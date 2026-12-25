#pragma once

#include "Item.h"

class ItemFishingRod : public Item {
public:
    ItemFishingRod(int id);

    bool isFull3D() override;
    bool shouldRotateAroundWhenRendering() override;
    ItemStack* onItemRightClick(ItemStack* itemstack, World* world, EntityPlayer* entityplayer) override;
    // Java 1.7.10 ItemFishingRod.getItemEnchantability: 1, so the table offers Luck of the Sea and Lure.
    int getItemEnchantability() override { return 1; }
};
