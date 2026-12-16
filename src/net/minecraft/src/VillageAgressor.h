#pragma once

#include "java/Type.h"

class EntityLivingBase;
class Village;
class World;

// net.minecraft.src.VillageAgressor
class VillageAgressor
{
public:
    VillageAgressor(Village *village, EntityLivingBase *aggressor, int_t aggressionTime);

    EntityLivingBase *resolve(World *world) const;
    bool matches(const EntityLivingBase *entity) const;

    int_t entityId;
    int_t agressionTime;
    Village *villageObj;
};
