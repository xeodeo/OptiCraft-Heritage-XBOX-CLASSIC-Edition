#pragma once
#include "IEnchantmentModifier.h"
class EntityLivingBase;
class EnchantmentModifierLiving : public IEnchantmentModifier
{
public:
    void calculateModifier(Enchantment *enchantment, int level) override;
    // Java 1.6.4: float (Sharpness adds 1.25 per level).
    float livingModifier = 0.0f;
    EntityLivingBase *entityLiving = nullptr;
};
