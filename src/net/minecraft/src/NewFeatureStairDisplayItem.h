#pragma once

#include "ItemBlock.h"

// From erluza 997144c6: item for the four stair display blocks. Damage selects
// the stair variant; placing creates the real stair block.
class NewFeatureStairDisplayItem : public ItemBlock
{
public:
    NewFeatureStairDisplayItem(int_t id, int_t displayBlockId);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                   int_t i, int_t j, int_t k, int_t l) override;
    std::string getItemNameIS(ItemStack *itemstack) override;
    std::string getItemName() override;
    int getMetadata(int damage) override;
};
