#include "EntityAIDefendVillage.h"

#include "EntityIronGolem.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "Village.h"
#include "World.h"

EntityAIDefendVillage::EntityAIDefendVillage(EntityIronGolem *golem)
	: EntityAITarget(golem, 16.0f, false, true), ironGolem(golem), villageAggressorEntityId(-1)
{
	setMutexBits(1);
}

EntityLivingBase *EntityAIDefendVillage::resolveTarget() const
{
	if (ironGolem == nullptr || ironGolem->worldObj == nullptr || villageAggressorEntityId < 0)
		return nullptr;
	return EntityLivingBase::asLivingBase(ironGolem->worldObj->getEntityByID(villageAggressorEntityId));
}

bool EntityAIDefendVillage::shouldExecute()
{
	villageAggressorEntityId = -1;
	if (ironGolem == nullptr)
		return false;
	Village *village = ironGolem->getVillage();
	if (village == nullptr)
		return false;
	EntityLivingBase *target = village->findNearestVillageAggressor(ironGolem);
	if (!isSuitableTarget(target, false))
	{
		// Java 1.5.2: now and then the golem also goes after a player the village dislikes.
		if (ironGolem->getRNG().nextInt(20) != 0)
			return false;
		target = village->findNearestPlayerWithNegativeReputation(ironGolem);
		if (!isSuitableTarget(target, false))
			return false;
	}
	villageAggressorEntityId = target->entityId;
	return true;
}

void EntityAIDefendVillage::startExecuting()
{
	EntityLivingBase *target = resolveTarget();
	if (ironGolem != nullptr)
		ironGolem->setAttackTarget(target);
	EntityAITarget::startExecuting();
}
