#include "NewFeatureStairDisplay.h"

#include "ItemStack.h"
#include "Material.h"
#include "NewFeatures.h"

// From erluza 997144c6: stair display block with 1.5.2 getSubBlocks for CreativeTabs.
NewFeatureStairDisplay::NewFeatureStairDisplay(int_t id, const char *name)
    : Block(id, 0, Material::rock)
{
    setHardness(1.0f);
    setResistance(1.0f);
    setBlockName(name);
    disableStats();
}

int_t NewFeatureStairDisplay::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
    const int_t tile = NewFeatures::stairTextureForDisplay(blockID, metadata, side);
    return tile >= 0 ? tile : 0;
}

int_t NewFeatureStairDisplay::getBlockTextureFromSide(int_t side)
{
    return getBlockTextureFromSideAndMetadata(side, 0);
}

void NewFeatureStairDisplay::getSubBlocks(int_t id, CreativeTabs *, std::vector<ItemStack *> &list)
{
    for (int_t damage = 0; damage < 16; ++damage)
    {
        if (NewFeatures::stairBlockForDisplay(blockID, damage) >= 0)
            list.push_back(new ItemStack(id, 1, damage));
    }
}
