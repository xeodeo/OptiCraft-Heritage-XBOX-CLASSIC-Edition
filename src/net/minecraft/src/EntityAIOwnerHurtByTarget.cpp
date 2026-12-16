#include "EntityAIOwnerHurtByTarget.h"

#include "EntityLiving.h"
#include "EntityTameable.h"
#include "World.h"

EntityAIOwnerHurtByTarget::EntityAIOwnerHurtByTarget(EntityTameable *entity)
	: EntityAITarget(entity, 32.0f, false), tameable(entity), ownerTargetEntityId(-1)
{
	setMutexBits(1);
}

EntityLivingBase *EntityAIOwnerHurtByTarget::resolveOwnerTarget() const
{
	if (tameable == nullptr || tameable->worldObj == nullptr || ownerTargetEntityId < 0)
		return nullptr;
	return EntityLivingBase::asLivingBase(tameable->worldObj->getEntityByID(ownerTargetEntityId));
}

bool EntityAIOwnerHurtByTarget::shouldExecute()
{
	ownerTargetEntityId = -1;
	if (tameable == nullptr || !tameable->isTamed())
		return false;
	EntityLivingBase *owner = tameable->getOwner();
	EntityLivingBase *target = owner != nullptr ? owner->getAITarget() : nullptr;
	if (!isSuitableTarget(target, false))
		return false;
	ownerTargetEntityId = target->entityId;
	return true;
}

void EntityAIOwnerHurtByTarget::startExecuting()
{
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(resolveOwnerTarget());
	EntityAITarget::startExecuting();
}
