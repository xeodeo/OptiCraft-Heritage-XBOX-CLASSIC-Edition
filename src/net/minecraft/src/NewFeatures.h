#pragma once

#include <string>
#include <vector>

#include "java/Type.h"

class Block;
class BlockFire;
class CraftingManager;
class IRecipe;
class Item;
class ItemStack;
class RenderEngine;
class World;

// From erluza 997144c6: optional 26.3 "New features" block/item set.
// Compiled into the engine for both Original Xbox and PS2; textures live in
// newfeatures.pak (gracefully degraded if missing) and are lazy-loaded only
// when a world with NewFeatures=1 in level.dat is opened.
//
// Contiguous zero-collision ID layout (1.5.2 -> 1.6.4..1.12.2 + ChocoCraft):
//   0..255      : vanilla 1.5.2..1.12.2 blocks (ChocoCraft stays at 210..212)
//   256..511    : vanilla 1.5.2..1.12.2 items
//   512..515    : NewFeatureStairDisplay blocks (4)
//   516..875    : kNewFeatureDefs blocks (360, O(1) index = blockId - 516)
//   876..916    : Nether blocks from erluza 8087fd86 (41, appended to the same table)
//   917..918    : Mojang 1.16.5 weeping/twisting_vines_plant (Nether 1.16.5 decoration)
//   919..923    : Mojang 1.16.5 lantern, chain, blackstone/stone brick wall, lodestone
//   2156..2177  : ChocoCraft items (untouched)
//   2256..2267  : vanilla 1.5.2 music discs (untouched)
//   2300..2327  : bed + sign items (28, raw 2044..2071)
//   2328..2352  : copper/netherite craft/tool/armor/spear items (25, raw 2072..2096)
//   2353        : Mojang 1.16.5 iron_nugget (same table, raw 2097)
namespace NewFeatures
{
constexpr int STAIR_DISPLAY_FIRST_ID = 512;
constexpr int STAIR_DISPLAY_COUNT = 4;
constexpr int STAIR_DISPLAY_LAST_ID = STAIR_DISPLAY_FIRST_ID + STAIR_DISPLAY_COUNT - 1; // 515

constexpr int DEF_FIRST_BLOCK_ID = 516;
// From erluza 8087fd86: +41 Nether defs (plants, slabs, fences, trapdoors,
// buttons, pressure plates, magma, crying obsidian...) appended at the end so
// every id up to 875 keeps its value in existing NewFeatures worlds.
// +2 (Mojang 1.16.5 weeping/twisting_vines_plant, the vine body blocks of the
// 1.16.5 Nether decoration), appended the same way.
// +5 (Mojang 1.16.5 lantern, chain, blackstone_wall, stone_brick_wall,
// lodestone: blocks of the bastion / ruined portal templates).
constexpr int BLOCK_COUNT = 408;
constexpr int LAST_BLOCK_ID = DEF_FIRST_BLOCK_ID + BLOCK_COUNT - 1; // 923

constexpr int BED_SIGN_ITEM_FIRST_RAW = 2044;
constexpr int BED_SIGN_ITEM_FIRST_ID = BED_SIGN_ITEM_FIRST_RAW + 256; // 2300
constexpr int BED_ITEM_COUNT = 16;
constexpr int SIGN_ITEM_COUNT = 12;
constexpr int BED_SIGN_ITEM_LAST_ID = BED_SIGN_ITEM_FIRST_ID + BED_ITEM_COUNT + SIGN_ITEM_COUNT - 1; // 2327

constexpr int CRAFT_ITEM_FIRST_RAW = 2072;
constexpr int CRAFT_ITEM_FIRST_ID = CRAFT_ITEM_FIRST_RAW + 256; // 2328
// +1: Mojang 1.16.5 iron_nugget (2353), appended so no id moves.
constexpr int CRAFT_ITEM_COUNT = 26;
constexpr int CRAFT_ITEM_LAST_ID = CRAFT_ITEM_FIRST_ID + CRAFT_ITEM_COUNT - 1; // 2353

// Called from Block::initialize(), before the post-init lookup fixup loop.
void registerBlocks();

// Registers flammable NewFeatures wood/leaves blocks into BlockFire.
void registerFlammableBlocks(BlockFire *fire);
// Mojang 1.16.5: crimson/warped wood and the Nether plants use the fireproof
// materials (NETHER_WOOD, NETHER_PLANTS...), so lava never ignites next to them.
// Ours reuse wood/vine, which burn; lava asks this before lighting a fire.
bool isFireproof1165(int blockId);

// Creates bed/sign items, block ItemBlocks (516..875), stair display items
// (512..515), and copper/netherite items (2328..2352). Call from Item::initItems().
void registerItems();

// Assigns NewFeatures blocks and items to our 1.5.2 CreativeTabs.
void initCreativeTabs();

// Lazy-loads newfeatures.pak when entering a NewFeatures=ON world. Safe to call
// repeatedly; no-op after first attempt or if pak is absent (graceful fallback).
void loadAssets(RenderEngine *engine);

// Adds crafting and furnace recipes (gated at match time by enabledForCurrentWorld()).
void addRecipes(CraftingManager *manager);

bool available();
int rawCopperItemId();
int copperIngotItemId();
int netheriteIngotItemId();
int textureId();
int textureId2();
// Animated Mojang 1.16.5 soul fire: a 16x32 texture (soul_fire_0 frame on top,
// soul_fire_1 below) that RenderEngine::updateSoulFireAnimation refreshes each tick.
int soulFireTextureId();
// Fills rgba (16x32x4) with animation step tick (0..31). False without the pak.
bool soulFireFrame(int tick, unsigned char *rgba);
int textureIdForBlock(Block *block);
bool usesSecondAtlas(int blockID);
int bedTextureId();
int itemTextureId();
int spectralArrowTextureId();
// from Mojang 1.16.5 textures/entity/hoglin/{hoglin,zoglin}.png,
// textures/entity/piglin/{piglin,piglin_brute}.png (buzon 166 step 3),
// textures/entity/shield_base_nopattern.png (buzon 174),
// and textures/entity/strider/{strider,strider_cold,strider_saddle}.png (buzon 178).
enum EntityTexture
{
    ENTITY_HOGLIN,
    ENTITY_ZOGLIN,
    ENTITY_PIGLIN,
    ENTITY_PIGLIN_BRUTE,
    ENTITY_SHIELD,
    ENTITY_STRIDER,
    ENTITY_STRIDER_COLD,
    ENTITY_STRIDER_SADDLE,
    ENTITY_TEXTURE_COUNT
};
int entityTextureId(int which);
// Item id (shiftedIndex) of a copper/netherite craft item by key, -1 if absent.
int craftItemId(const char *key);
int armorTextureForRenderIndex(int renderIndex, bool leggings);
int signTextureForBlock(int blockID);
// metadata >= 0: a Java 1.7.10 metadata drawn from /blocks164.png binds that
// atlas (Blocks164::usesAtlasFor), e.g. the podzol or acacia planks item.
int textureForBlock(RenderEngine *engine, Block *block, int metadata = -1);
int textureForItem(RenderEngine *engine, Item *item);
const std::vector<Block *> &blocks();
Block *findBlockByKey(const char *key);

// 1.6.4 build (buzon-xbox 203): NewFeatures blocks that Java 1.6.4 already has
// under its own id are no longer registered here; the Java block is the only
// one (user: "lo que vayamos metiendo de Java y este en NewFeatures, irlo
// sacando de NewFeatures"). Worlds shared with the 1.5.2 build still carry the
// NewFeatures ids, so they are converted where they enter the game (chunk
// load, item NBT, network tables). Table of what has moved: buzon-xbox
// 203-INFORME.md.
//   hay_block 781 -> 170, coal_block 803 -> 173, terracotta 714 -> 172,
//   <colour>_terracotta 715..730 -> 159:<colour>.
// Returns (javaId << 4) | javaMeta, or -1 when the id stays as it is. Valid
// after registerBlocks() (it fills the table on the main thread at startup).
int java164Replacement(int blockId);
// StairDisplay item (id, damage) -> Java (id << 4 | meta) for stairs Java owns, or -1.
int java164ForStairItem(int itemId, int damage);
// In place on one Anvil section (Blocks / Add / Data arrays, 4096 entries).
// Only sections with an Add array can hold ids above 255, so callers skip the
// rest and the common case costs nothing.
void remapSectionToJava164(std::vector<byte_t> &blocks, std::vector<byte_t> &add, std::vector<byte_t> &meta);

bool isPlainFeatureBlock(int blockID);
bool isXrayBlock(int blockID);
bool isBedBlock(int blockID);
bool isSignBlock(int blockID);
bool isStairBlock(int blockID);
bool isStairDisplayBlock(int blockID);
bool isBedItem(int itemID);
bool isSignItem(int itemID);
bool isCraftItem(int itemID);
bool craftItemIsEquipment(int itemID);
int bedParticleTile(int blockID);
int stairBlockForDisplay(int displayBlockID, int damage);
int stairTextureForDisplay(int displayBlockID, int damage, int side);
const char *stairKeyForDisplay(int displayBlockID, int damage);

bool isNewFeatureBlock(int blockId);
bool isNewFeatureItem(int itemId);
// Returns true for all non-NewFeatures items/recipes, and enabledForCurrentWorld()
// for NewFeatures items/recipes. Used to gate CreativeTabs, CraftingManager,
// FurnaceRecipes and XboxCraftingScreen.
bool isItemAllowedInCurrentWorld(int itemId);
bool isBlockAllowedInCurrentWorld(int blockId);
bool isRecipeAllowedInCurrentWorld(const IRecipe *recipe);
bool isSmeltingAllowedInCurrentWorld(int inputId, const ItemStack *output);
// Returns LegacyCraftingGroup index (0..6) for a NewFeatures item/block, or -1 if not NewFeatures.
int legacyCraftingGroupForItem(int itemId);
// Console crafting menu column (LegacyCraftingGroupEntry::baseType) for a
// NewFeatures result, so crimson planks share the planks column, copper tools
// the tool columns, etc., like LCE does with its own variants. 0 = own column.
int legacyCraftingBaseTypeForItem(int itemId);
// Column shared by every bed (vanilla red bed + the 16 colours).
constexpr int LEGACY_CRAFT_BASE_BED = 60;

const char *translatedName(const std::string &key, bool spanish);
bool enabledForWorld(World *world);
bool enabledForCurrentWorld();
}
