#include "WorldGen1710.h"

#include <cstdlib>

#include "Block.h"
#include "BlockDeadBush.h"
#include "BlockFlower.h"
#include "BlockGrass.h"
#include "BlockLeaves.h"
#include "BlockLilyPad.h"
#include "BlockMushroomCap.h"
#include "BlockMycelium.h"
#include "BlockTallGrass.h"
#include "BlockVine.h"
#include "MathHelper.h"
#include "Material.h"
#include "World.h"
#include "WorldProvider.h"
#include "java/Arithmetic.h"

// Every generate() below is the Java 1.7.10 method of the same class in
// net/minecraft/world/gen/feature/, kept in the same statement order: the random draws must come
// out in exactly the same sequence or every later feature of the chunk moves.

namespace
{
int_t idAt(World *w, int_t x, int_t y, int_t z) { return w->getBlockId(x, y, z); }
Material *matAt(World *w, int_t x, int_t y, int_t z) { return w->getBlockMaterial(x, y, z); }
bool airOrLeaves(Material *m) { return m == Material::air || m == Material::leaves; }
Block *blockOf(int_t id)
{
    return id > 0 && id < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[id] : nullptr;
}
bool canStay(int_t id, World *w, int_t x, int_t y, int_t z)
{
    Block *b = blockOf(id);
    return b != nullptr && b->canBlockStay(w, x, y, z);
}
bool canPlace(int_t id, World *w, int_t x, int_t y, int_t z)
{
    Block *b = blockOf(id);
    return b != nullptr && b->canPlaceBlockAt(w, x, y, z);
}
// Java World.setBlock(x, y, z, block, meta, 2): no neighbour updates (flag 1 off).
void put2(World *w, int_t x, int_t y, int_t z, int_t id, int_t meta)
{
    w->setBlock(x, y, z, id, meta, 2);
}
bool noSky(World *w) { return w->worldProvider != nullptr && w->worldProvider->hasNoSky; }
// Rounds to float like every Java float operation; see rf() in Terrain1710.cpp for why the
// Xbox build (x87) needs the volatile store.
inline float rf(float v)
{
    volatile float t = v;
    return t;
}
// Direction.offsetX / offsetZ (Direction.java 1.7.10).
const int_t kOffsetX[4] = { 0, -1, 0, 1 };
const int_t kOffsetZ[4] = { 1, 0, -1, 0 };
}

namespace Gen1710
{
bool isFullBlock(int_t blockId)
{
    // opaqueCubeLookup is filled once at registration (Block.cpp) and is not touched by
    // BlockLeaves::setGraphicsLevel, so leaves read as full like Java's fullBlock field.
    return blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE && Block::opaqueCubeLookup[blockId];
}

bool treeCanReplace(int_t blockId)
{
    // WorldGenAbstractTree.java:15-24
    if (blockId == 0)
        return true;
    Block *b = blockOf(blockId);
    if (b == nullptr)
        return false;
    return b->blockMaterial == Material::air || b->blockMaterial == Material::leaves ||
        blockId == Block::grass->blockID || blockId == Block::dirt->blockID ||
        blockId == Block::wood->blockID || (Block::wood2 != nullptr && blockId == Block::wood2->blockID) ||
        blockId == Block::sapling->blockID || blockId == Block::vine->blockID;
}
}

// --- WorldGenTrees.java ----------------------------------------------------------------------

WorldGenTrees1710::WorldGenTrees1710(bool notify, int_t minHeight, int_t woodMeta, int_t leavesMeta, bool vines)
    : WorldGenAbstractTree1710(notify), minTreeHeight(minHeight), metaWood(woodMeta),
      metaLeaves(leavesMeta), vinesGrow(vines)
{
}

bool WorldGenTrees1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t height = random.nextInt(3) + minTreeHeight;
    bool ok = true;
    if (y < 1 || y + height + 1 > 256)
        return false;

    for (int_t yy = y; yy <= y + 1 + height; ++yy)
    {
        int_t r = 1;
        if (yy == y)
            r = 0;
        if (yy >= y + 1 + height - 2)
            r = 2;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID || below == Block::tilledField->blockID) &&
          y < 256 - height - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    const int_t leafLayers = 3;
    const int_t baseRadius = 0;
    for (int_t yy = y - leafLayers + height; yy <= y + height; ++yy)
    {
        const int_t dy = yy - (y + height);
        const int_t radius = baseRadius + 1 - dy / 2;
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
        {
            const int_t dx = xx - x;
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                const int_t dz = zz - z;
                if (std::abs(dx) != radius || std::abs(dz) != radius || (random.nextInt(2) != 0 && dy != 0))
                {
                    if (airOrLeaves(matAt(world, xx, yy, zz)))
                        setBlockAndMetadata(world, xx, yy, zz, Block::leaves->blockID, metaLeaves);
                }
            }
        }
    }

    for (int_t i = 0; i < height; ++i)
    {
        if (!airOrLeaves(matAt(world, x, y + i, z)))
            continue;
        setBlockAndMetadata(world, x, y + i, z, Block::wood->blockID, metaWood);
        if (vinesGrow && i > 0)
        {
            if (random.nextInt(3) > 0 && world->isAirBlock(x - 1, y + i, z))
                setBlockAndMetadata(world, x - 1, y + i, z, Block::vine->blockID, 8);
            if (random.nextInt(3) > 0 && world->isAirBlock(x + 1, y + i, z))
                setBlockAndMetadata(world, x + 1, y + i, z, Block::vine->blockID, 2);
            if (random.nextInt(3) > 0 && world->isAirBlock(x, y + i, z - 1))
                setBlockAndMetadata(world, x, y + i, z - 1, Block::vine->blockID, 1);
            if (random.nextInt(3) > 0 && world->isAirBlock(x, y + i, z + 1))
                setBlockAndMetadata(world, x, y + i, z + 1, Block::vine->blockID, 4);
        }
    }

    if (vinesGrow)
    {
        for (int_t yy = y - 3 + height; yy <= y + height; ++yy)
        {
            const int_t dy = yy - (y + height);
            const int_t radius = 2 - dy / 2;
            for (int_t xx = x - radius; xx <= x + radius; ++xx)
                for (int_t zz = z - radius; zz <= z + radius; ++zz)
                {
                    if (matAt(world, xx, yy, zz) != Material::leaves)
                        continue;
                    if (random.nextInt(4) == 0 && matAt(world, xx - 1, yy, zz) == Material::air)
                        growVines(world, xx - 1, yy, zz, 8);
                    if (random.nextInt(4) == 0 && matAt(world, xx + 1, yy, zz) == Material::air)
                        growVines(world, xx + 1, yy, zz, 2);
                    if (random.nextInt(4) == 0 && matAt(world, xx, yy, zz - 1) == Material::air)
                        growVines(world, xx, yy, zz - 1, 1);
                    if (random.nextInt(4) == 0 && matAt(world, xx, yy, zz + 1) == Material::air)
                        growVines(world, xx, yy, zz + 1, 4);
                }
        }

        if (random.nextInt(5) == 0 && height > 5)
        {
            // Direction.offsetX/offsetZ/rotateOpposite (Direction.java 1.7.10).
            static const int_t offsetX[4] = { 0, -1, 0, 1 };
            static const int_t offsetZ[4] = { 1, 0, -1, 0 };
            static const int_t rotateOpposite[4] = { 2, 3, 0, 1 };
            for (int_t layer = 0; layer < 2; ++layer)
                for (int_t dir = 0; dir < 4; ++dir)
                {
                    if (random.nextInt(4 - layer) == 0)
                    {
                        const int_t age = random.nextInt(3);
                        setBlockAndMetadata(world, x + offsetX[rotateOpposite[dir]], y + height - 5 + layer,
                            z + offsetZ[rotateOpposite[dir]], Block::cocoaPlant->blockID, age << 2 | dir);
                    }
                }
        }
    }
    return true;
}

void WorldGenTrees1710::growVines(World *world, int_t x, int_t y, int_t z, int_t meta)
{
    setBlockAndMetadata(world, x, y, z, Block::vine->blockID, meta);
    for (int_t left = 4; matAt(world, x, --y, z) == Material::air && left > 0; --left)
        setBlockAndMetadata(world, x, y, z, Block::vine->blockID, meta);
}

// --- WorldGenShrub.java ----------------------------------------------------------------------

WorldGenShrub1710::WorldGenShrub1710(int_t woodMeta, int_t leavesMeta)
    : WorldGenTrees1710(false), shrubLeaves(leavesMeta), shrubWood(woodMeta)
{
}

bool WorldGenShrub1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (airOrLeaves(matAt(world, x, y, z)) && y > 0)
        --y;
    const int_t ground = idAt(world, x, y, z);
    if (ground == Block::dirt->blockID || ground == Block::grass->blockID)
    {
        setBlockAndMetadata(world, x, ++y, z, Block::wood->blockID, shrubWood);
        for (int_t yy = y; yy <= y + 2; ++yy)
        {
            const int_t dy = yy - y;
            const int_t radius = 2 - dy;
            for (int_t xx = x - radius; xx <= x + radius; ++xx)
            {
                const int_t dx = xx - x;
                for (int_t zz = z - radius; zz <= z + radius; ++zz)
                {
                    const int_t dz = zz - z;
                    if ((std::abs(dx) != radius || std::abs(dz) != radius || random.nextInt(2) != 0) &&
                        !Gen1710::isFullBlock(idAt(world, xx, yy, zz)))
                        setBlockAndMetadata(world, xx, yy, zz, Block::leaves->blockID, shrubLeaves);
                }
            }
        }
    }
    return true;
}

// --- WorldGenForest.java ---------------------------------------------------------------------

bool WorldGenForest1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    int_t height = random.nextInt(3) + 5;
    if (tallBirch)
        height += random.nextInt(7);
    bool ok = true;
    if (y < 1 || y + height + 1 > 256)
        return false;

    for (int_t yy = y; yy <= y + 1 + height; ++yy)
    {
        int_t r = 1;
        if (yy == y)
            r = 0;
        if (yy >= y + 1 + height - 2)
            r = 2;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID || below == Block::tilledField->blockID) &&
          y < 256 - height - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    for (int_t yy = y - 3 + height; yy <= y + height; ++yy)
    {
        const int_t dy = yy - (y + height);
        const int_t radius = 1 - dy / 2;
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
        {
            const int_t dx = xx - x;
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                const int_t dz = zz - z;
                if (std::abs(dx) != radius || std::abs(dz) != radius || (random.nextInt(2) != 0 && dy != 0))
                {
                    if (airOrLeaves(matAt(world, xx, yy, zz)))
                        setBlockAndMetadata(world, xx, yy, zz, Block::leaves->blockID, 2);
                }
            }
        }
    }
    for (int_t i = 0; i < height; ++i)
    {
        if (airOrLeaves(matAt(world, x, y + i, z)))
            setBlockAndMetadata(world, x, y + i, z, Block::wood->blockID, 2);
    }
    return true;
}

// --- WorldGenTaiga1.java ---------------------------------------------------------------------

bool WorldGenTaiga1_1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t height = random.nextInt(5) + 7;
    const int_t bare = height - random.nextInt(2) - 3;
    const int_t crown = height - bare;
    const int_t maxRadius = 1 + random.nextInt(crown + 1);
    bool ok = true;
    if (y < 1 || y + height + 1 > 256)
        return false;

    for (int_t yy = y; yy <= y + 1 + height && ok; ++yy)
    {
        const int_t r = yy - y < bare ? 0 : maxRadius;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID) && y < 256 - height - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    int_t radius = 0;
    for (int_t yy = y + height; yy >= y + bare; --yy)
    {
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
        {
            const int_t dx = xx - x;
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                const int_t dz = zz - z;
                if ((std::abs(dx) != radius || std::abs(dz) != radius || radius <= 0) &&
                    !Gen1710::isFullBlock(idAt(world, xx, yy, zz)))
                    setBlockAndMetadata(world, xx, yy, zz, Block::leaves->blockID, 1);
            }
        }
        if (radius >= 1 && yy == y + bare + 1)
            --radius;
        else if (radius < maxRadius)
            ++radius;
    }
    for (int_t i = 0; i < height - 1; ++i)
    {
        if (airOrLeaves(matAt(world, x, y + i, z)))
            setBlockAndMetadata(world, x, y + i, z, Block::wood->blockID, 1);
    }
    return true;
}

// --- WorldGenTaiga2.java ---------------------------------------------------------------------

bool WorldGenTaiga2_1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t height = random.nextInt(4) + 6;
    const int_t bare = 1 + random.nextInt(2);
    const int_t crown = height - bare;
    const int_t maxRadius = 2 + random.nextInt(2);
    bool ok = true;
    if (y < 1 || y + height + 1 > 256)
        return false;

    for (int_t yy = y; yy <= y + 1 + height && ok; ++yy)
    {
        const int_t r = yy - y < bare ? 0 : maxRadius;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    // Taiga2 alone keeps the old air/leaves test instead of func_150523_a.
                    if (!airOrLeaves(matAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID || below == Block::tilledField->blockID) &&
          y < 256 - height - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    int_t radius = random.nextInt(2);
    int_t limit = 1;
    int_t next = 0;
    for (int_t i = 0; i <= crown; ++i)
    {
        const int_t yy = y + height - i;
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
        {
            const int_t dx = xx - x;
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                const int_t dz = zz - z;
                if ((std::abs(dx) != radius || std::abs(dz) != radius || radius <= 0) &&
                    !Gen1710::isFullBlock(idAt(world, xx, yy, zz)))
                    setBlockAndMetadata(world, xx, yy, zz, Block::leaves->blockID, 1);
            }
        }
        if (radius >= limit)
        {
            radius = next;
            next = 1;
            if (++limit > maxRadius)
                limit = maxRadius;
        }
        else
            ++radius;
    }
    const int_t shortTop = random.nextInt(3);
    for (int_t i = 0; i < height - shortTop; ++i)
    {
        if (airOrLeaves(matAt(world, x, y + i, z)))
            setBlockAndMetadata(world, x, y + i, z, Block::wood->blockID, 1);
    }
    return true;
}

// --- WorldGenSwamp.java ----------------------------------------------------------------------

bool WorldGenSwamp1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t height = random.nextInt(4) + 5;
    while (matAt(world, x, y - 1, z) == Material::water)
        --y;
    bool ok = true;
    if (y < 1 || y + height + 1 > 256)
        return false;

    const int_t water = Block::waterStill->blockID;
    const int_t flowing = Block::waterMoving->blockID;
    for (int_t yy = y; yy <= y + 1 + height; ++yy)
    {
        int_t r = 1;
        if (yy == y)
            r = 0;
        if (yy >= y + 1 + height - 2)
            r = 3;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    const int_t id = idAt(world, xx, yy, zz);
                    if (!airOrLeaves(matAt(world, xx, yy, zz)))
                    {
                        if (id != water && id != flowing)
                            ok = false;
                        else if (yy > y)
                            ok = false;
                    }
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID) && y < 256 - height - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    for (int_t yy = y - 3 + height; yy <= y + height; ++yy)
    {
        const int_t dy = yy - (y + height);
        const int_t radius = 2 - dy / 2;
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
        {
            const int_t dx = xx - x;
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                const int_t dz = zz - z;
                if ((std::abs(dx) != radius || std::abs(dz) != radius || (random.nextInt(2) != 0 && dy != 0)) &&
                    !Gen1710::isFullBlock(idAt(world, xx, yy, zz)))
                    setBlock(world, xx, yy, zz, Block::leaves->blockID);
            }
        }
    }
    for (int_t i = 0; i < height; ++i)
    {
        const int_t id = idAt(world, x, y + i, z);
        if (airOrLeaves(matAt(world, x, y + i, z)) || id == flowing || id == water)
            setBlock(world, x, y + i, z, Block::wood->blockID);
    }
    for (int_t yy = y - 3 + height; yy <= y + height; ++yy)
    {
        const int_t dy = yy - (y + height);
        const int_t radius = 2 - dy / 2;
        for (int_t xx = x - radius; xx <= x + radius; ++xx)
            for (int_t zz = z - radius; zz <= z + radius; ++zz)
            {
                if (matAt(world, xx, yy, zz) != Material::leaves)
                    continue;
                if (random.nextInt(4) == 0 && matAt(world, xx - 1, yy, zz) == Material::air)
                    generateVines(world, xx - 1, yy, zz, 8);
                if (random.nextInt(4) == 0 && matAt(world, xx + 1, yy, zz) == Material::air)
                    generateVines(world, xx + 1, yy, zz, 2);
                if (random.nextInt(4) == 0 && matAt(world, xx, yy, zz - 1) == Material::air)
                    generateVines(world, xx, yy, zz - 1, 1);
                if (random.nextInt(4) == 0 && matAt(world, xx, yy, zz + 1) == Material::air)
                    generateVines(world, xx, yy, zz + 1, 4);
            }
    }
    return true;
}

void WorldGenSwamp1710::generateVines(World *world, int_t x, int_t y, int_t z, int_t meta)
{
    setBlockAndMetadata(world, x, y, z, Block::vine->blockID, meta);
    for (int_t left = 4; matAt(world, x, --y, z) == Material::air && left > 0; --left)
        setBlockAndMetadata(world, x, y, z, Block::vine->blockID, meta);
}

// --- small features --------------------------------------------------------------------------

bool WorldGenFlowers1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    for (int_t i = 0; i < 64; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && (!noSky(world) || yy < 255) && canStay(flowerId, world, xx, yy, zz))
            put2(world, xx, yy, zz, flowerId, flowerMeta);
    }
    return true;
}

bool WorldGenTallGrass1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (airOrLeaves(matAt(world, x, y, z)) && y > 0)
        --y;
    for (int_t i = 0; i < 128; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && canStay(grassId, world, xx, yy, zz))
            put2(world, xx, yy, zz, grassId, grassMeta);
    }
    return true;
}

bool WorldGenDeadBush1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (airOrLeaves(matAt(world, x, y, z)) && y > 0)
        --y;
    const int_t bush = Block::deadBush->blockID;
    for (int_t i = 0; i < 4; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && canStay(bush, world, xx, yy, zz))
            put2(world, xx, yy, zz, bush, 0);
    }
    return true;
}

bool WorldGenCactus1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t cactus = Block::cactus->blockID;
    for (int_t i = 0; i < 10; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (!world->isAirBlock(xx, yy, zz))
            continue;
        const int_t height = 1 + random.nextInt(random.nextInt(3) + 1);
        for (int_t h = 0; h < height; ++h)
        {
            if (canStay(cactus, world, xx, yy + h, zz))
                put2(world, xx, yy + h, zz, cactus, 0);
        }
    }
    return true;
}

bool WorldGenReed1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t reed = Block::reed->blockID;
    for (int_t i = 0; i < 20; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 4);
        const int_t zz = random.nextIntOffset(z, 4);
        if (!world->isAirBlock(xx, y, zz))
            continue;
        if (matAt(world, xx - 1, y - 1, zz) == Material::water || matAt(world, xx + 1, y - 1, zz) == Material::water ||
            matAt(world, xx, y - 1, zz - 1) == Material::water || matAt(world, xx, y - 1, zz + 1) == Material::water)
        {
            const int_t height = 2 + random.nextInt(random.nextInt(3) + 1);
            for (int_t h = 0; h < height; ++h)
            {
                if (canStay(reed, world, xx, y + h, zz))
                    put2(world, xx, y + h, zz, reed, 0);
            }
        }
    }
    return true;
}

bool WorldGenPumpkin1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t pumpkin = Block::pumpkin->blockID;
    for (int_t i = 0; i < 64; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && idAt(world, xx, yy - 1, zz) == Block::grass->blockID &&
            canPlace(pumpkin, world, xx, yy, zz))
            put2(world, xx, yy, zz, pumpkin, random.nextInt(4));
    }
    return true;
}

bool WorldGenMelon1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t melon = Block::melon->blockID;
    for (int_t i = 0; i < 64; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (canPlace(melon, world, xx, yy, zz) && idAt(world, xx, yy - 1, zz) == Block::grass->blockID)
            put2(world, xx, yy, zz, melon, 0);
    }
    return true;
}

bool WorldGenWaterlily1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t lily = Block::waterlily->blockID;
    for (int_t i = 0; i < 10; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && canPlace(lily, world, xx, yy, zz))
            put2(world, xx, yy, zz, lily, 0);
    }
    return true;
}

bool WorldGenVines1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    // Direction.facingToDirection[Facing.oppositeSide[side]] for sides 2..5.
    static const int_t facingToDirection[6] = { -1, -1, 2, 0, 1, 3 };
    static const int_t oppositeSide[6] = { 1, 0, 3, 2, 5, 4 };
    const int_t startX = x;
    const int_t startZ = z;
    Block *vine = Block::vine;
    for (; y < 128; ++y)
    {
        if (world->isAirBlock(x, y, z))
        {
            for (int_t side = 2; side <= 5; ++side)
            {
                if (vine->canPlaceBlockOnSide(world, x, y, z, side))
                {
                    put2(world, x, y, z, vine->blockID, 1 << facingToDirection[oppositeSide[side]]);
                    break;
                }
            }
        }
        else
        {
            x = random.nextIntOffset(startX, 4);
            z = random.nextIntOffset(startZ, 4);
        }
    }
    return true;
}

bool WorldGenSand1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    if (matAt(world, x, y, z) != Material::water)
        return false;
    const int_t radius = random.nextInt(sandRadius - 2) + 2;
    const int_t depth = 2;
    for (int_t xx = x - radius; xx <= x + radius; ++xx)
        for (int_t zz = z - radius; zz <= z + radius; ++zz)
        {
            const int_t dx = xx - x;
            const int_t dz = zz - z;
            if (dx * dx + dz * dz > radius * radius)
                continue;
            for (int_t yy = y - depth; yy <= y + depth; ++yy)
            {
                const int_t id = idAt(world, xx, yy, zz);
                if (id == Block::dirt->blockID || id == Block::grass->blockID)
                    put2(world, xx, yy, zz, sandId, 0);
            }
        }
    return true;
}

bool WorldGenClay1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    if (matAt(world, x, y, z) != Material::water)
        return false;
    const int_t radius = random.nextInt(numberOfBlocks - 2) + 2;
    const int_t depth = 1;
    for (int_t xx = x - radius; xx <= x + radius; ++xx)
        for (int_t zz = z - radius; zz <= z + radius; ++zz)
        {
            const int_t dx = xx - x;
            const int_t dz = zz - z;
            if (dx * dx + dz * dz > radius * radius)
                continue;
            for (int_t yy = y - depth; yy <= y + depth; ++yy)
            {
                const int_t id = idAt(world, xx, yy, zz);
                if (id == Block::dirt->blockID || id == Block::blockClay->blockID)
                    put2(world, xx, yy, zz, Block::blockClay->blockID, 0);
            }
        }
    return true;
}

bool WorldGenLiquids1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t stone = Block::stone->blockID;
    if (idAt(world, x, y + 1, z) != stone)
        return false;
    if (idAt(world, x, y - 1, z) != stone)
        return false;
    if (matAt(world, x, y, z) != Material::air && idAt(world, x, y, z) != stone)
        return false;

    int_t stoneSides = 0;
    if (idAt(world, x - 1, y, z) == stone) ++stoneSides;
    if (idAt(world, x + 1, y, z) == stone) ++stoneSides;
    if (idAt(world, x, y, z - 1) == stone) ++stoneSides;
    if (idAt(world, x, y, z + 1) == stone) ++stoneSides;
    int_t airSides = 0;
    if (world->isAirBlock(x - 1, y, z)) ++airSides;
    if (world->isAirBlock(x + 1, y, z)) ++airSides;
    if (world->isAirBlock(x, y, z - 1)) ++airSides;
    if (world->isAirBlock(x, y, z + 1)) ++airSides;

    if (stoneSides == 3 && airSides == 1)
    {
        put2(world, x, y, z, liquidId, 0);
        world->scheduledUpdatesAreImmediate = true;
        Block::blocksList[liquidId]->updateTick(world, x, y, z, random);
        world->scheduledUpdatesAreImmediate = false;
    }
    return true;
}

bool WorldGenDoublePlant1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    bool placed = false;
    const int_t plant = Block::doublePlant->blockID;
    for (int_t i = 0; i < 64; ++i)
    {
        const int_t xx = random.nextIntOffset(x, 8);
        const int_t yy = random.nextIntOffset(y, 4);
        const int_t zz = random.nextIntOffset(z, 8);
        if (world->isAirBlock(xx, yy, zz) && (!noSky(world) || yy < 254) && canPlace(plant, world, xx, yy, zz))
        {
            // BlockDoublePlant.func_149889_c: bottom with the type, top half 8 (no facing).
            put2(world, xx, yy, zz, plant, plantType);
            put2(world, xx, yy + 1, zz, plant, 8);
            placed = true;
        }
    }
    return placed;
}

bool WorldGenBlockBlob1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (y > 3)
    {
        if (!world->isAirBlock(x, y - 1, z))
        {
            const int_t id = idAt(world, x, y - 1, z);
            if (id == Block::grass->blockID || id == Block::dirt->blockID || id == Block::stone->blockID)
                break;
        }
        --y;
    }
    if (y <= 3)
        return false;

    const int_t size = blobSize;
    for (int_t pass = 0; size >= 0 && pass < 3; ++pass)
    {
        const int_t rx = size + random.nextInt(2);
        const int_t ry = size + random.nextInt(2);
        const int_t rz = size + random.nextInt(2);
        const float limit = rf(rf(static_cast<float>(rx + ry + rz) * 0.333F) + 0.5F);
        for (int_t xx = x - rx; xx <= x + rx; ++xx)
            for (int_t zz = z - rz; zz <= z + rz; ++zz)
                for (int_t yy = y - ry; yy <= y + ry; ++yy)
                {
                    const float fx = static_cast<float>(xx - x);
                    const float fz = static_cast<float>(zz - z);
                    const float fy = static_cast<float>(yy - y);
                    const float d = rf(rf(rf(fx * fx) + rf(fz * fz)) + rf(fy * fy));
                    if (!(d > rf(limit * limit)))
                        world->setBlock(xx, yy, zz, blobId, 0, 4);
                }
        x += -(size + 1) + random.nextInt(2 + size * 2);
        z += -(size + 1) + random.nextInt(2 + size * 2);
        y += 0 - random.nextInt(2);
    }
    return true;
}

bool WorldGenIcePath1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (world->isAirBlock(x, y, z) && y > 2)
        --y;
    if (idAt(world, x, y, z) != Block::blockSnow->blockID)
        return false;
    const int_t radius = random.nextInt(pathRadius - 2) + 2;
    const int_t depth = 1;
    for (int_t xx = x - radius; xx <= x + radius; ++xx)
        for (int_t zz = z - radius; zz <= z + radius; ++zz)
        {
            const int_t dx = xx - x;
            const int_t dz = zz - z;
            if (dx * dx + dz * dz > radius * radius)
                continue;
            for (int_t yy = y - depth; yy <= y + depth; ++yy)
            {
                const int_t id = idAt(world, xx, yy, zz);
                if (id == Block::dirt->blockID || id == Block::blockSnow->blockID || id == Block::ice->blockID)
                    put2(world, xx, yy, zz, Block::icePacked->blockID, 0);
            }
        }
    return true;
}

// --- WorldGenHugeTrees.java ------------------------------------------------------------------

int_t WorldGenHugeTrees1710::pickHeight(Random &random)
{
    int_t h = random.nextInt(3) + baseHeight;
    if (extraHeight > 1)
        h += random.nextInt(extraHeight);
    return h;
}

bool WorldGenHugeTrees1710::hasRoom(World *world, int_t x, int_t y, int_t z, int_t h)
{
    bool ok = true;
    if (y < 1 || y + h + 1 > 256)
        return false;
    for (int_t yy = y; yy <= y + 1 + h; ++yy)
    {
        int_t r = 2;
        if (yy == y)
            r = 1;
        if (yy >= y + 1 + h - 2)
            r = 2;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    return ok;
}

bool WorldGenHugeTrees1710::placeDirt(World *world, int_t x, int_t y, int_t z)
{
    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID) && y >= 2))
        return false;
    const int_t dirt = Block::dirt->blockID;
    put2(world, x, y - 1, z, dirt, 0);
    put2(world, x + 1, y - 1, z, dirt, 0);
    put2(world, x, y - 1, z + 1, dirt, 0);
    put2(world, x + 1, y - 1, z + 1, dirt, 0);
    return true;
}

bool WorldGenHugeTrees1710::roomAndGround(World *world, Random &random, int_t x, int_t y, int_t z, int_t h)
{
    (void)random;
    return hasRoom(world, x, y, z, h) && placeDirt(world, x, y, z);
}

void WorldGenHugeTrees1710::leafDisc2x2(World *world, int_t x, int_t y, int_t z, int_t radius)
{
    const int_t r2 = radius * radius;
    for (int_t xx = x - radius; xx <= x + radius + 1; ++xx)
    {
        const int_t dx = xx - x;
        for (int_t zz = z - radius; zz <= z + radius + 1; ++zz)
        {
            const int_t dz = zz - z;
            const int_t dx1 = dx - 1;
            const int_t dz1 = dz - 1;
            if (dx * dx + dz * dz <= r2 || dx1 * dx1 + dz1 * dz1 <= r2 || dx * dx + dz1 * dz1 <= r2 ||
                dx1 * dx1 + dz * dz <= r2)
            {
                if (airOrLeaves(matAt(world, xx, y, zz)))
                    setBlockAndMetadata(world, xx, y, zz, Block::leaves->blockID, leavesMetadata);
            }
        }
    }
}

void WorldGenHugeTrees1710::leafDisc(World *world, int_t x, int_t y, int_t z, int_t radius)
{
    const int_t r2 = radius * radius;
    for (int_t xx = x - radius; xx <= x + radius; ++xx)
    {
        const int_t dx = xx - x;
        for (int_t zz = z - radius; zz <= z + radius; ++zz)
        {
            const int_t dz = zz - z;
            if (dx * dx + dz * dz <= r2 && airOrLeaves(matAt(world, xx, y, zz)))
                setBlockAndMetadata(world, xx, y, zz, Block::leaves->blockID, leavesMetadata);
        }
    }
}

// --- WorldGenMegaJungle.java -----------------------------------------------------------------

bool WorldGenMegaJungle1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t h = pickHeight(random);
    if (!roomAndGround(world, random, x, y, z, h))
        return false;

    // func_150543_c: three 2x2 leaf discs at the top.
    for (int_t yy = y + h - 2; yy <= y + h; ++yy)
        leafDisc2x2(world, x, yy, z, 2 + 1 - (yy - (y + h)));

    const int_t wood = Block::wood->blockID;
    const int_t vine = Block::vine->blockID;
    for (int_t by = y + h - 2 - random.nextInt(4); by > y + h / 2; by -= 2 + random.nextInt(4))
    {
        const float angle = rf(rf(rf(random.nextFloat() * 3.1415927F) * 2.0F));
        int_t bx = x + JavaArithmetic::floatToInt(rf(0.5F + rf(MathHelper::cos(angle) * 4.0F)));
        int_t bz = z + JavaArithmetic::floatToInt(rf(0.5F + rf(MathHelper::sin(angle) * 4.0F)));
        for (int_t i = 0; i < 5; ++i)
        {
            bx = x + JavaArithmetic::floatToInt(rf(1.5F + rf(MathHelper::cos(angle) * static_cast<float>(i))));
            bz = z + JavaArithmetic::floatToInt(rf(1.5F + rf(MathHelper::sin(angle) * static_cast<float>(i))));
            setBlockAndMetadata(world, bx, by - 3 + i / 2, bz, wood, woodMetadata);
        }
        const int_t layers = 1 + random.nextInt(2);
        for (int_t yy = by - layers; yy <= by; ++yy)
            leafDisc(world, bx, yy, bz, 1 - (yy - by));
    }

    for (int_t i = 0; i < h; ++i)
    {
        const int_t yy = y + i;
        if (airOrLeaves(matAt(world, x, yy, z)))
        {
            setBlockAndMetadata(world, x, yy, z, wood, woodMetadata);
            if (i > 0)
            {
                if (random.nextInt(3) > 0 && world->isAirBlock(x - 1, yy, z))
                    setBlockAndMetadata(world, x - 1, yy, z, vine, 8);
                if (random.nextInt(3) > 0 && world->isAirBlock(x, yy, z - 1))
                    setBlockAndMetadata(world, x, yy, z - 1, vine, 1);
            }
        }
        if (i < h - 1)
        {
            if (airOrLeaves(matAt(world, x + 1, yy, z)))
            {
                setBlockAndMetadata(world, x + 1, yy, z, wood, woodMetadata);
                if (i > 0)
                {
                    if (random.nextInt(3) > 0 && world->isAirBlock(x + 2, yy, z))
                        setBlockAndMetadata(world, x + 2, yy, z, vine, 2);
                    if (random.nextInt(3) > 0 && world->isAirBlock(x + 1, yy, z - 1))
                        setBlockAndMetadata(world, x + 1, yy, z - 1, vine, 1);
                }
            }
            if (airOrLeaves(matAt(world, x + 1, yy, z + 1)))
            {
                setBlockAndMetadata(world, x + 1, yy, z + 1, wood, woodMetadata);
                if (i > 0)
                {
                    if (random.nextInt(3) > 0 && world->isAirBlock(x + 2, yy, z + 1))
                        setBlockAndMetadata(world, x + 2, yy, z + 1, vine, 2);
                    if (random.nextInt(3) > 0 && world->isAirBlock(x + 1, yy, z + 2))
                        setBlockAndMetadata(world, x + 1, yy, z + 2, vine, 4);
                }
            }
            if (airOrLeaves(matAt(world, x, yy, z + 1)))
            {
                setBlockAndMetadata(world, x, yy, z + 1, wood, woodMetadata);
                if (i > 0)
                {
                    if (random.nextInt(3) > 0 && world->isAirBlock(x - 1, yy, z + 1))
                        setBlockAndMetadata(world, x - 1, yy, z + 1, vine, 8);
                    if (random.nextInt(3) > 0 && world->isAirBlock(x, yy, z + 2))
                        setBlockAndMetadata(world, x, yy, z + 2, vine, 4);
                }
            }
        }
    }
    return true;
}

// --- WorldGenMegaPineTree.java ---------------------------------------------------------------

bool WorldGenMegaPineTree1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t h = pickHeight(random);
    if (!roomAndGround(world, random, x, y, z, h))
        return false;

    crown(world, x, z, y + h, 0, random);
    const int_t wood = Block::wood->blockID;
    for (int_t i = 0; i < h; ++i)
    {
        const int_t yy = y + i;
        if (airOrLeaves(matAt(world, x, yy, z)))
            setBlockAndMetadata(world, x, yy, z, wood, woodMetadata);
        if (i < h - 1)
        {
            if (airOrLeaves(matAt(world, x + 1, yy, z)))
                setBlockAndMetadata(world, x + 1, yy, z, wood, woodMetadata);
            if (airOrLeaves(matAt(world, x + 1, yy, z + 1)))
                setBlockAndMetadata(world, x + 1, yy, z + 1, wood, woodMetadata);
            if (airOrLeaves(matAt(world, x, yy, z + 1)))
                setBlockAndMetadata(world, x, yy, z + 1, wood, woodMetadata);
        }
    }
    return true;
}

void WorldGenMegaPineTree1710::crown(World *world, int_t x, int_t z, int_t topY, int_t radius, Random &random)
{
    int_t depth = random.nextInt(5);
    if (spruceTop)
        depth += baseHeight;
    else
        depth += 3;
    int_t last = 0;
    for (int_t yy = topY - depth; yy <= topY; ++yy)
    {
        const int_t down = topY - yy;
        const int_t r = radius + MathHelper::floor_float(rf(rf(static_cast<float>(down) / static_cast<float>(depth)) * 3.5F));
        leafDisc2x2(world, x, yy, z, r + (down > 0 && r == last && (yy & 1) == 0 ? 1 : 0));
        last = r;
    }
}

void WorldGenMegaPineTree1710::afterGrow(World *world, Random &random, int_t x, int_t y, int_t z)
{
    podzolPatch(world, x - 1, y, z - 1);
    podzolPatch(world, x + 2, y, z - 1);
    podzolPatch(world, x - 1, y, z + 2);
    podzolPatch(world, x + 2, y, z + 2);
    for (int_t i = 0; i < 5; ++i)
    {
        const int_t n = random.nextInt(64);
        const int_t px = n % 8;
        const int_t pz = n / 8;
        if (px == 0 || px == 7 || pz == 0 || pz == 7)
            podzolPatch(world, x - 3 + px, y, z - 3 + pz);
    }
}

void WorldGenMegaPineTree1710::podzolPatch(World *world, int_t x, int_t y, int_t z)
{
    for (int_t dx = -2; dx <= 2; ++dx)
        for (int_t dz = -2; dz <= 2; ++dz)
            if (std::abs(dx) != 2 || std::abs(dz) != 2)
                podzolColumn(world, x + dx, y, z + dz);
}

void WorldGenMegaPineTree1710::podzolColumn(World *world, int_t x, int_t y, int_t z)
{
    for (int_t yy = y + 2; yy >= y - 3; --yy)
    {
        const int_t id = idAt(world, x, yy, z);
        if (id == Block::grass->blockID || id == Block::dirt->blockID)
        {
            setBlockAndMetadata(world, x, yy, z, Block::dirt->blockID, 2);
            break;
        }
        if (matAt(world, x, yy, z) != Material::air && yy < y)
            break;
    }
}

// --- WorldGenCanopyTree.java -----------------------------------------------------------------

bool WorldGenCanopyTree1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t h3 = random.nextInt(3); // Java: left operand first
    const int_t h = h3 + random.nextInt(2) + 6;
    bool ok = true;
    if (y < 1 || y + h + 1 > 256)
        return false;
    for (int_t yy = y; yy <= y + 1 + h; ++yy)
    {
        int_t r = 1;
        if (yy == y)
            r = 0;
        if (yy >= y + 1 + h - 2)
            r = 2;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID) && y < 256 - h - 1))
        return false;

    const int_t dirt = Block::dirt->blockID;
    setBlock(world, x, y - 1, z, dirt);
    setBlock(world, x + 1, y - 1, z, dirt);
    setBlock(world, x + 1, y - 1, z + 1, dirt);
    setBlock(world, x, y - 1, z + 1, dirt);

    const int_t log2 = Block::wood2->blockID;
    const int_t dir = random.nextInt(4);
    const int_t bendAt = h - random.nextInt(4);
    int_t bend = 2 - random.nextInt(3);
    int_t tx = x;
    int_t tz = z;
    int_t topY = 0;
    for (int_t i = 0; i < h; ++i)
    {
        const int_t yy = y + i;
        if (i >= bendAt && bend > 0)
        {
            tx += kOffsetX[dir];
            tz += kOffsetZ[dir];
            --bend;
        }
        if (airOrLeaves(matAt(world, tx, yy, tz)))
        {
            setBlockAndMetadata(world, tx, yy, tz, log2, 1);
            setBlockAndMetadata(world, tx + 1, yy, tz, log2, 1);
            setBlockAndMetadata(world, tx, yy, tz + 1, log2, 1);
            setBlockAndMetadata(world, tx + 1, yy, tz + 1, log2, 1);
            topY = yy;
        }
    }

    for (int_t dx = -2; dx <= 0; ++dx)
        for (int_t dz = -2; dz <= 0; ++dz)
        {
            int_t off = -1;
            leafIfAir(world, tx + dx, topY + off, tz + dz);
            leafIfAir(world, 1 + tx - dx, topY + off, tz + dz);
            leafIfAir(world, tx + dx, topY + off, 1 + tz - dz);
            leafIfAir(world, 1 + tx - dx, topY + off, 1 + tz - dz);
            if ((dx > -2 || dz > -1) && (dx != -1 || dz != -2))
            {
                off = 1;
                leafIfAir(world, tx + dx, topY + off, tz + dz);
                leafIfAir(world, 1 + tx - dx, topY + off, tz + dz);
                leafIfAir(world, tx + dx, topY + off, 1 + tz - dz);
                leafIfAir(world, 1 + tx - dx, topY + off, 1 + tz - dz);
            }
        }

    if (random.nextBoolean())
    {
        leafIfAir(world, tx, topY + 2, tz);
        leafIfAir(world, tx + 1, topY + 2, tz);
        leafIfAir(world, tx + 1, topY + 2, tz + 1);
        leafIfAir(world, tx, topY + 2, tz + 1);
    }

    for (int_t dx = -3; dx <= 4; ++dx)
        for (int_t dz = -3; dz <= 4; ++dz)
        {
            if ((dx != -3 || dz != -3) && (dx != -3 || dz != 4) && (dx != 4 || dz != -3) && (dx != 4 || dz != 4) &&
                (std::abs(dx) < 3 || std::abs(dz) < 3))
                leafIfAir(world, tx + dx, topY, tz + dz);
        }

    for (int_t dx = -1; dx <= 2; ++dx)
        for (int_t dz = -1; dz <= 2; ++dz)
        {
            if ((dx < 0 || dx > 1 || dz < 0 || dz > 1) && random.nextInt(3) <= 0)
            {
                const int_t len = random.nextInt(3) + 2;
                // Java hangs these branches off the start column (x, z), not the bent top.
                for (int_t i = 0; i < len; ++i)
                    setBlockAndMetadata(world, x + dx, topY - i - 1, z + dz, log2, 1);
                for (int_t ax = -1; ax <= 1; ++ax)
                    for (int_t az = -1; az <= 1; ++az)
                        leafIfAir(world, tx + dx + ax, topY - 0, tz + dz + az);
                for (int_t ax = -2; ax <= 2; ++ax)
                    for (int_t az = -2; az <= 2; ++az)
                        if (std::abs(ax) != 2 || std::abs(az) != 2)
                            leafIfAir(world, tx + dx + ax, topY - 1, tz + dz + az);
            }
        }
    return true;
}

void WorldGenCanopyTree1710::leafIfAir(World *world, int_t x, int_t y, int_t z)
{
    if (matAt(world, x, y, z) == Material::air)
        setBlockAndMetadata(world, x, y, z, Block::leaves2->blockID, 1);
}

// --- WorldGenSavannaTree.java ----------------------------------------------------------------

bool WorldGenSavannaTree1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    const int_t h3 = random.nextInt(3); // Java: left operand first
    const int_t h = h3 + random.nextInt(3) + 5;
    bool ok = true;
    if (y < 1 || y + h + 1 > 256)
        return false;
    for (int_t yy = y; yy <= y + 1 + h; ++yy)
    {
        int_t r = 1;
        if (yy == y)
            r = 0;
        if (yy >= y + 1 + h - 2)
            r = 2;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!Gen1710::treeCanReplace(idAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (!((below == Block::grass->blockID || below == Block::dirt->blockID) && y < 256 - h - 1))
        return false;

    setBlock(world, x, y - 1, z, Block::dirt->blockID);
    const int_t log2 = Block::wood2->blockID;
    const int_t dir = random.nextInt(4);
    const int_t bendAt = h - random.nextInt(4) - 1;
    int_t bend = 3 - random.nextInt(3);
    int_t tx = x;
    int_t tz = z;
    int_t topY = 0;
    for (int_t i = 0; i < h; ++i)
    {
        const int_t yy = y + i;
        if (i >= bendAt && bend > 0)
        {
            tx += kOffsetX[dir];
            tz += kOffsetZ[dir];
            --bend;
        }
        if (airOrLeaves(matAt(world, tx, yy, tz)))
        {
            setBlockAndMetadata(world, tx, yy, tz, log2, 0);
            topY = yy;
        }
    }

    for (int_t dx = -1; dx <= 1; ++dx)
        for (int_t dz = -1; dz <= 1; ++dz)
            leaf(world, tx + dx, topY + 1, tz + dz);
    leaf(world, tx + 2, topY + 1, tz);
    leaf(world, tx - 2, topY + 1, tz);
    leaf(world, tx, topY + 1, tz + 2);
    leaf(world, tx, topY + 1, tz - 2);
    for (int_t dx = -3; dx <= 3; ++dx)
        for (int_t dz = -3; dz <= 3; ++dz)
            if (std::abs(dx) != 3 || std::abs(dz) != 3)
                leaf(world, tx + dx, topY, tz + dz);

    tx = x;
    tz = z;
    const int_t dir2 = random.nextInt(4);
    if (dir2 != dir)
    {
        const int_t start = bendAt - random.nextInt(2) - 1;
        int_t len = 1 + random.nextInt(3);
        topY = 0;
        for (int_t i = start; i < h && len > 0; --len)
        {
            if (i >= 1)
            {
                const int_t yy = y + i;
                tx += kOffsetX[dir2];
                tz += kOffsetZ[dir2];
                if (airOrLeaves(matAt(world, tx, yy, tz)))
                {
                    setBlockAndMetadata(world, tx, yy, tz, log2, 0);
                    topY = yy;
                }
            }
            ++i;
        }
        if (topY > 0)
        {
            for (int_t dx = -1; dx <= 1; ++dx)
                for (int_t dz = -1; dz <= 1; ++dz)
                    leaf(world, tx + dx, topY + 1, tz + dz);
            for (int_t dx = -2; dx <= 2; ++dx)
                for (int_t dz = -2; dz <= 2; ++dz)
                    if (std::abs(dx) != 2 || std::abs(dz) != 2)
                        leaf(world, tx + dx, topY, tz + dz);
        }
    }
    return true;
}

void WorldGenSavannaTree1710::leaf(World *world, int_t x, int_t y, int_t z)
{
    if (airOrLeaves(matAt(world, x, y, z)))
        setBlockAndMetadata(world, x, y, z, Block::leaves2->blockID, 0);
}

// --- WorldGenBigMushroom.java ----------------------------------------------------------------

bool WorldGenBigMushroom1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    int_t type = random.nextInt(2);
    if (mushroomType >= 0)
        type = mushroomType;
    const int_t h = random.nextInt(3) + 4;
    bool ok = true;
    if (y < 1 || y + h + 1 >= 256)
        return false;
    for (int_t yy = y; yy <= y + 1 + h; ++yy)
    {
        const int_t r = yy <= y + 3 ? 0 : 3;
        for (int_t xx = x - r; xx <= x + r && ok; ++xx)
            for (int_t zz = z - r; zz <= z + r && ok; ++zz)
            {
                if (yy >= 0 && yy < 256)
                {
                    if (!airOrLeaves(matAt(world, xx, yy, zz)))
                        ok = false;
                }
                else
                    ok = false;
            }
    }
    if (!ok)
        return false;

    const int_t below = idAt(world, x, y - 1, z);
    if (below != Block::dirt->blockID && below != Block::grass->blockID && below != Block::mycelium->blockID)
        return false;

    const int_t capId = Block::mushroomCapBrown->blockID + type;
    int_t capBottom = y + h;
    if (type == 1)
        capBottom = y + h - 3;
    for (int_t yy = capBottom; yy <= y + h; ++yy)
    {
        int_t r = 1;
        if (yy < y + h)
            ++r;
        if (type == 0)
            r = 3;
        for (int_t xx = x - r; xx <= x + r; ++xx)
            for (int_t zz = z - r; zz <= z + r; ++zz)
            {
                int_t meta = 5;
                if (xx == x - r) --meta;
                if (xx == x + r) ++meta;
                if (zz == z - r) meta -= 3;
                if (zz == z + r) meta += 3;
                if (type == 0 || yy < y + h)
                {
                    if ((xx == x - r || xx == x + r) && (zz == z - r || zz == z + r))
                        continue;
                    if (xx == x - (r - 1) && zz == z - r) meta = 1;
                    if (xx == x - r && zz == z - (r - 1)) meta = 1;
                    if (xx == x + (r - 1) && zz == z - r) meta = 3;
                    if (xx == x + r && zz == z - (r - 1)) meta = 3;
                    if (xx == x - (r - 1) && zz == z + r) meta = 7;
                    if (xx == x - r && zz == z + (r - 1)) meta = 7;
                    if (xx == x + (r - 1) && zz == z + r) meta = 9;
                    if (xx == x + r && zz == z + (r - 1)) meta = 9;
                }
                if (meta == 5 && yy < y + h)
                    meta = 0;
                if ((meta != 0 || y >= y + h - 1) && !Gen1710::isFullBlock(idAt(world, xx, yy, zz)))
                    setBlockAndMetadata(world, xx, yy, zz, capId, meta);
            }
    }
    for (int_t i = 0; i < h; ++i)
    {
        if (!Gen1710::isFullBlock(idAt(world, x, y + i, z)))
            setBlockAndMetadata(world, x, y + i, z, capId, 10);
    }
    return true;
}

// --- WorldGenIceSpike.java -------------------------------------------------------------------

bool WorldGenIceSpike1710::generate(World *world, Random &random, int_t x, int_t y, int_t z)
{
    while (world->isAirBlock(x, y, z) && y > 2)
        --y;
    const int_t snowBlock = Block::blockSnow->blockID;
    if (idAt(world, x, y, z) != snowBlock)
        return false;

    const int_t packed = Block::icePacked->blockID;
    const int_t dirt = Block::dirt->blockID;
    const int_t ice = Block::ice->blockID;
    auto meltable = [&](int_t id) {
        return blockOf(id) == nullptr || blockOf(id)->blockMaterial == Material::air ||
            id == dirt || id == snowBlock || id == ice;
    };

    y += random.nextInt(4);
    const int_t h = random.nextInt(4) + 7;
    const int_t width = h / 4 + random.nextInt(2);
    if (width > 1 && random.nextInt(60) == 0)
        y += 10 + random.nextInt(30);

    for (int_t i = 0; i < h; ++i)
    {
        const float radius = rf(rf(1.0F - rf(static_cast<float>(i) / static_cast<float>(h))) * static_cast<float>(width));
        const int_t r = MathHelper::ceiling_float_int(radius);
        for (int_t dx = -r; dx <= r; ++dx)
        {
            const float fx = rf(static_cast<float>(std::abs(dx)) - 0.25F);
            for (int_t dz = -r; dz <= r; ++dz)
            {
                const float fz = rf(static_cast<float>(std::abs(dz)) - 0.25F);
                if (((dx == 0 && dz == 0) || !(rf(rf(fx * fx) + rf(fz * fz)) > rf(radius * radius))) &&
                    ((dx != -r && dx != r && dz != -r && dz != r) || !(random.nextFloat() > 0.75F)))
                {
                    if (meltable(idAt(world, x + dx, y + i, z + dz)))
                        setBlock(world, x + dx, y + i, z + dz, packed);
                    if (i != 0 && r > 1 && meltable(idAt(world, x + dx, y - i, z + dz)))
                        setBlock(world, x + dx, y - i, z + dz, packed);
                }
            }
        }
    }

    int_t base = width - 1;
    if (base < 0)
        base = 0;
    else if (base > 1)
        base = 1;
    for (int_t dx = -base; dx <= base; ++dx)
        for (int_t dz = -base; dz <= base; ++dz)
        {
            int_t yy = y - 1;
            int_t run = 50;
            if (std::abs(dx) == 1 && std::abs(dz) == 1)
                run = random.nextInt(5);
            while (yy > 50)
            {
                const int_t id = idAt(world, x + dx, yy, z + dz);
                if (!meltable(id) && id != packed)
                    break;
                setBlock(world, x + dx, yy, z + dz, packed);
                --yy;
                if (--run <= 0)
                {
                    yy -= random.nextInt(5) + 1;
                    run = random.nextInt(5);
                }
            }
        }
    return true;
}
