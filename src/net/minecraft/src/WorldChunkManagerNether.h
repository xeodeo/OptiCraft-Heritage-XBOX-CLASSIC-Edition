#pragma once

#include <memory>
#include <vector>

#include "WorldChunkManager.h"

class Random;

// From erluza 8087fd86. Five-biome Nether source used only when New Features is enabled. It uses a
// jittered 160-block Voronoi cell map instead of high-frequency noise: this
// guarantees large, evenly distributed biomes on the PS2 without the modern
// multi-noise density router.
class WorldChunkManagerNether : public WorldChunkManager
{
public:
    explicit WorldChunkManagerNether(long_t worldSeed);
    ~WorldChunkManagerNether() override;

    BiomeGenBase *getBiomeGenAt(int_t x, int_t z) override;
    BiomeNoiseBuffer &getTemperatures(BiomeNoiseBuffer &values,
                                      int_t x, int_t z, int_t width, int_t height) override;
    BiomeNoiseBuffer &getRainfall(BiomeNoiseBuffer &values,
                                  int_t x, int_t z, int_t width, int_t height) override;
    std::vector<BiomeGenBase *> &getBiomesForGeneration(std::vector<BiomeGenBase *> &values,
                                                         int_t x, int_t z, int_t width, int_t height) override;
    std::vector<BiomeGenBase *> &loadBlockGeneratorData(std::vector<BiomeGenBase *> &values,
                                                         int_t x, int_t z, int_t width, int_t height) override;
    std::vector<BiomeGenBase *> &getBiomeGenAt(std::vector<BiomeGenBase *> &values,
                                                int_t x, int_t z, int_t width, int_t height,
                                                bool useCache) override;
    ChunkPosition *findBiomePosition(int_t x, int_t z, int_t radius,
                                     const std::vector<BiomeGenBase *> &allowedBiomes,
                                     Random &random) override;
    bool areBiomesViable(int_t x, int_t z, int_t radius,
                         const std::vector<BiomeGenBase *> &allowedBiomes) override;

private:
    void sampleBiomes(int_t x, int_t z, int_t width, int_t height,
                      std::vector<BiomeGenBase *> &out);
    BiomeGenBase *biomeAt(int_t x, int_t z) const;
    struct CellCache;
    BiomeGenBase *biomeAt(int_t x, int_t z, CellCache &cache) const;

    long_t worldSeed;
    std::vector<BiomeGenBase *> spawnBiomes;
};
