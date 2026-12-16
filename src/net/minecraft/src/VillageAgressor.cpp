#include "VillageAgressor.h"

#include "Entity.h"
#include "EntityLivingBase.h"
#include "World.h"

VillageAgressor::VillageAgressor(Village *village, EntityLivingBase *aggressor, int_t time)
    : entityId(aggressor != nullptr ? aggressor->entityId : -1), agressionTime(time), villageObj(village)
{
}

EntityLivingBase *VillageAgressor::resolve(World *world) const
{
    if (world == nullptr || entityId < 0)
        return nullptr;
    return dynamic_cast<EntityLivingBase *>(world->getEntityByID(entityId));
}

bool VillageAgressor::matches(const EntityLivingBase *entity) const
{
    return entity != nullptr && entityId == entity->entityId;
}
