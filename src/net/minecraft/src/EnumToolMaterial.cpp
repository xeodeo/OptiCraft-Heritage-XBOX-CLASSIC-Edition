#include "EnumToolMaterial.h"
#include "Block.h"
#include "Item.h"
#include "NewFeatures.h"

// From erluza 997144c6: COPPER and NETHERITE tool tiers.
int EnumToolMaterialHelper::getMaxUses(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return 59;
        case EnumToolMaterial::STONE: return 131;
        case EnumToolMaterial::IRON: return 250;
        case EnumToolMaterial::EMERALD: return 1561;
        case EnumToolMaterial::GOLD: return 32;
        case EnumToolMaterial::COPPER: return 190;
        case EnumToolMaterial::NETHERITE: return 2031;
        default: return 0;
    }
}

float EnumToolMaterialHelper::getEfficiencyOnProperMaterial(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return 2.0f;
        case EnumToolMaterial::STONE: return 4.0f;
        case EnumToolMaterial::IRON: return 6.0f;
        case EnumToolMaterial::EMERALD: return 8.0f;
        case EnumToolMaterial::GOLD: return 12.0f;
        case EnumToolMaterial::COPPER: return 5.0f;
        case EnumToolMaterial::NETHERITE: return 9.0f;
        default: return 0.0f;
    }
}

int EnumToolMaterialHelper::getDamageVsEntity(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return 0;
        case EnumToolMaterial::STONE: return 1;
        case EnumToolMaterial::IRON: return 2;
        case EnumToolMaterial::EMERALD: return 3;
        case EnumToolMaterial::GOLD: return 0;
        case EnumToolMaterial::COPPER: return 1;
        case EnumToolMaterial::NETHERITE: return 4;
        default: return 0;
    }
}

int EnumToolMaterialHelper::getHarvestLevel(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return 0;
        case EnumToolMaterial::STONE: return 1;
        case EnumToolMaterial::IRON: return 2;
        case EnumToolMaterial::EMERALD: return 3;
        case EnumToolMaterial::GOLD: return 0;
        case EnumToolMaterial::COPPER: return 1;
        case EnumToolMaterial::NETHERITE: return 4;
        default: return 0;
    }
}

int EnumToolMaterialHelper::getEnchantability(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return 15;
        case EnumToolMaterial::STONE: return 5;
        case EnumToolMaterial::IRON: return 14;
        case EnumToolMaterial::EMERALD: return 10;
        case EnumToolMaterial::GOLD: return 22;
        case EnumToolMaterial::COPPER: return 13;
        case EnumToolMaterial::NETHERITE: return 15;
        default: return 0;
    }
}

int EnumToolMaterialHelper::getToolCraftingMaterial(EnumToolMaterial material) {
    switch (material) {
        case EnumToolMaterial::WOOD: return (Block::planks != nullptr ? Block::planks->blockID : 5);
        case EnumToolMaterial::STONE: return (Block::cobblestone != nullptr ? Block::cobblestone->blockID : 4);
        case EnumToolMaterial::IRON: return (Item::ingotIron != nullptr ? Item::ingotIron->shiftedIndex : 265);
        case EnumToolMaterial::EMERALD: return (Item::diamond != nullptr ? Item::diamond->shiftedIndex : 264);
        case EnumToolMaterial::GOLD: return (Item::ingotGold != nullptr ? Item::ingotGold->shiftedIndex : 266);
        case EnumToolMaterial::COPPER: return NewFeatures::copperIngotItemId();
        case EnumToolMaterial::NETHERITE: return NewFeatures::netheriteIngotItemId();
        default: return 0;
    }
}
