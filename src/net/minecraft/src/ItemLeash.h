#pragma once

#include "Item.h"

class EntityPlayer;
class World;

// net.minecraft.src.ItemLeash (Java 1.6.4, id 420): ties mobs (EntityLiving::interactFirstLeash)
// and, used on a fence, moves the player's leashed mobs to a knot on it.
class ItemLeash : public Item
{
public:
    explicit ItemLeash(int id);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *player, World *world, int x, int y, int z, int side) override;
    // Java func_135066_a, also called by BlockFence when the fence is right-clicked.
    static bool tieLeashedMobsToFence(EntityPlayer *player, World *world, int x, int y, int z);
    // MP client side of the same check: whether the click would tie anything.
    static bool hasLeashedMobsNear(EntityPlayer *player, World *world, int x, int y, int z);
};
