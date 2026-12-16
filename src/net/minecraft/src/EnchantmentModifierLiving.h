#pragma once
#include "IEnchantmentModifier.h"
class EntityLivingBase;
class EnchantmentModifierLiving : public IEnchantmentModifier
{
public:
    void calculateModifier(Enchantment *enchantment, int level) override;
    int livingModifier = 0;
    EntityLivingBase *entityLiving = nullptr;
};
