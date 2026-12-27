#pragma once
#include "NoiseBuffer.h"

#include <vector>

#include <array>
#include "NoiseGenerator.h"
#include "java/Random.h"
#include "java/Type.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_FLOAT_TERRAIN_NOISE
using perlin_real_t = float;
#else
using perlin_real_t = double;
#endif

// net.minecraft.src.NoiseGeneratorPerlin
class NoiseGeneratorPerlin : public NoiseGenerator
{
public:
	NoiseGeneratorPerlin();
	NoiseGeneratorPerlin(Random &random);

	perlin_real_t generateNoise(perlin_real_t d, perlin_real_t d1, perlin_real_t d2);
	// Java uses double throughout this math. Keep the low-CPU float shortcut
	// isolated so normal PC/Wii profiles preserve vanilla precision.
	perlin_real_t lerp(perlin_real_t d, perlin_real_t d1, perlin_real_t d2);
	perlin_real_t getBlockMetadata(int_t i, perlin_real_t d, perlin_real_t d1);
	perlin_real_t grad(int_t i, perlin_real_t d, perlin_real_t d1, perlin_real_t d2);
	perlin_real_t getDropItemId(perlin_real_t d, perlin_real_t d1);
	void getCanSpawnHere(TerrainNoiseBuffer &ad, perlin_real_t d, perlin_real_t d1, perlin_real_t d2,
	                int_t i, int_t j, int_t k,
	                perlin_real_t d3, perlin_real_t d4, perlin_real_t d5, perlin_real_t d6);

#if !PLATFORM_FLOAT_TERRAIN_NOISE
	// The terrain density grid of ChunkProviderGenerate: 5 x 17 x 5 samples, y origin 0.
	static constexpr int_t FIELD_SIDE = 5;
	static constexpr int_t FIELD_LEVELS = 17;
	// getCanSpawnHere() on that grid for the levels set in need[x * 5 + z] (bit y) only. Writes
	// (add false) or adds value * amp to out[(x * 5 + z) * 17 + y]. Same value as getCanSpawnHere
	// for every level written, including its reuse of the x-lerped edges along a run of equal Y
	// cells; see the definition.
	void populateField(double *out, bool add, const unsigned *need, double x0, double z0,
	                   double sx, double sy, double sz, double amp) const;
#endif

	perlin_real_t xCoord;
	perlin_real_t yCoord;
	perlin_real_t zCoord;

private:
	std::array<int_t, 512> permutations;
};
