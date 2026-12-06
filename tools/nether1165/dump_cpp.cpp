// Host-side twin of NetherDump.java: runs our C++ port of the 1.16.5 Nether
// generator (src/net/minecraft/src/Nether1165*.cpp, the very files the consoles
// build) and writes the same dump format. Built by build_host.bat; never part
// of a console build.
//
//   dump_cpp <seed> <out.bin> [chunkMin=-16] [chunkCount=32]
#include "Nether1165Generator.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

int main(int argc, char **argv)
{
	if (argc < 3)
	{
		std::fprintf(stderr, "usage: dump_cpp <seed> <out.bin> [chunkMin] [chunkCount]\n");
		return 1;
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

	const auto t0 = std::chrono::steady_clock::now();
	Nether1165::Generator gen(seed);
	const auto t1 = std::chrono::steady_clock::now();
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
	const auto t2 = std::chrono::steady_clock::now();

	FILE *f = std::fopen(argv[2], "wb");
	if (f == nullptr)
		return 2;
	std::fwrite("N165", 1, 4, f);
	std::fwrite(&seed, 8, 1, f); // little endian hosts only (x86/x64)
	std::fwrite(&chunkMin, 4, 1, f);
	std::fwrite(&chunkCount, 4, 1, f);
	std::fwrite(data.data(), 1, data.size(), f);
	std::fclose(f);
	const double initMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
	const double genMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
	std::printf("seed %lld: init %.1f ms, %d chunks in %.1f ms (%.2f ms/chunk)\n",
	            static_cast<long long>(seed), initMs, chunkCount * chunkCount, genMs, genMs / (chunkCount * chunkCount));
	return 0;
}
