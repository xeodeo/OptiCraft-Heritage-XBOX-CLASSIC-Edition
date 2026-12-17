#include "EntityAIOwnerHurtTarget.h"

#include "EntityLiving.h"
#include "EntityTameable.h"
#include "World.h"

EntityAIOwnerHurtTarget::EntityAIOwnerHurtTarget(EntityTameable *entity)
	: EntityAITarget(entity, 32.0f, false), tameable(entity), ownerTargetEntityId(-1), lastOwnerStamp(0)
{
	setMutexBits(1);
}

EntityLivingBase *EntityAIOwnerHurtTarget::resolveOwnerTarget() const
{
	if (tameable == nullptr || tameable->worldObj == nullptr || ownerTargetEntityId < 0)
		return nullptr;
	return EntityLivingBase::asLivingBase(tameable->worldObj->getEntityByID(ownerTargetEntityId));
}

bool EntityAIOwnerHurtTarget::shouldExecute()
{
	ownerTargetEntityId = -1;
	if (tameable == nullptr || !tameable->isTamed())
		return false;
	EntityLivingBase *owner = tameable->getOwner();
	if (owner == nullptr)
		return false;
	EntityLivingBase *target = owner->getLastAttackingEntity();
	// Java 1.6.4: once per new hit (stamp), and only if the pet agrees (func_142018_a).
	if (owner->getLastAttackerTime() == lastOwnerStamp || !isSuitableTarget(target, false) || !tameable->func_142018_a(target, owner))
		return false;
	ownerTargetEntityId = target->entityId;
	return true;
}

void EntityAIOwnerHurtTarget::startExecuting()
{
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(resolveOwnerTarget());
	if (EntityLivingBase *owner = tameable != nullptr ? tameable->getOwner() : nullptr)
		lastOwnerStamp = owner->getLastAttackerTime();
	EntityAITarget::startExecuting();
}
