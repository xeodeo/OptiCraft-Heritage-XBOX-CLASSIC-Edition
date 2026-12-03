#pragma once

enum class EnumArmorMaterial
{
    CLOTH,
    CHAIN,
    IRON,
    GOLD,
    DIAMOND,
    COPPER,
    NETHERITE
};

namespace EnumArmorMaterialHelper
{
    int getDurability(EnumArmorMaterial material, int armorType);
    int getDamageReductionAmount(EnumArmorMaterial material, int armorType);
    int getEnchantability(EnumArmorMaterial material);
    int getArmorCraftingMaterial(EnumArmorMaterial material);
}
