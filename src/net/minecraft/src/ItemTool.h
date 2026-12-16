#pragma once

#include "Item.h"
#include "EnumToolMaterial.h"

class ItemTool : public Item {
public:
    ItemTool(int id, int attackDamage, EnumToolMaterial material, Block** blocksEffectiveAgainst, int numBlocks);

    float getStrVsBlock(ItemStack* itemstack, Block* block) override;
    bool hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1) override;
    bool onBlockDestroyed(ItemStack* itemstack, int i, int j, int k, int l, EntityLivingBase* entityliving) override;
    int getDamageVsEntity(Entity* entity) override;
    AttributeModifierList getItemAttributeModifiers() const override;
    bool isFull3D() override;
    int getItemEnchantability() override;
    // Read by the 1.16.5 piglins (Mob.canReplaceCurrentItem, attack damage).
    EnumToolMaterial getToolMaterial() const { return toolMaterial; }
    bool getIsRepairable(ItemStack* stack1, ItemStack* stack2) override;

protected:
    Block** blocksEffectiveAgainst;
    int numBlocksEffectiveAgainst;
    float efficiencyOnProperMaterial;
    int damageVsEntity;
    EnumToolMaterial toolMaterial;
};
