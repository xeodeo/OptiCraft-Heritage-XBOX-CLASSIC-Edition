#pragma once
// Java 1.7.10 world generation features (net.minecraft.world.gen.feature), ported line by line
// so a seed decorates exactly like the jar. The 1.6.4 classes of the same name stay as they were
// for the other builds; these are only used by Decorate1710 and the 1.7.10 populate.
//
// Ground rules kept from Java on purpose, even where the console world is 128 high:
//  - every "<= 256" / "< 256" bound stays, because changing it would change which random
//    numbers are drawn; blocks the jar would put at y >= 128 are simply dropped by the world;
//  - Block.isFullBlock() is the opacity the block had when it was registered (Java fullBlock),
//    which for leaves is "opaque" whatever the graphics setting is now (Gen1710::isFullBlock).
#include "WorldGenerator.h"

class Block;
class Material;

namespace Gen1710
{
// Block.isFullBlock() in 1.7.10 (field fullBlock, set from isOpaqueCube() in the Block ctor).
bool isFullBlock(int_t blockId);
// WorldGenAbstractTree.func_150523_a: blocks a growing tree may replace.
bool treeCanReplace(int_t blockId);
}

// WorldGenAbstractTree (1.7.10). func_150524_b is the hook BiomeDecorator calls after a tree grew.
class WorldGenAbstractTree1710 : public WorldGenerator
{
public:
    explicit WorldGenAbstractTree1710(bool notify) : WorldGenerator(notify) {}
    virtual void afterGrow(World *world, Random &random, int_t x, int_t y, int_t z)
    {
        (void)world; (void)random; (void)x; (void)y; (void)z;
    }
};

// WorldGenTrees: oak (and jungle when given metadata 3 + vines).
class WorldGenTrees1710 : public WorldGenAbstractTree1710
{
public:
    explicit WorldGenTrees1710(bool notify) : WorldGenTrees1710(notify, 4, 0, 0, false) {}
    WorldGenTrees1710(bool notify, int_t minHeight, int_t woodMeta, int_t leavesMeta, bool vines);
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    void growVines(World *world, int_t x, int_t y, int_t z, int_t meta);
    int_t minTreeHeight;
    int_t metaWood;
    int_t metaLeaves;
    bool vinesGrow;
};

// WorldGenShrub: one log with a leaf mound (jungle floor).
class WorldGenShrub1710 : public WorldGenTrees1710
{
public:
    WorldGenShrub1710(int_t woodMeta, int_t leavesMeta);
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t shrubLeaves;
    int_t shrubWood;
};

// WorldGenForest: birch, tall when "tall" is set (birch forest M).
class WorldGenForest1710 : public WorldGenAbstractTree1710
{
public:
    WorldGenForest1710(bool notify, bool tall) : WorldGenAbstractTree1710(notify), tallBirch(tall) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    bool tallBirch;
};

class WorldGenTaiga1_1710 : public WorldGenAbstractTree1710
{
public:
    WorldGenTaiga1_1710() : WorldGenAbstractTree1710(false) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenTaiga2_1710 : public WorldGenAbstractTree1710
{
public:
    explicit WorldGenTaiga2_1710(bool notify) : WorldGenAbstractTree1710(notify) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenSwamp1710 : public WorldGenAbstractTree1710
{
public:
    WorldGenSwamp1710() : WorldGenAbstractTree1710(false) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    void generateVines(World *world, int_t x, int_t y, int_t z, int_t meta);
};

// --- small features --------------------------------------------------------------------------

class WorldGenFlowers1710 : public WorldGenerator
{
public:
    explicit WorldGenFlowers1710(int_t blockId) : flowerId(blockId), flowerMeta(0) {}
    void setFlower(int_t blockId, int_t meta) { flowerId = blockId; flowerMeta = meta; } // func_150550_a
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t flowerId;
    int_t flowerMeta;
};

class WorldGenTallGrass1710 : public WorldGenerator
{
public:
    WorldGenTallGrass1710(int_t blockId, int_t meta) : grassId(blockId), grassMeta(meta) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t grassId;
    int_t grassMeta;
};

class WorldGenDeadBush1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenCactus1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenReed1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenPumpkin1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenMelon1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenWaterlily1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

class WorldGenVines1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

// WorldGenSand (sand/gravel discs under water) and WorldGenClay.
class WorldGenSand1710 : public WorldGenerator
{
public:
    WorldGenSand1710(int_t blockId, int_t radius) : sandId(blockId), sandRadius(radius) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t sandId;
    int_t sandRadius;
};

class WorldGenClay1710 : public WorldGenerator
{
public:
    explicit WorldGenClay1710(int_t count) : numberOfBlocks(count) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t numberOfBlocks;
};

class WorldGenLiquids1710 : public WorldGenerator
{
public:
    explicit WorldGenLiquids1710(int_t blockId) : liquidId(blockId) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t liquidId;
};

// WorldGenDoublePlant: func_150548_a picks the plant type (0 sunflower .. 5 peony).
class WorldGenDoublePlant1710 : public WorldGenerator
{
public:
    void setType(int_t type) { plantType = type; }
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t plantType = 0;
};

// WorldGenBlockBlob: mossy cobblestone boulders of the mega taiga.
class WorldGenBlockBlob1710 : public WorldGenerator
{
public:
    WorldGenBlockBlob1710(int_t blockId, int_t size) : WorldGenerator(false), blobId(blockId), blobSize(size) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t blobId;
    int_t blobSize;
};

class WorldGenIcePath1710 : public WorldGenerator
{
public:
    explicit WorldGenIcePath1710(int_t radius) : pathRadius(radius) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t pathRadius;
};

// --- big trees -------------------------------------------------------------------------------

// WorldGenHugeTrees (1.7.10 base of the 2x2 trees).
class WorldGenHugeTrees1710 : public WorldGenAbstractTree1710
{
public:
    WorldGenHugeTrees1710(bool notify, int_t baseHeight, int_t extraHeight, int_t woodMeta, int_t leavesMeta)
        : WorldGenAbstractTree1710(notify), baseHeight(baseHeight), woodMetadata(woodMeta),
          leavesMetadata(leavesMeta), extraHeight(extraHeight) {}
protected:
    int_t pickHeight(Random &random);                                                     // func_150533_a
    bool roomAndGround(World *world, Random &random, int_t x, int_t y, int_t z, int_t h);  // func_150537_a
    void leafDisc2x2(World *world, int_t x, int_t y, int_t z, int_t radius);                // func_150535_a
    void leafDisc(World *world, int_t x, int_t y, int_t z, int_t radius);                   // func_150534_b
    const int_t baseHeight;
    const int_t woodMetadata;
    const int_t leavesMetadata;
    int_t extraHeight;
private:
    bool hasRoom(World *world, int_t x, int_t y, int_t z, int_t h);                         // func_150536_b
    bool placeDirt(World *world, int_t x, int_t y, int_t z);                                // func_150532_c
};

class WorldGenMegaJungle1710 : public WorldGenHugeTrees1710
{
public:
    WorldGenMegaJungle1710(bool notify, int_t baseHeight, int_t extraHeight, int_t woodMeta, int_t leavesMeta)
        : WorldGenHugeTrees1710(notify, baseHeight, extraHeight, woodMeta, leavesMeta) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};

// WorldGenMegaPineTree: mega taiga; "spruce" is the Mega Spruce Taiga variant. afterGrow lays
// the podzol rings (func_150524_b).
class WorldGenMegaPineTree1710 : public WorldGenHugeTrees1710
{
public:
    WorldGenMegaPineTree1710(bool notify, bool spruce)
        : WorldGenHugeTrees1710(notify, 13, 15, 1, 1), spruceTop(spruce) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
    void afterGrow(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    void crown(World *world, int_t x, int_t z, int_t topY, int_t radius, Random &random);
    void podzolPatch(World *world, int_t x, int_t y, int_t z);
    void podzolColumn(World *world, int_t x, int_t y, int_t z);
    bool spruceTop;
};

// WorldGenCanopyTree: dark oak.
class WorldGenCanopyTree1710 : public WorldGenAbstractTree1710
{
public:
    explicit WorldGenCanopyTree1710(bool notify) : WorldGenAbstractTree1710(notify) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    void leafIfAir(World *world, int_t x, int_t y, int_t z);
};

// WorldGenSavannaTree: acacia.
class WorldGenSavannaTree1710 : public WorldGenAbstractTree1710
{
public:
    explicit WorldGenSavannaTree1710(bool notify) : WorldGenAbstractTree1710(notify) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    void leaf(World *world, int_t x, int_t y, int_t z);
};

// WorldGenBigMushroom (1.7.10: caps keep their side metadata, any non-full block is replaced).
class WorldGenBigMushroom1710 : public WorldGenerator
{
public:
    WorldGenBigMushroom1710() : WorldGenerator(false), mushroomType(-1) {}
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
private:
    int_t mushroomType;
};

// WorldGenIceSpike: Ice Plains Spikes.
class WorldGenIceSpike1710 : public WorldGenerator
{
public:
    bool generate(World *world, Random &random, int_t x, int_t y, int_t z) override;
};
