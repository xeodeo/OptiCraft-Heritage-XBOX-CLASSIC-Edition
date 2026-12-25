#pragma once

#include <vector>

#include "java/Type.h"

class Random;

// Java 1.7.10 overworld terrain shape and surface (net/minecraft/world/gen/ChunkProviderGenerate.java
// and BiomeGenBase/BiomeGenHills/BiomeGenTaiga/BiomeGenSavanna$Mutated/BiomeGenMesa/BiomeGenSwamp
// genTerrainBlocks), cut to 128 blocks of height (user decision 25-12, buzon 227): only the bottom
// 17 of the 33 density levels are computed. Every density sample is independent of the levels
// above it, so y 0..127 comes out exactly as in Java; only the few peaks Java builds above y=127
// (about 0.05 % of columns, Extreme Hills) are cut flat.
//
// Plain ids and byte buffers, no engine types, so tools/gen1710 builds it on the PC and compares
// it with the jar. Buffers are 32768 bytes, index (x * 16 + z) * 128 + y, as the engine's.
namespace Terrain1710
{
constexpr int_t HEIGHT = 128;
constexpr int_t BLOCKS = 16 * 16 * HEIGHT;

class ImprovedNoise; // NoiseGeneratorImproved
class SimplexNoise;  // NoiseGeneratorSimplex

// NoiseGeneratorOctaves (1.7.10: octaves of NoiseGeneratorImproved).
class Octaves
{
public:
	Octaves(Random &rand, int_t octaves);
	~Octaves();
	Octaves(const Octaves &) = delete;
	Octaves &operator=(const Octaves &) = delete;
	void generate(std::vector<double> &out, int_t x, int_t y, int_t z, int_t w, int_t h, int_t d,
		double sx, double sy, double sz) const;
	// The 2D overload: y 10, height 1, y scale 1.0 (the last Java argument is unused).
	void generate2D(std::vector<double> &out, int_t x, int_t z, int_t w, int_t d, double sx, double sz) const;

private:
	std::vector<ImprovedNoise *> layers;
};

// NoiseGeneratorPerlin (1.7.10: octaves of NoiseGeneratorSimplex).
class Perlin
{
public:
	Perlin(Random &rand, int_t octaves);
	~Perlin();
	Perlin(const Perlin &) = delete;
	Perlin &operator=(const Perlin &) = delete;
	double sample(double x, double z) const;                           // func_151601_a
	void generate(std::vector<double> &out, double x, double z, int_t w, int_t h,
		double sx, double sz, double ampScale, double freqScale = 0.5) const; // func_151600_a

private:
	std::vector<SimplexNoise *> layers;
};

class Generator
{
public:
	explicit Generator(long_t worldSeed);
	~Generator();

	// ChunkProviderGenerate.func_147424_a. biomes10x10: getBiomesForGeneration(cx*4-2, cz*4-2, 10, 10).
	void generateTerrain(int_t chunkX, int_t chunkZ, const int_t *biomes10x10, byte_t *blocks);

	// ChunkProviderGenerate.replaceBlocksForBiome. rand is the chunk's Random right after its
	// setSeed in provideChunk; biomes16x16: loadBlockGeneratorData(cx*16, cz*16, 16, 16).
	void replaceBlocksForBiome(int_t chunkX, int_t chunkZ, Random &rand, const int_t *biomes16x16,
		byte_t *blocks, byte_t *metadata);

	// MapGenCaves then MapGenRavine (MapGenBase.generate, range 8) on the chunk buffer, after
	// replaceBlocksForBiome. biomes16x16 as for replaceBlocksForBiome.
	void carve(int_t chunkX, int_t chunkZ, const int_t *biomes16x16, byte_t *blocks);
	// The same sweep in slices of at most budget source columns (<= 0: all). cursor starts at 0
	// and belongs to the caller with the block buffer; returns true once the sweep is complete.
	bool carveRange(int_t chunkX, int_t chunkZ, const int_t *biomes16x16, byte_t *blocks,
		int_t &cursor, int_t budget);

	// The three Octaves the populate step and mob spawning still use (noiseGen5, noiseGen6 is
	// internal, mobSpawnerNoise), in Java's creation order.
	const Octaves &mobSpawnerNoise() const { return *mobSpawner; }

private:
	void densityField(int_t x, int_t z, const int_t *biomes10x10);
	void genBiomeTerrain(int_t biome, Random &rand, byte_t *blocks, byte_t *metadata, int_t x, int_t z,
		double noise, int_t top, int_t topMeta, int_t filler);
	void genMesaTerrain(int_t biome, Random &rand, byte_t *blocks, byte_t *metadata, int_t x, int_t z,
		double noise);
	byte_t mesaBand(int_t x, int_t y, int_t z) const;
	void caveSource(Random &rand, int_t srcX, int_t srcZ, int_t chunkX, int_t chunkZ, byte_t *blocks);
	void ravineSource(Random &rand, int_t srcX, int_t srcZ, int_t chunkX, int_t chunkZ, byte_t *blocks);
	void caveNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
		float width, float yaw, float pitch, int_t step, int_t steps, double vscale);
	void ravineNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
		float width, float yaw, float pitch, int_t step, int_t steps, double vscale);
	// Shared by both carvers: the water test and the carving of one ellipsoid step.
	bool carveStep(int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z, double hr, double vr,
		bool ravine, const float *ravineWidth);

	long_t worldSeed;
	const int_t *carveBiomes; // biomes16x16 of the chunk being carved
	// BiomeGenBase.topBlock per biome object as the last genTerrainBlocks left it: Hills, Mega
	// Taiga and Savanna M rewrite their own field per column, and the carvers read it back
	// (MapGenCaves.java:166) for the dirt under carved grass.
	int_t instanceTop[256];
	Octaves *noiseMain1; // field_147431_j
	Octaves *noiseMain2; // field_147432_k
	Octaves *noiseSelect; // field_147429_l
	Perlin *stoneNoiseGen; // field_147430_m
	Octaves *noiseGen5;
	Octaves *noiseGen6;
	Octaves *mobSpawner;
	float parabolicField[25];
	std::vector<double> field;      // field_147434_q, 5x17x5 (Java: 5x33x5)
	std::vector<double> depthNoise; // field_147426_g
	std::vector<double> selectNoise; // field_147427_d
	std::vector<double> main1Noise; // field_147428_e
	std::vector<double> main2Noise; // field_147425_f
	std::vector<double> stoneNoise;

	// BiomeGenMesa state (bands from the world seed, func_150619_a).
	byte_t mesaBands[64];
	Perlin *mesaBandNoise;  // field_150625_aG
	Perlin *bryceNoise;     // field_150623_aE
	Perlin *bryceHeight;    // field_150624_aF
};
}
