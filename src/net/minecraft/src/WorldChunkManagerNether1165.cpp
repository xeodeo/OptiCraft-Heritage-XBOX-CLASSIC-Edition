#include "WorldChunkManagerNether1165.h"

#include "BiomeGenBase.h"
#include "ChunkPosition.h"
#include "Nether1165Generator.h"
#include "java/Arithmetic.h"
#include "java/Random.h"

#include <algorithm>

namespace
{
BiomeGenBase *biomeForId(int_t id)
{
	BiomeGenBase *biome = id >= 0 && id < BiomeGenBase::BIOME_REGISTRY_SIZE ? BiomeGenBase::biomeList[id] : nullptr;
	return biome != nullptr ? biome : BiomeGenBase::hell;
}

bool containsBiome(const std::vector<BiomeGenBase *> &biomes, BiomeGenBase *biome)
{
	return std::find(biomes.begin(), biomes.end(), biome) != biomes.end();
}

// Same temperature/rainfall as the vanilla Nether manager (WorldChunkManagerHell(hell, 1.0, 0.0)).
const float NETHER_TEMPERATURE = 1.0f;
const float NETHER_RAINFALL = 0.0f;
}

WorldChunkManagerNether1165::WorldChunkManagerNether1165(long_t seed)
	: WorldChunkManager()
	, generator(new Nether1165::Generator(seed))
{
}

WorldChunkManagerNether1165::~WorldChunkManagerNether1165()
{
	delete generator;
}

BiomeGenBase *WorldChunkManagerNether1165::getBiomeGenAt(int_t x, int_t z)
{
	return biomeForId(Nether1165::BIOME_ID_BASE + generator->biomeAt(x, Nether1165::BIOME_ARRAY_Y, z));
}

double WorldChunkManagerNether1165::getTemperature(int_t, int_t)
{
	return static_cast<double>(NETHER_TEMPERATURE);
}

BiomeNoiseBuffer &WorldChunkManagerNether1165::getTemperatures(BiomeNoiseBuffer &values,
                                                                int_t, int_t, int_t width, int_t height)
{
	const int_t count = checkedBiomeAreaCount(width, height);
	if (values.size() < static_cast<std::size_t>(count))
		values.resize(static_cast<std::size_t>(count));
	std::fill(values.begin(), values.begin() + count, static_cast<biome_noise_real_t>(NETHER_TEMPERATURE));
	return values;
}

BiomeNoiseBuffer &WorldChunkManagerNether1165::getRainfall(BiomeNoiseBuffer &values,
                                                            int_t, int_t, int_t width, int_t height)
{
	const int_t count = checkedBiomeAreaCount(width, height);
	if (values.size() < static_cast<std::size_t>(count))
		values.resize(static_cast<std::size_t>(count));
	std::fill(values.begin(), values.begin() + count, static_cast<biome_noise_real_t>(NETHER_RAINFALL));
	return values;
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether1165::getBiomesForGeneration(std::vector<BiomeGenBase *> &values,
                                                                                  int_t x, int_t z, int_t width, int_t height)
{
	const int_t count = checkedBiomeAreaCount(width, height);
	if (values.size() < static_cast<std::size_t>(count))
		values.resize(static_cast<std::size_t>(count));
	for (int_t dz = 0; dz < height; ++dz)
		for (int_t dx = 0; dx < width; ++dx)
			values[static_cast<std::size_t>(dz * width + dx)] =
				biomeForId(Nether1165::BIOME_ID_BASE + generator->noiseBiome(x + dx, z + dz));
	return values;
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether1165::loadBlockGeneratorData(std::vector<BiomeGenBase *> &values,
                                                                                  int_t x, int_t z, int_t width, int_t height)
{
	return getBiomeGenAt(values, x, z, width, height, true);
}

std::vector<BiomeGenBase *> &WorldChunkManagerNether1165::getBiomeGenAt(std::vector<BiomeGenBase *> &values,
                                                                         int_t x, int_t z, int_t width, int_t height,
                                                                         bool)
{
	const int_t count = checkedBiomeAreaCount(width, height);
	if (values.size() < static_cast<std::size_t>(count))
		values.resize(static_cast<std::size_t>(count));
	for (int_t dz = 0; dz < height; ++dz)
		for (int_t dx = 0; dx < width; ++dx)
			values[static_cast<std::size_t>(dz * width + dx)] = getBiomeGenAt(x + dx, z + dz);
	return values;
}

// Same walk as the 1.5.2 WorldChunkManager.findBiomePosition (4-block cells,
// reservoir pick), over the 1.16.5 noise biomes.
ChunkPosition *WorldChunkManagerNether1165::findBiomePosition(int_t x, int_t z, int_t radius,
                                                               const std::vector<BiomeGenBase *> &allowedBiomes,
                                                               Random &random)
{
	const int_t x0 = JavaArithmetic::intSub(x, radius) >> 2;
	const int_t z0 = JavaArithmetic::intSub(z, radius) >> 2;
	const int_t x1 = JavaArithmetic::intAdd(x, radius) >> 2;
	const int_t z1 = JavaArithmetic::intAdd(z, radius) >> 2;
	const int_t width = x1 - x0 + 1;
	const int_t height = z1 - z0 + 1;
	ChunkPosition *found = nullptr;
	int_t matches = 0;
	for (int_t i = 0; i < width * height; ++i)
	{
		const int_t qx = x0 + i % width;
		const int_t qz = z0 + i / width;
		BiomeGenBase *biome = biomeForId(Nether1165::BIOME_ID_BASE + generator->noiseBiome(qx, qz));
		if (containsBiome(allowedBiomes, biome) && (found == nullptr || random.nextInt(matches + 1) == 0))
		{
			delete found;
			found = new ChunkPosition(qx << 2, 0, qz << 2);
			++matches;
		}
	}
	return found;
}

bool WorldChunkManagerNether1165::areBiomesViable(int_t x, int_t z, int_t radius,
                                                   const std::vector<BiomeGenBase *> &allowedBiomes)
{
	const int_t x0 = JavaArithmetic::intSub(x, radius) >> 2;
	const int_t z0 = JavaArithmetic::intSub(z, radius) >> 2;
	const int_t x1 = JavaArithmetic::intAdd(x, radius) >> 2;
	const int_t z1 = JavaArithmetic::intAdd(z, radius) >> 2;
	for (int_t qz = z0; qz <= z1; ++qz)
		for (int_t qx = x0; qx <= x1; ++qx)
			if (!containsBiome(allowedBiomes, biomeForId(Nether1165::BIOME_ID_BASE + generator->noiseBiome(qx, qz))))
				return false;
	return true;
}
