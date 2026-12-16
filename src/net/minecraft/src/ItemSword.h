#pragma once

#include "Item.h"
#include "EnumToolMaterial.h"

class ItemSword : public Item {
public:
    ItemSword(int id, EnumToolMaterial material);

    float getStrVsBlock(ItemStack* itemstack, Block* block) override;
    bool hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1) override;
    bool onBlockDestroyed(ItemStack* itemstack, int i, int j, int k, int l, EntityLivingBase* entityliving) override;
    int getDamageVsEntity(Entity* entity) override;
    AttributeModifierList getItemAttributeModifiers() const override;
    bool isFull3D() override;
    bool canHarvestBlock(Block* block) override;
    EnumAction getItemUseAction(ItemStack* itemstack) override;
    int getMaxItemUseDuration(ItemStack* itemstack) override;
    ItemStack* onItemRightClick(ItemStack* itemstack, World* world, EntityPlayer* entityplayer) override;
    int getItemEnchantability() override;
    // Read by the 1.16.5 piglins (Mob.canReplaceCurrentItem, attack damage).
    EnumToolMaterial getToolMaterial() const { return toolMaterial; }
    bool getIsRepairable(ItemStack* stack1, ItemStack* stack2) override;

private:
    int weaponDamage;
    EnumToolMaterial toolMaterial;
};
