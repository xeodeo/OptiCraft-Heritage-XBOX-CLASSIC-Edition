#pragma once

#include <vector>

#include "WorldGenerator.h"

class Chunk;

// net.minecraft.src.WorldGenMinable
class WorldGenMinable : public WorldGenerator
{
public:
	WorldGenMinable(int_t i, int_t j);
	WorldGenMinable(int_t i, int_t j, int_t targetBlockId);

	bool generate(World *world, Random &random, int_t i, int_t j, int_t k) override;
	// From erluza 997144c6: generates directly into a newly built Chunk's 16-bit
	// ExtendedBlockStorage so block IDs >= 256 (copper ore) work before skylight.
	bool generateInChunk(Chunk *chunk, Random &random, int_t chunkX, int_t chunkZ,
	                     int_t i, int_t j, int_t k);

private:
	int_t minableBlockId;
	int_t numberOfBlocks;
	int_t targetBlockId;
	// sin(l * pi / numberOfBlocks) + 1 for each step of a vein, filled by the first one.
	std::vector<double> stepWidth;
};
