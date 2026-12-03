#pragma once

#include "Block.h"

// From erluza 997144c6: inventory-only block used by the four stair display
// items. Metadata selects one of the stair variants; placing creates the real
// NewFeatureStairs block.
class NewFeatureStairDisplay : public Block
{
public:
    NewFeatureStairDisplay(int_t id, const char *name);

    const char *getTextureFile() const override { return "/newfeatures.png"; }
    bool isOpaqueCube() override { return false; }
    bool renderAsNormalBlock() override { return false; }
    int_t getRenderType() override { return 10; }
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    int_t getBlockTextureFromSide(int_t side) override;
    void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
};
