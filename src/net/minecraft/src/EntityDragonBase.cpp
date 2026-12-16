#include "EntityDragonBase.h"

#include "AttributeInstance.h"
#include "DamageSource.h"
#include "SharedMonsterAttributes.h"

EntityDragonBase::EntityDragonBase(World *world, int_t maxHealth)
    : EntityLiving(world), dragonMaxHealth(maxHealth)
{
    applyEntityAttributes();
    setHealth(getMaxHealth());
}

void EntityDragonBase::applyEntityAttributes()
{
    EntityLiving::applyEntityAttributes();
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(static_cast<double>(dragonMaxHealth));
}

bool EntityDragonBase::attackEntityFromPart(EntityDragonPart *, const DamageSource &source, float damage)
{
    return attackEntityFrom(source, damage);
}

bool EntityDragonBase::attackEntityFrom(const DamageSource &, float)
{
    return false;
}

bool EntityDragonBase::superAttackFrom(const DamageSource &source, float damage)
{
    return EntityLiving::attackEntityFrom(source, damage);
}
