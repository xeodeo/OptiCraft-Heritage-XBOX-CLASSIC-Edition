#include "EntityAITarget.h"

#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "EntitySenses.h"
#include "EntityTameable.h"
#include "MathHelper.h"
#include "PathEntity.h"
#include "PathNavigate.h"
#include "PathPoint.h"
#include "PlayerCapabilities.h"
#include "SharedMonsterAttributes.h"
#include "AttributeInstance.h"
#include "java/Arithmetic.h"

EntityAITarget::EntityAITarget(EntityLiving *owner, float distance, bool checkSight)
	: EntityAITarget(owner, distance, checkSight, false)
{
}

EntityAITarget::EntityAITarget(EntityLiving *owner, float distance, bool checkSight, bool onlyNearby)
	: taskOwner(owner), targetDistance(distance), shouldCheckSight(checkSight), nearbyOnly(onlyNearby),
	  targetSearchStatus(0), targetSearchDelay(0), unseenTicks(0)
{
}

bool EntityAITarget::continueExecuting()
{
	if (taskOwner == nullptr)
		return false;
	EntityLivingBase *target = taskOwner->getAttackTarget();
	if (target == nullptr || !target->isEntityAlive())
		return false;
	const double range = getTargetDistance();
	if (taskOwner->getDistanceSqToEntity(target) > range * range)
		return false;
	if (shouldCheckSight)
	{
		EntitySenses *senses = taskOwner->getEntitySenses();
		if (senses == nullptr || !senses->canSee(target))
		{
			if (++unseenTicks > 60)
				return false;
		}
		else
		{
			unseenTicks = 0;
		}
	}
	// Java 1.7.10 EntityAITarget.java:53: never keep chasing a player in creative.
	if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(target))
		if (player->capabilities.isCreativeMode)
			return false;
	return true;
}

double EntityAITarget::getTargetDistance() const
{
	// Java 1.6.4 EntityAITarget.java:45-48.
	AttributeInstance *range = taskOwner != nullptr ? taskOwner->getEntityAttribute(SharedMonsterAttributes::followRange) : nullptr;
	return range == nullptr ? 16.0 : range->getAttributeValue();
}

void EntityAITarget::startExecuting()
{
	targetSearchStatus = 0;
	targetSearchDelay = 0;
	unseenTicks = 0;
}

void EntityAITarget::resetTask()
{
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(nullptr);
}

bool EntityAITarget::isSuitableTarget(EntityLivingBase *target, bool includeInvulnerablePlayers)
{
	if (taskOwner == nullptr || target == nullptr || target == taskOwner || !target->isEntityAlive())
		return false;
	if (target->boundingBox == nullptr || taskOwner->boundingBox == nullptr)
		return false;
	if (!taskOwner->canAttackEntity(target))
		return false;
	EntityTameable *tameableOwner = dynamic_cast<EntityTameable *>(taskOwner);
	if (tameableOwner != nullptr && !tameableOwner->getOwnerName().empty())
	{
		// Java 1.6.4 (EntityOwnable): only pets of the SAME owner are spared; 1.5.2 spared any tamed pet.
		EntityTameable *tameableTarget = dynamic_cast<EntityTameable *>(target);
		if (tameableTarget != nullptr && tameableOwner->getOwnerName() == tameableTarget->getOwnerName())
			return false;
		if (target == tameableOwner->getOwner())
			return false;
	}
	else
	{
		EntityPlayer *player = dynamic_cast<EntityPlayer *>(target);
		if (player != nullptr && !includeInvulnerablePlayers && player->capabilities.disableDamage)
			return false;
	}
	if (!taskOwner->isWithinHomeDistance(MathHelper::floor_double(target->posX), MathHelper::floor_double(target->posY), MathHelper::floor_double(target->posZ)))
		return false;
	if (shouldCheckSight)
	{
		EntitySenses *senses = taskOwner->getEntitySenses();
		if (senses == nullptr || !senses->canSee(target))
			return false;
	}
	if (nearbyOnly)
	{
		if (--targetSearchDelay <= 0)
			targetSearchStatus = 0;
		if (targetSearchStatus == 0)
			targetSearchStatus = canEasilyReach(target) ? 1 : 2;
		if (targetSearchStatus == 2)
			return false;
	}
	return true;
}

bool EntityAITarget::func_48376_a(EntityLivingBase *target, bool includeInvulnerablePlayers)
{
	return isSuitableTarget(target, includeInvulnerablePlayers);
}

bool EntityAITarget::canEasilyReach(EntityLivingBase *target)
{
	if (taskOwner == nullptr || target == nullptr || taskOwner->getNavigator() == nullptr)
		return false;
	targetSearchDelay = 10 + taskOwner->getRNG().nextInt(5);
	PathEntity *path = taskOwner->getNavigator()->getPathToEntityLiving(target);
	if (path == nullptr)
		return false;
	PathPoint *finalPoint = path->getFinalPathPoint();
	bool reachable = false;
	if (finalPoint != nullptr)
	{
		int_t dx = JavaArithmetic::intSub(finalPoint->xCoord, MathHelper::floor_double(target->posX));
		int_t dz = JavaArithmetic::intSub(finalPoint->zCoord, MathHelper::floor_double(target->posZ));
		int_t distanceSquared = JavaArithmetic::intAdd(
			JavaArithmetic::intMul(dx, dx), JavaArithmetic::intMul(dz, dz));
		reachable = (double)distanceSquared <= 2.25;
	}
	delete path;
	return reachable;
}
