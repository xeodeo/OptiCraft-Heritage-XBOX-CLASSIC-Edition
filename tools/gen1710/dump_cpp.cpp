// Host-side twin of Gen1710Dump.java: runs our C++ port of the Java 1.7.10 overworld generator
// (the very files the consoles build) and writes the same dump format. Built by build_host.bat;
// never part of a console build.
//
//   dump_cpp biomes <seed> <out.bin> [blockMin=-256] [size=512]
//   dump_cpp bench <seed> <chunkMin> <count>   per-chunk biome calls as ChunkProviderGenerate makes
//                                               them; prints the time and an FNV hash of every result
//   dump_cpp tbench <seed> <chunkMin> <count> [chunkMinZ]
//                                               CPU time of each terrain phase (density+fill, surface,
//                                               carvers) and one hash of every block and metadata byte
//   dump_cpp terrain <seed> <out.bin> [chunkMin=-8] [count=16] [0|shape|surface] [chunkMinZ]
#include "Biome1710.h"
#include "GenLayer.h"
#include "IntCache.h"
#include "Terrain1710.h"
#include "java/Random.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define NOMINMAX
#include <windows.h>

namespace
{
FILE *openDump(const char *path, const char *magic, long long seed, int a, int b)
{
	FILE *f = std::fopen(path, "wb");
	if (f == nullptr)
	{
		std::perror(path);
		std::exit(1);
	}
	std::fwrite(magic, 1, 4, f);
	std::fwrite(&seed, 8, 1, f); // little endian on every host we build on
	std::fwrite(&a, 4, 1, f);
	std::fwrite(&b, 4, 1, f);
	return f;
}

void writeBytes(FILE *f, const std::vector<int_t> &v, std::size_t n)
{
	std::string bytes(n, '\0');
	for (std::size_t i = 0; i < n; ++i)
		bytes[i] = static_cast<char>(v[i]);
	std::fwrite(bytes.data(), 1, n, f);
}
}

int main(int argc, char **argv)
{
	if (argc < 4)
	{
		std::fprintf(stderr, "usage: dump_cpp biomes <seed> <out.bin> [blockMin] [size]\n");
		return 2;
	}
	const std::string mode = argv[1];
	const long long seed = std::strtoll(argv[2], nullptr, 10);
	if (mode == "bench")
	{
		// Same two calls per chunk as ChunkProviderGenerate's 1.7.10 path (coarse 10x10 for the
		// density field, Voronoi 16x16 for the surface), in row order like a player walking.
		const int cmin = std::atoi(argv[3]);
		const int count = argc > 4 ? std::atoi(argv[4]) : 32;
		std::array<GenLayer::Ptr, 3> g = GenLayer::initializeAllBiomeGenerators(seed, GenLayer::KIND_DEFAULT);
		unsigned int hash = 2166136261u;
		const auto t0 = std::chrono::steady_clock::now();
		for (int cz = cmin; cz < cmin + count; ++cz)
			for (int cx = cmin; cx < cmin + count; ++cx)
			{
				IntCache::resetIntCache();
				const std::vector<int_t> &a = g[0]->getInts(cx * 4 - 2, cz * 4 - 2, 10, 10);
				for (int i = 0; i < 100; ++i) hash = (hash ^ static_cast<unsigned int>(a[i])) * 16777619u;
				IntCache::resetIntCache();
				const std::vector<int_t> &v = g[1]->getInts(cx * 16, cz * 16, 16, 16);
				for (int i = 0; i < 256; ++i) hash = (hash ^ static_cast<unsigned int>(v[i])) * 16777619u;
			}
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		std::printf("bench %d chunks: %.1f ms (%.3f ms/chunk) hash %08x\n", count * count, ms, ms / (count * count), hash);
		return 0;
	}
	if (mode == "tbench")
	{
		// Times the three Terrain1710 phases apart. The hash covers the whole block and metadata
		// buffers, so two builds that print the same hash generated the same chunks.
		const int cmin = std::atoi(argv[3]);
		const int count = argc > 4 ? std::atoi(argv[4]) : 32;
		const int zmin = argc > 5 ? std::atoi(argv[5]) : cmin;
		std::array<GenLayer::Ptr, 3> g = GenLayer::initializeAllBiomeGenerators(seed, GenLayer::KIND_DEFAULT);
		Terrain1710::Generator gen(seed);
		std::vector<byte_t> blocks(Terrain1710::BLOCKS), meta(Terrain1710::BLOCKS);
		unsigned int hash = 2166136261u;
		// Thread cycles, not wall time (other programs run on the PC), and the best of three passes
		// for each chunk and phase.
		const auto cycles = [] {
			ULONG64 c = 0;
			QueryThreadCycleTime(GetCurrentThread(), &c);
			return static_cast<double>(c);
		};
		std::vector<double> best(static_cast<std::size_t>(count) * count * 3, 1e30);
		for (int pass = 0; pass < 3; ++pass)
		{
			std::size_t slot = 0;
			for (int cz = zmin; cz < zmin + count; ++cz)
				for (int cx = cmin; cx < cmin + count; ++cx, slot += 3)
				{
					Random rand(static_cast<long_t>(cx) * 341873128712LL + static_cast<long_t>(cz) * 132897987541LL);
					std::fill(blocks.begin(), blocks.end(), 0);
					std::fill(meta.begin(), meta.end(), 0);
					IntCache::resetIntCache();
					const std::vector<int_t> b10 = g[0]->getInts(cx * 4 - 2, cz * 4 - 2, 10, 10);
					IntCache::resetIntCache();
					const std::vector<int_t> b16 = g[1]->getInts(cx * 16, cz * 16, 16, 16);
					const double t0 = cycles();
					gen.generateTerrain(cx, cz, b10.data(), blocks.data());
					const double t1 = cycles();
					gen.replaceBlocksForBiome(cx, cz, rand, b16.data(), blocks.data(), meta.data());
					const double t2 = cycles();
					gen.carve(cx, cz, b16.data(), blocks.data());
					const double t3 = cycles();
					best[slot] = std::min(best[slot], t1 - t0);
					best[slot + 1] = std::min(best[slot + 1], t2 - t1);
					best[slot + 2] = std::min(best[slot + 2], t3 - t2);
					for (int i = 0; pass == 0 && i < Terrain1710::BLOCKS; ++i)
					{
						hash = (hash ^ static_cast<unsigned char>(blocks[i])) * 16777619u;
						hash = (hash ^ static_cast<unsigned char>(meta[i])) * 16777619u;
					}
				}
		}
		double sum[3] = {0.0, 0.0, 0.0};
		for (std::size_t i = 0; i < best.size(); ++i)
			sum[i % 3] += best[i];
		const double n = static_cast<double>(count) * count * 1000.0;
		std::printf("tbench seed %lld at %d,%d: %d chunks, kcycles/chunk noise %.0f surface %.0f carve %.0f total %.0f hash %08x\n",
			seed, cmin, zmin, count * count, sum[0] / n, sum[1] / n, sum[2] / n, (sum[0] + sum[1] + sum[2]) / n, hash);
		return 0;
	}
	if (mode == "biomes")
	{
		const int min = argc > 4 ? std::atoi(argv[4]) : -256;
		const int size = argc > 5 ? std::atoi(argv[5]) : 512;
		std::array<GenLayer::Ptr, 3> g = GenLayer::initializeAllBiomeGenerators(seed, GenLayer::KIND_DEFAULT);
		FILE *f = openDump(argv[3], "B171", seed, min, size);
		IntCache::resetIntCache();
		writeBytes(f, g[0]->getInts(min >> 2, min >> 2, size >> 2, size >> 2), static_cast<std::size_t>(size >> 2) * (size >> 2));
		IntCache::resetIntCache();
		writeBytes(f, g[1]->getInts(min, min, size, size), static_cast<std::size_t>(size) * size);
		std::fclose(f);
		return 0;
	}
	if (mode == "terrain")
	{
		// Gen1710Dump terrain with stage shape/surface: provideChunk up to the carvers.
		const int cmin = argc > 4 ? std::atoi(argv[4]) : -8;
		const int count = argc > 5 ? std::atoi(argv[5]) : 16;
		// Stages as in Gen1710Dump: shape, surface, or (default, Java "0") the whole provideChunk
		// without structures: shape + surface + caves + ravines.
		const char *stage = argc > 6 ? argv[6] : "0";
		const bool surface = std::strcmp(stage, "shape") != 0;
		const bool carvers = surface && std::strcmp(stage, "surface") != 0;
		const int zmin = argc > 7 ? std::atoi(argv[7]) : cmin;
		std::array<GenLayer::Ptr, 3> g = GenLayer::initializeAllBiomeGenerators(seed, GenLayer::KIND_DEFAULT);
		Terrain1710::Generator gen(seed);
		FILE *f = openDump(argv[3], "T171", seed, cmin, count);
		std::vector<byte_t> blocks(Terrain1710::BLOCKS), meta(Terrain1710::BLOCKS);
		std::string ids(65536, '\0'), metas(65536, '\0');
		for (int cz = zmin; cz < zmin + count; ++cz)
			for (int cx = cmin; cx < cmin + count; ++cx)
			{
				Random rand(static_cast<long_t>(cx) * 341873128712LL + static_cast<long_t>(cz) * 132897987541LL);
				std::fill(blocks.begin(), blocks.end(), 0);
				std::fill(meta.begin(), meta.end(), 0);
				IntCache::resetIntCache();
				const std::vector<int_t> b10 = g[0]->getInts(cx * 4 - 2, cz * 4 - 2, 10, 10);
				gen.generateTerrain(cx, cz, b10.data(), blocks.data());
				IntCache::resetIntCache();
				const std::vector<int_t> b16 = g[1]->getInts(cx * 16, cz * 16, 16, 16);
				if (surface)
					gen.replaceBlocksForBiome(cx, cz, rand, b16.data(), blocks.data(), meta.data());
				if (carvers)
				{
					// DUMP_CARVE_BUDGET=n runs the carvers in slices of n source columns, the way
					// the Xbox's incremental generation does; the dump must not change.
					const char *budgetEnv = std::getenv("DUMP_CARVE_BUDGET");
					const int budget = budgetEnv != nullptr ? std::atoi(budgetEnv) : 0;
					int_t cursor = 0;
					while (!gen.carveRange(cx, cz, b16.data(), blocks.data(), cursor, budget)) {}
				}
				char bio[256];
				for (int i = 0; i < 256; ++i)
					bio[i] = static_cast<char>(Biome1710::chunkBiomeId(b16[i]));
				std::fwrite(bio, 1, 256, f);
				for (int z = 0; z < 16; ++z)
					for (int x = 0; x < 16; ++x)
					{
						short top = -1;
						for (int y = Terrain1710::HEIGHT - 1; y >= 0; --y)
							if (blocks[(x * 16 + z) * Terrain1710::HEIGHT + y] != 0) { top = static_cast<short>(y); break; }
						std::fwrite(&top, 2, 1, f);
					}
				std::fill(ids.begin(), ids.end(), '\0');
				std::fill(metas.begin(), metas.end(), '\0');
				for (int x = 0; x < 16; ++x)
					for (int z = 0; z < 16; ++z)
						for (int y = 0; y < Terrain1710::HEIGHT; ++y)
						{
							const int src = (x * 16 + z) * Terrain1710::HEIGHT + y;
							ids[(x << 12) | (z << 8) | y] = static_cast<char>(blocks[src]);
							// new Chunk(world, blocks, meta, x, z) stores metadata only for non-air
							// blocks (Chunk.java:104-111): a carved podzol leaves its 2 behind.
							metas[(x << 12) | (z << 8) | y] = blocks[src] != 0 ? static_cast<char>(meta[src]) : 0;
						}
				std::fwrite(ids.data(), 1, ids.size(), f);
				std::fwrite(metas.data(), 1, metas.size(), f);
			}
		std::fclose(f);
		return 0;
	}
	std::fprintf(stderr, "unknown mode %s\n", mode.c_str());
	return 2;
}
