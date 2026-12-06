// Host-side twin of NetherDump.java: runs our C++ port of the 1.16.5 Nether
// generator (src/net/minecraft/src/Nether1165*.cpp, the very files the consoles
// build) and writes the same dump format. Built by build_host.bat; never part
// of a console build.
//
//   dump_cpp <seed> <out.bin> [chunkMin=-16] [chunkCount=32]
//   dump_cpp hash [seed=12345] [chunkMin=-2] [chunkCount=4]
//   dump_cpp decor <seed> <out.bin> [chunkMin=-8] [chunkCount=16] [order 0|1|2]
//   dump_cpp decorhash [seed=12345] [chunkMin=-2] [chunkCount=4]
//
// "decor" is the twin of NetherDecorDump.java: terrain for the area plus a
// 2-chunk margin, then Nether1165::Decorator on every chunk of the area in
// z-major / x-minor order, like the Java harness.
//
// "hash" (also the default with no arguments, which is how the PS2 build of
// build_ps2.bat runs under PCSX2) prints an FNV-1a 64 of the blocks + biomes
// of the area and the time per chunk, so console builds can be compared with
// the host build without moving a dump around.
#include "Nether1165Features.h"
#include "Nether1165Generator.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

namespace
{
// Chunks of 16x16x256 palette bytes, (x << 12) | (z << 8) | y.
class ChunkLevel : public Nether1165::DecorationLevel
{
public:
	ChunkLevel(int minChunk, int count) : minChunk(minChunk), count(count),
		chunks(static_cast<std::size_t>(count) * count) {}

	std::vector<std::uint8_t> &chunk(int cx, int cz)
	{
		return chunks[static_cast<std::size_t>(cz - minChunk) * count + (cx - minChunk)];
	}
	bool inside(int cx, int cz) const
	{
		return cx >= minChunk && cz >= minChunk && cx < minChunk + count && cz < minChunk + count;
	}
	std::uint8_t getBlock(int_t x, int_t y, int_t z) override
	{
		if (!inside(x >> 4, z >> 4))
		{
			++outsideReads;
			return Nether1165::AIR;
		}
		return chunk(x >> 4, z >> 4)[((x & 15) << 12) | ((z & 15) << 8) | y];
	}
	void setBlock(int_t x, int_t y, int_t z, std::uint8_t block, int_t) override
	{
		if (!inside(x >> 4, z >> 4))
		{
			++outsideWrites;
			return;
		}
		chunk(x >> 4, z >> 4)[((x & 15) << 12) | ((z & 15) << 8) | y] = block;
		if (y >= 128 && block != Nether1165::AIR)
			++highBlocks;
	}

	int minChunk, count;
	std::vector<std::vector<std::uint8_t> > chunks;
	long outsideReads = 0, outsideWrites = 0, highBlocks = 0;
};

// Terrain of [chunkMin - 2, chunkMin + chunkCount + 2) then decoration of the area.
// order 0: z-major / x-minor like NetherDecorDump; 1: the reverse; 2: x-major.
// Only to measure how much the result depends on the order chunks are decorated in.
int g_decorOrder = 0;

void decorateArea(Nether1165::Generator &gen, ChunkLevel &level, int chunkMin, int chunkCount, double &terrainMs,
                  double &decorMs)
{
	std::vector<std::uint8_t> blocks(16 * 16 * 128);
	const std::clock_t t0 = std::clock();
	for (int cz = level.minChunk; cz < level.minChunk + level.count; ++cz)
	{
		for (int cx = level.minChunk; cx < level.minChunk + level.count; ++cx)
		{
			gen.generateChunk(cx, cz, blocks.data(), nullptr);
			std::vector<std::uint8_t> &c = level.chunk(cx, cz);
			c.assign(16 * 16 * 256, Nether1165::AIR);
			for (int x = 0; x < 16; ++x)
				for (int z = 0; z < 16; ++z)
					for (int y = 0; y < 128; ++y)
						c[(x << 12) | (z << 8) | y] = blocks[Nether1165::blockIndex(x, y, z)];
		}
	}
	const std::clock_t t1 = std::clock();
	Nether1165::Decorator decorator(gen);
	for (int a = 0; a < chunkCount; ++a)
	{
		for (int b = 0; b < chunkCount; ++b)
		{
			if (g_decorOrder == 1)
				decorator.decorate(level, chunkMin + chunkCount - 1 - b, chunkMin + chunkCount - 1 - a);
			else if (g_decorOrder == 2)
				decorator.decorate(level, chunkMin + a, chunkMin + b);
			else
				decorator.decorate(level, chunkMin + b, chunkMin + a);
		}
	}
	const std::clock_t t2 = std::clock();
	terrainMs = 1000.0 * static_cast<double>(t1 - t0) / CLOCKS_PER_SEC;
	decorMs = 1000.0 * static_cast<double>(t2 - t1) / CLOCKS_PER_SEC;
}

int decorMode(long_t seed, const char *out, int chunkMin, int chunkCount)
{
	Nether1165::Generator gen(seed);
	ChunkLevel level(chunkMin - 2, chunkCount + 4);
	double terrainMs, decorMs;
	decorateArea(gen, level, chunkMin, chunkCount, terrainMs, decorMs);
	const int size = chunkCount * 16;
	std::vector<std::uint8_t> data(static_cast<std::size_t>(size) * size * 129);
	for (int az = 0; az < size; ++az)
	{
		for (int ax = 0; ax < size; ++ax)
		{
			const int x = chunkMin * 16 + ax, z = chunkMin * 16 + az;
			std::uint8_t *rec = &data[(static_cast<std::size_t>(az) * size + ax) * 129];
			rec[0] = static_cast<std::uint8_t>(Nether1165::BIOME_ID_BASE + gen.biomeAt(x, Nether1165::BIOME_ARRAY_Y, z));
			for (int y = 0; y < 128; ++y)
				rec[1 + y] = level.getBlock(x, y, z);
		}
	}
	FILE *f = std::fopen(out, "wb");
	if (f == nullptr)
		return 2;
	std::fwrite("N165", 1, 4, f);
	std::fwrite(&seed, 8, 1, f);
	std::fwrite(&chunkMin, 4, 1, f);
	std::fwrite(&chunkCount, 4, 1, f);
	std::fwrite(data.data(), 1, data.size(), f);
	std::fclose(f);
	std::printf("seed %lld: terrain %.1f ms, decoration %d chunks %.1f ms (%.2f ms/chunk), outside reads %ld writes %ld, blocks above 127: %ld\n",
	            static_cast<long long>(seed), terrainMs, chunkCount * chunkCount, decorMs,
	            decorMs / (chunkCount * chunkCount), level.outsideReads, level.outsideWrites, level.highBlocks);
	return 0;
}

int decorHashMode(long_t seed, int chunkMin, int chunkCount)
{
	Nether1165::Generator gen(seed);
	ChunkLevel level(chunkMin - 2, chunkCount + 4);
	double terrainMs, decorMs;
	decorateArea(gen, level, chunkMin, chunkCount, terrainMs, decorMs);
	std::uint64_t h = 1469598103934665603ULL;
	for (int z = chunkMin * 16; z < (chunkMin + chunkCount) * 16; ++z)
		for (int x = chunkMin * 16; x < (chunkMin + chunkCount) * 16; ++x)
			for (int y = 0; y < 256; ++y)
				h = (h ^ level.getBlock(x, y, z)) * 1099511628211ULL;
	char line[256];
	std::snprintf(line, sizeof(line),
	              "nether1165 decor seed %lld chunks %d..%d: hash %016llx, terrain %.2f ms/chunk, decoration %.2f ms/chunk\n",
	              static_cast<long long>(seed), chunkMin, chunkMin + chunkCount - 1, static_cast<unsigned long long>(h),
	              terrainMs / (level.count * level.count), decorMs / (chunkCount * chunkCount));
	std::fputs(line, stdout);
#ifdef _EE
	if (FILE *f = std::fopen("host:nether_bench.txt", "a"))
	{
		std::fputs(line, f);
		std::fclose(f);
	}
#endif
	return 0;
}

int hashMode(long_t seed, int chunkMin, int chunkCount)
{
	std::vector<std::uint8_t> blocks(16 * 16 * 128);
	std::uint8_t biomes[256];
	std::uint64_t h = 1469598103934665603ULL;
	const std::clock_t c0 = std::clock();
	Nether1165::Generator gen(seed);
	const std::clock_t c1 = std::clock();
	for (int cz = chunkMin; cz < chunkMin + chunkCount; ++cz)
	{
		for (int cx = chunkMin; cx < chunkMin + chunkCount; ++cx)
		{
			gen.generateChunk(cx, cz, blocks.data(), biomes);
			for (std::size_t i = 0; i < blocks.size(); ++i)
				h = (h ^ blocks[i]) * 1099511628211ULL;
			for (int i = 0; i < 256; ++i)
				h = (h ^ biomes[i]) * 1099511628211ULL;
		}
	}
	const std::clock_t c2 = std::clock();
	const double initMs = 1000.0 * static_cast<double>(c1 - c0) / CLOCKS_PER_SEC;
	const double genMs = 1000.0 * static_cast<double>(c2 - c1) / CLOCKS_PER_SEC;
	char line[256];
	std::snprintf(line, sizeof(line), "nether1165 seed %lld chunks %d..%d: hash %016llx, init %.1f ms, %.2f ms/chunk\n",
	              static_cast<long long>(seed), chunkMin, chunkMin + chunkCount - 1,
	              static_cast<unsigned long long>(h), initMs, genMs / (chunkCount * chunkCount));
	std::fputs(line, stdout);
#ifdef _EE
	// PCSX2 HostFs: the result lands next to the ELF.
	if (FILE *f = std::fopen("host:nether_bench.txt", "a"))
	{
		std::fputs(line, f);
		std::fclose(f);
	}
#endif
	return 0;
}
}

int main(int argc, char **argv)
{
	if (argc >= 4 && std::strcmp(argv[1], "decor") == 0)
	{
		g_decorOrder = argc > 6 ? std::atoi(argv[6]) : 0;
		return decorMode(std::strtoll(argv[2], nullptr, 10), argv[3], argc > 4 ? std::atoi(argv[4]) : -8,
		                 argc > 5 ? std::atoi(argv[5]) : 16);
	}
	if (argc >= 2 && std::strcmp(argv[1], "decorhash") == 0)
		return decorHashMode(argc > 2 ? std::strtoll(argv[2], nullptr, 10) : 12345, argc > 3 ? std::atoi(argv[3]) : -2,
		                     argc > 4 ? std::atoi(argv[4]) : 4);
	if (argc < 3 || std::strcmp(argv[1], "hash") == 0)
	{
		const bool hashArgs = argc >= 2 && std::strcmp(argv[1], "hash") == 0;
		const long_t seed = hashArgs && argc > 2 ? std::strtoll(argv[2], nullptr, 10) : 12345;
		const int chunkMin = hashArgs && argc > 3 ? std::atoi(argv[3]) : -2;
		const int chunkCount = hashArgs && argc > 4 ? std::atoi(argv[4]) : 4;
		const int rc = hashMode(seed, chunkMin, chunkCount);
		// No arguments (the PS2 bench): also time the decoration.
		return argc < 2 ? decorHashMode(seed, chunkMin, chunkCount) : rc;
	}
	if (std::strcmp(argv[1], "sincheck") == 0)
	{
		// sincheck <table.bin>: 65536 little-endian floats of Mth.SIN from the jar.
		FILE *t = std::fopen(argv[2], "rb");
		if (t == nullptr)
			return 2;
		std::vector<float> ref(65536);
		const std::size_t got = std::fread(ref.data(), 4, 65536, t);
		std::fclose(t);
		int bad = 0;
		for (int i = 0; i < 65536 && got == 65536; ++i)
		{
			const float v = Nether1165::Mth::sinIndex(i);
			bad += std::memcmp(&ref[i], &v, 4) != 0;
		}
		std::printf("Mth.SIN mismatches: %d / 65536\n", got == 65536 ? bad : -1);
		return bad == 0 ? 0 : 3;
	}
	const long_t seed = std::strtoll(argv[1], nullptr, 10);
	const int chunkMin = argc > 3 ? std::atoi(argv[3]) : -16;
	const int chunkCount = argc > 4 ? std::atoi(argv[4]) : 32;
	// Debug only: "nocarve" stops after SURFACE + bedrock.
	const bool carve = !(argc > 5 && std::strcmp(argv[5], "nocarve") == 0);
	const int size = chunkCount * 16;

	std::vector<std::uint8_t> data(static_cast<std::size_t>(size) * size * 129);
	std::vector<std::uint8_t> blocks(16 * 16 * 128);
	std::uint8_t biomes[256];

	const std::clock_t t0 = std::clock();
	Nether1165::Generator gen(seed);
	const std::clock_t t1 = std::clock();
	for (int cz = chunkMin; cz < chunkMin + chunkCount; ++cz)
	{
		for (int cx = chunkMin; cx < chunkMin + chunkCount; ++cx)
		{
			gen.generateChunk(cx, cz, blocks.data(), biomes, carve);
			for (int lz = 0; lz < 16; ++lz)
			{
				for (int lx = 0; lx < 16; ++lx)
				{
					const int ax = (cx - chunkMin) * 16 + lx;
					const int az = (cz - chunkMin) * 16 + lz;
					std::uint8_t *rec = &data[(static_cast<std::size_t>(az) * size + ax) * 129];
					rec[0] = biomes[lz * 16 + lx];
					for (int y = 0; y < 128; ++y)
						rec[1 + y] = blocks[Nether1165::blockIndex(lx, y, lz)];
				}
			}
		}
	}
	const std::clock_t t2 = std::clock();

	FILE *f = std::fopen(argv[2], "wb");
	if (f == nullptr)
		return 2;
	std::fwrite("N165", 1, 4, f);
	std::fwrite(&seed, 8, 1, f); // little endian hosts only (x86/x64)
	std::fwrite(&chunkMin, 4, 1, f);
	std::fwrite(&chunkCount, 4, 1, f);
	std::fwrite(data.data(), 1, data.size(), f);
	std::fclose(f);
	const double initMs = 1000.0 * static_cast<double>(t1 - t0) / CLOCKS_PER_SEC;
	const double genMs = 1000.0 * static_cast<double>(t2 - t1) / CLOCKS_PER_SEC;
	std::printf("seed %lld: init %.1f ms, %d chunks in %.1f ms (%.2f ms/chunk)\n",
	            static_cast<long long>(seed), initMs, chunkCount * chunkCount, genMs, genMs / (chunkCount * chunkCount));
	return 0;
}
