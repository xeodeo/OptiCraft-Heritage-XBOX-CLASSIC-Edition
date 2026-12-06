#pragma once

#include <string>
#include <vector>

#include "Item.h"

class EntityLiving;

// from Mojang 1.16.5 CrossbowItem: charged by holding use for
// getChargeDuration ticks (25, Quick Charge -5 per level), loaded on release
// (NBT Charged + ChargedProjectiles), fired with the next use: 3.15 power,
// 1.0 spread, Multishot adds two arrows at -10/+10 degrees, Piercing sets the
// arrow PierceLevel. Durability 326, enchantment value 1.
//
// Firework rockets are not loadable: 1.16.5 only takes them from the hands
// (Player.getProjectile -> getHeldProjectile, off hand first) and the port has
// no off hand; from the inventory only arrows (ARROW_ONLY) are loaded.
class ItemCrossbow : public Item
{
public:
    explicit ItemCrossbow(int id);

    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *player) override;
    void onPlayerStoppedUsing(ItemStack *itemstack, World *world, EntityPlayer *player, int timeLeft) override;
    void onUsingItemTick(ItemStack *itemstack, World *world, EntityPlayer *player, int remaining) override;
    bool useOnRelease(ItemStack *) override { return true; }
    int getMaxItemUseDuration(ItemStack *itemstack) override;
    EnumAction getItemUseAction(ItemStack *itemstack) override;
    int getItemEnchantability() override;
    void addInformation(ItemStack *itemstack, std::vector<std::string> &information) override;
    int getIconIndex(ItemStack *itemstack) override;

    static bool isCrossbow(const ItemStack *itemstack);
    static bool isCharged(ItemStack *itemstack);
    static void setCharged(ItemStack *itemstack, bool charged);
    static int getChargeDuration(ItemStack *itemstack);
    // The item model override (crossbow.json): standby, pulling_0..2, arrow.
    static int iconFor(ItemStack *itemstack, EntityLiving *holder);

private:
    bool startSoundPlayed = false;
    bool midLoadSoundPlayed = false;
};
