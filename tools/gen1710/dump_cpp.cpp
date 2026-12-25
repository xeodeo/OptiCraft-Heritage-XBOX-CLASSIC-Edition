// Host-side twin of Gen1710Dump.java: runs our C++ port of the Java 1.7.10 overworld generator
// (the very files the consoles build) and writes the same dump format. Built by build_host.bat;
// never part of a console build.
//
//   dump_cpp biomes <seed> <out.bin> [blockMin=-256] [size=512]
#include "GenLayer.h"
#include "IntCache.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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
	std::fprintf(stderr, "unknown mode %s\n", mode.c_str());
	return 2;
}
