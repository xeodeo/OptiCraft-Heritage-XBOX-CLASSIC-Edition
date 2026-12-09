#include "LootTable1165.h"

#include <cstdint>

#include "Block.h"
#include "Enchantment.h"
#include "EnchantmentData.h"
#include "IInventory.h"
#include "Item.h"
#include "ItemEnchantedBook.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NewFeature1165Items.h"
#include "NewFeatures.h"
#include "java/Random.h"

namespace LootTable1165
{

namespace
{

enum LootItemKind : std::uint8_t
{
    LI_OBSIDIAN,
    LI_FLINT,
    LI_IRON_NUGGET,
    LI_FLINT_AND_STEEL,
    LI_FIRE_CHARGE,
    LI_GOLDEN_APPLE,
    LI_ENCHANTED_GOLDEN_APPLE,
    LI_GOLD_NUGGET,
    LI_GOLDEN_SWORD,
    LI_GOLDEN_AXE,
    LI_GOLDEN_HOE,
    LI_GOLDEN_SHOVEL,
    LI_GOLDEN_PICKAXE,
    LI_GOLDEN_BOOTS,
    LI_GOLDEN_CHESTPLATE,
    LI_GOLDEN_HELMET,
    LI_GOLDEN_LEGGINGS,
    LI_GLISTERING_MELON,
    LI_GOLD_PRESSURE_PLATE,
    LI_GOLDEN_CARROT,
    LI_CLOCK,
    LI_GOLD_INGOT,
    LI_GOLD_BLOCK,
    LI_LODESTONE,
    LI_CROSSBOW,
    LI_SPECTRAL_ARROW,
    LI_GILDED_BLACKSTONE,
    LI_CRYING_OBSIDIAN,
    LI_IRON_INGOT,
    LI_STRING,
    LI_LEATHER,
    LI_ARROW,
    LI_DIAMOND_SHOVEL,
    LI_DIAMOND_PICKAXE,
    LI_DIAMOND_SWORD,
    LI_DIAMOND_CHESTPLATE,
    LI_DIAMOND_HELMET,
    LI_DIAMOND_LEGGINGS,
    LI_DIAMOND_BOOTS,
    LI_DIAMOND,
    LI_NETHERITE_SCRAP,
    LI_NETHERITE_INGOT,
    LI_ANCIENT_DEBRIS,
    LI_SADDLE,
    LI_GLOWSTONE,
    LI_SOUL_SAND,
    LI_CRIMSON_NYLIUM,
    LI_PORKCHOP,
    LI_COOKED_PORKCHOP,
    LI_CRIMSON_FUNGUS,
    LI_CRIMSON_ROOTS,
    LI_MUSIC_DISC_PIGSTEP,
    LI_BOOK,
    LI_IRON_SWORD,
    LI_IRON_BLOCK,
    LI_CHAIN,
    LI_MAGMA_CREAM,
    LI_BONE_BLOCK,
    LI_QUARTZ
};

enum LootEnchMode : std::uint8_t
{
    LENCH_NONE = 0,
    LENCH_RANDOM_ANY = 1,
    LENCH_SOUL_SPEED = 2
};

struct LootEntry1165
{
    LootItemKind item;
    std::uint8_t weight;
    std::uint8_t minCount;
    std::uint8_t maxCount;
    float minDurability; // 0 = no set_damage; else 1.16.5 remaining durability fraction [0..1]
    float maxDurability;
    LootEnchMode enchMode;
};

struct LootPool1165
{
    std::uint8_t minRolls;
    std::uint8_t maxRolls;
    const LootEntry1165 *entries;
    std::uint8_t entryCount;
};

// --- ruined_portal.json ---
// Note: minecraft:golden_horse_armor (w=5) and minecraft:bell (w=1) do not exist
// in 1.5.2 / NewFeatures and are omitted (documented in buzon-xbox/177-INFORME.md).
static const LootEntry1165 kRuinedPortalPool0[] = {
    { LI_OBSIDIAN,              40, 1,  2, 0.0f, 0.0f, LENCH_NONE },
    { LI_FLINT,                 40, 1,  4, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_NUGGET,           40, 9, 18, 0.0f, 0.0f, LENCH_NONE },
    { LI_FLINT_AND_STEEL,       40, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_FIRE_CHARGE,           40, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_APPLE,          15, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_NUGGET,           15, 4, 24, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_SWORD,          15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_AXE,            15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_HOE,            15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_SHOVEL,         15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_PICKAXE,        15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_BOOTS,          15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_CHESTPLATE,     15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_HELMET,         15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_LEGGINGS,       15, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GLISTERING_MELON,       5, 4, 12, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_PRESSURE_PLATE,    5, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_CARROT,          5, 4, 12, 0.0f, 0.0f, LENCH_NONE },
    { LI_CLOCK,                  5, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_INGOT,             5, 2,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_ENCHANTED_GOLDEN_APPLE, 1, 1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_BLOCK,             1, 1,  2, 0.0f, 0.0f, LENCH_NONE },
};

static const LootPool1165 kRuinedPortalPools[] = {
    { 4, 8, kRuinedPortalPool0, static_cast<std::uint8_t>(sizeof(kRuinedPortalPool0) / sizeof(kRuinedPortalPool0[0])) },
};

// --- bastion_bridge.json ---
static const LootEntry1165 kBastionBridgePool0[] = {
    { LI_LODESTONE, 1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
};

static const LootEntry1165 kBastionBridgePool1[] = {
    { LI_CROSSBOW,          1,  1,  1, 0.1f, 0.5f, LENCH_RANDOM_ANY },
    { LI_SPECTRAL_ARROW,    1, 10, 28, 0.0f, 0.0f, LENCH_NONE },
    { LI_GILDED_BLACKSTONE, 1,  8, 12, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRYING_OBSIDIAN,   1,  3,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_BLOCK,        1,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_INGOT,        1,  4,  9, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_INGOT,        1,  4,  9, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_SWORD,      1,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_CHESTPLATE, 1,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_HELMET,     1,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_LEGGINGS,   1,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_BOOTS,      1,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLDEN_AXE,        1,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
};

static const LootEntry1165 kBastionBridgePool2[] = {
    { LI_STRING,      1, 1,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_LEATHER,     1, 1,  3, 0.0f, 0.0f, LENCH_NONE },
    { LI_ARROW,       1, 5, 17, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_NUGGET, 1, 2,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_NUGGET, 1, 2,  6, 0.0f, 0.0f, LENCH_NONE },
};

static const LootPool1165 kBastionBridgePools[] = {
    { 1, 1, kBastionBridgePool0, static_cast<std::uint8_t>(sizeof(kBastionBridgePool0) / sizeof(kBastionBridgePool0[0])) },
    { 1, 2, kBastionBridgePool1, static_cast<std::uint8_t>(sizeof(kBastionBridgePool1) / sizeof(kBastionBridgePool1[0])) },
    { 2, 4, kBastionBridgePool2, static_cast<std::uint8_t>(sizeof(kBastionBridgePool2) / sizeof(kBastionBridgePool2[0])) },
};

// --- bastion_hoglin_stable.json ---
static const LootEntry1165 kBastionStablePool0[] = {
    { LI_DIAMOND_SHOVEL,  15, 1,  1, 0.15f, 0.80f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_PICKAXE, 12, 1,  1, 0.15f, 0.95f, LENCH_RANDOM_ANY },
    { LI_NETHERITE_SCRAP,  8, 1,  1, 0.00f, 0.00f, LENCH_NONE },
    { LI_ANCIENT_DEBRIS,  12, 1,  1, 0.00f, 0.00f, LENCH_NONE },
    { LI_ANCIENT_DEBRIS,   5, 2,  2, 0.00f, 0.00f, LENCH_NONE },
    { LI_SADDLE,          12, 1,  1, 0.00f, 0.00f, LENCH_NONE },
    { LI_GOLD_BLOCK,      16, 2,  4, 0.00f, 0.00f, LENCH_NONE },
    { LI_GOLDEN_CARROT,   10, 8, 17, 0.00f, 0.00f, LENCH_NONE },
    { LI_GOLDEN_APPLE,    10, 1,  1, 0.00f, 0.00f, LENCH_NONE },
};

static const LootEntry1165 kBastionStablePool1[] = {
    { LI_GOLDEN_AXE,        1, 1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_CRYING_OBSIDIAN,   1, 1,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_GLOWSTONE,         1, 3,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_GILDED_BLACKSTONE, 1, 2,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_SOUL_SAND,         1, 2,  7, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRIMSON_NYLIUM,    1, 2,  7, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_NUGGET,       1, 2,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_LEATHER,           1, 1,  3, 0.0f, 0.0f, LENCH_NONE },
    { LI_ARROW,             1, 5, 17, 0.0f, 0.0f, LENCH_NONE },
    { LI_STRING,            1, 3,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_PORKCHOP,          1, 2,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_COOKED_PORKCHOP,   1, 2,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRIMSON_FUNGUS,    1, 2,  7, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRIMSON_ROOTS,     1, 2,  7, 0.0f, 0.0f, LENCH_NONE },
};

static const LootPool1165 kBastionStablePools[] = {
    { 1, 1, kBastionStablePool0, static_cast<std::uint8_t>(sizeof(kBastionStablePool0) / sizeof(kBastionStablePool0[0])) },
    { 3, 4, kBastionStablePool1, static_cast<std::uint8_t>(sizeof(kBastionStablePool1) / sizeof(kBastionStablePool1[0])) },
};

// --- bastion_other.json ---
// Note: minecraft:piglin_banner_pattern (w=9) does not exist in 1.5.2 / NewFeatures
// and is omitted (documented in buzon-xbox/177-INFORME.md).
static const LootEntry1165 kBastionOtherPool0[] = {
    { LI_DIAMOND_PICKAXE,     6,  1,  1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_SHOVEL,      6,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_CROSSBOW,            6,  1,  1, 0.1f, 0.9f, LENCH_RANDOM_ANY },
    { LI_ANCIENT_DEBRIS,     12,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_NETHERITE_SCRAP,     4,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_SPECTRAL_ARROW,     10, 10, 22, 0.0f, 0.0f, LENCH_NONE },
    { LI_MUSIC_DISC_PIGSTEP,  5,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_CARROT,      12,  6, 17, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_APPLE,        9,  1,  1, 0.0f, 0.0f, LENCH_NONE },
    { LI_BOOK,               10,  1,  1, 0.0f, 0.0f, LENCH_SOUL_SPEED },
};

static const LootEntry1165 kBastionOtherPool1[] = {
    { LI_IRON_SWORD,        2, 1, 1, 0.1f, 0.9f, LENCH_RANDOM_ANY },
    { LI_IRON_BLOCK,        2, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_BOOTS,      1, 1, 1, 0.0f, 0.0f, LENCH_SOUL_SPEED },
    { LI_GOLDEN_AXE,        1, 1, 1, 0.0f, 0.0f, LENCH_RANDOM_ANY },
    { LI_GOLD_BLOCK,        2, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_CROSSBOW,          1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_INGOT,        2, 1, 6, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_INGOT,        2, 1, 6, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_SWORD,      1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_CHESTPLATE, 1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_HELMET,     1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_LEGGINGS,   1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLDEN_BOOTS,      1, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRYING_OBSIDIAN,   2, 1, 5, 0.0f, 0.0f, LENCH_NONE },
};

static const LootEntry1165 kBastionOtherPool2[] = {
    { LI_GILDED_BLACKSTONE, 2, 1,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_CHAIN,             1, 2, 10, 0.0f, 0.0f, LENCH_NONE },
    { LI_MAGMA_CREAM,       2, 2,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_BONE_BLOCK,        1, 3,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_NUGGET,       1, 2,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_OBSIDIAN,          1, 4,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_NUGGET,       1, 2,  8, 0.0f, 0.0f, LENCH_NONE },
    { LI_STRING,            1, 4,  6, 0.0f, 0.0f, LENCH_NONE },
    { LI_ARROW,             2, 5, 17, 0.0f, 0.0f, LENCH_NONE },
    { LI_COOKED_PORKCHOP,   1, 1,  1, 0.0f, 0.0f, LENCH_NONE },
};

static const LootPool1165 kBastionOtherPools[] = {
    { 1, 1, kBastionOtherPool0, static_cast<std::uint8_t>(sizeof(kBastionOtherPool0) / sizeof(kBastionOtherPool0[0])) },
    { 2, 2, kBastionOtherPool1, static_cast<std::uint8_t>(sizeof(kBastionOtherPool1) / sizeof(kBastionOtherPool1[0])) },
    { 3, 4, kBastionOtherPool2, static_cast<std::uint8_t>(sizeof(kBastionOtherPool2) / sizeof(kBastionOtherPool2[0])) },
};

// --- bastion_treasure.json ---
static const LootEntry1165 kBastionTreasurePool0[] = {
    { LI_NETHERITE_INGOT,       15, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_ANCIENT_DEBRIS,        10, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_NETHERITE_SCRAP,        8, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_ANCIENT_DEBRIS,         4, 2, 2, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND_SWORD,          6, 1, 1, 0.8f, 1.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_CHESTPLATE,     6, 1, 1, 0.8f, 1.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_HELMET,         6, 1, 1, 0.8f, 1.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_LEGGINGS,       6, 1, 1, 0.8f, 1.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_BOOTS,          6, 1, 1, 0.8f, 1.0f, LENCH_RANDOM_ANY },
    { LI_DIAMOND_SWORD,          6, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND_CHESTPLATE,     5, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND_HELMET,         5, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND_BOOTS,          5, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND_LEGGINGS,       5, 1, 1, 0.0f, 0.0f, LENCH_NONE },
    { LI_DIAMOND,                5, 2, 6, 0.0f, 0.0f, LENCH_NONE },
    { LI_ENCHANTED_GOLDEN_APPLE, 2, 1, 1, 0.0f, 0.0f, LENCH_NONE },
};

static const LootEntry1165 kBastionTreasurePool1[] = {
    { LI_SPECTRAL_ARROW,    1, 12, 25, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_BLOCK,        1,  2,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_BLOCK,        1,  2,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_GOLD_INGOT,        1,  3,  9, 0.0f, 0.0f, LENCH_NONE },
    { LI_IRON_INGOT,        1,  3,  9, 0.0f, 0.0f, LENCH_NONE },
    { LI_CRYING_OBSIDIAN,   1,  3,  5, 0.0f, 0.0f, LENCH_NONE },
    { LI_QUARTZ,            1,  8, 23, 0.0f, 0.0f, LENCH_NONE },
    { LI_GILDED_BLACKSTONE, 1,  5, 15, 0.0f, 0.0f, LENCH_NONE },
    { LI_MAGMA_CREAM,       1,  3,  8, 0.0f, 0.0f, LENCH_NONE },
};

static const LootPool1165 kBastionTreasurePools[] = {
    { 3, 3, kBastionTreasurePool0, static_cast<std::uint8_t>(sizeof(kBastionTreasurePool0) / sizeof(kBastionTreasurePool0[0])) },
    { 3, 4, kBastionTreasurePool1, static_cast<std::uint8_t>(sizeof(kBastionTreasurePool1) / sizeof(kBastionTreasurePool1[0])) },
};

int_t itemIdFromItem(Item *it)
{
    return it != nullptr ? it->shiftedIndex : -1;
}

int_t itemIdFromBlock(Block *b)
{
    return b != nullptr ? b->blockID : -1;
}

bool resolveLootItem(LootItemKind kind, int_t &outItemId, int_t &outDamage)
{
    outItemId = -1;
    outDamage = 0;

    switch (kind)
    {
    case LI_OBSIDIAN:              outItemId = itemIdFromBlock(Block::obsidian); break;
    case LI_FLINT:                 outItemId = itemIdFromItem(Item::flint); break;
    case LI_IRON_NUGGET:           outItemId = NewFeatures::craftItemId("iron_nugget"); break;
    case LI_FLINT_AND_STEEL:       outItemId = itemIdFromItem(Item::flintAndSteel); break;
    case LI_FIRE_CHARGE:           outItemId = itemIdFromItem(Item::fireballCharge); break;
    case LI_GOLDEN_APPLE:          outItemId = itemIdFromItem(Item::appleGold); outDamage = 0; break;
    case LI_ENCHANTED_GOLDEN_APPLE:outItemId = itemIdFromItem(Item::appleGold); outDamage = 1; break;
    case LI_GOLD_NUGGET:           outItemId = itemIdFromItem(Item::goldNugget); break;
    case LI_GOLDEN_SWORD:          outItemId = itemIdFromItem(Item::swordGold); break;
    case LI_GOLDEN_AXE:            outItemId = itemIdFromItem(Item::axeGold); break;
    case LI_GOLDEN_HOE:            outItemId = itemIdFromItem(Item::hoeGold); break;
    case LI_GOLDEN_SHOVEL:         outItemId = itemIdFromItem(Item::shovelGold); break;
    case LI_GOLDEN_PICKAXE:        outItemId = itemIdFromItem(Item::pickaxeGold); break;
    case LI_GOLDEN_BOOTS:          outItemId = itemIdFromItem(Item::bootsGold); break;
    case LI_GOLDEN_CHESTPLATE:     outItemId = itemIdFromItem(Item::plateGold); break;
    case LI_GOLDEN_HELMET:         outItemId = itemIdFromItem(Item::helmetGold); break;
    case LI_GOLDEN_LEGGINGS:       outItemId = itemIdFromItem(Item::legsGold); break;
    case LI_GLISTERING_MELON:      outItemId = itemIdFromItem(Item::speckledMelon); break;
    case LI_GOLD_PRESSURE_PLATE:   outItemId = itemIdFromBlock(Block::pressurePlateGold); break;
    case LI_GOLDEN_CARROT:         outItemId = itemIdFromItem(Item::goldenCarrot); break;
    case LI_CLOCK:                 outItemId = itemIdFromItem(Item::pocketSundial); break;
    case LI_GOLD_INGOT:            outItemId = itemIdFromItem(Item::ingotGold); break;
    case LI_GOLD_BLOCK:            outItemId = itemIdFromBlock(Block::blockGold); break;
    case LI_LODESTONE:             outItemId = itemIdFromBlock(NewFeatures::findBlockByKey("lodestone")); break;
    case LI_CROSSBOW:              outItemId = itemIdFromItem(Mojang1165Items::crossbow); break;
    case LI_SPECTRAL_ARROW:        outItemId = itemIdFromItem(Mojang1165Items::spectralArrow); break;
    case LI_GILDED_BLACKSTONE:     outItemId = itemIdFromBlock(Block::gildedBlackstone); break;
    case LI_CRYING_OBSIDIAN:       outItemId = itemIdFromBlock(Block::cryingObsidian); break;
    case LI_IRON_INGOT:            outItemId = itemIdFromItem(Item::ingotIron); break;
    case LI_STRING:                outItemId = itemIdFromItem(Item::silk); break;
    case LI_LEATHER:               outItemId = itemIdFromItem(Item::leather); break;
    case LI_ARROW:                 outItemId = itemIdFromItem(Item::arrow); break;
    case LI_DIAMOND_SHOVEL:        outItemId = itemIdFromItem(Item::shovelDiamond); break;
    case LI_DIAMOND_PICKAXE:       outItemId = itemIdFromItem(Item::pickaxeDiamond); break;
    case LI_DIAMOND_SWORD:         outItemId = itemIdFromItem(Item::swordDiamond); break;
    case LI_DIAMOND_CHESTPLATE:    outItemId = itemIdFromItem(Item::plateDiamond); break;
    case LI_DIAMOND_HELMET:        outItemId = itemIdFromItem(Item::helmetDiamond); break;
    case LI_DIAMOND_LEGGINGS:      outItemId = itemIdFromItem(Item::legsDiamond); break;
    case LI_DIAMOND_BOOTS:         outItemId = itemIdFromItem(Item::bootsDiamond); break;
    case LI_DIAMOND:               outItemId = itemIdFromItem(Item::diamond); break;
    case LI_NETHERITE_SCRAP:       outItemId = NewFeatures::craftItemId("netherite_scrap"); break;
    case LI_NETHERITE_INGOT:       outItemId = NewFeatures::craftItemId("netherite_ingot"); break;
    case LI_ANCIENT_DEBRIS:        outItemId = itemIdFromBlock(Block::ancientDebris); break;
    case LI_SADDLE:                outItemId = itemIdFromItem(Item::saddle); break;
    case LI_GLOWSTONE:             outItemId = itemIdFromBlock(Block::glowStone); break;
    case LI_SOUL_SAND:             outItemId = itemIdFromBlock(Block::slowSand); break;
    case LI_CRIMSON_NYLIUM:        outItemId = itemIdFromBlock(Block::crimsonNylium); break;
    case LI_PORKCHOP:              outItemId = itemIdFromItem(Item::porkRaw); break;
    case LI_COOKED_PORKCHOP:       outItemId = itemIdFromItem(Item::porkCooked); break;
    case LI_CRIMSON_FUNGUS:        outItemId = itemIdFromBlock(Block::crimsonFungus); break;
    case LI_CRIMSON_ROOTS:         outItemId = itemIdFromBlock(Block::crimsonRoots); break;
    case LI_MUSIC_DISC_PIGSTEP:    outItemId = itemIdFromItem(Mojang1165Items::musicDiscPigstep); break;
    case LI_BOOK:                  outItemId = itemIdFromItem(Item::book); break;
    case LI_IRON_SWORD:            outItemId = itemIdFromItem(Item::swordSteel); break;
    case LI_IRON_BLOCK:            outItemId = itemIdFromBlock(Block::blockSteel); break;
    case LI_CHAIN:                 outItemId = itemIdFromBlock(NewFeatures::findBlockByKey("chain")); break;
    case LI_MAGMA_CREAM:           outItemId = itemIdFromItem(Item::magmaCream); break;
    case LI_BONE_BLOCK:            outItemId = itemIdFromBlock(Block::boneBlock); break;
    case LI_QUARTZ:                outItemId = itemIdFromItem(Item::netherQuartz); break;
    default: break;
    }

    return outItemId >= 0 && outItemId < Item::ITEM_LIST_SIZE && Item::itemsList[outItemId] != nullptr;
}

// Mojang 1.16.5 EnchantRandomlyFunction: pick one applicable enchantment (or
// explicit Soul Speed) and apply a uniform random level in [minLevel..maxLevel].
void applyEnchantment(ItemStack *stack, LootEnchMode mode, Random &random)
{
    if (stack == nullptr || mode == LENCH_NONE)
        return;

    Enchantment::initEnchantments();
    const bool isBook = Item::book != nullptr && stack->itemID == Item::book->shiftedIndex;
    ItemEnchantedBook *enchBook = dynamic_cast<ItemEnchantedBook *>(Item::enchantedBook);

    Enchantment *chosen = nullptr;
    if (mode == LENCH_SOUL_SPEED)
    {
        chosen = Mojang1165Enchantments::soulSpeed;
    }
    else
    {
        Enchantment *candidates[64];
        int candCount = 0;
        for (int i = 0; i < 256 && candCount < 64; ++i)
        {
            Enchantment *e = Enchantment::enchantmentsList[i];
            if (e == nullptr)
                continue;
            // Mojang 1.16.5 EnchantRandomlyFunction checks enchantment.isDiscoverable():
            // Soul Speed is treasure-only / non-discoverable unless explicitly listed.
            if (Mojang1165Enchantments::isTreasureOnly(e))
                continue;
            if (isBook || e->canApply(stack))
                candidates[candCount++] = e;
        }
        if (candCount > 0)
            chosen = candidates[random.nextInt(candCount)];
    }

    if (chosen == nullptr)
        return;

    const int minL = chosen->getMinLevel();
    const int maxL = chosen->getMaxLevel();
    const int level = maxL > minL ? (minL + random.nextInt(maxL - minL + 1)) : minL;

    if (isBook && enchBook != nullptr)
    {
        stack->itemID = enchBook->shiftedIndex;
        enchBook->func_92115_a(stack, EnchantmentData(chosen, level));
    }
    else
    {
        stack->addEnchantment(chosen, level);
    }
}

} // namespace

void fillChest(Structures1165::LootTableId1165 tableId, IInventory *inv, Random &random)
{
    if (inv == nullptr)
        return;
    const int_t invSize = inv->getSizeInventory();
    if (invSize <= 0)
        return;

    const LootPool1165 *pools = nullptr;
    int poolCount = 0;
    switch (tableId)
    {
    case Structures1165::LOOT1165_RUINED_PORTAL:
        pools = kRuinedPortalPools;
        poolCount = static_cast<int>(sizeof(kRuinedPortalPools) / sizeof(kRuinedPortalPools[0]));
        break;
    case Structures1165::LOOT1165_BASTION_BRIDGE:
        pools = kBastionBridgePools;
        poolCount = static_cast<int>(sizeof(kBastionBridgePools) / sizeof(kBastionBridgePools[0]));
        break;
    case Structures1165::LOOT1165_BASTION_HOGLIN_STABLE:
        pools = kBastionStablePools;
        poolCount = static_cast<int>(sizeof(kBastionStablePools) / sizeof(kBastionStablePools[0]));
        break;
    case Structures1165::LOOT1165_BASTION_OTHER:
        pools = kBastionOtherPools;
        poolCount = static_cast<int>(sizeof(kBastionOtherPools) / sizeof(kBastionOtherPools[0]));
        break;
    case Structures1165::LOOT1165_BASTION_TREASURE:
        pools = kBastionTreasurePools;
        poolCount = static_cast<int>(sizeof(kBastionTreasurePools) / sizeof(kBastionTreasurePools[0]));
        break;
    default:
        return;
    }

    // Collect empty chest slots and shuffle them (Mojang 1.16.5 LootTable.fill)
    // so guaranteed drops like the Bastion Bridge lodestone are never overwritten.
    int_t freeSlots[64];
    int_t freeCount = 0;
    const int_t maxTrack = invSize < 64 ? invSize : 64;
    for (int_t s = 0; s < maxTrack; ++s)
    {
        if (inv->getStackInSlot(s) == nullptr)
            freeSlots[freeCount++] = s;
    }
    for (int_t i = freeCount - 1; i > 0; --i)
    {
        const int_t j = random.nextInt(i + 1);
        const int_t tmp = freeSlots[i];
        freeSlots[i] = freeSlots[j];
        freeSlots[j] = tmp;
    }
    int_t nextFree = 0;

    for (int p = 0; p < poolCount; ++p)
    {
        const LootPool1165 &pool = pools[p];
        int totalWeight = 0;
        for (int e = 0; e < pool.entryCount; ++e)
            totalWeight += pool.entries[e].weight;
        if (totalWeight <= 0)
            continue;

        const int rolls = pool.maxRolls > pool.minRolls
            ? (pool.minRolls + random.nextInt(pool.maxRolls - pool.minRolls + 1))
            : pool.minRolls;

        for (int r = 0; r < rolls; ++r)
        {
            int pick = random.nextInt(totalWeight);
            const LootEntry1165 *chosen = &pool.entries[0];
            for (int e = 0; e < pool.entryCount; ++e)
            {
                pick -= pool.entries[e].weight;
                if (pick < 0)
                {
                    chosen = &pool.entries[e];
                    break;
                }
            }

            int_t itemId = -1;
            int_t itemDamage = 0;
            if (!resolveLootItem(chosen->item, itemId, itemDamage))
                continue;

            int_t count = chosen->minCount;
            if (chosen->maxCount > chosen->minCount)
                count += random.nextInt(chosen->maxCount - chosen->minCount + 1);
            if (count <= 0)
                continue;

            const int_t maxStack = Item::itemsList[itemId]->getItemStackLimit();
            const int_t stackCount = maxStack >= count ? 1 : count;
            const int_t perStack = maxStack >= count ? count : 1;

            for (int_t s = 0; s < stackCount; ++s)
            {
                ItemStack *stack = new ItemStack(itemId, perStack, itemDamage);

                // Mojang 1.16.5 SetItemDamageFunction: minDurability..maxDurability
                // is the remaining durability fraction [0..1].
                if (chosen->maxDurability > 0.0f && stack->getMaxDamage() > 0)
                {
                    const float frac = chosen->minDurability
                        + random.nextFloat() * (chosen->maxDurability - chosen->minDurability);
                    int_t dmg = MathHelper::floor_float((1.0f - frac) * static_cast<float>(stack->getMaxDamage()));
                    if (dmg < 0) dmg = 0;
                    if (dmg >= stack->getMaxDamage()) dmg = stack->getMaxDamage() - 1;
                    stack->setItemDamage(dmg);
                }

                if (chosen->enchMode != LENCH_NONE)
                    applyEnchantment(stack, chosen->enchMode, random);

                const int_t slot = nextFree < freeCount ? freeSlots[nextFree++] : random.nextInt(invSize);
                inv->setInventorySlotContents(slot, stack);
            }
        }
    }
}

} // namespace LootTable1165
