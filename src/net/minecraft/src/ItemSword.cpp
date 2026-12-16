#include "ItemSword.h"
#include "ItemStack.h"
#include "Block.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "SharedMonsterAttributes.h"
#include "World.h"

ItemSword::ItemSword(int i, EnumToolMaterial enumtoolmaterial)
    : Item(i) {
    toolMaterial = enumtoolmaterial;
    maxStackSize = 1;
    setMaxDamage(EnumToolMaterialHelper::getMaxUses(enumtoolmaterial));
    weaponDamage = 4 + EnumToolMaterialHelper::getDamageVsEntity(enumtoolmaterial);
}

float ItemSword::getStrVsBlock(ItemStack* itemstack, Block* block) {
    return block->blockID != Block::web->blockID ? 1.5f : 15.0f;
}

bool ItemSword::hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1) {
    itemstack->damageItem(1, entityliving1);
    return true;
}

bool ItemSword::onBlockDestroyed(ItemStack* itemstack, int i, int j, int k, int l, EntityLivingBase* entityliving) {
    itemstack->damageItem(2, entityliving);
    return true;
}

int ItemSword::getDamageVsEntity(Entity* entity) {
    return weaponDamage;
}

AttributeModifierList ItemSword::getItemAttributeModifiers() const {
    AttributeModifierList list = Item::getItemAttributeModifiers();
    list.push_back(std::make_pair(
        SharedMonsterAttributes::attackDamage->getAttributeUnlocalizedName(),
        AttributeModifier(field_111210_e, "Weapon modifier", static_cast<double>(weaponDamage), 0)));
    return list;
}

bool ItemSword::isFull3D() {
    return true;
}

bool ItemSword::canHarvestBlock(Block* block) {
    return block->blockID == Block::web->blockID;
}

EnumAction ItemSword::getItemUseAction(ItemStack*) { return EnumAction::block; }
int ItemSword::getMaxItemUseDuration(ItemStack*) { return 72000; }
ItemStack* ItemSword::onItemRightClick(ItemStack* itemstack, World*, EntityPlayer* entityplayer) { entityplayer->setItemInUse(itemstack, getMaxItemUseDuration(itemstack)); return itemstack; }
int ItemSword::getItemEnchantability() { return EnumToolMaterialHelper::getEnchantability(toolMaterial); }

bool ItemSword::getIsRepairable(ItemStack* stack1, ItemStack* stack2)
{
    if (stack2 != nullptr && EnumToolMaterialHelper::getToolCraftingMaterial(toolMaterial) == stack2->itemID)
    {
        return true;
    }
    return Item::getIsRepairable(stack1, stack2);
}
