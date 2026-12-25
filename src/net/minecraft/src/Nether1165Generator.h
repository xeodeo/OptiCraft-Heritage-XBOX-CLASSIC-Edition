#pragma once

// From Mojang 1.16.5: the Nether chunk generator, ported line by line from
// MultiNoiseBiomeSource (preset NETHER), FuzzyOffsetBiomeZoomer,
// NoiseBasedChunkGenerator with the NETHER NoiseGeneratorSettings, the four
// Nether surface builders and NetherWorldCarver. Only used by worlds created
// with NewFeatures ("Bloques 26.3"); every other world keeps the 1.5.2 Nether.
//
// Engine independent (see Nether1165Noise.h): it writes a 16x16x128 column
// buffer of the small palette below, indexed like the 1.5.2 byte chunk array
// ((x << 11) | (z << 7) | y). ChunkProviderHell maps the palette to block ids;
// tools/nether1165 builds the same file on the PC to compare with the jar.

#include "Nether1165Noise.h"

#include <cstdint>

namespace Nether1165
{

enum Block : std::uint8_t
{
	AIR = 0, // AIR and CAVE_AIR
	NETHERRACK,
	LAVA,
	BEDROCK,
	SOUL_SAND,
	SOUL_SOIL,
	GRAVEL,
	BLACKSTONE,
	BASALT,
	CRIMSON_NYLIUM,
	WARPED_NYLIUM,
	MAGMA_BLOCK,
	NETHER_WART_BLOCK,
	WARPED_WART_BLOCK,
	BLOCK_COUNT, // generateChunk only writes the blocks above

	// Blocks the 1.16.5 biome decoration (Nether1165Features) places or reads.
	// FIRE..TWISTING_VINES_PLANT keep the order of tools/nether1165/NetherDecorDump.java.
	FIRE = BLOCK_COUNT,
	SOUL_FIRE,
	GLOWSTONE,
	BROWN_MUSHROOM,
	RED_MUSHROOM,
	NETHER_QUARTZ_ORE,
	NETHER_GOLD_ORE,
	ANCIENT_DEBRIS,
	CRIMSON_ROOTS,
	WARPED_ROOTS,
	NETHER_SPROUTS,
	CRIMSON_FUNGUS,
	WARPED_FUNGUS,
	CRIMSON_STEM,
	WARPED_STEM,
	SHROOMLIGHT,
	WEEPING_VINES,
	WEEPING_VINES_PLANT,
	TWISTING_VINES,
	TWISTING_VINES_PLANT,
	// Only read, never placed: what the world can hold besides the above
	// (the 1.5.2 fortress and anything else, by shape).
	NETHER_BRICKS,
	NETHER_BRICK_FENCE,
	NETHER_BRICK_STAIRS,
	NETHER_WART,
	CHEST,
	SPAWNER,
	WATER,
	OTHER_SOLID,    // full opaque cube (isSolidRender, sturdy, blocks motion)
	OTHER_NONSOLID, // anything else that is not air (blocks motion, not replaceable)
	PALETTE_COUNT
};

// Order of MultiNoiseBiomeSource.Preset.NETHER; biome id = BIOME_ID_BASE + index.
enum Biome : std::uint8_t
{
	NETHER_WASTES = 0,
	SOUL_SAND_VALLEY,
	CRIMSON_FOREST,
	WARPED_FOREST,
	BASALT_DELTAS,
	BIOME_COUNT
};
// 1.7.10: was 23 in the 1.6.4 build, but Java 1.7.10 uses 23-27 for Jungle Edge, Deep Ocean,
// Stone Beach, Cold Beach and Birch Forest (BiomeGenBase.java:156-173). 169..173 is free in
// 1.7.10 (its mutated biomes stop at 167) and makes soul sand valley .. basalt deltas land on
// their real 1.16.5 ids 170..173. Old Nether chunks are converted on load (AnvilChunkLoader).
constexpr int_t BIOME_ID_BASE = 169;
// Base used by the 1.6.4 build; only for converting saved chunks.
constexpr int_t OLD_BIOME_ID_BASE_164 = 23;
constexpr int_t HEIGHT = 128;
constexpr int_t SEA_LEVEL = 32;
// The 2D chunk biome array stores the 3D 1.16.5 biome sampled at this height.
constexpr int_t BIOME_ARRAY_Y = 64;

inline int_t blockIndex(int_t x, int_t y, int_t z) { return (x << 11) | (z << 7) | y; }

class Generator
{
public:
	explicit Generator(long_t seed);
	~Generator();
	Generator(const Generator &) = delete;
	Generator &operator=(const Generator &) = delete;

	long_t seed() const { return worldSeed; }

	// MultiNoiseBiomeSource.getNoiseBiome(qx, qy, qz); the NETHER preset has
	// useY = false, so the quart y is ignored.
	int_t noiseBiome(int_t qx, int_t qz) const;
	// BiomeManager.getBiome(BlockPos) with FuzzyOffsetBiomeZoomer: 3D, because
	// the zoomer's jitter includes y even though the noise biome does not.
	int_t biomeAt(int_t x, int_t y, int_t z) const;

	// Biomes, NOISE, SURFACE (+bedrock) and CARVERS of chunk (cx, cz).
	// blocks: 16*16*128 palette bytes; biomes (optional): 256 indices z*16+x,
	// each biomeAt(x, BIOME_ARRAY_Y, z) as an id (BIOME_ID_BASE + Biome).
	// carve = false is only for the comparison tool (stops before CARVERS).
	void generateChunk(int_t cx, int_t cz, std::uint8_t *blocks, std::uint8_t *biomes, bool carve = true);

	// Incremental / sliced state for generateChunk() (Xbox bounded-frame streaming).
	// Holds its own noiseBiomeCache, surfaceRng and carvingMask so an interleaved
	// synchronous generateChunk() call cannot clobber an in-flight task.
	// Bit-identical to generateChunk(): same RNG draws, same float/double order.
	struct ChunkTask
	{
		enum class Stage : std::uint8_t
		{
			Idle = 0,
			Biomes,
			NoiseCols,
			NoiseFill,
			Surface,
			Carvers,
			BiomeArray,
			Done
		};

		int_t cx = 0;
		int_t cz = 0;
		bool carve = true;
		std::uint8_t *blocks = nullptr;
		std::uint8_t *biomes = nullptr;
		Stage stage = Stage::Idle;
		int_t sub = 0;
		int_t cacheQx0 = 0;
		int_t cacheQz0 = 0;
		std::uint8_t noiseBiomeCache[6][6] = {};
		WorldgenRandom surfaceRng;
		std::vector<std::uint8_t> carvingMask;

		bool isDone() const { return stage == Stage::Done; }
		void reset()
		{
			stage = Stage::Idle;
			sub = 0;
			blocks = nullptr;
			biomes = nullptr;
		}
	};

	void beginChunk(ChunkTask &task, int_t cx, int_t cz, std::uint8_t *blocks, std::uint8_t *biomes, bool carve = true);
	// Advances one bounded slice (~1-3 ms on Xbox) and returns true when Done.
	bool advanceChunk(ChunkTask &task);

private:
	struct Impl;
	Impl *impl;
	long_t worldSeed;
};

}
