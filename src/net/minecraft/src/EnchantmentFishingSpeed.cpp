#include "EnchantmentFishingSpeed.h"
EnchantmentFishingSpeed::EnchantmentFishingSpeed(int id, int weight, EnumEnchantmentType typeValue) : Enchantment(id, weight, typeValue)
{
    setName("fishingSpeed");
}
// EnchantmentFishingSpeed.java 1.7.10: same ranges as the loot bonus enchantments.
int EnchantmentFishingSpeed::getMinEnchantability(int level) const { return 15 + (level - 1) * 9; }
int EnchantmentFishingSpeed::getMaxEnchantability(int level) const { return Enchantment::getMinEnchantability(level) + 50; }
int EnchantmentFishingSpeed::getMaxLevel() const { return 3; }
