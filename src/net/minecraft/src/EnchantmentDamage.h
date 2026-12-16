#pragma once
#include "Enchantment.h"
class EnchantmentDamage : public Enchantment
{
public:
    EnchantmentDamage(int id, int weight, int damageType);
    int getMinEnchantability(int level) const override;
    int getMaxEnchantability(int level) const override;
    int getMaxLevel() const override;
    float calcModifierLiving(int level, EntityLivingBase *living) const override;
    std::string getName() const override;
    bool canApplyTogether(const Enchantment *other) const override;
    bool canApply(ItemStack *stack) const override;
    const int damageType;
};
