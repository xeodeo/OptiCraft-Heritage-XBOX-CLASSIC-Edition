#pragma once

#include "EntityLiving.h"

class EntityDragonPart;
class DamageSource;

// net.minecraft.src.EntityDragonBase
class EntityDragonBase : public EntityLiving
{
public:
    explicit EntityDragonBase(World *world, int_t maxHealth = 100);

    void applyEntityAttributes() override;
    virtual bool attackEntityFromPart(EntityDragonPart *part, const DamageSource &source, float damage);
    bool attackEntityFrom(const DamageSource &source, float damage) override;

protected:
    bool superAttackFrom(const DamageSource &source, float damage);
    int_t dragonMaxHealth;
};
