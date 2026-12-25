#pragma once
#include "Enchantment.h"
// Java 1.7.10 EnchantmentFishingSpeed (Lure, id 62): fishing rods only, levels 1-3.
class EnchantmentFishingSpeed : public Enchantment
{
public:
    EnchantmentFishingSpeed(int id, int weight, EnumEnchantmentType type);
    int getMinEnchantability(int level) const override;
    int getMaxEnchantability(int level) const override;
    int getMaxLevel() const override;
};
