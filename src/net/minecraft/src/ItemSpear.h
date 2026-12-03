#pragma once

#include "ItemSword.h"

// From erluza 997144c6: 26.3's spear is a melee weapon without the sword's
// right-click block. Keeps sword damage and durability.
class ItemSpear : public ItemSword
{
public:
    ItemSpear(int id, EnumToolMaterial material);

    EnumAction getItemUseAction(ItemStack *itemstack) override;
    int getMaxItemUseDuration(ItemStack *itemstack) override;
    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
};
