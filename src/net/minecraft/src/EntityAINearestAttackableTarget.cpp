#include "EntityAINearestAttackableTarget.h"

#include <algorithm>
#include <vector>

#include "Entity.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "World.h"
#include "platform/Log.h"
#if MC_LOG_LEVEL > 0
#include "platform/PlatformCompat.h"
#endif

EntityAINearestAttackableTarget::EntityAINearestAttackableTarget(EntityLiving *owner, const std::type_info &targetType,
	float distance, int_t chance, bool checkSight)
	: EntityAINearestAttackableTarget(owner, targetType, distance, chance, checkSight, false)
{
}

EntityAINearestAttackableTarget::EntityAINearestAttackableTarget(EntityLiving *owner, const std::type_info &targetType,
	float distance, int_t chance, bool checkSight, bool nearbyOnly)
	: EntityAITarget(owner, distance, checkSight, nearbyOnly), targetClass(&targetType), targetChance(chance), targetEntityId(-1)
{
	setMutexBits(1);
}

EntityAINearestAttackableTarget::EntityAINearestAttackableTarget(EntityLiving *owner, const std::type_info &targetType,
	float distance, int_t chance, bool checkSight, bool nearbyOnly, EntitySelector selector)
	: EntityAINearestAttackableTarget(owner, targetType, distance, chance, checkSight, nearbyOnly)
{
	entitySelector = selector;
}

EntityLiving *EntityAINearestAttackableTarget::resolveTarget() const
{
	if (taskOwner == nullptr || taskOwner->worldObj == nullptr || targetEntityId < 0)
		return nullptr;
	return dynamic_cast<EntityLiving *>(taskOwner->worldObj->getEntityByID(targetEntityId));
}

bool EntityAINearestAttackableTarget::shouldExecute()
{
	targetEntityId = -1;
	if (taskOwner == nullptr || taskOwner->worldObj == nullptr || targetClass == nullptr)
		return false;
	if (targetChance > 0 && taskOwner->getRNG().nextInt(targetChance) != 0)
		return false;
	if (*targetClass == typeid(EntityPlayer))
	{
		EntityPlayer *player = taskOwner->worldObj->getClosestVulnerablePlayerToEntity(taskOwner, (double)targetDistance);
		if ((entitySelector == nullptr || entitySelector(player)) && isSuitableTarget(player, false))
		{
			targetEntityId = player->entityId;
			return true;
		}
		return false;
	}

#if MC_LOG_LEVEL > 0
	const uint64_t scanStartUs = PlatformCompat::getMonotonicMicros();
#endif
	const std::vector<Entity *> &source = taskOwner->worldObj->getEntitiesWithinAABB(*targetClass,
		taskOwner->boundingBox->expand((double)targetDistance, 4.0, (double)targetDistance));
	std::vector<EntityLiving *> candidates;
	candidates.reserve(source.size());
	for (Entity *entity : source)
	{
		EntityLiving *living = dynamic_cast<EntityLiving *>(entity);
		if (living != nullptr && (entitySelector == nullptr || entitySelector(living)))
			candidates.push_back(living);
	}
	std::stable_sort(candidates.begin(), candidates.end(), [this](EntityLiving *left, EntityLiving *right)
	{
		return taskOwner->getDistanceSqToEntity(left) < taskOwner->getDistanceSqToEntity(right);
	});
	bool foundTarget = false;
	for (EntityLiving *candidate : candidates)
	{
		if (isSuitableTarget(candidate, false))
		{
			targetEntityId = candidate->entityId;
			foundTarget = true;
			break;
		}
	}
#if MC_LOG_LEVEL > 0
	const uint64_t scanUs = PlatformCompat::getMonotonicMicros() - scanStartUs;
	if (scanUs >= 2000)
	{
		MC_LOG_WARN("wither", "targetScan us=%llu dist=%.1f src=%zu cand=%zu found=%d\n",
			static_cast<unsigned long long>(scanUs), static_cast<double>(targetDistance),
			source.size(), candidates.size(), foundTarget ? 1 : 0);
	}
#endif
	return foundTarget;
}

void EntityAINearestAttackableTarget::startExecuting()
{
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(resolveTarget());
	EntityAITarget::startExecuting();
}
