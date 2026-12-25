#include "GenLayer.h"

#include "GenLayer1710.h"
#include "java/Arithmetic.h"

#if defined(_M_IX86)
#include <intrin.h>
#endif

namespace
{
constexpr long_t GEN_LAYER_MULTIPLIER = 6364136223846793005LL;
constexpr long_t GEN_LAYER_ADDEND = 1442695040888963407LL;
}

namespace
{
// Low 64 bits of a 64x64 product, which is all Java's long multiply keeps. On 32-bit x86 MSVC
// turns a 64-bit multiply into a call to _allmul; GenLayer does two per mixSeed and several
// mixSeeds per cell, so it is spelled out as three 32-bit multiplies (the high*high term only
// lands above bit 63). Same bits as JavaArithmetic::longMul.
inline ulong_t mulLow64(ulong_t a, ulong_t b)
{
#if defined(_M_IX86)
    const unsigned int al = static_cast<unsigned int>(a);
    const unsigned int ah = static_cast<unsigned int>(a >> 32);
    const unsigned int bl = static_cast<unsigned int>(b);
    const unsigned int bh = static_cast<unsigned int>(b >> 32);
    const unsigned int cross = al * bh + ah * bl;
    return __emulu(al, bl) + (static_cast<ulong_t>(cross) << 32);
#else
    return a * b;
#endif
}
}

// GenLayer.java:183-188: seed * (seed * M + A) + addend, wrapping like Java longs.
long_t GenLayer::mixSeed(long_t seed, long_t addend)
{
    const ulong_t s = static_cast<ulong_t>(seed);
    const ulong_t factor = mulLow64(s, static_cast<ulong_t>(GEN_LAYER_MULTIPLIER)) + static_cast<ulong_t>(GEN_LAYER_ADDEND);
    return JavaArithmetic::longFromBits(mulLow64(s, factor) + static_cast<ulong_t>(addend));
}

GenLayer::GenLayer(long_t seed)
    : worldGenSeed(0),
      chunkSeed(0),
      baseSeed(seed)
{
    baseSeed = mixSeed(baseSeed, seed);
    baseSeed = mixSeed(baseSeed, seed);
    baseSeed = mixSeed(baseSeed, seed);
}

void GenLayer::initWorldGenSeed(long_t worldSeedValue)
{
    worldGenSeed = worldSeedValue;
    if (parent)
        parent->initWorldGenSeed(worldSeedValue);

    worldGenSeed = mixSeed(worldGenSeed, baseSeed);
    worldGenSeed = mixSeed(worldGenSeed, baseSeed);
    worldGenSeed = mixSeed(worldGenSeed, baseSeed);
}

void GenLayer::initChunkSeed(long_t x, long_t z)
{
    chunkSeed = worldGenSeed;
    chunkSeed = mixSeed(chunkSeed, x);
    chunkSeed = mixSeed(chunkSeed, z);
    chunkSeed = mixSeed(chunkSeed, x);
    chunkSeed = mixSeed(chunkSeed, z);
}

int_t GenLayer::nextInt(int_t bound)
{
    const long_t shifted = JavaArithmetic::longShr(chunkSeed, 24);
    int_t value = static_cast<int_t>(shifted % static_cast<long_t>(bound));
    if (value < 0)
        value += bound;

    chunkSeed = mixSeed(chunkSeed, worldGenSeed);
    return value;
}

int_t GenLayer::selectRandom(int_t a, int_t b)
{
    return nextInt(2) == 0 ? a : b;
}

int_t GenLayer::selectRandom(int_t a, int_t b, int_t c, int_t d)
{
    const int_t pick = nextInt(4);
    return pick == 0 ? a : pick == 1 ? b : pick == 2 ? c : d;
}

// GenLayer.java:159-181.
int_t GenLayer::selectModeOrRandom(int_t a, int_t b, int_t c, int_t d)
{
    if (b == c && c == d) return b;
    if (a == b && a == c) return a;
    if (a == b && a == d) return a;
    if (a == c && a == d) return a;
    if (a == b && c != d) return a;
    if (a == c && b != d) return a;
    if (a == d && b != c) return a;
    if (b == c && a != d) return b;
    if (b == d && a != c) return b;
    if (c == d && a != b) return c;
    return selectRandom(a, b, c, d);
}

// GenLayer.java:15-80 (initializeAllBiomeGenerators). The 1.6.4 chain (no edge/deep ocean/rare
// layers, GenLayerSwampRivers, the old hills layer) is gone: 1.7.10 gives a different biome map
// for the same seed, as in Java.
std::array<GenLayer::Ptr, 3> GenLayer::initializeAllBiomeGenerators(long_t worldSeed, WorldKind kind)
{
    using namespace GenLayer1710;
    Ptr layer = std::make_shared<Island>(1LL);
    layer = std::make_shared<FuzzyZoom>(2000LL, layer);
    layer = std::make_shared<AddIsland>(1LL, layer);
    layer = std::make_shared<Zoom>(2001LL, layer);
    layer = std::make_shared<AddIsland>(2LL, layer);
    layer = std::make_shared<AddIsland>(50LL, layer);
    layer = std::make_shared<AddIsland>(70LL, layer);
    layer = std::make_shared<RemoveTooMuchOcean>(2LL, layer);
    layer = std::make_shared<AddSnow>(2LL, layer);
    layer = std::make_shared<AddIsland>(3LL, layer);
    layer = std::make_shared<Edge>(2LL, layer, Edge::COOL_WARM);
    layer = std::make_shared<Edge>(2LL, layer, Edge::HEAT_ICE);
    layer = std::make_shared<Edge>(3LL, layer, Edge::SPECIAL);
    layer = std::make_shared<Zoom>(2002LL, layer);
    layer = std::make_shared<Zoom>(2003LL, layer);
    layer = std::make_shared<AddIsland>(4LL, layer);
    layer = std::make_shared<AddMushroomIsland>(5LL, layer);
    layer = std::make_shared<DeepOcean>(4LL, layer);
    const Ptr base = Zoom::magnify(1000LL, layer, 0);

    const int_t biomeSize = kind == KIND_LARGE_BIOMES ? 6 : 4;

    Ptr river = Zoom::magnify(1000LL, base, 0);
    const Ptr riverInit = std::make_shared<RiverInit>(100LL, river);

    Ptr biomes = std::make_shared<Biome>(200LL, base, kind == KIND_DEFAULT_1_1);
    biomes = Zoom::magnify(1000LL, biomes, 2);
    biomes = std::make_shared<BiomeEdge>(1000LL, biomes);

    const Ptr hillsNoise = Zoom::magnify(1000LL, riverInit, 2);
    biomes = std::make_shared<Hills>(1000LL, biomes, hillsNoise);

    river = Zoom::magnify(1000LL, riverInit, 2);
    river = Zoom::magnify(1000LL, river, biomeSize);
    river = std::make_shared<River>(1LL, river);
    river = std::make_shared<Smooth>(1000LL, river);

    biomes = std::make_shared<RareBiome>(1001LL, biomes);
    for (int_t i = 0; i < biomeSize; ++i)
    {
        biomes = std::make_shared<Zoom>(static_cast<long_t>(1000 + i), biomes);
        if (i == 0)
            biomes = std::make_shared<AddIsland>(3LL, biomes);
        if (i == 1)
            biomes = std::make_shared<Shore>(1000LL, biomes);
    }

    biomes = std::make_shared<Smooth>(1000LL, biomes);
    biomes = std::make_shared<RiverMix>(100LL, biomes, river);
    // Exact speed-up, not in Java: both outputs read the 1:4 map through a tile cache.
    biomes = std::make_shared<TileCache>(biomes);
    const Ptr voronoi = std::make_shared<VoronoiZoom>(10LL, biomes);
    biomes->initWorldGenSeed(worldSeed);
    voronoi->initWorldGenSeed(worldSeed);
    return {biomes, voronoi, biomes};
}
