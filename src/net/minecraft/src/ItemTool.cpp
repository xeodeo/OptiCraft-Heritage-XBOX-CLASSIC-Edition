#include "ItemTool.h"
#include "ItemStack.h"
#include "Block.h"
#include "EntityLivingBase.h"
#include "SharedMonsterAttributes.h"

ItemTool::ItemTool(int i, int j, EnumToolMaterial enumtoolmaterial, Block** ablock, int numBlocks)
    : Item(i) {
    efficiencyOnProperMaterial = 4.0f;
    toolMaterial = enumtoolmaterial;
    blocksEffectiveAgainst = ablock;
    numBlocksEffectiveAgainst = numBlocks;
    maxStackSize = 1;
    setMaxDamage(EnumToolMaterialHelper::getMaxUses(enumtoolmaterial));
    efficiencyOnProperMaterial = EnumToolMaterialHelper::getEfficiencyOnProperMaterial(enumtoolmaterial);
    damageVsEntity = j + EnumToolMaterialHelper::getDamageVsEntity(enumtoolmaterial);
}

float ItemTool::getStrVsBlock(ItemStack* itemstack, Block* block) {
    for (int i = 0; i < numBlocksEffectiveAgainst; i++) {
        if (blocksEffectiveAgainst[i] == block) {
            return efficiencyOnProperMaterial;
        }
    }
    return 1.0f;
}

bool ItemTool::hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1) {
    itemstack->damageItem(2, entityliving1);
    return true;
}

bool ItemTool::onBlockDestroyed(ItemStack* itemstack, int i, int j, int k, int l, EntityLivingBase* entityliving) {
    itemstack->damageItem(1, entityliving);
    return true;
}

int ItemTool::getDamageVsEntity(Entity* entity) {
    return damageVsEntity;
}

AttributeModifierList ItemTool::getItemAttributeModifiers() const {
    AttributeModifierList list = Item::getItemAttributeModifiers();
    list.push_back(std::make_pair(
        SharedMonsterAttributes::attackDamage->getAttributeUnlocalizedName(),
        AttributeModifier(field_111210_e, "Tool modifier", static_cast<double>(damageVsEntity), 0)));
    return list;
}

bool ItemTool::isFull3D() {
    return true;
}

int ItemTool::getItemEnchantability() { return EnumToolMaterialHelper::getEnchantability(toolMaterial); }

bool ItemTool::getIsRepairable(ItemStack* stack1, ItemStack* stack2)
{
    if (stack2 != nullptr && EnumToolMaterialHelper::getToolCraftingMaterial(toolMaterial) == stack2->itemID)
    {
        return true;
    }
    return Item::getIsRepairable(stack1, stack2);
}
