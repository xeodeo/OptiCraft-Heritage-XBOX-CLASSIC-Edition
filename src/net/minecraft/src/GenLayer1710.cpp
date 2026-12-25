// Java 1.7.10 biome layers: net/minecraft/world/gen/layer/GenLayer*.java. Kept line by line with
// the decompiled source (src1710), including its quirks, because the same seed must give the same
// biome map as Java. Checked against the jar with tools/gen1710 (biomes mode).
#include "GenLayer1710.h"

#include "Biome1710.h"
#include "IntCache.h"

#include <algorithm>
#include <cstring>

namespace GenLayer1710
{
using namespace Biome1710;

namespace
{
inline GenLayer::IntArray &cache(int_t w, int_t h)
{
    return IntCache::getIntCache(IntCache::checkedAreaSize(w, h));
}
}

// GenLayerIsland.java
GenLayer::IntArray &Island::getInts(int_t x, int_t z, int_t w, int_t h)
{
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(x + i), static_cast<long_t>(z + j));
            out[i + j * w] = nextInt(10) == 0 ? 1 : 0;
        }
    if (x > -w && x <= 0 && z > -h && z <= 0)
        out[-x + -z * w] = 1;
    return out;
}

// GenLayerZoom.java
GenLayer::IntArray &Zoom::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t px = x >> 1;
    const int_t pz = z >> 1;
    const int_t pw = (w >> 1) + 2;
    const int_t ph = (h >> 1) + 2;
    const IntArray &in = parent->getInts(px, pz, pw, ph);
    const int_t zw = (pw - 1) << 1;
    const int_t zh = (ph - 1) << 1;
    IntArray &zoomed = cache(zw, zh);

    for (int_t j = 0; j < ph - 1; ++j)
    {
        int_t idx = (j << 1) * zw;
        int_t i = 0;
        int_t topLeft = in[i + (j + 0) * pw];
        for (int_t bottomLeft = in[i + (j + 1) * pw]; i < pw - 1; ++i)
        {
            initChunkSeed(static_cast<long_t>((i + px) << 1), static_cast<long_t>((j + pz) << 1));
            const int_t topRight = in[i + 1 + (j + 0) * pw];
            const int_t bottomRight = in[i + 1 + (j + 1) * pw];
            zoomed[idx] = topLeft;
            zoomed[idx++ + zw] = selectRandom(topLeft, bottomLeft);
            zoomed[idx] = selectRandom(topLeft, topRight);
            zoomed[idx++ + zw] = corner(topLeft, topRight, bottomLeft, bottomRight);
            topLeft = topRight;
            bottomLeft = bottomRight;
        }
    }

    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        std::memcpy(&out[j * w], &zoomed[(j + (z & 1)) * zw + (x & 1)], sizeof(int_t) * w);
    return out;
}

GenLayer::Ptr Zoom::magnify(long_t seed, Ptr layer, int_t count)
{
    for (int_t i = 0; i < count; ++i)
        layer = std::make_shared<Zoom>(seed + i, layer);
    return layer;
}

// GenLayerAddIsland.java
GenLayer::IntArray &AddIsland::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t a = in[i + 0 + (j + 0) * pw];
            const int_t b = in[i + 2 + (j + 0) * pw];
            const int_t c = in[i + 0 + (j + 2) * pw];
            const int_t d = in[i + 2 + (j + 2) * pw];
            const int_t k = in[i + 1 + (j + 1) * pw];
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            int_t &o = out[i + j * w];
            if (k != 0 || (a == 0 && b == 0 && c == 0 && d == 0))
            {
                if (k > 0 && (a == 0 || b == 0 || c == 0 || d == 0))
                {
                    if (nextInt(5) == 0)
                        o = k == 4 ? 4 : 0;
                    else
                        o = k;
                }
                else
                    o = k;
            }
            else
            {
                int_t n = 1;
                int_t pick = 1;
                if (a != 0 && nextInt(n++) == 0) pick = a;
                if (b != 0 && nextInt(n++) == 0) pick = b;
                if (c != 0 && nextInt(n++) == 0) pick = c;
                if (d != 0 && nextInt(n++) == 0) pick = d;
                if (nextInt(3) == 0)
                    o = pick;
                else
                    o = pick == 4 ? 4 : 0;
            }
        }
    return out;
}

// GenLayerRemoveTooMuchOcean.java
GenLayer::IntArray &RemoveTooMuchOcean::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t n = in[i + 1 + (j + 1 - 1) * pw];
            const int_t e = in[i + 1 + 1 + (j + 1) * pw];
            const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
            const int_t s = in[i + 1 + (j + 1 + 1) * pw];
            const int_t k = in[i + 1 + (j + 1) * pw];
            out[i + j * w] = k;
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            if (k == 0 && n == 0 && e == 0 && wv == 0 && s == 0 && nextInt(2) == 0)
                out[i + j * w] = 1;
        }
    return out;
}

// GenLayerAddSnow.java
GenLayer::IntArray &AddSnow::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t k = in[i + 1 + (j + 1) * pw];
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            if (k == 0)
                out[i + j * w] = 0;
            else
            {
                const int_t r = nextInt(6);
                out[i + j * w] = r == 0 ? 4 : r <= 1 ? 3 : 1;
            }
        }
    return out;
}

// GenLayerEdge.java (COOL_WARM, HEAT_ICE, SPECIAL)
GenLayer::IntArray &Edge::getInts(int_t x, int_t z, int_t w, int_t h)
{
    if (mode == SPECIAL)
    {
        const IntArray &in = parent->getInts(x, z, w, h);
        IntArray &out = cache(w, h);
        for (int_t j = 0; j < h; ++j)
            for (int_t i = 0; i < w; ++i)
            {
                initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
                int_t k = in[i + j * w];
                if (k != 0 && nextInt(13) == 0)
                    k |= ((1 + nextInt(15)) << 8) & 3840;
                out[i + j * w] = k;
            }
        return out;
    }

    const int_t pw = 1 + w + 1;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, 1 + h + 1);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            // HEAT_ICE does not touch the random state (no initChunkSeed in Java either).
            if (mode == COOL_WARM)
                initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            int_t k = in[i + 1 + (j + 1) * pw];
            const int_t n = in[i + 1 + (j + 1 - 1) * pw];
            const int_t e = in[i + 1 + 1 + (j + 1) * pw];
            const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
            const int_t s = in[i + 1 + (j + 1 + 1) * pw];
            if (mode == COOL_WARM)
            {
                if (k == 1 && (n == 3 || e == 3 || wv == 3 || s == 3 || n == 4 || e == 4 || wv == 4 || s == 4))
                    k = 2;
            }
            else if (k == 4 && (n == 2 || e == 2 || wv == 2 || s == 2 || n == 1 || e == 1 || wv == 1 || s == 1))
                k = 3;
            out[i + j * w] = k;
        }
    return out;
}

// GenLayerAddMushroomIsland.java
GenLayer::IntArray &AddMushroomIsland::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t a = in[i + 0 + (j + 0) * pw];
            const int_t b = in[i + 2 + (j + 0) * pw];
            const int_t c = in[i + 0 + (j + 2) * pw];
            const int_t d = in[i + 2 + (j + 2) * pw];
            const int_t k = in[i + 1 + (j + 1) * pw];
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            if (k == 0 && a == 0 && b == 0 && c == 0 && d == 0 && nextInt(100) == 0)
                out[i + j * w] = MUSHROOM_ISLAND;
            else
                out[i + j * w] = k;
        }
    return out;
}

// GenLayerDeepOcean.java
GenLayer::IntArray &DeepOcean::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t n = in[i + 1 + (j + 1 - 1) * pw];
            const int_t e = in[i + 1 + 1 + (j + 1) * pw];
            const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
            const int_t s = in[i + 1 + (j + 1 + 1) * pw];
            const int_t k = in[i + 1 + (j + 1) * pw];
            int_t oceans = 0;
            if (n == 0) ++oceans;
            if (e == 0) ++oceans;
            if (wv == 0) ++oceans;
            if (s == 0) ++oceans;
            out[i + j * w] = k == 0 && oceans > 3 ? DEEP_OCEAN : k;
        }
    return out;
}

// GenLayerRiverInit.java
GenLayer::IntArray &RiverInit::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const IntArray &in = parent->getInts(x, z, w, h);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            out[i + j * w] = in[i + j * w] > 0 ? nextInt(299999) + 2 : 0;
        }
    return out;
}

// GenLayerBiome.java
GenLayer::IntArray &Biome::getInts(int_t x, int_t z, int_t w, int_t h)
{
    // field_151623_c .. field_151620_f; DEFAULT_1_1 swaps the warm list for the 1.1 biomes.
    static const int_t kWarm[] = {DESERT, DESERT, DESERT, SAVANNA, SAVANNA, PLAINS};
    static const int_t kWarm11[] = {DESERT, FOREST, EXTREME_HILLS, SWAMPLAND, PLAINS, TAIGA};
    static const int_t kMedium[] = {FOREST, ROOFED_FOREST, EXTREME_HILLS, PLAINS, BIRCH_FOREST, SWAMPLAND};
    static const int_t kCold[] = {FOREST, EXTREME_HILLS, TAIGA, PLAINS};
    static const int_t kIce[] = {ICE_PLAINS, ICE_PLAINS, ICE_PLAINS, COLD_TAIGA};
    const int_t *warm = default11 ? kWarm11 : kWarm;

    const IntArray &in = parent->getInts(x, z, w, h);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            int_t k = in[i + j * w];
            const int_t special = (k & 3840) >> 8;
            k &= -3841;
            int_t &o = out[i + j * w];
            if (isOceanic(k))
                o = k;
            else if (k == MUSHROOM_ISLAND)
                o = k;
            else if (k == 1)
            {
                if (special > 0)
                    o = nextInt(3) == 0 ? MESA_PLATEAU : MESA_PLATEAU_F;
                else
                    o = warm[nextInt(6)];
            }
            else if (k == 2)
                o = special > 0 ? JUNGLE : kMedium[nextInt(6)];
            else if (k == 3)
                o = special > 0 ? MEGA_TAIGA : kCold[nextInt(4)];
            else if (k == 4)
                o = kIce[nextInt(4)];
            else
                o = MUSHROOM_ISLAND;
        }
    return out;
}

namespace
{
// GenLayerBiomeEdge.canBiomesBeNeighbors
bool canBeNeighbors(int_t a, int_t b)
{
    if (biomesEqualOrMesaPlateau(a, b))
        return true;
    const Info *ia = get(a);
    const Info *ib = get(b);
    if (ia == nullptr || ib == nullptr)
        return false;
    return ia->tempCategory == ib->tempCategory || ia->tempCategory == TEMP_MEDIUM || ib->tempCategory == TEMP_MEDIUM;
}
}

// GenLayerBiomeEdge.java
GenLayer::IntArray &BiomeEdge::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            const int_t k = in[i + 1 + (j + 1) * pw];
            const int_t n = in[i + 1 + (j + 1 - 1) * pw];
            const int_t e = in[i + 1 + 1 + (j + 1) * pw];
            const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
            const int_t s = in[i + 1 + (j + 1 + 1) * pw];
            int_t &o = out[i + j * w];

            // replaceBiomeEdgeIfNecessary(extremeHills -> extremeHillsEdge)
            if (biomesEqualOrMesaPlateau(k, EXTREME_HILLS))
            {
                o = canBeNeighbors(n, EXTREME_HILLS) && canBeNeighbors(e, EXTREME_HILLS) &&
                    canBeNeighbors(wv, EXTREME_HILLS) && canBeNeighbors(s, EXTREME_HILLS) ? k : EXTREME_HILLS_EDGE;
                continue;
            }
            // replaceBiomeEdge(mesaPlateau_F / mesaPlateau -> mesa, megaTaiga -> taiga)
            const int_t edgeOf[3][2] = {{MESA_PLATEAU_F, MESA}, {MESA_PLATEAU, MESA}, {MEGA_TAIGA, TAIGA}};
            bool done = false;
            for (const auto &pair : edgeOf)
            {
                if (k != pair[0])
                    continue;
                o = biomesEqualOrMesaPlateau(n, pair[0]) && biomesEqualOrMesaPlateau(e, pair[0]) &&
                    biomesEqualOrMesaPlateau(wv, pair[0]) && biomesEqualOrMesaPlateau(s, pair[0]) ? k : pair[1];
                done = true;
                break;
            }
            if (done)
                continue;

            if (k == DESERT)
                o = n != ICE_PLAINS && e != ICE_PLAINS && wv != ICE_PLAINS && s != ICE_PLAINS ? k : EXTREME_HILLS_PLUS;
            else if (k == SWAMPLAND)
            {
                if (n == DESERT || e == DESERT || wv == DESERT || s == DESERT ||
                    n == COLD_TAIGA || e == COLD_TAIGA || wv == COLD_TAIGA || s == COLD_TAIGA ||
                    n == ICE_PLAINS || e == ICE_PLAINS || wv == ICE_PLAINS || s == ICE_PLAINS)
                    o = PLAINS;
                else if (n != JUNGLE && s != JUNGLE && e != JUNGLE && wv != JUNGLE)
                    o = k;
                else
                    o = JUNGLE_EDGE;
            }
            else
                o = k;
        }
    return out;
}

// GenLayerHills.java
GenLayer::IntArray &Hills::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    const IntArray &riv = noise->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            const int_t k = in[i + 1 + (j + 1) * pw];
            const int_t r = riv[i + 1 + (j + 1) * pw];
            // Java % keeps the sign, as C++ does: (0 - 2) % 29 is -2, not 27.
            const bool mutate = (r - 2) % 29 == 0;
            int_t &o = out[i + j * w];

            if (k != 0 && r >= 2 && (r - 2) % 29 == 1 && k < 128)
            {
                o = get(k + 128) != nullptr ? k + 128 : k;
                continue;
            }
            if (nextInt(3) != 0 && !mutate)
            {
                o = k;
                continue;
            }

            int_t hill = k;
            if (k == DESERT) hill = DESERT_HILLS;
            else if (k == FOREST) hill = FOREST_HILLS;
            else if (k == BIRCH_FOREST) hill = BIRCH_FOREST_HILLS;
            else if (k == ROOFED_FOREST) hill = PLAINS;
            else if (k == TAIGA) hill = TAIGA_HILLS;
            else if (k == MEGA_TAIGA) hill = MEGA_TAIGA_HILLS;
            else if (k == COLD_TAIGA) hill = COLD_TAIGA_HILLS;
            else if (k == PLAINS) hill = nextInt(3) == 0 ? FOREST_HILLS : FOREST;
            else if (k == ICE_PLAINS) hill = ICE_MOUNTAINS;
            else if (k == JUNGLE) hill = JUNGLE_HILLS;
            else if (k == OCEAN) hill = DEEP_OCEAN;
            else if (k == EXTREME_HILLS) hill = EXTREME_HILLS_PLUS;
            else if (k == SAVANNA) hill = SAVANNA_PLATEAU;
            else if (biomesEqualOrMesaPlateau(k, MESA_PLATEAU_F)) hill = MESA;
            else if (k == DEEP_OCEAN && nextInt(3) == 0)
                hill = nextInt(2) == 0 ? PLAINS : FOREST;

            if (mutate && hill != k)
                hill = get(hill + 128) != nullptr ? hill + 128 : k;

            if (hill == k)
                o = k;
            else
            {
                const int_t n = in[i + 1 + (j + 1 - 1) * pw];
                const int_t e = in[i + 1 + 1 + (j + 1) * pw];
                const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
                const int_t s = in[i + 1 + (j + 1 + 1) * pw];
                int_t same = 0;
                if (biomesEqualOrMesaPlateau(n, k)) ++same;
                if (biomesEqualOrMesaPlateau(e, k)) ++same;
                if (biomesEqualOrMesaPlateau(wv, k)) ++same;
                if (biomesEqualOrMesaPlateau(s, k)) ++same;
                o = same >= 3 ? hill : k;
            }
        }
    return out;
}

// GenLayerRiver.java
GenLayer::IntArray &River::getInts(int_t x, int_t z, int_t w, int_t h)
{
    auto reduce = [](int_t v) { return v >= 2 ? 2 + (v & 1) : v; }; // func_151630_c
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t wv = reduce(in[i + 0 + (j + 1) * pw]);
            const int_t e = reduce(in[i + 2 + (j + 1) * pw]);
            const int_t n = reduce(in[i + 1 + (j + 0) * pw]);
            const int_t s = reduce(in[i + 1 + (j + 2) * pw]);
            const int_t k = reduce(in[i + 1 + (j + 1) * pw]);
            out[i + j * w] = k == wv && k == n && k == e && k == s ? -1 : RIVER;
        }
    return out;
}

// GenLayerSmooth.java
GenLayer::IntArray &Smooth::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            const int_t wv = in[i + 0 + (j + 1) * pw];
            const int_t e = in[i + 2 + (j + 1) * pw];
            const int_t n = in[i + 1 + (j + 0) * pw];
            const int_t s = in[i + 1 + (j + 2) * pw];
            int_t k = in[i + 1 + (j + 1) * pw];
            if (wv == e && n == s)
            {
                initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
                k = nextInt(2) == 0 ? wv : n;
            }
            else
            {
                if (wv == e) k = wv;
                if (n == s) k = n;
            }
            out[i + j * w] = k;
        }
    return out;
}

// GenLayerRareBiome.java
GenLayer::IntArray &RareBiome::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            const int_t k = in[i + 1 + (j + 1) * pw];
            out[i + j * w] = nextInt(57) == 0 && k == PLAINS ? PLAINS + 128 : k;
        }
    return out;
}

namespace
{
// GenLayerShore.func_151631_c
bool jungleCompatible(int_t v)
{
    if (isJungleClass(v))
        return true;
    return v == JUNGLE_EDGE || v == JUNGLE || v == JUNGLE_HILLS || v == FOREST || v == TAIGA || isOceanic(v);
}
}

// GenLayerShore.java
GenLayer::IntArray &Shore::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const int_t pw = w + 2;
    const IntArray &in = parent->getInts(x - 1, z - 1, pw, h + 2);
    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        for (int_t i = 0; i < w; ++i)
        {
            initChunkSeed(static_cast<long_t>(i + x), static_cast<long_t>(j + z));
            const int_t k = in[i + 1 + (j + 1) * pw];
            const Info *biome = get(k);
            const int_t n = in[i + 1 + (j + 1 - 1) * pw];
            const int_t e = in[i + 1 + 1 + (j + 1) * pw];
            const int_t wv = in[i + 1 - 1 + (j + 1) * pw];
            const int_t s = in[i + 1 + (j + 1 + 1) * pw];
            const bool oceanNear = isOceanic(n) || isOceanic(e) || isOceanic(wv) || isOceanic(s);
            int_t &o = out[i + j * w];

            if (k == MUSHROOM_ISLAND)
                o = n != OCEAN && e != OCEAN && wv != OCEAN && s != OCEAN ? k : MUSHROOM_ISLAND_SHORE;
            else if (biome != nullptr && isJungleClass(k))
            {
                if (!jungleCompatible(n) || !jungleCompatible(e) || !jungleCompatible(wv) || !jungleCompatible(s))
                    o = JUNGLE_EDGE;
                else
                    o = oceanNear ? BEACH : k;
            }
            else if (k == EXTREME_HILLS || k == EXTREME_HILLS_PLUS || k == EXTREME_HILLS_EDGE)
                o = isOceanic(k) || !oceanNear ? k : STONE_BEACH; // func_151632_a
            else if (biome != nullptr && biome->enableSnow) // func_150559_j
                o = isOceanic(k) || !oceanNear ? k : COLD_BEACH;
            else if (k == MESA || k == MESA_PLATEAU_F)
            {
                if (oceanNear)
                    o = k;
                else if (isMesaInstance(n) && isMesaInstance(e) && isMesaInstance(wv) && isMesaInstance(s))
                    o = k;
                else
                    o = DESERT;
            }
            else if (k != OCEAN && k != DEEP_OCEAN && k != RIVER && k != SWAMPLAND)
                o = oceanNear ? BEACH : k;
            else
                o = k;
        }
    return out;
}

// GenLayerRiverMix.java
void RiverMix::initWorldGenSeed(long_t worldSeed)
{
    biomes->initWorldGenSeed(worldSeed);
    rivers->initWorldGenSeed(worldSeed);
    GenLayer::initWorldGenSeed(worldSeed);
}

GenLayer::IntArray &RiverMix::getInts(int_t x, int_t z, int_t w, int_t h)
{
    const IntArray &b = biomes->getInts(x, z, w, h);
    const IntArray &r = rivers->getInts(x, z, w, h);
    IntArray &out = cache(w, h);
    for (int_t n = 0; n < w * h; ++n)
    {
        if (b[n] == OCEAN || b[n] == DEEP_OCEAN)
            out[n] = b[n];
        else if (r[n] == RIVER)
        {
            if (b[n] == ICE_PLAINS)
                out[n] = FROZEN_RIVER;
            else if (b[n] != MUSHROOM_ISLAND && b[n] != MUSHROOM_ISLAND_SHORE)
                out[n] = r[n] & 0xFF;
            else
                out[n] = MUSHROOM_ISLAND_SHORE;
        }
        else
            out[n] = b[n];
    }
    return out;
}

// GenLayerVoronoiZoom.java. Doubles as in Java; the Xbox build keeps doubles on x87 with
// /fp:strict like the rest of the generator.
GenLayer::IntArray &VoronoiZoom::getInts(int_t x, int_t z, int_t w, int_t h)
{
    x -= 2;
    z -= 2;
    const int_t px = x >> 2;
    const int_t pz = z >> 2;
    const int_t pw = (w >> 2) + 2;
    const int_t ph = (h >> 2) + 2;
    const IntArray &in = parent->getInts(px, pz, pw, ph);
    const int_t zw = (pw - 1) << 2;
    const int_t zh = (ph - 1) << 2;
    IntArray &zoomed = cache(zw, zh);

    for (int_t j = 0; j < ph - 1; ++j)
    {
        int_t i = 0;
        int_t topLeft = in[i + (j + 0) * pw];
        for (int_t bottomLeft = in[i + (j + 1) * pw]; i < pw - 1; ++i)
        {
            initChunkSeed(static_cast<long_t>((i + px) << 2), static_cast<long_t>((j + pz) << 2));
            const double ax = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6;
            const double az = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6;
            initChunkSeed(static_cast<long_t>((i + px + 1) << 2), static_cast<long_t>((j + pz) << 2));
            const double bx = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6 + 4.0;
            const double bz = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6;
            initChunkSeed(static_cast<long_t>((i + px) << 2), static_cast<long_t>((j + pz + 1) << 2));
            const double cx = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6;
            const double cz = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6 + 4.0;
            initChunkSeed(static_cast<long_t>((i + px + 1) << 2), static_cast<long_t>((j + pz + 1) << 2));
            const double dx = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6 + 4.0;
            const double dz = (static_cast<double>(nextInt(1024)) / 1024.0 - 0.5) * 3.6 + 4.0;
            // Java masks only the right-hand column with & 0xFF (GenLayerVoronoiZoom.java).
            const int_t topRight = in[i + 1 + (j + 0) * pw] & 0xFF;
            const int_t bottomRight = in[i + 1 + (j + 1) * pw] & 0xFF;
            for (int_t lz = 0; lz < 4; ++lz)
            {
                int_t idx = ((j << 2) + lz) * zw + (i << 2);
                for (int_t lx = 0; lx < 4; ++lx)
                {
                    const double fz = static_cast<double>(lz);
                    const double fx = static_cast<double>(lx);
                    const double da = (fz - az) * (fz - az) + (fx - ax) * (fx - ax);
                    const double db = (fz - bz) * (fz - bz) + (fx - bx) * (fx - bx);
                    const double dc = (fz - cz) * (fz - cz) + (fx - cx) * (fx - cx);
                    const double dd = (fz - dz) * (fz - dz) + (fx - dx) * (fx - dx);
                    if (da < db && da < dc && da < dd)
                        zoomed[idx++] = topLeft;
                    else if (db < da && db < dc && db < dd)
                        zoomed[idx++] = topRight;
                    else if (dc < da && dc < db && dc < dd)
                        zoomed[idx++] = bottomLeft;
                    else
                        zoomed[idx++] = bottomRight;
                }
            }
            topLeft = topRight;
            bottomLeft = bottomRight;
        }
    }

    IntArray &out = cache(w, h);
    for (int_t j = 0; j < h; ++j)
        std::memcpy(&out[j * w], &zoomed[(j + (z & 3)) * zw + (x & 3)], sizeof(int_t) * w);
    return out;
}

// TileCache (see GenLayer1710.h).
void TileCache::initWorldGenSeed(long_t worldSeed)
{
    source->initWorldGenSeed(worldSeed);
    for (Slot &slot : slots)
        slot.lastUse = 0;
}

const int_t *TileCache::tile(int_t tx, int_t tz)
{
    Slot *victim = &slots[0];
    for (Slot &slot : slots)
    {
        if (slot.lastUse != 0 && slot.tx == tx && slot.tz == tz)
        {
            slot.lastUse = ++clock;
            return slot.cells;
        }
        if (slot.lastUse < victim->lastUse)
            victim = &slot;
    }
    // The source result lives in an IntCache array until the caller's next reset, which is
    // fine: it is copied out at once.
    const IntArray &in = source->getInts(tx << TILE_SHIFT, tz << TILE_SHIFT, TILE, TILE);
    std::memcpy(victim->cells, in.data(), sizeof(victim->cells));
    victim->tx = tx;
    victim->tz = tz;
    victim->lastUse = ++clock;
    return victim->cells;
}

GenLayer::IntArray &TileCache::getInts(int_t x, int_t z, int_t w, int_t h)
{
    // Big windows (spawn search, structure biome checks) would cycle the whole cache for one
    // use: hand them to the chain directly.
    if (w > 2 * TILE || h > 2 * TILE)
        return source->getInts(x, z, w, h);
    IntArray &out = cache(w, h);
    for (int_t tz = z >> TILE_SHIFT; tz <= (z + h - 1) >> TILE_SHIFT; ++tz)
    {
        for (int_t tx = x >> TILE_SHIFT; tx <= (x + w - 1) >> TILE_SHIFT; ++tx)
        {
            const int_t *cells = tile(tx, tz);
            const int_t x0 = std::max(x, tx << TILE_SHIFT);
            const int_t x1 = std::min(x + w, (tx + 1) << TILE_SHIFT);
            const int_t z0 = std::max(z, tz << TILE_SHIFT);
            const int_t z1 = std::min(z + h, (tz + 1) << TILE_SHIFT);
            for (int_t zz = z0; zz < z1; ++zz)
                std::memcpy(&out[(zz - z) * w + (x0 - x)],
                            &cells[(zz - (tz << TILE_SHIFT)) * TILE + (x0 - (tx << TILE_SHIFT))],
                            sizeof(int_t) * (x1 - x0));
        }
    }
    return out;
}
}
