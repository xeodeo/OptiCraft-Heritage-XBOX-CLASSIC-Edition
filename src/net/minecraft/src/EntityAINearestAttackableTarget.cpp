#include "EntityAINearestAttackableTarget.h"

#include <algorithm>
#include <vector>

#include "Entity.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "World.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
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

EntityLivingBase *EntityAINearestAttackableTarget::resolveTarget() const
{
	if (taskOwner == nullptr || taskOwner->worldObj == nullptr || targetEntityId < 0)
		return nullptr;
	return EntityLivingBase::asLivingBase(taskOwner->worldObj->getEntityByID(targetEntityId));
}

bool EntityAINearestAttackableTarget::shouldExecute()
{
	targetEntityId = -1;
	if (taskOwner == nullptr || taskOwner->worldObj == nullptr || targetClass == nullptr)
		return false;
	if (targetChance > 0 && taskOwner->getRNG().nextInt(targetChance) != 0)
		return false;
#if PLATFORM_XBOX || PLATFORM_PS2
	// When targetChance == 0 (e.g. EntityWither's 30-block scan for any non-undead
	// EntityLiving), vanilla scans a 60x8x60 AABB + stable_sort every tick while idle.
	// Back off 4 ticks (~0.2 s) only after an empty scan; resetTask clears it immediately.
	if (targetChance == 0 && emptyScanCooldown > 0)
	{
		--emptyScanCooldown;
		return false;
	}
#endif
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
	std::vector<EntityLivingBase *> candidates;
	candidates.reserve(source.size());
	for (Entity *entity : source)
	{
		EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
		if (living != nullptr && (entitySelector == nullptr || entitySelector(living)))
			candidates.push_back(living);
	}
	std::stable_sort(candidates.begin(), candidates.end(), [this](EntityLivingBase *left, EntityLivingBase *right)
	{
		return taskOwner->getDistanceSqToEntity(left) < taskOwner->getDistanceSqToEntity(right);
	});
	bool foundTarget = false;
	for (EntityLivingBase *candidate : candidates)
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
	if (foundTarget)
	{
		emptyScanCooldown = 0;
	}
#if PLATFORM_XBOX || PLATFORM_PS2
	else if (targetChance == 0)
	{
		emptyScanCooldown = 4;
	}
#endif
	return foundTarget;
}

void EntityAINearestAttackableTarget::startExecuting()
{
	emptyScanCooldown = 0;
	if (taskOwner != nullptr)
		taskOwner->setAttackTarget(resolveTarget());
	EntityAITarget::startExecuting();
}

void EntityAINearestAttackableTarget::resetTask()
{
	emptyScanCooldown = 0;
	EntityAITarget::resetTask();
}
