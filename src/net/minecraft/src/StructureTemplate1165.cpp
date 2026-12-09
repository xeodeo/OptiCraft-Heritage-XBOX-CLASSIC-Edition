#include "StructureTemplate1165.h"

#include "Block.h"
#include "BlockFire.h"
#include "NewFeatures.h"

namespace Structures1165
{

namespace
{
bool s_cacheInit = false;
int_t s_blockIds[BK_COUNT];

int_t lookupBlockId(Block *block)
{
    return block != nullptr ? block->blockID : -1;
}

int_t lookupNewFeatureId(const char *key, Block *fallback = nullptr)
{
    if (Block *b = NewFeatures::findBlockByKey(key))
        return b->blockID;
    return lookupBlockId(fallback);
}

void initBlockCache()
{
    if (s_cacheInit)
        return;

    for (int i = 0; i < BK_COUNT; ++i)
        s_blockIds[i] = -1;

    s_blockIds[BK_VOID] = -1;
    s_blockIds[BK_AIR] = 0;
    s_blockIds[BK_NETHERRACK] = lookupBlockId(Block::netherrack);
    s_blockIds[BK_OBSIDIAN] = lookupBlockId(Block::obsidian);
    s_blockIds[BK_CRYING_OBSIDIAN] = Block::cryingObsidian != nullptr
        ? Block::cryingObsidian->blockID
        : lookupNewFeatureId("crying_obsidian", Block::obsidian);
    s_blockIds[BK_GOLD_BLOCK] = lookupBlockId(Block::blockGold);
    s_blockIds[BK_LAVA] = lookupBlockId(Block::lavaStill);
    s_blockIds[BK_MAGMA_BLOCK] = Block::magmaBlock != nullptr
        ? Block::magmaBlock->blockID
        : lookupNewFeatureId("magma_block", Block::netherrack);
    s_blockIds[BK_STONE] = lookupBlockId(Block::stone);
    s_blockIds[BK_STONE_BRICKS] = lookupBlockId(Block::stoneBrick);
    s_blockIds[BK_MOSSY_STONE_BRICKS] = lookupBlockId(Block::stoneBrick);
    s_blockIds[BK_CRACKED_STONE_BRICKS] = lookupBlockId(Block::stoneBrick);
    s_blockIds[BK_CHISELED_STONE_BRICKS] = lookupBlockId(Block::stoneBrick);
    s_blockIds[BK_STONE_BRICK_STAIRS] = lookupBlockId(Block::stairsStoneBrickSmooth);
    s_blockIds[BK_STONE_BRICK_SLAB] = lookupBlockId(Block::stairSingle);
    s_blockIds[BK_STONE_BRICK_DOUBLE_SLAB] = lookupBlockId(Block::stairDouble);
    s_blockIds[BK_STONE_SLAB] = lookupBlockId(Block::stairSingle);
    s_blockIds[BK_STONE_DOUBLE_SLAB] = lookupBlockId(Block::stairDouble);
    s_blockIds[BK_STONE_BRICK_WALL] = lookupNewFeatureId("stone_brick_wall", Block::cobblestoneWall);
    s_blockIds[BK_IRON_BARS] = lookupBlockId(Block::fenceIron);
    s_blockIds[BK_CHEST] = lookupBlockId(Block::chest);

    s_blockIds[BK_BLACKSTONE] = Block::blackstone != nullptr
        ? Block::blackstone->blockID
        : lookupNewFeatureId("blackstone", Block::cobblestone);
    s_blockIds[BK_POLISHED_BLACKSTONE] = Block::polishedBlackstone != nullptr
        ? Block::polishedBlackstone->blockID
        : lookupNewFeatureId("polished_blackstone", Block::blackstone);
    s_blockIds[BK_POLISHED_BLACKSTONE_BRICKS] = lookupNewFeatureId("polished_blackstone_bricks", Block::blackstone);
    s_blockIds[BK_CRACKED_POLISHED_BLACKSTONE_BRICKS] = lookupNewFeatureId("cracked_polished_blackstone_bricks", Block::blackstone);
    s_blockIds[BK_CHISELED_POLISHED_BLACKSTONE] = lookupNewFeatureId("chiseled_polished_blackstone", Block::blackstone);
    s_blockIds[BK_GILDED_BLACKSTONE] = Block::gildedBlackstone != nullptr
        ? Block::gildedBlackstone->blockID
        : lookupNewFeatureId("gilded_blackstone", Block::blackstone);
    s_blockIds[BK_BLACKSTONE_STAIRS] = lookupNewFeatureId("blackstone_stairs", Block::stairsStoneBrickSmooth);
    s_blockIds[BK_POLISHED_BLACKSTONE_BRICK_STAIRS] = lookupNewFeatureId("polished_blackstone_brick_stairs", Block::stairsStoneBrickSmooth);
    s_blockIds[BK_BLACKSTONE_SLAB] = lookupNewFeatureId("blackstone_slab", Block::stairSingle);
    s_blockIds[BK_BLACKSTONE_DOUBLE_SLAB] = lookupNewFeatureId("blackstone_slab_double", Block::stairDouble);
    s_blockIds[BK_BLACKSTONE_WALL] = lookupNewFeatureId("blackstone_wall", Block::cobblestoneWall);

    s_blockIds[BK_BASALT] = Block::basalt != nullptr
        ? Block::basalt->blockID
        : lookupNewFeatureId("basalt", Block::stone);
    s_blockIds[BK_POLISHED_BASALT] = lookupNewFeatureId("polished_basalt", Block::basalt);
    s_blockIds[BK_QUARTZ_BLOCK] = Block::blockNetherQuartz != nullptr
        ? Block::blockNetherQuartz->blockID
        : lookupNewFeatureId("quartz_block", Block::stone);
    s_blockIds[BK_SMOOTH_QUARTZ] = lookupNewFeatureId("smooth_quartz", Block::blockNetherQuartz);
    s_blockIds[BK_SMOOTH_QUARTZ_SLAB] = lookupNewFeatureId("smooth_quartz_slab", Block::stairSingle);
    s_blockIds[BK_SMOOTH_QUARTZ_DOUBLE_SLAB] = lookupNewFeatureId("smooth_quartz_slab_double", Block::stairDouble);

    s_blockIds[BK_GLOWSTONE] = lookupBlockId(Block::glowStone);
    s_blockIds[BK_SOUL_SAND] = lookupBlockId(Block::slowSand);
    s_blockIds[BK_NETHER_WART] = lookupBlockId(Block::netherStalk);
    s_blockIds[BK_FIRE] = lookupBlockId(Block::fire);
    s_blockIds[BK_LANTERN] = lookupNewFeatureId("lantern", Block::torchWood);
    s_blockIds[BK_CHAIN] = lookupNewFeatureId("chain", Block::fenceIron);
    s_blockIds[BK_SPAWNER_MAGMA] = lookupBlockId(Block::mobSpawner);

    s_blockIds[BK_MOSSY_STONE_BRICK_STAIRS] = lookupNewFeatureId("mossy_stone_brick_stairs", Block::stairsStoneBrickSmooth);
    s_blockIds[BK_COBBLESTONE] = lookupBlockId(Block::cobblestone);
    s_blockIds[BK_MOSSY_COBBLESTONE] = lookupBlockId(Block::cobblestoneMossy);
    s_blockIds[BK_POLISHED_BLACKSTONE_STAIRS] = lookupNewFeatureId("polished_blackstone_stairs", Block::stairsStoneBrickSmooth);
    s_blockIds[BK_POLISHED_BLACKSTONE_SLAB] = lookupNewFeatureId("polished_blackstone_slab", Block::stairSingle);
    s_blockIds[BK_POLISHED_BLACKSTONE_DOUBLE_SLAB] = lookupNewFeatureId("polished_blackstone_slab_double", Block::stairDouble);
    s_blockIds[BK_POLISHED_BLACKSTONE_BRICK_SLAB] = lookupNewFeatureId("polished_blackstone_brick_slab", Block::stairSingle);
    s_blockIds[BK_POLISHED_BLACKSTONE_BRICK_DOUBLE_SLAB] = lookupNewFeatureId("polished_blackstone_brick_slab_double", Block::stairDouble);
    s_blockIds[BK_ANCIENT_DEBRIS] = Block::ancientDebris != nullptr
        ? Block::ancientDebris->blockID
        : lookupNewFeatureId("ancient_debris", Block::netherrack);
    s_blockIds[BK_NETHER_GOLD_ORE] = Block::netherGoldOre != nullptr
        ? Block::netherGoldOre->blockID
        : lookupNewFeatureId("nether_gold_ore", Block::netherrack);
    s_blockIds[BK_SOUL_SOIL] = Block::soulSoil != nullptr
        ? Block::soulSoil->blockID
        : lookupNewFeatureId("soul_soil", Block::slowSand);
    s_blockIds[BK_GRAVEL] = lookupBlockId(Block::gravel);

    s_cacheInit = true;
}
} // namespace

void resetBlockCache1165()
{
    s_cacheInit = false;
}

bool resolveBlock1165(BlockKind1165 kind, std::uint8_t inMeta, int_t &outBlockId, int_t &outMeta)
{
    if (kind == BK_VOID || kind >= BK_COUNT)
        return false;

    initBlockCache();

    // Flowing lava levels (1..8) use lavaMoving so falling lava columns in
    // treasure bastions and ruined portals render/flow properly; source (0) uses lavaStill.
    if (kind == BK_LAVA)
    {
        if (inMeta == 0)
        {
            outBlockId = Block::lavaStill != nullptr ? Block::lavaStill->blockID : 0;
            outMeta = 0;
        }
        else
        {
            outBlockId = Block::lavaMoving != nullptr ? Block::lavaMoving->blockID : 0;
            outMeta = static_cast<int_t>(inMeta);
        }
        return outBlockId >= 0;
    }

    const int_t id = s_blockIds[kind];
    if (id < 0)
        return false;

    outBlockId = id;
    outMeta = static_cast<int_t>(inMeta);

    // Ensure vanilla BlockStoneBrick variants always carry their 1.5.2 damage value
    // even when produced by a processor (which may pass meta=0).
    if (kind == BK_MOSSY_STONE_BRICKS)
        outMeta = 1;
    else if (kind == BK_CRACKED_STONE_BRICKS)
        outMeta = 2;
    else if (kind == BK_CHISELED_STONE_BRICKS)
        outMeta = 3;

    return true;
}

void transformLocalPos(
    int_t lx, int_t ly, int_t lz,
    Mirror1165 mirror, Rot1165 rot,
    int_t pivotX, int_t pivotZ,
    int_t originX, int_t originY, int_t originZ,
    int_t &outX, int_t &outY, int_t &outZ)
{
    // Mojang 1.16.5 StructureTemplate.transform(BlockPos, Mirror, Rotation, BlockPos):
    // Mirror is applied first around 0, then Rotation around (pivotX, pivotZ).
    int_t x = lx;
    int_t z = lz;
    if (mirror == MIRROR_LEFT_RIGHT)
        z = -z;
    else if (mirror == MIRROR_FRONT_BACK)
        x = -x;

    int_t rx = x;
    int_t rz = z;
    switch (rot)
    {
    case ROT_CW_90:
        rx = pivotX + pivotZ - z;
        rz = pivotZ - pivotX + x;
        break;
    case ROT_CW_180:
        rx = pivotX + pivotX - x;
        rz = pivotZ + pivotZ - z;
        break;
    case ROT_CCW_90:
        rx = pivotX - pivotZ + z;
        rz = pivotX + pivotZ - x;
        break;
    case ROT_NONE:
    default:
        break;
    }

    outX = originX + rx;
    outY = originY + ly;
    outZ = originZ + rz;
}

StructureBoundingBox computeTemplateBounds(
    const TemplateDesc1165 &desc,
    Mirror1165 mirror, Rot1165 rot,
    int_t pivotX, int_t pivotZ,
    int_t originX, int_t originY, int_t originZ)
{
    const int_t maxLX = desc.sx > 0 ? static_cast<int_t>(desc.sx) - 1 : 0;
    const int_t maxLY = desc.sy > 0 ? static_cast<int_t>(desc.sy) - 1 : 0;
    const int_t maxLZ = desc.sz > 0 ? static_cast<int_t>(desc.sz) - 1 : 0;

    int_t x0, y0, z0;
    int_t x1, y1, z1;
    transformLocalPos(0, 0, 0, mirror, rot, pivotX, pivotZ, originX, originY, originZ, x0, y0, z0);
    transformLocalPos(maxLX, maxLY, maxLZ, mirror, rot, pivotX, pivotZ, originX, originY, originZ, x1, y1, z1);

    const int_t minX = x0 < x1 ? x0 : x1;
    const int_t maxX = x0 > x1 ? x0 : x1;
    const int_t minY = y0 < y1 ? y0 : y1;
    const int_t maxY = y0 > y1 ? y0 : y1;
    const int_t minZ = z0 < z1 ? z0 : z1;
    const int_t maxZ = z0 > z1 ? z0 : z1;
    return StructureBoundingBox(minX, minY, minZ, maxX, maxY, maxZ);
}

std::uint8_t oppositeDir(std::uint8_t dir)
{
    static const std::uint8_t kOpp[6] = {
        DIR_UP, DIR_DOWN, DIR_SOUTH, DIR_NORTH, DIR_EAST, DIR_WEST
    };
    return dir < 6 ? kOpp[dir] : dir;
}

std::uint8_t mirrorDir(std::uint8_t dir, Mirror1165 mirror)
{
    if (mirror == MIRROR_LEFT_RIGHT)
    {
        if (dir == DIR_NORTH) return DIR_SOUTH;
        if (dir == DIR_SOUTH) return DIR_NORTH;
    }
    else if (mirror == MIRROR_FRONT_BACK)
    {
        if (dir == DIR_WEST) return DIR_EAST;
        if (dir == DIR_EAST) return DIR_WEST;
    }
    return dir;
}

std::uint8_t rotateDir(std::uint8_t dir, Rot1165 rot)
{
    if (dir < 2 || dir >= 6)
        return dir;
    // Clockwise cycle: NORTH(2) -> EAST(5) -> SOUTH(3) -> WEST(4)
    static const std::uint8_t kCW[6] = { 0, 1, DIR_EAST, DIR_WEST, DIR_NORTH, DIR_SOUTH };
    std::uint8_t d = dir;
    const int steps = static_cast<int>(rot) & 3;
    for (int i = 0; i < steps; ++i)
        d = kCW[d];
    return d;
}

void dirStep(std::uint8_t dir, int_t &dx, int_t &dy, int_t &dz)
{
    static const int_t kDX[6] = {  0, 0,  0, 0, -1, 1 };
    static const int_t kDY[6] = { -1, 1,  0, 0,  0, 0 };
    static const int_t kDZ[6] = {  0, 0, -1, 1,  0, 0 };
    if (dir < 6)
    {
        dx = kDX[dir];
        dy = kDY[dir];
        dz = kDZ[dir];
    }
    else
    {
        dx = dy = dz = 0;
    }
}

std::uint8_t transformMeta(RotKind1165 rotKind, std::uint8_t meta, Mirror1165 mirror, Rot1165 rot)
{
    if (rotKind == ROT1165_NONE || (mirror == MIRROR_NONE && rot == ROT_NONE))
        return meta;

    if (rotKind == ROT1165_STAIR)
    {
        // 1.5.2 BlockStairs: bits 0..1 = 0:E, 1:W, 2:S, 3:N; bit 2 = top half.
        static const std::uint8_t kStairToDir[4] = { DIR_EAST, DIR_WEST, DIR_SOUTH, DIR_NORTH };
        static const std::uint8_t kDirToStair[6] = { 0, 0, 3, 2, 1, 0 };
        std::uint8_t d = kStairToDir[meta & 3u];
        d = mirrorDir(d, mirror);
        d = rotateDir(d, rot);
        return static_cast<std::uint8_t>((meta & 4u) | kDirToStair[d]);
    }

    if (rotKind == ROT1165_CHEST)
    {
        // 1.5.2 BlockChest: 2=N, 3=S, 4=W, 5=E (identical to Dir1165).
        std::uint8_t d = meta;
        d = mirrorDir(d, mirror);
        d = rotateDir(d, rot);
        return d;
    }

    if (rotKind == ROT1165_CHAIN_AXIS)
    {
        // NewFeatureChain: 0=Y, 1=X, 2=Z.
        if ((rot == ROT_CW_90 || rot == ROT_CCW_90) && (meta == 1 || meta == 2))
            return meta == 1 ? 2u : 1u;
        return meta;
    }

    return meta;
}

} // namespace Structures1165
