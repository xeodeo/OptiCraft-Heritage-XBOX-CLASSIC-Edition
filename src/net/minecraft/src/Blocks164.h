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
    CELL_COUNT = 20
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
};

// GL texture of /blocks164.png. Taken on the main thread (setWorld) because
// chunk meshes are built on worker threads that must not touch RenderEngine.
void loadTexture(RenderEngine *engine);
int textureId();

bool usesAtlas(const Block *block);
// Names: the tile.* keys of these blocks come from the Java 1.6.4 .lang files
// of every language, merged into the 1.6.4 data dir and assets.pak by
// scripts/port164/merge_lang_164.py (buzon-xbox 203); en_US is the fallback.
}
