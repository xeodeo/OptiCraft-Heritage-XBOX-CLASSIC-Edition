#include "WorldChunkManagerNether.h"

#include <algorithm>
#include <cstdint>

#include "BiomeGenBase.h"
#include "ChunkPosition.h"
#include "java/Random.h"

// From erluza 8087fd86 (WorldChunkManagerNether). Only the cell cache is ours.
namespace
{
constexpr int_t kCellSize = 192;
constexpr int_t kCellJitter = 64;
constexpr int_t kCellJitterRange = kCellSize - kCellJitter * 2;
constexpr int_t kBiomeGroup = 5;

uint64_t mix64(uint64_t value)
{
    value ^= value >> 33;
    value *= UINT64_C(0xff51afd7ed558ccd);
    value ^= value >> 33;
    value *= UINT64_C(0xc4ceb9fe1a85ec53);
    value ^= value >> 33;
    return value;
}

int_t floorDiv(int_t value, int_t divisor)
{
    int_t quotient = value / divisor;
    const int_t remainder = value % divisor;
    if (remainder != 0 && ((remainder < 0) != (divisor < 0)))
        --quotient;
    return quotient;
}

uint64_t cellHash(long_t seed, int_t cellX, int_t cellZ, int_t salt)
{
    uint64_t hash = static_cast<uint64_t>(seed);
    hash ^= static_cast<uint64_t>(static_cast<uint32_t>(cellX)) * UINT64_C(0x9E3779B97F4A7C15);
    hash ^= static_cast<uint64_t>(static_cast<uint32_t>(cellZ)) * UINT64_C(0xC2B2AE3D27D4EB4F);
    hash ^= static_cast<uint64_t>(static_cast<uint32_t>(salt)) * UINT64_C(0x165667B19E3779F9);
    return mix64(hash);
}

bool containsBiome(const std::vector<BiomeGenBase *> &biomes, BiomeGenBase *biome)
{
    return std::find(biomes.begin(), biomes.end(), biome) != biomes.end();
}
}

WorldChunkManagerNether::WorldChunkManagerNether(long_t seed)
    : WorldChunkManager()
    , worldSeed(seed)
{
    spawnBiomes.push_back(BiomeGenBase::netherWastes);
    spawnBiomes.push_back(BiomeGenBase::soulSandValley);
    spawnBiomes.push_back(BiomeGenBase::crimsonForest);
    spawnBiomes.push_back(BiomeGenBase::warpedForest);
    spawnBiomes.push_back(BiomeGenBase::basaltDeltas);
    for (BiomeGenBase *biome : spawnBiomes)
        if (biome != nullptr)
            biomesToSpawnIn.push_back(biome);
}

WorldChunkManagerNether::~WorldChunkManagerNether() = default;

// OptiCraft: the 3x3 cell centres and biome picks only change when the sample
// crosses a 192-block cell, so a 16x16 chunk sample reuses them instead of
// redoing 9 64-bit hashes per column (the R5900 has no 64-bit multiply; the
// per-column work was ~2300 software multiplies per chunk). The cache lives on
// the caller's stack, so worker threads never share it.
struct WorldChunkManagerNether::CellCache
{
    bool valid = false;
    int_t baseCellX = 0;
    int_t baseCellZ = 0;
    int_t centerX[9] = {};
    int_t centerZ[9] = {};
    int_t biome[9] = {};
};

BiomeGenBase *WorldChunkManagerNether::biomeAt(int_t x, int_t z) const
{
    CellCache cache;
    return biomeAt(x, z, cache);
}

BiomeGenBase *WorldChunkManagerNether::biomeAt(int_t x, int_t z, CellCache &cache) const
{
    BiomeGenBase *biomes[5] = {
        BiomeGenBase::netherWastes,
        BiomeGenBase::soulSandValley,
        BiomeGenBase::crimsonForest,
        BiomeGenBase::warpedForest,
        BiomeGenBase::basaltDeltas,
    };

    const int_t baseCellX = floorDiv(x, kCellSize);
    const int_t baseCellZ = floorDiv(z, kCellSize);
    if (!cache.valid || cache.baseCellX != baseCellX || cache.baseCellZ != baseCellZ)
    {
        int_t n = 0;
        for (int_t dx = -1; dx <= 1; ++dx)
        {
            for (int_t dz = -1; dz <= 1; ++dz, ++n)
            {
                const int_t cellX = baseCellX + dx;
                const int_t cellZ = baseCellZ + dz;
                cache.centerX[n] = cellX * kCellSize + kCellJitter +
                    static_cast<int_t>(cellHash(worldSeed, cellX, cellZ, 0) % kCellJitterRange);
                cache.centerZ[n] = cellZ * kCellSize + kCellJitter +
                    static_cast<int_t>(cellHash(worldSeed, cellX, cellZ, 1) % kCellJitterRange);
                // A 5x5 Latin-square group contains each biome exactly five
                // times. This keeps every biome at ~20% of the world while
                // the 192-block Voronoi cells keep the regions large.
                const int_t groupX = floorDiv(cellX, kBiomeGroup);
                const int_t groupZ = floorDiv(cellZ, kBiomeGroup);
                const int_t localX = cellX - groupX * kBiomeGroup;
                const int_t localZ = cellZ - groupZ * kBiomeGroup;
                const int_t offset = static_cast<int_t>(cellHash(worldSeed, groupX, groupZ, 3) % kBiomeGroup);
                cache.biome[n] = (localX + localZ * 2 + offset) % kBiomeGroup;
            }
        }
        cache.baseCellX = baseCellX;
        cache.baseCellZ = baseCellZ;
        cache.valid = true;
    }

    // Same visiting order and strict "<" as upstream, so ties resolve the same.
    int_t bestBiome = 0;
    int64_t bestDistance = INT64_MAX;
    for (int_t n = 0; n < 9; ++n)
    {
        const int_t deltaX = x - cache.centerX[n];
        const int_t deltaZ = z - cache.centerZ[n];
        const int64_t distance = static_cast<int64_t>(deltaX) * deltaX +
                                 static_cast<int64_t>(deltaZ) * deltaZ;
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestBiome = cache.biome[n];
        }
    }

    BiomeGenBase *biome = biomes[bestBiome];
    return biome != nullptr ? biome : BiomeGenBase::netherWastes;
}

void WorldChunkManagerNether::sampleBiomes(int_t x, int_t z, int_t width, int_t height,
                                           std::vector<BiomeGenBase *> &out)
{
    const int_t count = checkedBiomeAreaCount(width, height);
    if (out.size() < static_cast<std::size_t>(count))
        out.resize(static_cast<std::size_t>(count));
    CellCache cache;
    for (int_t j = 0; j < height; ++j)
        for (int_t i = 0; i < width; ++i)
            out[static_cast<std::size_t>(i + j * width)] = biomeAt(x + i, z + j, cache);
}

BiomeGenBase *WorldChunkManagerNether::getBiomeGenAt(int_t x, int_t z)
{
    return biomeAt(x, z);
}

BiomeNoiseBuffer &WorldChunkManagerNether::getTemperatures(BiomeNoiseBuffer &values,
                                                           int_t x, int_t z, int_t width, int_t height)
{
    const int_t count = checkedBiomeAreaCount(width, height);
    if (values.size() < static_cast<std::size_t>(count))
        values.resize(static_cast<std::size_t>(count));
    std::fill(values.begin(), values.begin() + count, static_cast<biome_noise_real_t>(2.0f));
    (void)x;
    (void)z;
    return values;
}

BiomeNoiseBuffer &WorldChunkManagerNether::getRainfall(BiomeNoiseBuffer &values,
                                                        int_t x, int_t z, int_t width, int_t height)
{
    const int_t count = checkedBiomeAreaCount(width, height);
    if (values.size() < static_cast<std::size_t>(count))
        values.resize(static_cast<std::size_t>(count));
    std::fill(values.begin(), values.begin() + count, static_cast<biome_noise_real_t>(0.0f));
    (void)x;
    (void)z;
    return values;
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether::getBiomesForGeneration(
    std::vector<BiomeGenBase *> &values, int_t x, int_t z, int_t width, int_t height)
{
    sampleBiomes(x, z, width, height, values);
    return values;
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether::loadBlockGeneratorData(
    std::vector<BiomeGenBase *> &values, int_t x, int_t z, int_t width, int_t height)
{
    sampleBiomes(x, z, width, height, values);
    return values;
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether::getBiomeGenAt(
    std::vector<BiomeGenBase *> &values, int_t x, int_t z, int_t width, int_t height, bool)
{
    sampleBiomes(x, z, width, height, values);
    return values;
}

ChunkPosition *WorldChunkManagerNether::findBiomePosition(
    int_t x, int_t z, int_t radius, const std::vector<BiomeGenBase *> &allowedBiomes, Random &random)
{
    for (int_t attempt = 0; attempt < 1000; ++attempt)
    {
        const int_t sampleX = x + random.nextInt(radius * 2 + 1) - radius;
        const int_t sampleZ = z + random.nextInt(radius * 2 + 1) - radius;
        if (containsBiome(allowedBiomes, biomeAt(sampleX, sampleZ)))
            return new ChunkPosition(sampleX, 0, sampleZ);
    }
    return nullptr;
}

bool WorldChunkManagerNether::areBiomesViable(
    int_t x, int_t z, int_t, const std::vector<BiomeGenBase *> &allowedBiomes)
{
    return containsBiome(allowedBiomes, biomeAt(x, z));
}
