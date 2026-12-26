#include "Decorate1710.h"

#include <cstdio>
#include <cstring>
#include <memory>

#include "Biome1710.h"
#include "BiomeGenBase.h"
#include "Block.h"
#include "BlockFlower.h"
#include "BlockGrass.h"
#include "EnumSkyBlock.h"
#include "Material.h"
#include "MathHelper.h"
#include "Terrain1710.h"
#include "World.h"
#include "WorldGen1710.h"
#include "WorldGenBigTree.h"
#include "WorldGenDesertWells.h"
#include "WorldGenLakes.h"
#include "WorldGenMinable.h"
#include "java/Random.h"
#include "platform/Log.h"

// Sources: net/minecraft/world/biome/*.java of the 1.7.10 jar (mcp-diff/src1710). Each step
// keeps Java's order of random draws; a reordered nextInt shifts everything after it.

#if XBOX_AUTOPILOT
extern Random *g_autotestTraceRand; // ChunkProviderGenerate.cpp
#include "platform/Log.h"
#include "java/System.h"
extern long_t g_autotestDecorNs[8]; // ChunkProviderGenerate.cpp: time per decoration group
namespace
{
struct DecorTimer
{
    long_t mark = System::nanoTime();
    void lap(int group)
    {
        const long_t now = System::nanoTime();
        g_autotestDecorNs[group] += now - mark;
        mark = now;
    }
};
}
#define DECOR_TIMER() DecorTimer decorTimer
#define DECOR_LAP(group) decorTimer.lap(group)
#else
#define DECOR_TIMER() ((void)0)
#define DECOR_LAP(group) ((void)0)
#endif

namespace
{
enum class Kind
{
    Default,     // Ocean, River, Beach, Stone Beach, Mushroom Island, Snow without spikes
    Plains,
    Desert,
    Hills,
    Forest,
    Taiga,
    Swamp,
    Snow,
    Jungle,
    Savanna,
    SavannaM,    // BiomeGenSavanna$Mutated: own decorator, base's trees
    Mesa,
    Mutated,     // BiomeGenMutated: base's decorator and trees, default flowers/grass, no extras
    BirchM,      // BiomeGenForest$1: Mutated with tall birch
};

// BiomeDecorator counts (BiomeDecorator.java 1.7.10:31-55 defaults, then each biome ctor).
struct Counts
{
    int_t trees = 0, flowers = 2, grass = 1, deadBush = 0, mushrooms = 0, reeds = 0, cacti = 0;
    int_t sand = 1, sand2 = 3, clay = 1, bigMushrooms = 0, waterlily = 0;
};

struct Biome
{
    bool valid = false;
    Kind kind = Kind::Default;
    int_t param = 0;      // forest/taiga type, jungle edge, snow spikes, plains sunflowers
    int_t treeBiome = -1; // biome whose func_150567_a picks the trees (Mutated: the base)
    Counts counts;        // the decorator decorate() runs (Mutated: the base's)
};

Biome g_biomes[256];
bool g_ready = false;

// BiomeGenBase static noises (BiomeGenBase.java 1.7.10:569-570).
std::unique_ptr<Terrain1710::Perlin> g_temperatureNoise;
std::unique_ptr<Terrain1710::Perlin> g_plantNoise;

Counts countsFor(int_t id, Kind kind, int_t param)
{
    Counts c;
    switch (kind)
    {
    case Kind::Plains:
        c.trees = -999; c.flowers = 4; c.grass = 10;
        break;
    case Kind::Desert:
        c.trees = -999; c.deadBush = 2; c.reeds = 50; c.cacti = 10;
        break;
    case Kind::Hills:
        // BiomeGenHills(id, true) for Extreme Hills Edge and Extreme Hills+; the M variants are
        // built with false.
        if (id == 20 || id == 34)
            c.trees = 3;
        break;
    case Kind::Forest:
        c.trees = 10; c.grass = 2;
        if (param == 1) { c.trees = 6; c.flowers = 100; c.grass = 1; }
        if (param == 3) c.trees = -999;
        break;
    case Kind::Taiga:
        c.trees = 10;
        if (param != 1 && param != 2) { c.grass = 1; c.mushrooms = 1; }
        else { c.grass = 7; c.deadBush = 1; c.mushrooms = 3; }
        break;
    case Kind::Swamp:
        c.trees = 2; c.flowers = 1; c.deadBush = 1; c.mushrooms = 8; c.reeds = 10; c.clay = 1;
        c.waterlily = 4; c.sand2 = 0; c.sand = 0; c.grass = 5;
        break;
    case Kind::Jungle:
        c.trees = param ? 2 : 50; c.grass = 25; c.flowers = 4;
        break;
    case Kind::Savanna:
        c.trees = 1; c.flowers = 4; c.grass = 20;
        break;
    case Kind::SavannaM:
        c.trees = 2; c.flowers = 2; c.grass = 5;
        break;
    case Kind::Mesa:
        c.trees = (id == 38 || id == 166) ? 5 : -999;
        c.deadBush = 20; c.reeds = 3; c.cacti = 5; c.flowers = 0;
        break;
    default:
        break;
    }
    // Shared ctors that are not their own Kind.
    const Biome1710::Info *info = Biome1710::get(id);
    if (info != nullptr && kind == Kind::Default)
    {
        if (std::strcmp(info->instanceClass, "BiomeGenMushroomIsland") == 0)
        {
            c.trees = -100; c.flowers = -100; c.grass = -100; c.mushrooms = 1; c.bigMushrooms = 1;
        }
        else if (std::strcmp(info->instanceClass, "BiomeGenBeach") == 0 ||
                 std::strcmp(info->instanceClass, "BiomeGenStoneBeach") == 0)
        {
            c.trees = -999; c.deadBush = 0; c.reeds = 0; c.cacti = 0;
        }
    }
    return c;
}

void classify(int_t id, Kind &kind, int_t &param)
{
    kind = Kind::Default;
    param = 0;
    const Biome1710::Info *info = Biome1710::get(id);
    if (info == nullptr)
        return;
    const char *cls = info->instanceClass;
    if (!std::strcmp(cls, "BiomeGenPlains")) { kind = Kind::Plains; param = id == 129; }
    else if (!std::strcmp(cls, "BiomeGenDesert")) kind = Kind::Desert;
    else if (!std::strcmp(cls, "BiomeGenHills")) kind = Kind::Hills;
    else if (!std::strcmp(cls, "BiomeGenForest"))
    {
        kind = Kind::Forest;
        // BiomeGenBase.java 1.7.10:63-121 ctor arguments; 132 is Flower Forest (type 1).
        param = (id == 27 || id == 28) ? 2 : id == 29 ? 3 : id == 132 ? 1 : 0;
    }
    else if (!std::strcmp(cls, "BiomeGenForest$1")) kind = Kind::BirchM;
    else if (!std::strcmp(cls, "BiomeGenForest$2"))
    {
        // Roofed Forest M decorates through its base biome (BiomeGenForest$2.decorate).
        kind = Kind::Forest;
        param = 3;
    }
    else if (!std::strcmp(cls, "BiomeGenTaiga"))
    {
        kind = Kind::Taiga;
        param = (id == 32 || id == 33) ? 1 : (id == 160 || id == 161) ? 2 : 0;
    }
    else if (!std::strcmp(cls, "BiomeGenSwamp")) kind = Kind::Swamp;
    else if (!std::strcmp(cls, "BiomeGenSnow")) { kind = Kind::Snow; param = id == 140; }
    else if (!std::strcmp(cls, "BiomeGenJungle")) { kind = Kind::Jungle; param = id == 23; }
    else if (!std::strcmp(cls, "BiomeGenSavanna")) kind = Kind::Savanna;
    else if (!std::strcmp(cls, "BiomeGenSavanna$Mutated")) kind = Kind::SavannaM;
    else if (!std::strcmp(cls, "BiomeGenMesa")) kind = Kind::Mesa;
    else if (!std::strcmp(cls, "BiomeGenMutated")) kind = Kind::Mutated;
}

void init()
{
    if (g_ready)
        return;
    {
        Random r(1234LL);
        g_temperatureNoise.reset(new Terrain1710::Perlin(r, 1));
    }
    {
        Random r(2345LL);
        g_plantNoise.reset(new Terrain1710::Perlin(r, 1));
    }
    for (int_t id = 0; id < 256; ++id)
    {
        const Biome1710::Info *info = Biome1710::get(id);
        if (info == nullptr)
            continue;
        Biome &b = g_biomes[id];
        b.valid = true;
        classify(id, b.kind, b.param);
        b.treeBiome = id;
        if (b.kind == Kind::Mutated || b.kind == Kind::BirchM || b.kind == Kind::SavannaM)
        {
            const int_t base = info->base >= 0 ? info->base : id;
            Kind baseKind;
            int_t baseParam;
            classify(base, baseKind, baseParam);
            b.treeBiome = base;
            b.counts = b.kind == Kind::SavannaM ? countsFor(id, b.kind, 0) : countsFor(base, baseKind, baseParam);
        }
        else if (std::strcmp(info->instanceClass, "BiomeGenForest$2") == 0)
        {
            b.treeBiome = info->base >= 0 ? info->base : id;
            b.counts = countsFor(b.treeBiome, Kind::Forest, 3);
        }
        else
            b.counts = countsFor(id, b.kind, b.param);
    }
    g_ready = true;
}

const Biome &biomeOf(int_t id)
{
    static const Biome none;
    return id >= 0 && id < 256 && g_biomes[id].valid ? g_biomes[id] : none;
}

// world->getHeightValue, and in traced test populates also a log line like Replay1710's
// ("h x z height nextInt-peek"), so both traces line up.
int_t heightAt(World *world, int_t x, int_t z)
{
    const int_t h = world->getHeightValue(x, z);
    // No normal Java column has height 0, and nextInt(0) here does not use up a random number, so
    // from that point on this chunk's plants differ from Java. Seen on the console on 26-12 while
    // flying; this says which chunk was not ready.
    if (h <= 0)
    {
        const int_t kx = x >> 4, kz = z >> 4;
        const bool exists = world->chunkExists(kx, kz);
        MC_LOG_ERROR("gen", "decorate: height 0 at %d %d, chunk %d,%d exists=%d bedrock=%d\n", static_cast<int>(x),
            static_cast<int>(z), static_cast<int>(kx), static_cast<int>(kz), exists ? 1 : 0,
            exists ? static_cast<int>(world->getBlockId(x, 0, z)) : -1);
    }
#if XBOX_AUTOPILOT
    if (g_autotestTraceRand != nullptr)
    {
        Random peek = *g_autotestTraceRand;
        MC_LOG_INFO("gentr", "h %d %d %d %08x\n", static_cast<int>(x), static_cast<int>(z), static_cast<int>(h),
            static_cast<unsigned>(peek.nextInt()));
        // Console only (the replay has no "b" lines): what stands at and under the height.
        MC_LOG_INFO("gentr", "b %d %d %d:%d %d:%d %d:%d\n", static_cast<int>(x), static_cast<int>(z),
            static_cast<int>(world->getBlockId(x, h + 1, z)), static_cast<int>(world->getBlockMetadata(x, h + 1, z)),
            static_cast<int>(world->getBlockId(x, h, z)), static_cast<int>(world->getBlockMetadata(x, h, z)),
            static_cast<int>(world->getBlockId(x, h - 1, z)), static_cast<int>(world->getBlockMetadata(x, h - 1, z)));
    }
#endif
    return h;
}

// Shared generator instances, as Java keeps them in static/instance fields. They are stateless
// between calls except WorldGenFlowers1710/WorldGenDoublePlant1710, which are set right before use.
struct Gens
{
    WorldGenTrees1710 oak{ false };
    // One big tree per biome, as BiomeGenBase.java:257 keeps one in each biome object: the
    // generator sets heightLimit on its first tree and never clears it (WorldGenBigTree.java:
    // 346-348, validTreeLocation may only lower it), so every later big tree of that biome
    // reuses that height. A single shared instance grew them at another biome's height.
    std::unique_ptr<WorldGenBigTree> bigTrees[256];
    WorldGenBigTree *bigTreeOf(int_t biomeId)
    {
        std::unique_ptr<WorldGenBigTree> &t = bigTrees[biomeId & 255];
        if (!t)
            t.reset(new WorldGenBigTree(false, true));
        return t.get();
    }
    WorldGenSwamp1710 swamp;
    WorldGenForest1710 birch{ false, false };
    WorldGenForest1710 tallBirch{ false, true };
    WorldGenCanopyTree1710 canopy{ false };
    WorldGenTaiga1_1710 taiga1;
    WorldGenTaiga2_1710 taiga2{ false };
    WorldGenMegaPineTree1710 megaPine{ false, false };
    WorldGenMegaPineTree1710 megaSpruce{ false, true };
    WorldGenSavannaTree1710 acacia{ false };
    WorldGenShrub1710 jungleShrub{ 3, 0 };
    WorldGenMegaJungle1710 megaJungle{ false, 10, 20, 3, 3 };
    WorldGenDoublePlant1710 tallFlowers;
    WorldGenBlockBlob1710 boulder{ 48, 0 }; // mossy cobblestone
    WorldGenIceSpike1710 iceSpike;
    WorldGenIcePath1710 icePath{ 4 };
    WorldGenSand1710 sandGen{ 12, 7 };
    WorldGenSand1710 gravelAsSandGen{ 13, 6 };
    WorldGenClay1710 clayGen{ 4 };
    WorldGenFlowers1710 flowerGen{ 37 };
    WorldGenFlowers1710 mushroomBrownGen{ 39 };
    WorldGenFlowers1710 mushroomRedGen{ 40 };
    WorldGenBigMushroom1710 bigMushroomGen;
    WorldGenReed1710 reedGen;
    WorldGenCactus1710 cactusGen;
    WorldGenWaterlily1710 waterlilyGen;
    WorldGenDeadBush1710 deadBushGen;
    WorldGenPumpkin1710 pumpkinGen;
    WorldGenMelon1710 melonGen;
    WorldGenVines1710 vinesGen;
    WorldGenTallGrass1710 grass{ 31, 1 };
    WorldGenTallGrass1710 fern{ 31, 2 };
    WorldGenLiquids1710 waterSpring{ 8 }; // Blocks.flowing_water
    WorldGenLiquids1710 lavaSpring{ 10 }; // Blocks.flowing_lava
    WorldGenMinable dirtGen{ 3, 32 };
    WorldGenMinable gravelGen{ 13, 32 };
    WorldGenMinable coalGen{ 16, 16 };
    WorldGenMinable ironGen{ 15, 8 };
    WorldGenMinable goldGen{ 14, 8 };
    WorldGenMinable redstoneGen{ 73, 7 };
    WorldGenMinable diamondGen{ 56, 7 };
    WorldGenMinable lapisGen{ 21, 6 };
    WorldGenMinable silverfishGen{ 97, 8 }; // BiomeGenHills: monster egg in stone
};

Gens &gens()
{
    static Gens g;
    return g;
}

// func_150567_a of the biome that picks trees (WorldGenAbstractTree subclasses only).
WorldGenAbstractTree1710 *pickTree1710(const Biome &b, Random &rand, std::unique_ptr<WorldGenAbstractTree1710> &owned,
                                       WorldGenBigTree *&bigOut)
{
    Gens &g = gens();
    bigOut = nullptr;
    const Biome &t = biomeOf(b.treeBiome);
    if (b.kind == Kind::BirchM)
        return rand.nextBoolean() ? &g.tallBirch : &g.birch;

    switch (t.kind)
    {
    case Kind::Forest:
        if (t.param == 3 && rand.nextInt(3) > 0)
            return &g.canopy;
        return (t.param != 2 && rand.nextInt(5) != 0) ? static_cast<WorldGenAbstractTree1710 *>(&g.oak) : &g.birch;
    case Kind::Taiga:
        if ((t.param == 1 || t.param == 2) && rand.nextInt(3) == 0)
            return (t.param != 2 && rand.nextInt(13) != 0) ? &g.megaPine : &g.megaSpruce;
        return rand.nextInt(3) == 0 ? static_cast<WorldGenAbstractTree1710 *>(&g.taiga1) : &g.taiga2;
    case Kind::Swamp:
        return &g.swamp;
    case Kind::Snow:
        return &g.taiga2; // new WorldGenTaiga2(false) each time; it holds no state
    case Kind::Jungle:
        if (rand.nextInt(10) == 0)
        {
            bigOut = g.bigTreeOf(b.treeBiome);
            return nullptr;
        }
        if (rand.nextInt(2) == 0)
            return &g.jungleShrub;
        if (!t.param && rand.nextInt(3) == 0)
            return &g.megaJungle;
        owned.reset(new WorldGenTrees1710(false, 4 + rand.nextInt(7), 3, 3, true));
        return owned.get();
    case Kind::Hills:
        if (rand.nextInt(3) > 0)
            return &g.taiga2;
        break; // super: oak or big tree
    case Kind::Savanna:
        return rand.nextInt(5) > 0 ? static_cast<WorldGenAbstractTree1710 *>(&g.acacia) : &g.oak;
    case Kind::Mesa:
        return &g.oak;
    default:
        break;
    }
    // BiomeGenBase.func_150567_a
    if (rand.nextInt(10) == 0)
    {
        bigOut = g.bigTreeOf(b.treeBiome);
        return nullptr;
    }
    return &g.oak;
}

// Grows one tree like BiomeDecorator.java 1.7.10:100-108 / BiomeGenForest.java:99-105.
void growTree(const Biome &b, World *world, Random &rand, int_t x, int_t y, int_t z)
{

    std::unique_ptr<WorldGenAbstractTree1710> owned;
    WorldGenBigTree *big = nullptr;
    WorldGenAbstractTree1710 *tree = pickTree1710(b, rand, owned, big);
    if (big != nullptr)
    {
        big->setScale(1.0, 1.0, 1.0);
#if XBOX_AUTOPILOT
        const int_t hlBefore = big->heightLimitForTrace();
#endif
        big->generate(world, rand, x, y, z); // WorldGenBigTree has no after-grow hook
#if XBOX_AUTOPILOT
        MC_LOG_INFO("genbig", "B %d %d %d %d %d %d\n", static_cast<int>(x), static_cast<int>(y), static_cast<int>(z),
            static_cast<int>(b.treeBiome), static_cast<int>(hlBefore), static_cast<int>(big->heightLimitForTrace()));
#endif
        return;
    }
    tree->setScale(1.0, 1.0, 1.0);
    if (tree->generate(world, rand, x, y, z))
        tree->afterGrow(world, rand, x, y, z);
}

// func_150572_a: (block id, metadata) of the flower to plant at (x, y, z).
void pickFlower(const Biome &b, Random &rand, int_t x, int_t z, int_t &id, int_t &meta)
{
    const int_t yellow = Block::plantYellow->blockID;
    const int_t red = Block::plantRed->blockID;
    switch (b.kind)
    {
    case Kind::Plains:
    {
        const double n = g_plantNoise->sample(static_cast<double>(x) / 200.0, static_cast<double>(z) / 200.0);
        if (n < -0.8)
        {
            id = red;
            meta = 4 + rand.nextInt(4);
            return;
        }
        if (rand.nextInt(3) > 0)
        {
            const int_t pick = rand.nextInt(3);
            id = red;
            meta = pick == 0 ? 0 : pick == 1 ? 3 : 8;
            return;
        }
        id = yellow;
        meta = 0;
        return;
    }
    case Kind::Forest:
        if (b.param == 1)
        {
            // MathHelper.clamp_double(v, 0.0, 0.9999)
            double v = (1.0 + g_plantNoise->sample(static_cast<double>(x) / 48.0, static_cast<double>(z) / 48.0)) / 2.0;
            v = v < 0.0 ? 0.0 : (v > 0.9999 ? 0.9999 : v);
            int_t type = static_cast<int_t>(v * 9.0);
            if (type == 1)
                type = 0;
            id = red;
            meta = type;
            return;
        }
        break;
    case Kind::Swamp:
        id = red;
        meta = 1;
        return;
    default:
        break;
    }
    // BiomeGenBase.func_150572_a (Mutated biomes do not override it either).
    if (rand.nextInt(3) > 0)
    {
        id = yellow;
        meta = 0;
    }
    else
    {
        id = red;
        meta = 0;
    }
}

WorldGenerator *pickGrass(const Biome &b, Random &rand)
{
    Gens &g = gens();
    switch (b.kind)
    {
    case Kind::Taiga:
        return rand.nextInt(5) > 0 ? &g.fern : &g.grass;
    case Kind::Jungle:
        return rand.nextInt(4) == 0 ? &g.fern : &g.grass;
    default:
        return &g.grass;
    }
}

int_t at16(Random &rand, int_t base) { return base + rand.nextInt(16) + 8; }

void genStandardOre1(World *world, Random &rand, int_t cx, int_t cz, int_t count, WorldGenerator &gen, int_t minY, int_t maxY)
{
    for (int_t i = 0; i < count; ++i)
    {
        const int_t x = cx + rand.nextInt(16);
        const int_t y = rand.nextInt(maxY - minY) + minY;
        const int_t z = cz + rand.nextInt(16);
        gen.generate(world, rand, x, y, z);
    }
}

void genStandardOre2(World *world, Random &rand, int_t cx, int_t cz, int_t count, WorldGenerator &gen, int_t center, int_t spread)
{
    for (int_t i = 0; i < count; ++i)
    {
        const int_t x = cx + rand.nextInt(16);
        const int_t y = rand.nextIntSum(spread) + (center - spread);
        const int_t z = cz + rand.nextInt(16);
        gen.generate(world, rand, x, y, z);
    }
}

// BiomeDecorator.genDecorations (1.7.10:73-238). "c" is the decorator's counts, "b" the biome
// that was passed in (its tree/flower/grass choices).
void genDecorations(const Biome &b, const Counts &c, World *world, Random &rand, int_t cx, int_t cz)
{
    Gens &g = gens();
    DECOR_TIMER();
    // generateOres (1.7.10:248-257): dirt and gravel now reach y 256.
    genStandardOre1(world, rand, cx, cz, 20, g.dirtGen, 0, 256);
    genStandardOre1(world, rand, cx, cz, 10, g.gravelGen, 0, 256);
    genStandardOre1(world, rand, cx, cz, 20, g.coalGen, 0, 128);
    genStandardOre1(world, rand, cx, cz, 20, g.ironGen, 0, 64);
    genStandardOre1(world, rand, cx, cz, 2, g.goldGen, 0, 32);
    genStandardOre1(world, rand, cx, cz, 8, g.redstoneGen, 0, 16);
    genStandardOre1(world, rand, cx, cz, 1, g.diamondGen, 0, 16);
    genStandardOre2(world, rand, cx, cz, 1, g.lapisGen, 16, 16);
    DECOR_LAP(0);

    for (int_t i = 0; i < c.sand2; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        g.sandGen.generate(world, rand, x, world->getTopSolidOrLiquidBlock(x, z), z);
    }
    for (int_t i = 0; i < c.clay; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        g.clayGen.generate(world, rand, x, world->getTopSolidOrLiquidBlock(x, z), z);
    }
    for (int_t i = 0; i < c.sand; ++i)
    {
        // 1.7.10 fixed the 1.6.4 copy-paste: this pass lays gravel, not sand.
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        g.gravelAsSandGen.generate(world, rand, x, world->getTopSolidOrLiquidBlock(x, z), z);
    }

    DECOR_LAP(1);
    int_t trees = c.trees;
    if (rand.nextInt(10) == 0)
        ++trees;
    for (int_t i = 0; i < trees; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = heightAt(world, x, z);
        growTree(b, world, rand, x, y, z);
    }

    DECOR_LAP(2);
    for (int_t i = 0; i < c.bigMushrooms; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        g.bigMushroomGen.generate(world, rand, x, heightAt(world, x, z), z);
    }

    for (int_t i = 0; i < c.flowers; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) + 32);
        int_t id = 0, meta = 0;
        pickFlower(b, rand, x, z, id, meta);
        g.flowerGen.setFlower(id, meta);
        g.flowerGen.generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.grass; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        pickGrass(b, rand)->generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.deadBush; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.deadBushGen.generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.waterlily; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        while (y > 0 && world->isAirBlock(x, y - 1, z))
            --y;
        g.waterlilyGen.generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.mushrooms; ++i)
    {
        if (rand.nextInt(4) == 0)
        {
            const int_t x = at16(rand, cx), z = at16(rand, cz);
            g.mushroomBrownGen.generate(world, rand, x, heightAt(world, x, z), z);
        }
        if (rand.nextInt(8) == 0)
        {
            const int_t x = at16(rand, cx), z = at16(rand, cz);
            const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
            g.mushroomRedGen.generate(world, rand, x, y, z);
        }
    }
    if (rand.nextInt(4) == 0)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.mushroomBrownGen.generate(world, rand, x, y, z);
    }
    if (rand.nextInt(8) == 0)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.mushroomRedGen.generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.reeds; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.reedGen.generate(world, rand, x, y, z);
    }
    for (int_t i = 0; i < 10; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.reedGen.generate(world, rand, x, y, z);
    }

    if (rand.nextInt(32) == 0)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.pumpkinGen.generate(world, rand, x, y, z);
    }

    for (int_t i = 0; i < c.cacti; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) * 2);
        g.cactusGen.generate(world, rand, x, y, z);
    }

    DECOR_LAP(3);
    // generateLakes is true for every overworld biome: the springs.
    for (int_t i = 0; i < 50; ++i)
    {
        const int_t x = at16(rand, cx);
        const int_t y = rand.nextInt(rand.nextInt(248) + 8);
        const int_t z = at16(rand, cz);
        g.waterSpring.generate(world, rand, x, y, z);
    }
    for (int_t i = 0; i < 20; ++i)
    {
        const int_t x = at16(rand, cx);
        const int_t y = rand.nextInt(rand.nextInt(rand.nextInt(240) + 8) + 8);
        const int_t z = at16(rand, cz);
        g.lavaSpring.generate(world, rand, x, y, z);
    }
    DECOR_LAP(4);
}

// genTallFlowers.func_150548_a(type) + N tries at nextInt(height + 32).
void tallFlowers(World *world, Random &rand, int_t cx, int_t cz, int_t type, int_t tries)
{
    Gens &g = gens();
    g.tallFlowers.setType(type);
    for (int_t i = 0; i < tries; ++i)
    {
        const int_t x = at16(rand, cx), z = at16(rand, cz);
        const int_t y = rand.nextInt(heightAt(world, x, z) + 32);
        g.tallFlowers.generate(world, rand, x, y, z);
    }
}
}

namespace Decorate1710
{
void decorate(World *world, Random &rand, int_t biomeId, int_t cx, int_t cz)
{
    init();
    Gens &g = gens();
    const Biome &b = biomeOf(biomeId);
    Counts c = b.counts;

    switch (b.kind)
    {
    case Kind::Plains:
    {
        // BiomeGenPlains.decorate (1.7.10:44-74).
        const double n = g_plantNoise->sample(static_cast<double>(cx + 8) / 200.0, static_cast<double>(cz + 8) / 200.0);
        if (n < -0.8)
        {
            c.flowers = 15;
            c.grass = 5;
        }
        else
        {
            c.flowers = 4;
            c.grass = 10;
            tallFlowers(world, rand, cx, cz, 2, 7);
        }
        if (b.param)
            tallFlowers(world, rand, cx, cz, 0, 10); // Sunflower Plains
        genDecorations(b, c, world, rand, cx, cz);
        return;
    }
    case Kind::Forest:
    {
        // BiomeGenForest.decorate (1.7.10:93-129).
        if (b.param == 3)
        {
            for (int_t i = 0; i < 4; ++i)
                for (int_t j = 0; j < 4; ++j)
                {
                    const int_t x = cx + i * 4 + 1 + 8 + rand.nextInt(3);
                    const int_t z = cz + j * 4 + 1 + 8 + rand.nextInt(3);
                    const int_t y = heightAt(world, x, z);
                    if (rand.nextInt(20) == 0)
                    {
                        WorldGenBigMushroom1710 mushroom;
                        mushroom.generate(world, rand, x, y, z);
                    }
                    else
                        growTree(b, world, rand, x, y, z);
                }
        }
        int_t doubles = rand.nextInt(5) - 3;
        if (b.param == 1)
            doubles += 2;
        for (int_t i = 0; i < doubles; ++i)
        {
            const int_t pick = rand.nextInt(3);
            g.tallFlowers.setType(pick == 0 ? 1 : pick == 1 ? 4 : 5);
            for (int_t t = 0; t < 5; ++t)
            {
                const int_t x = at16(rand, cx), z = at16(rand, cz);
                const int_t y = rand.nextInt(heightAt(world, x, z) + 32);
                if (g.tallFlowers.generate(world, rand, x, y, z))
                    break;
            }
        }
        genDecorations(b, c, world, rand, cx, cz);
        return;
    }
    case Kind::Taiga:
    {
        // BiomeGenTaiga.decorate (1.7.10:52-72).
        if (b.param == 1 || b.param == 2)
        {
            const int_t boulders = rand.nextInt(3);
            for (int_t i = 0; i < boulders; ++i)
            {
                const int_t x = at16(rand, cx), z = at16(rand, cz);
                g.boulder.generate(world, rand, x, heightAt(world, x, z), z);
            }
        }
        tallFlowers(world, rand, cx, cz, 3, 7);
        genDecorations(b, c, world, rand, cx, cz);
        return;
    }
    case Kind::Savanna:
        tallFlowers(world, rand, cx, cz, 2, 7); // BiomeGenSavanna.decorate
        genDecorations(b, c, world, rand, cx, cz);
        return;
    case Kind::Snow:
        if (b.param)
        {
            // BiomeGenSnow.decorate (Ice Plains Spikes).
            for (int_t i = 0; i < 3; ++i)
            {
                const int_t x = at16(rand, cx), z = at16(rand, cz);
                g.iceSpike.generate(world, rand, x, heightAt(world, x, z), z);
            }
            for (int_t i = 0; i < 2; ++i)
            {
                const int_t x = at16(rand, cx), z = at16(rand, cz);
                g.icePath.generate(world, rand, x, heightAt(world, x, z), z);
            }
        }
        genDecorations(b, c, world, rand, cx, cz);
        return;
    case Kind::Jungle:
    {
        // BiomeGenJungle.decorate: decorator first, then a melon patch and 50 vine columns.
        genDecorations(b, c, world, rand, cx, cz);
        const int_t mx = at16(rand, cx), mz = at16(rand, cz);
        const int_t my = rand.nextInt(heightAt(world, mx, mz) * 2);
        g.melonGen.generate(world, rand, mx, my, mz);
        for (int_t i = 0; i < 50; ++i)
        {
            const int_t x = at16(rand, cx);
            const int_t z = at16(rand, cz);
            g.vinesGen.generate(world, rand, x, 128, z);
        }
        return;
    }
    case Kind::Hills:
    {
        // BiomeGenHills.decorate: emerald ore and silverfish stone, no +8 offset.
        genDecorations(b, c, world, rand, cx, cz);
        const int_t emeralds = 3 + rand.nextInt(6);
        for (int_t i = 0; i < emeralds; ++i)
        {
            const int_t x = cx + rand.nextInt(16);
            const int_t y = rand.nextInt(28) + 4;
            const int_t z = cz + rand.nextInt(16);
            if (world->getBlockId(x, y, z) == Block::stone->blockID)
                world->setBlock(x, y, z, Block::oreEmerald->blockID, 0, 2);
        }
        for (int_t i = 0; i < 7; ++i)
        {
            const int_t x = cx + rand.nextInt(16);
            const int_t y = rand.nextInt(64);
            const int_t z = cz + rand.nextInt(16);
            g.silverfishGen.generate(world, rand, x, y, z);
        }
        return;
    }
    case Kind::Desert:
    {
        genDecorations(b, c, world, rand, cx, cz);
        if (rand.nextInt(1000) == 0)
        {
            const int_t x = at16(rand, cx), z = at16(rand, cz);
            WorldGenDesertWells well;
            well.generate(world, rand, x, heightAt(world, x, z) + 1, z);
        }
        return;
    }
    default:
        // Default/Swamp/Mesa/Mutated/BirchM/SavannaM: just the decorator.
        genDecorations(b, c, world, rand, cx, cz);
        return;
    }
}

void initNoise()
{
    init();
}

double plantNoiseAt(double x, double z)
{
    init();
    return g_plantNoise->sample(x, z);
}

float temperatureAt(int_t biomeId, int_t x, int_t y, int_t z)
{
    init();
    const Biome1710::Info *info = Biome1710::get(biomeId);
    const float base = info != nullptr ? info->temperature : 0.5F;
    if (y <= 64)
        return base;
    // Java: (float)noise * 4.0F, then temperature - (f + y - 64F) * 0.05F / 30F, float steps.
    volatile float f = static_cast<float>(g_temperatureNoise->sample(static_cast<double>(x) * 1.0 / 8.0,
        static_cast<double>(z) * 1.0 / 8.0));
    f = f * 4.0F;
    volatile float t = f + static_cast<float>(y);
    t = t - 64.0F;
    t = t * 0.05F;
    t = t / 30.0F;
    volatile float r = base - t;
    return r;
}

bool isBlockFreezable(World *world, int_t x, int_t y, int_t z)
{
    BiomeGenBase *biome = world->getBiomeGenForCoords(x, z);
    const int_t id = biome != nullptr ? biome->biomeID : 0;
    if (temperatureAt(id, x, y, z) > 0.15F)
        return false;
    if (y >= 0 && y < 256 && world->getSavedLightValue(EnumSkyBlock::Block, x, y, z) < 10)
    {
        const int_t block = world->getBlockId(x, y, z);
        if ((block == Block::waterStill->blockID || block == Block::waterMoving->blockID) &&
            world->getBlockMetadata(x, y, z) == 0)
            return true;
    }
    return false;
}

bool canSnowAt(World *world, int_t x, int_t y, int_t z)
{
    BiomeGenBase *biome = world->getBiomeGenForCoords(x, z);
    const int_t id = biome != nullptr ? biome->biomeID : 0;
    if (temperatureAt(id, x, y, z) > 0.15F)
        return false;
    if (y < 0 || y >= 256 || world->getSavedLightValue(EnumSkyBlock::Block, x, y, z) >= 10)
        return false;
    if (world->getBlockMaterial(x, y, z) != Material::air)
        return false;
    // BlockSnow.canPlaceBlockAt (1.7.10:73-84).
    const int_t below = world->getBlockId(x, y - 1, z);
    if (below == Block::ice->blockID || below == Block::icePacked->blockID)
        return false;
    Block *b = below > 0 ? Block::blocksList[below] : nullptr;
    if (b == nullptr)
        return false;
    if (b->blockMaterial == Material::leaves)
        return true;
    if (below == Block::snow->blockID && (world->getBlockMetadata(x, y - 1, z) & 7) == 7)
        return true;
    return b->isOpaqueCube() && b->blockMaterial->getIsSolid();
}
}
