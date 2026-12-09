#pragma once

#include "Item.h"

class EntityPlayer;
class ItemStack;
class World;

// From Mojang 1.16.5 FoodOnAStickItem(EntityType.STRIDER, 1), durability 100
// (Items.WARPED_FUNGUS_ON_A_STICK, buzon 178). NewFeatures worlds only.
class ItemWarpedFungusOnAStick : public Item
{
public:
    explicit ItemWarpedFungusOnAStick(int id);

    bool isFull3D() override;
    bool shouldRotateAroundWhenRendering() override;
    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
};
