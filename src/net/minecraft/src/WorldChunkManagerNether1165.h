#pragma once

#include "WorldChunkManager.h"

namespace Nether1165
{
class Generator;
}

// From Mojang 1.16.5: the Nether biome lookup of a NewFeatures world
// (MultiNoiseBiomeSource preset NETHER through the FuzzyOffsetBiomeZoomer).
// The 1.5.2 biome API is 2D, so a block column answers with the 3D 1.16.5 biome
// at Nether1165::BIOME_ARRAY_Y, the same layer ChunkProviderHell stores in each
// chunk's biome array. The 4-block "generation" lookups return the noise biome
// of that quart cell. Temperature/rainfall stay those of WorldChunkManagerHell.
class WorldChunkManagerNether1165 : public WorldChunkManager
{
public:
	explicit WorldChunkManagerNether1165(long_t seed);
	~WorldChunkManagerNether1165() override;

	BiomeGenBase *getBiomeGenAt(int_t x, int_t z) override;
	double getTemperature(int_t x, int_t z) override;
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
	Nether1165::Generator *generator;
};
