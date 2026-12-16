#include "Blocks164.h"

#include <cstring>

#include "Block.h"
#include "RenderEngine.h"

namespace Blocks164
{
namespace
{
int s_textureId = -1;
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
}
