#pragma once

#include "EntityThrowable.h"

class MovingObjectPosition;
class EntityLivingBase;

// net.minecraft.src.EntityEnderPearl
class EntityEnderPearl : public EntityThrowable
{
public:
    explicit EntityEnderPearl(World *world);
    EntityEnderPearl(World *world, EntityLivingBase *thrower);
    EntityEnderPearl(World *world, double x, double y, double z);

protected:
    void onImpact(MovingObjectPosition *hit) override;
};
