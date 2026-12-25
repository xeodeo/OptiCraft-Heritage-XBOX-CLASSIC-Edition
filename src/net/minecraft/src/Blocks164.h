#pragma once

#include <string>

class RenderEngine;
class Block;

// Minecraft Java 1.6.4 blocks that 1.5.2 does not have (buzon-xbox 201):
// 159 stained clay, 170 hay bale, 171 carpet, 172 hardened clay, 173 coal block.
//
// Why a second atlas: the 1.5.2 /terrain.png is full (256 cells, 3 free), and
// the 16 stained clay colours alone need 16. So these blocks draw from their
// own 256x256 /blocks164.png (16x16 cells, same UV rules as terrain.png),
// built by scripts/port164/build_blocks164_atlas.py from the 1.6.4 PNGs and
// routed to its own chunk texture group in RenderBlocks::resolveFaceTexture,
// the way NewFeatures does with /newfeatures.png. Carpets reuse the wool
// cells of terrain.png, as Java 1.6.4 BlockCarpet reuses Block.cloth's icons.
namespace Blocks164
{
constexpr const char *ATLAS_FILE = "/blocks164.png";

// Cell layout of /blocks164.png. Stained clay metadata m sits in cell m,
// so BlockStainedClay can return its metadata as the texture index.
enum Cell
{
    CELL_STAINED_CLAY_FIRST = 0, // 0..15, by block metadata (0 = white)
    CELL_HARDENED_CLAY = 16,
    CELL_COAL_BLOCK = 17,
    CELL_HAY_SIDE = 18,
    CELL_HAY_TOP = 19,
    // Java 1.7.10 (buzon-xbox 227): the new blocks, and the new metadata of
    // old ones (podzol, red sand, acacia/dark oak planks and saplings, the
    // eight new small flowers), since /terrain.png has no room left for them.
    // The art comes from the 1.7.10 jar (scripts/port1710/build_data_1710.py).
    CELL_PLANKS_ACACIA = 20,
    CELL_PLANKS_BIG_OAK = 21,
    CELL_PODZOL_TOP = 22,
    CELL_PODZOL_SIDE = 23,
    CELL_RED_SAND = 24,
    CELL_SAPLING_ACACIA = 25,
    CELL_SAPLING_ROOFED_OAK = 26,
    CELL_LOG_ACACIA = 27,
    CELL_LOG_ACACIA_TOP = 28,
    CELL_LOG_BIG_OAK = 29,
    CELL_LOG_BIG_OAK_TOP = 30,
    CELL_LEAVES_ACACIA = 31,       // fancy; the opaque (fast) icon is the next cell
    CELL_LEAVES_ACACIA_OPAQUE = 32,
    CELL_LEAVES_BIG_OAK = 33,
    CELL_LEAVES_BIG_OAK_OPAQUE = 34,
    CELL_PACKED_ICE = 35,
    CELL_FLOWER_FIRST = 36,        // red flower (38) metadata 1..8 -> cell 36 + meta - 1
    CELL_DOUBLE_PLANT_FIRST = 44,  // 175: per type bottom, top (sunflower front/back after)
    CELL_SUNFLOWER_FRONT = 56,
    CELL_SUNFLOWER_BACK = 57,
    CELL_STAINED_GLASS_FIRST = 58, // 95: metadata m in cell 58 + m (0 = white)
    CELL_STAINED_PANE_TOP_FIRST = 74, // 160: pane edge, metadata m in cell 74 + m
    // 1.7.10 BlockOldLog gives spruce, birch and jungle their own end grain
    // (log_<type>_top); up to 1.6.4 all four logs used the oak top.
    CELL_LOG_SPRUCE_TOP = 90,
    CELL_LOG_BIRCH_TOP = 91,
    CELL_LOG_JUNGLE_TOP = 92,
    // Copies of /terrain.png pictures, so that every (block, metadata) pair
    // draws all its faces from ONE atlas: the inventory/hand/dropped item binds
    // a single texture for the whole cube (Blocks164::usesAtlasFor). Spruce,
    // birch and jungle logs need their bark here because their tops are here;
    // podzol needs dirt (bottom, and sides under dirt/grass) and the snowy grass
    // side (BlockDirt.getIcon 1.7.10:31-47).
    CELL_LOG_SPRUCE = 93,
    CELL_LOG_BIRCH = 94,
    CELL_LOG_JUNGLE = 95,
    CELL_DIRT = 96,
    CELL_GRASS_SIDE_SNOWED = 97,
    CELL_COUNT = 98
};

// 1.6.4 texture file name (textures/blocks/<name>.png) of each cell. The
// atlas script and the texture pack converter (texdl) use the same list.
// Java 1.6.4 BlockColored.registerIcons: icon[m] = "hardened_clay_stained_" +
// ItemDye.dyeItemNames[~m & 15], so metadata 0 is white and 15 is black.
inline constexpr const char *kCellNames[CELL_COUNT] = {
    "hardened_clay_stained_white",
    "hardened_clay_stained_orange",
    "hardened_clay_stained_magenta",
    "hardened_clay_stained_light_blue",
    "hardened_clay_stained_yellow",
    "hardened_clay_stained_lime",
    "hardened_clay_stained_pink",
    "hardened_clay_stained_gray",
    "hardened_clay_stained_silver",
    "hardened_clay_stained_cyan",
    "hardened_clay_stained_purple",
    "hardened_clay_stained_blue",
    "hardened_clay_stained_brown",
    "hardened_clay_stained_green",
    "hardened_clay_stained_red",
    "hardened_clay_stained_black",
    "hardened_clay",
    "coal_block",
    "hay_block_side",
    "hay_block_top",
    // Java 1.7.10: BlockWood/BlockDirt/BlockSand/BlockSapling/BlockNewLog/
    // BlockNewLeaf/BlockPackedIce/BlockFlower(1)/BlockDoublePlant icon names;
    // stained glass and panes by metadata like ItemDye.field_150921_b[~m & 15].
    "planks_acacia",
    "planks_big_oak",
    "dirt_podzol_top",
    "dirt_podzol_side",
    "red_sand",
    "sapling_acacia",
    "sapling_roofed_oak",
    "log_acacia",
    "log_acacia_top",
    "log_big_oak",
    "log_big_oak_top",
    "leaves_acacia",
    "leaves_acacia_opaque",
    "leaves_big_oak",
    "leaves_big_oak_opaque",
    "ice_packed",
    "flower_blue_orchid",
    "flower_allium",
    "flower_houstonia",
    "flower_tulip_red",
    "flower_tulip_orange",
    "flower_tulip_white",
    "flower_tulip_pink",
    "flower_oxeye_daisy",
    "double_plant_sunflower_bottom",
    "double_plant_sunflower_top",
    "double_plant_syringa_bottom",
    "double_plant_syringa_top",
    "double_plant_grass_bottom",
    "double_plant_grass_top",
    "double_plant_fern_bottom",
    "double_plant_fern_top",
    "double_plant_rose_bottom",
    "double_plant_rose_top",
    "double_plant_paeonia_bottom",
    "double_plant_paeonia_top",
    "double_plant_sunflower_front",
    "double_plant_sunflower_back",
    "glass_white",
    "glass_orange",
    "glass_magenta",
    "glass_light_blue",
    "glass_yellow",
    "glass_lime",
    "glass_pink",
    "glass_gray",
    "glass_silver",
    "glass_cyan",
    "glass_purple",
    "glass_blue",
    "glass_brown",
    "glass_green",
    "glass_red",
    "glass_black",
    "glass_pane_top_white",
    "glass_pane_top_orange",
    "glass_pane_top_magenta",
    "glass_pane_top_light_blue",
    "glass_pane_top_yellow",
    "glass_pane_top_lime",
    "glass_pane_top_pink",
    "glass_pane_top_gray",
    "glass_pane_top_silver",
    "glass_pane_top_cyan",
    "glass_pane_top_purple",
    "glass_pane_top_blue",
    "glass_pane_top_brown",
    "glass_pane_top_green",
    "glass_pane_top_red",
    "glass_pane_top_black",
    "log_spruce_top",
    "log_birch_top",
    "log_jungle_top",
    "log_spruce",
    "log_birch",
    "log_jungle",
    "dirt",
    "grass_side_snowed",
};

// GL texture of /blocks164.png. Taken on the main thread (setWorld) because
// chunk meshes are built on worker threads that must not touch RenderEngine.
void loadTexture(RenderEngine *engine);
int textureId();

bool usesAtlas(const Block *block);

// Java 1.7.10 gave new metadata to blocks that stay on /terrain.png for the
// old ones (dirt 2 podzol, sand 1 red sand, planks/slabs/saplings 4-5, logs
// 1-3, red flower 1-8). Those blocks are marked once at registration so the
// chunk mesher only reads the metadata (and calls Block::usesBlocks164Meta)
// for them, not for every face of every block.
void markMetaBlock(int blockId);
bool hasMetaCells(int blockId);
// Whole-block atlas users, or a marked block whose metadata draws from it.
bool usesAtlasFor(Block *block, int metadata);
// Names: the tile.* keys of these blocks come from the Java 1.6.4 .lang files
// of every language, merged into the 1.6.4 data dir and assets.pak by
// scripts/port164/merge_lang_164.py (buzon-xbox 203); en_US is the fallback.
}
