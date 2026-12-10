#pragma once

// From Mojang 1.16.5: the biome decoration of the five Nether biomes, i.e.
// ChunkGenerator.applyBiomeDecoration + Biome.generate with the configured
// features of VanillaBiomes / BiomeDefaultFeatures / Features, their
// decorators (count, square, range, very_biased_range, chance, depth_average,
// heightmap_spread_double, fire, glowstone, magma, count_multilayer) and the
// features themselves (spring, random_patch, glowstone_blob, ore,
// no_surface_ore, basalt_pillar, delta_feature, replace_blobs, basalt_columns,
// weeping_vines, twisting_vines, nether_forest_vegetation, huge_fungus).
// Ported line by line, same random draws in the same order.
//
// Engine independent like Nether1165Generator: the features see the world
// through DecorationLevel (palette blocks). ChunkProviderHell maps it to the
// 1.5.2 World; tools/nether1165 maps it to plain chunk buffers and compares
// the result with the jar (NetherDecorDump.java).
//
// Structures are not generated here (1.5.2 keeps its own fortress), but their
// feature-seed indices are kept, as Biome.generate does.

#include "Nether1165Generator.h"

#include <cstdint>
#include <vector>

namespace Nether1165
{

class DecorationLevel
{
public:
	virtual ~DecorationLevel() {}
	// Only called with 0 <= y < 256 (the features see AIR outside).
	virtual std::uint8_t getBlock(int_t x, int_t y, int_t z) = 0;
	// age: GrowingPlantHeadBlock.AGE (0..25) for WEEPING_VINES / TWISTING_VINES;
	// 1 for the LAVA of SpringFeature (it also schedules a liquid tick); else 0.
	virtual void setBlock(int_t x, int_t y, int_t z, std::uint8_t block, int_t age) = 0;
};

class Decorator
{
public:
	explicit Decorator(const Generator &generator);

	// Decorates 1.16.5 chunk (cx, cz). The features read and write around it
	// (about 16 blocks out in x/z), so the neighbouring chunks must already
	// have their terrain, as in the 1.16.5 FEATURES step.
	void decorate(DecorationLevel &level, int_t cx, int_t cz);

	struct Pos
	{
		int_t x, y, z;
	};

	// Incremental / sliced state for decorate() (Xbox bounded-frame streaming).
	// Runs one feature (or a bounded sub-batch of heavy features such as DELTA,
	// BASALT_BLOBS, ORE_QUARTZ_DELTAS, HUGE_FUNGUS) per advanceDecorate() call
	// with the exact same WorldgenRandom draws and block write order as decorate().
	struct Task
	{
		int_t cx = 0;
		int_t cz = 0;
		int_t biome = 0;
		long_t decorationSeed = 0;
		int_t stepIdx = 0;
		int_t featureIdx = 0;
		bool subActive = false;
		bool gatheringPositions = false;
		bool mlFound = false;
		int_t mlLayer = 0;
		int_t subCursor = 0;
		int_t subTotal = 0;
		bool done = true;
		WorldgenRandom r;
		std::vector<Pos> positions;

		bool isDone() const { return done; }
		void reset()
		{
			done = true;
			subActive = false;
			gatheringPositions = false;
			mlFound = false;
			mlLayer = 0;
			subCursor = 0;
			subTotal = 0;
			positions.clear();
		}
	};

	void beginDecorate(Task &task, int_t cx, int_t cz) const;
	// Advances one bounded feature slice and returns true when decoration is done.
	bool advanceDecorate(Task &task, DecorationLevel &level);

	// WeightedStateProvider keeps its entries in the order of its last
	// shuffle (WeightedList sorts the shared list in place). Java keeps that
	// order for the life of the process; we keep it per Decorator.
	struct WeightedProvider
	{
		int_t count;
		std::uint8_t block[4];
		int_t weight[4];
		std::uint8_t order[4];
		double randWeight[4];
	};

private:
	const Generator &generator;
	WeightedProvider crimsonForest;
	WeightedProvider warpedForest;
	std::vector<std::uint8_t> oreBits;
};

}
