#include "Blocks164.h"

#include <cstring>

#include "Block.h"
#include "RenderEngine.h"

namespace Blocks164
{
namespace
{
int s_textureId = -1;
// Written by Block::initializeBlocks on the main thread before any world
// exists, read-only afterwards (chunk worker threads read it).
bool s_metaBlock[4096] = {};
}

void loadTexture(RenderEngine *engine)
{
    if (engine != nullptr)
        s_textureId = engine->getTexture(ATLAS_FILE);
}

int textureId()
{
    return s_textureId;
}

bool usesAtlas(const Block *block)
{
    return block != nullptr && std::strcmp(block->getTextureFile(), ATLAS_FILE) == 0;
}

void markMetaBlock(int blockId)
{
    if (blockId >= 0 && blockId < 4096)
        s_metaBlock[blockId] = true;
}

bool hasMetaCells(int blockId)
{
    return blockId >= 0 && blockId < 4096 && s_metaBlock[blockId];
}

bool usesAtlasFor(Block *block, int metadata)
{
    if (block == nullptr)
        return false;
    if (usesAtlas(block))
        return true;
    return metadata >= 0 && hasMetaCells(block->blockID) && block->usesBlocks164Meta(metadata);
}
}
