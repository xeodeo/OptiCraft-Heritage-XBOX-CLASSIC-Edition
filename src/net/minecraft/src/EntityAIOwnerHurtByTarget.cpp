#include "EntityAIOwnerHurtByTarget.h"

#include "EntityLiving.h"
#include "EntityTameable.h"
#include "World.h"

EntityAIOwnerHurtByTarget::EntityAIOwnerHurtByTarget(EntityTameable *entity)
	: EntityAITarget(entity, 32.0f, false), tameable(entity), ownerTargetEntityId(-1), lastOwnerStamp(0)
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
	if (owner == nullptr)
		return false;
	EntityLivingBase *target = owner->getAITarget();
	// Java 1.6.4: once per new hit (stamp), and only if the pet agrees (func_142018_a).
	if (owner->getRevengeSetTick() == lastOwnerStamp || !isSuitableTarget(target, false) || !tameable->func_142018_a(target, owner))
		return false;
	ownerTargetEntityId = target->entityId;
	return true;
}

void EntityAIOwnerHurtByTarget::startExecuting()
{
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(resolveOwnerTarget());
	if (EntityLivingBase *owner = tameable != nullptr ? tameable->getOwner() : nullptr)
		lastOwnerStamp = owner->getRevengeSetTick();
	EntityAITarget::startExecuting();
}
