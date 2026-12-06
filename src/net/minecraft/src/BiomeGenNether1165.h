#pragma once

#include "BiomeGenBase.h"

// From Mojang 1.16.5 VanillaBiomes: the five Nether biomes (ids 23..27, free in
// 1.5.2: the overworld GenLayer only emits 0..22). Registered always, but only
// WorldChunkManagerNether1165 / ChunkProviderHell of a NewFeatures world hand
// them out; every other Nether stays the single 1.5.2 Hell biome.
class BiomeGenNether1165 : public BiomeGenBase
{
public:
	// index: Nether1165::Biome (0 nether_wastes .. 4 basalt_deltas).
	explicit BiomeGenNether1165(int_t index);

	int_t getNetherIndex() const { return netherIndex; }
	// BiomeSpecialEffects.fogColor, 0xRRGGBB.
	int_t getFogColor() const { return fogColor; }

private:
	int_t netherIndex;
	int_t fogColor;
};
