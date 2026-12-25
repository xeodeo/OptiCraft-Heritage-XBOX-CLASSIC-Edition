#pragma once

#include <array>
#include <memory>
#include <vector>

#include "java/Type.h"

// net.minecraft.world.gen.layer.GenLayer (Java 1.7.10). The layers only deal in biome ids
// (Biome1710 table), never in BiomeGenBase or WorldType, so tools/gen1710 can build them on the
// PC and check them against the jar.
class GenLayer
{
public:
    using Ptr = std::shared_ptr<GenLayer>;
    using IntArray = std::vector<int_t>;

    // What GenLayer.initializeAllBiomeGenerators reads from the WorldType.
    enum WorldKind : int_t { KIND_DEFAULT = 0, KIND_LARGE_BIOMES = 1, KIND_DEFAULT_1_1 = 2 };

    explicit GenLayer(long_t seed);
    virtual ~GenLayer() = default;

    // GenLayer.java:15-80. Returns {biomes 1:4, biomes 1:1 (Voronoi), biomes 1:4}.
    static std::array<Ptr, 3> initializeAllBiomeGenerators(long_t worldSeed, WorldKind kind);

    virtual void initWorldGenSeed(long_t worldSeed);
    void initChunkSeed(long_t x, long_t z);
    virtual IntArray &getInts(int_t x, int_t z, int_t width, int_t height) = 0;

protected:
    int_t nextInt(int_t bound);
    // GenLayer.selectRandom(int...) with 2 and 4 arguments (no array per call).
    int_t selectRandom(int_t a, int_t b);
    int_t selectRandom(int_t a, int_t b, int_t c, int_t d);
    int_t selectModeOrRandom(int_t a, int_t b, int_t c, int_t d);

    Ptr parent;

private:
    static long_t mixSeed(long_t seed, long_t addend);

    long_t worldGenSeed;
    long_t chunkSeed;
    long_t baseSeed;
};
