#pragma once

#include "GenLayer.h"

// The Java 1.7.10 biome layers (net/minecraft/world/gen/layer/*.java), one class per Java class.
// They replace the 1.6.4 GenLayer* files. Each getInts() follows the Java loop order exactly,
// because every nextInt() call moves the layer's random state.
namespace GenLayer1710
{
class Island : public GenLayer
{
public:
    explicit Island(long_t seed) : GenLayer(seed) {}
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;
};

class Zoom : public GenLayer
{
public:
    Zoom(long_t seed, Ptr p) : GenLayer(seed) { parent = std::move(p); }
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;
    // GenLayerZoom.magnify: count zooms with seeds seed, seed+1, ...; 0 returns the layer itself.
    static Ptr magnify(long_t seed, Ptr layer, int_t count);

protected:
    virtual int_t corner(int_t a, int_t b, int_t c, int_t d) { return selectModeOrRandom(a, b, c, d); }
};

// GenLayerFuzzyZoom: a zoom whose corner pick is selectRandom of the four.
class FuzzyZoom : public Zoom
{
public:
    FuzzyZoom(long_t seed, Ptr p) : Zoom(seed, std::move(p)) {}

protected:
    int_t corner(int_t a, int_t b, int_t c, int_t d) override { return selectRandom(a, b, c, d); }
};

#define GENLAYER1710_SIMPLE(Name)                                         \
    class Name : public GenLayer                                          \
    {                                                                     \
    public:                                                               \
        Name(long_t seed, Ptr p) : GenLayer(seed) { parent = std::move(p); } \
        IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;   \
    };

GENLAYER1710_SIMPLE(AddIsland)
GENLAYER1710_SIMPLE(RemoveTooMuchOcean)
GENLAYER1710_SIMPLE(AddSnow)
GENLAYER1710_SIMPLE(AddMushroomIsland)
GENLAYER1710_SIMPLE(DeepOcean)
GENLAYER1710_SIMPLE(RiverInit)
GENLAYER1710_SIMPLE(BiomeEdge)
GENLAYER1710_SIMPLE(River)
GENLAYER1710_SIMPLE(Smooth)
GENLAYER1710_SIMPLE(RareBiome)
GENLAYER1710_SIMPLE(Shore)
GENLAYER1710_SIMPLE(VoronoiZoom)
#undef GENLAYER1710_SIMPLE

class Edge : public GenLayer
{
public:
    enum Mode { COOL_WARM, HEAT_ICE, SPECIAL };
    Edge(long_t seed, Ptr p, Mode m) : GenLayer(seed), mode(m) { parent = std::move(p); }
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;

private:
    Mode mode;
};

class Biome : public GenLayer
{
public:
    Biome(long_t seed, Ptr p, bool default11) : GenLayer(seed), default11(default11) { parent = std::move(p); }
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;

private:
    bool default11;
};

class Hills : public GenLayer
{
public:
    Hills(long_t seed, Ptr p, Ptr riverNoise) : GenLayer(seed), noise(std::move(riverNoise)) { parent = std::move(p); }
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;
    // No initWorldGenSeed override, as in Java (GenLayerHills.java): the two zooms that only feed
    // `noise` never get the world seed and run with worldGenSeed 0. Their parent (RiverInit) is
    // shared with the river branch, so it is seeded. Seeding them here would change the map.

private:
    Ptr noise;
};

class RiverMix : public GenLayer
{
public:
    RiverMix(long_t seed, Ptr biomes, Ptr rivers) : GenLayer(seed), biomes(std::move(biomes)), rivers(std::move(rivers)) {}
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;
    void initWorldGenSeed(long_t worldSeed) override;

private:
    Ptr biomes;
    Ptr rivers;
};

// Not a Java class: a cache of the final 1:4 map in fixed tiles. Every Java layer gives the same
// value for a cell whatever window it is asked for (each cell only reads its own coordinates and
// its parents' cells), so serving a window from tiles is exact. Per chunk the generator asks for
// a 10x10 window (density) and, through Voronoi, a 6x6 one (surface); walking the whole chain for
// such small windows spends most of the time on the margins every layer adds, and neighbour
// chunks redo the same cells. 32x32 tiles cut the 1:4 work per chunk several times over.
// Not thread safe, like the layers themselves: each generating thread owns its own chain.
class TileCache : public GenLayer
{
public:
    explicit TileCache(Ptr source) : GenLayer(0), source(std::move(source)) {}
    IntArray &getInts(int_t x, int_t z, int_t w, int_t h) override;
    void initWorldGenSeed(long_t worldSeed) override;

    static constexpr int_t TILE_SHIFT = 5;
    static constexpr int_t TILE = 1 << TILE_SHIFT;
    static constexpr int_t SLOTS = 16;

private:
    struct Slot
    {
        int_t tx = 0;
        int_t tz = 0;
        unsigned int lastUse = 0; // 0 = empty
        int_t cells[TILE * TILE];
    };
    const int_t *tile(int_t tx, int_t tz);

    Ptr source;
    Slot slots[SLOTS];
    unsigned int clock = 0;
};
}
