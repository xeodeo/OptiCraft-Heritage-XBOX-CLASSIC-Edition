// OFF check: the 1.5.2 Nether of a world WITHOUT NewFeatures must not change.
// Compiles the real ChunkProviderHell.cpp (HEAD, or an older copy given by
// off_dump.bat) with the real MapGenBase / MapGenCavesHell / noise / Random,
// and stubs for what the terrain does not use (World, fortress registry,
// NewFeatures switch = OFF). Prints a hash of generateHellTerrain +
// replaceHellBlocks + MapGenCavesHell for an area, the byte arrays
// ChunkProviderHell::provideChunk turns into a Chunk. Never part of a game build.
//
//   off_dump <seed> <chunkMin> <chunkCount> [out.bin]
#define private public
#define protected public
#include "ChunkProviderHell.h"
#include "Block.h"
#include "MapGenBase.h"
#include "MapGenNetherBridge.h"
#include "NewFeatures.h"
#include "World.h"
#include "java/Arithmetic.h"
#undef private
#undef protected

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
long_t g_seed = 0;

Block *fakeBlock(int_t id)
{
	void *raw = std::calloc(1, sizeof(Block));
	Block *b = static_cast<Block *>(raw);
	*const_cast<int_t *>(&b->blockID) = id;
	return b;
}
}

// ---- Stubs (the terrain path only needs the seed and the block ids) ----------
Block *Block::netherrack = nullptr;
Block *Block::lavaStill = nullptr;
Block *Block::lavaMoving = nullptr;
Block *Block::bedrock = nullptr;
Block *Block::slowSand = nullptr;
Block *Block::gravel = nullptr;
BlockGrass *Block::grass = nullptr;
Block *Block::dirt = nullptr;
long_t World::getRandomSeed() { return g_seed; }
bool NewFeatures::enabledForWorld(World *) { return false; }
MapGenStructure::MapGenStructure() {}
MapGenStructure::~MapGenStructure() {}
void MapGenStructure::generateChunk(World *, int_t, int_t, int_t, int_t, byte_t[]) {}
bool MapGenStructure::sourceNeedsGeneration(int_t, int_t) { return false; }
std::vector<ChunkPosition *> MapGenStructure::getStructureCoordinates() { return {}; }
MapGenNetherBridge::MapGenNetherBridge() {}
bool MapGenNetherBridge::canSpawnStructureAtCoords(int_t, int_t) { return false; }
StructureStart *MapGenNetherBridge::getStructureStart(int_t, int_t) { return nullptr; }

int main(int argc, char **argv)
{
	if (argc < 4)
		return 1;
	g_seed = std::strtoll(argv[1], nullptr, 10);
	const int chunkMin = std::atoi(argv[2]);
	const int chunkCount = std::atoi(argv[3]);

	Block::netherrack = fakeBlock(87);
	Block::lavaStill = fakeBlock(11);
	Block::lavaMoving = fakeBlock(10);
	Block::bedrock = fakeBlock(7);
	Block::slowSand = fakeBlock(88);
	Block::gravel = fakeBlock(13);
	Block::grass = reinterpret_cast<BlockGrass *>(fakeBlock(2));
	Block::dirt = fakeBlock(3);

	alignas(16) static unsigned char worldBytes[4096];
	World *world = reinterpret_cast<World *>(worldBytes);
	ChunkProviderHell provider(world, g_seed);

	FILE *out = argc > 4 ? std::fopen(argv[4], "wb") : nullptr;
	std::uint64_t h = 1469598103934665603ULL;
	std::vector<byte_t> blocks(32768);
	for (int cz = chunkMin; cz < chunkMin + chunkCount; ++cz)
	{
		for (int cx = chunkMin; cx < chunkMin + chunkCount; ++cx)
		{
			// ChunkProviderHell::provideChunk, minus Chunk/biome/fortress registry.
			const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(cx)) * 0x4f9939f508ULL
			                            + static_cast<ulong_t>(static_cast<long_t>(cz)) * 0x1ef1565bd5ULL;
			provider.hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));
			std::fill(blocks.begin(), blocks.end(), 0);
			provider.generateHellTerrain(cx, cz, blocks.data());
			provider.replaceHellBlocks(cx, cz, blocks.data());
			provider.caveGenerator->generate(&provider, world, cx, cz, blocks.data());
			for (byte_t b : blocks)
				h = (h ^ static_cast<std::uint8_t>(b)) * 1099511628211ULL;
			// hellRNG state after the chunk (populate starts from it).
			h = (h ^ static_cast<std::uint64_t>(provider.hellRNG.nextLong())) * 1099511628211ULL;
			if (out != nullptr)
				std::fwrite(blocks.data(), 1, blocks.size(), out);
		}
	}
	if (out != nullptr)
		std::fclose(out);
	std::printf("1.5.2 nether OFF seed %lld chunks %d..%d: hash %016llx\n", static_cast<long long>(g_seed), chunkMin,
	            chunkMin + chunkCount - 1, static_cast<unsigned long long>(h));
	return 0;
}
