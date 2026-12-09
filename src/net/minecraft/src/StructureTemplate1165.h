#pragma once

#include <cstdint>

#include "StructureBoundingBox.h"
#include "java/Type.h"

// Shared runtime types and helpers for Mojang 1.16.5 NBT structure templates
// (Ruined Portals and Bastion Remnants, NewFeatures worlds only).
// Templates are pre-baked by tools/make_structures_1165.py into static RLE
// byte arrays in .rdata so chunk placement streams voxels with zero heap
// allocations on 64 MB Xbox / 32 MB PS2.
namespace Structures1165
{

// 6-way direction matching 1.5.2 Facing and 1.16.5 Direction.
enum Dir1165 : std::uint8_t
{
    DIR_DOWN = 0,
    DIR_UP = 1,
    DIR_NORTH = 2, // -Z
    DIR_SOUTH = 3, // +Z
    DIR_WEST = 4,  // -X
    DIR_EAST = 5   // +X
};

// Matches Mojang 1.16.5 Mirror.
enum Mirror1165 : std::uint8_t
{
    MIRROR_NONE = 0,
    MIRROR_LEFT_RIGHT = 1, // mirrors Z (north <-> south)
    MIRROR_FRONT_BACK = 2  // mirrors X (west <-> east)
};

// Matches Mojang 1.16.5 Rotation (clockwise around Y from above).
enum Rot1165 : std::uint8_t
{
    ROT_NONE = 0,
    ROT_CW_90 = 1,
    ROT_CW_180 = 2,
    ROT_CCW_90 = 3
};

enum RotKind1165 : std::uint8_t
{
    ROT1165_NONE = 0,
    ROT1165_STAIR = 1,
    ROT1165_CHEST = 2,
    ROT1165_CHAIN_AXIS = 3
};

enum LootTableId1165 : std::uint8_t
{
    LOOT1165_RUINED_PORTAL = 0,
    LOOT1165_BASTION_BRIDGE = 1,
    LOOT1165_BASTION_HOGLIN_STABLE = 2,
    LOOT1165_BASTION_OTHER = 3,
    LOOT1165_BASTION_TREASURE = 4,
    LOOT1165_COUNT = 5
};

// Matches Mojang 1.16.5 ProcessorLists bastion entries.
enum BastionProcessor1165 : std::uint8_t
{
    BPROC_NONE = 0,
    BPROC_GENERIC_DEGRADATION = 1,
    BPROC_ENTRANCE_REPLACEMENT = 2,
    BPROC_BRIDGE = 3,
    BPROC_RAMPART_DEGRADATION = 4,
    BPROC_STABLE_DEGRADATION = 5,
    BPROC_SIDE_WALL_DEGRADATION = 6,
    BPROC_HOUSING = 7,
    BPROC_TREASURE_ROOMS = 8,
    BPROC_HIGH_WALL = 9,
    BPROC_BOTTOM_RAMPART = 10,
    BPROC_HIGH_RAMPART = 11,
    BPROC_ROOF = 12
};

enum EntityKind1165 : std::uint8_t
{
    ENT1165_PIGLIN_CROSSBOW = 0,
    ENT1165_PIGLIN_SWORD = 1,
    ENT1165_PIGLIN_BRUTE = 2,
    ENT1165_HOGLIN = 3
};

// Logical block kinds referenced by 1.16.5 templates and structure processors.
// Resolved lazily at runtime to 1.5.2 Block::* / NewFeatures::findBlockByKey IDs
// so generated headers stay independent of runtime block ID assignment.
enum BlockKind1165 : std::uint8_t
{
    BK_VOID = 0,
    BK_AIR,
    BK_NETHERRACK,
    BK_OBSIDIAN,
    BK_CRYING_OBSIDIAN,
    BK_GOLD_BLOCK,
    BK_LAVA,
    BK_MAGMA_BLOCK,
    BK_STONE,
    BK_STONE_BRICKS,
    BK_MOSSY_STONE_BRICKS,
    BK_CRACKED_STONE_BRICKS,
    BK_CHISELED_STONE_BRICKS,
    BK_STONE_BRICK_STAIRS,
    BK_STONE_BRICK_SLAB,
    BK_STONE_BRICK_DOUBLE_SLAB,
    BK_STONE_SLAB,
    BK_STONE_DOUBLE_SLAB,
    BK_STONE_BRICK_WALL,
    BK_IRON_BARS,
    BK_CHEST,
    BK_BLACKSTONE,
    BK_POLISHED_BLACKSTONE,
    BK_POLISHED_BLACKSTONE_BRICKS,
    BK_CRACKED_POLISHED_BLACKSTONE_BRICKS,
    BK_CHISELED_POLISHED_BLACKSTONE,
    BK_GILDED_BLACKSTONE,
    BK_BLACKSTONE_STAIRS,
    BK_POLISHED_BLACKSTONE_BRICK_STAIRS,
    BK_BLACKSTONE_SLAB,
    BK_BLACKSTONE_DOUBLE_SLAB,
    BK_BLACKSTONE_WALL,
    BK_BASALT,
    BK_POLISHED_BASALT,
    BK_QUARTZ_BLOCK,
    BK_SMOOTH_QUARTZ,
    BK_SMOOTH_QUARTZ_SLAB,
    BK_SMOOTH_QUARTZ_DOUBLE_SLAB,
    BK_GLOWSTONE,
    BK_SOUL_SAND,
    BK_NETHER_WART,
    BK_FIRE,
    BK_LANTERN,
    BK_CHAIN,
    BK_SPAWNER_MAGMA,
    // Extra kinds emitted only by BlockAgeProcessor, BlackstoneReplaceProcessor
    // and Bastion ProcessorLists at placement time:
    BK_MOSSY_STONE_BRICK_STAIRS,
    BK_COBBLESTONE,
    BK_MOSSY_COBBLESTONE,
    BK_POLISHED_BLACKSTONE_STAIRS,
    BK_POLISHED_BLACKSTONE_SLAB,
    BK_POLISHED_BLACKSTONE_DOUBLE_SLAB,
    BK_POLISHED_BLACKSTONE_BRICK_SLAB,
    BK_POLISHED_BLACKSTONE_BRICK_DOUBLE_SLAB,
    BK_ANCIENT_DEBRIS,
    BK_NETHER_GOLD_ORE,
    BK_SOUL_SOIL,
    BK_GRAVEL,
    BK_COUNT
};

struct TemplateState1165
{
    BlockKind1165 kind;
    std::uint8_t meta;
    RotKind1165 rotKind;
};

struct TemplateChest1165
{
    std::uint8_t x;
    std::uint8_t y;
    std::uint8_t z;
    LootTableId1165 lootTable;
};

struct TemplateJigsaw1165
{
    std::uint8_t x;
    std::uint8_t y;
    std::uint8_t z;
    std::uint8_t frontDir; // Dir1165
    std::uint8_t topDir;   // Dir1165
    std::uint8_t rollable; // 0 = aligned, 1 = rollable
    std::uint8_t poolId;   // 0..59 or 255 = minecraft:empty
    std::uint8_t nameId;   // interned name index
    std::uint8_t targetId; // interned target index
};

struct TemplateEntity1165
{
    std::uint8_t x;
    std::uint8_t y;
    std::uint8_t z;
    EntityKind1165 kind;
};

struct TemplateDesc1165
{
    std::uint8_t sx;
    std::uint8_t sy;
    std::uint8_t sz;
    std::uint32_t rleOffset;
    std::uint16_t rleLen;
    std::uint16_t chestStart;
    std::uint8_t chestCount;
    std::uint16_t jigsawStart;
    std::uint8_t jigsawCount;
    std::uint16_t entityStart;
    std::uint8_t entityCount;
};

struct BastionPoolEntry1165
{
    std::uint8_t templateId;
    BastionProcessor1165 processor;
    std::uint8_t weight;
};

struct BastionPool1165
{
    std::uint16_t entryStart;
    std::uint8_t entryCount;
};

// Resolves a logical BlockKind1165 + metadata to a 1.5.2/NewFeatures (blockId, meta).
// Returns false for BK_VOID or if a required NewFeatures block is unavailable.
bool resolveBlock1165(BlockKind1165 kind, std::uint8_t inMeta, int_t &outBlockId, int_t &outMeta);

// Resets cached block IDs (call if Block::cleanup/re-init ever runs).
void resetBlockCache1165();

// Exact Mojang 1.16.5 StructureTemplate.transform(pos, mirror, rotation, pivot) + origin.
void transformLocalPos(
    int_t lx, int_t ly, int_t lz,
    Mirror1165 mirror, Rot1165 rot,
    int_t pivotX, int_t pivotZ,
    int_t originX, int_t originY, int_t originZ,
    int_t &outX, int_t &outY, int_t &outZ);

// Exact Mojang 1.16.5 StructureTemplate.getBoundingBox for (origin, mirror, rot, pivot).
StructureBoundingBox computeTemplateBounds(
    const TemplateDesc1165 &desc,
    Mirror1165 mirror, Rot1165 rot,
    int_t pivotX, int_t pivotZ,
    int_t originX, int_t originY, int_t originZ);

// Direction helpers matching 1.16.5 Direction / Mirror / Rotation.
std::uint8_t oppositeDir(std::uint8_t dir);
std::uint8_t mirrorDir(std::uint8_t dir, Mirror1165 mirror);
std::uint8_t rotateDir(std::uint8_t dir, Rot1165 rot);
void dirStep(std::uint8_t dir, int_t &dx, int_t &dy, int_t &dz);

// Rotates & mirrors metadata for stairs, chests, and chain axes.
std::uint8_t transformMeta(RotKind1165 rotKind, std::uint8_t meta, Mirror1165 mirror, Rot1165 rot);

// Streams every non-void voxel of an RLE-encoded template in-place with zero
// heap allocation. Callback signature: void(int_t lx, int_t ly, int_t lz, std::uint8_t palIdx).
template <typename Fn>
inline void forEachTemplateVoxel(const TemplateDesc1165 &desc, const std::uint8_t *rleBlob, Fn &&fn)
{
    const int_t sx = desc.sx;
    const int_t sy = desc.sy;
    const int_t sz = desc.sz;
    const int_t plane = sx * sz;
    const int_t total = plane * sy;
    const std::uint8_t *ptr = rleBlob + desc.rleOffset;
    const std::uint8_t *end = ptr + desc.rleLen;

    int_t idx = 0;
    while (ptr < end && idx < total)
    {
        const std::uint8_t b = *ptr++;
        std::uint8_t palIdx = b & 0x7Fu;
        int_t run = 1;
        if ((b & 0x80u) != 0 && ptr < end)
        {
            run = static_cast<int_t>(*ptr++) + 2;
        }
        if (palIdx == 0)
        {
            // Palette index 0 is always BK_VOID in both generated datasets.
            idx += run;
            continue;
        }
        int_t rem = run;
        if (idx + rem > total)
            rem = total - idx;
        while (rem-- > 0)
        {
            const int_t ly = idx / plane;
            const int_t xz = idx - ly * plane;
            const int_t lz = xz / sx;
            const int_t lx = xz - lz * sx;
            fn(lx, ly, lz, palIdx);
            ++idx;
        }
    }
}

} // namespace Structures1165
