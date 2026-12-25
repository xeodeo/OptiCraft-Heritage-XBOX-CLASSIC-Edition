#include "EntityAIAttackOnCollide.h"

#include <algorithm>

#include "EntityLiving.h"
#include "EntityLookHelper.h"
#include "EntitySenses.h"
#include "MathHelper.h"
#include "PathEntity.h"
#include "PathNavigate.h"
#include "World.h"

EntityAIAttackOnCollide::EntityAIAttackOnCollide(EntityLiving *owner, const std::type_info &targetType, float speed, bool rememberTarget)
	: EntityAIAttackOnCollide(owner, speed, rememberTarget)
{
	classTarget = &targetType;
}

EntityAIAttackOnCollide::EntityAIAttackOnCollide(EntityLiving *owner, float speed, bool rememberTarget)
	: worldObj(owner != nullptr ? owner->worldObj : nullptr), attacker(owner), classTarget(nullptr), targetEntityId(-1),
	  attackTick(0), speedTowardsTarget(speed), longMemory(rememberTarget), pendingPath(nullptr), delayCounter(0)
{
	setMutexBits(3);
}

EntityAIAttackOnCollide::~EntityAIAttackOnCollide()
{
	delete pendingPath;
}

EntityLivingBase *EntityAIAttackOnCollide::resolveTarget() const
{
	if (worldObj == nullptr || targetEntityId < 0)
		return nullptr;
	return EntityLivingBase::asLivingBase(worldObj->getEntityByID(targetEntityId));
}

bool EntityAIAttackOnCollide::matchesTargetType(EntityLivingBase *target) const
{
	return target != nullptr && (classTarget == nullptr || target->isAssignableTo(*classTarget));
}

bool EntityAIAttackOnCollide::shouldExecute()
{
	delete pendingPath;
	pendingPath = nullptr;
	targetEntityId = -1;
	if (attacker == nullptr || attacker->getNavigator() == nullptr)
		return false;
	EntityLivingBase *target = attacker->getAttackTarget();
	if (!matchesTargetType(target))
		return false;
	pendingPath = attacker->getNavigator()->getPathToEntityLiving(target);
	if (pendingPath == nullptr)
		return false;
	targetEntityId = target->entityId;
	return true;
}

bool EntityAIAttackOnCollide::continueExecuting()
{
	if (attacker == nullptr || attacker->getNavigator() == nullptr)
		return false;
	EntityLivingBase *target = resolveTarget();
	if (attacker->getAttackTarget() == nullptr || target == nullptr || !target->isEntityAlive())
		return false;
	if (!longMemory)
		return !attacker->getNavigator()->noPath();
	return attacker->isWithinHomeDistance(MathHelper::floor_double(target->posX), MathHelper::floor_double(target->posY), MathHelper::floor_double(target->posZ));
}

void EntityAIAttackOnCollide::startExecuting()
{
	if (attacker == nullptr || attacker->getNavigator() == nullptr)
		return;
	if (pendingPath != nullptr)
	{
		attacker->getNavigator()->setPath(pendingPath, speedTowardsTarget);
		pendingPath = nullptr;
	}
	delayCounter = 0;
}

void EntityAIAttackOnCollide::resetTask()
{
	delete pendingPath;
	pendingPath = nullptr;
	targetEntityId = -1;
	if (attacker != nullptr && attacker->getNavigator() != nullptr)
		attacker->getNavigator()->clearPathEntity();
}

void EntityAIAttackOnCollide::updateTask()
{
	EntityLivingBase *target = resolveTarget();
	if (attacker == nullptr || target == nullptr)
		return;
	if (attacker->getLookHelper() != nullptr)
		attacker->getLookHelper()->setLookPositionWithEntity(target, 30.0f, 30.0f);
	// Java 1.7.10 EntityAIAttackOnCollide.java:80-113: re-path only when the target moved a block
	// (or 5 %), and less often far away or after a failed path -- fewer A* searches per mob, which
	// also helps the Xbox CPU. The swing check is attackTick <= 20 (every tick, the target's
	// 10-tick hurt immunity is the real limit) and the reach adds the target's width.
	EntitySenses *senses = attacker->getEntitySenses();
	const double distSq = target->boundingBox != nullptr
		? attacker->getDistanceSq(target->posX, target->boundingBox->minY, target->posZ) : 1.0e30;
	const double reach = (double)(attacker->width * 2.0f * attacker->width * 2.0f + target->width);
	--delayCounter;
	if ((longMemory || (senses != nullptr && senses->canSee(target))) && delayCounter <= 0 && target->boundingBox != nullptr &&
		((lastTargetX == 0.0 && lastTargetY == 0.0 && lastTargetZ == 0.0) ||
		 target->getDistanceSq(lastTargetX, lastTargetY, lastTargetZ) >= 1.0 ||
		 attacker->getRNG().nextFloat() < 0.05f))
	{
		lastTargetX = target->posX;
		lastTargetY = target->boundingBox->minY;
		lastTargetZ = target->posZ;
		delayCounter = 4 + attacker->getRNG().nextInt(7);
		if (distSq > 1024.0)
			delayCounter += 10;
		else if (distSq > 256.0)
			delayCounter += 5;
		if (attacker->getNavigator() == nullptr || !attacker->getNavigator()->tryMoveToEntityLiving(target, speedTowardsTarget))
			delayCounter += 15;
	}
	attackTick = std::max(attackTick - 1, 0);
	if (distSq <= reach && attackTick <= 20)
	{
		attackTick = 20;
		// Java also swings the held item here; the engine has no swing animation for mobs.
		attacker->attackEntityAsMob(target);
	}
}
