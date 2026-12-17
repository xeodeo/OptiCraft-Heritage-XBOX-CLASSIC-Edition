#pragma once

#include "Item.h"

class Entity;

// net.minecraft.src.ItemMonsterPlacer
class ItemMonsterPlacer : public Item
{
public:
    explicit ItemMonsterPlacer(int id);
    std::string getItemDisplayName(ItemStack *stack) override;
    int getColorFromDamage(int damage, int renderPass) override;
    bool func_46058_c() override;
    int func_46057_a(int damage, int renderPass) override;
    bool onItemUse(ItemStack *stack, EntityPlayer *player, World *world, int x, int y, int z, int side) override;
    // Java 1.6.4: aiming at water (no solid block in reach) still spawns the mob, e.g. squids.
    ItemStack *onItemRightClick(ItemStack *stack, World *world, EntityPlayer *player) override;

    static Entity *spawnCreatureEntity(World *world, int_t entityId, double x, double y, double z);
    static bool spawnCreature(World *world, int_t entityId, double x, double y, double z);
    void getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
};
