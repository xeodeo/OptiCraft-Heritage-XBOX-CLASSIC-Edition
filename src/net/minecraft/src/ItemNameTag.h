#pragma once

#include "Item.h"

// net.minecraft.src.ItemNameTag (Java 1.6.4, id 421): renamed on the anvil, then used on a mob
// it gives it that CustomName and stops it despawning. Only found in dungeon chests.
class ItemNameTag : public Item
{
public:
    explicit ItemNameTag(int id);

    void useItemOnEntity(ItemStack *itemstack, EntityLivingBase *entityliving) override;
};
