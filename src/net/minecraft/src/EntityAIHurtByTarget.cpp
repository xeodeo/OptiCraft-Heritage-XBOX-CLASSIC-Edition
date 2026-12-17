#include "EntityAIHurtByTarget.h"

#include <vector>

#include "AxisAlignedBB.h"
#include "Entity.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "EntityTameable.h"
#include "scoreboard/ScorePlayerTeam.h"
#include "World.h"

EntityAIHurtByTarget::EntityAIHurtByTarget(EntityLiving *owner, bool notifyOthers)
	: EntityAITarget(owner, 16.0f, false), callsForHelp(notifyOthers), lastRevengeTick(0)
{
	setMutexBits(1);
}

// Java 1.6.4 EntityLivingBase.getTeam: players have their scoreboard team, tamed pets take the
// owner's (EntityTameable.getTeam), every other mob has none.
static ScorePlayerTeam *teamOf(EntityLivingBase *living)
{
	if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(living))
		return player->getTeam();
	if (EntityTameable *pet = dynamic_cast<EntityTameable *>(living))
	{
		if (pet->isTamed())
		{
			if (EntityPlayer *owner = dynamic_cast<EntityPlayer *>(pet->getOwner()))
				return owner->getTeam();
		}
	}
	return nullptr;
}

bool EntityAIHurtByTarget::shouldExecute()
{
	// Java 1.6.4: only a NEW hit (revenge stamp changed) retargets, and creative players are
	// not suitable (isSuitableTarget(..., false); 1.5.2 passed true).
	return taskOwner != nullptr && taskOwner->getRevengeSetTick() != lastRevengeTick
		&& isSuitableTarget(taskOwner->getAITarget(), false);
}

void EntityAIHurtByTarget::startExecuting()
{
	if (taskOwner == nullptr)
		return;
	EntityLivingBase *revengeTarget = taskOwner->getAITarget();
	taskOwner->setAttackTarget(revengeTarget);
	lastRevengeTick = taskOwner->getRevengeSetTick();
	if (callsForHelp && revengeTarget != nullptr && taskOwner->worldObj != nullptr && taskOwner->boundingBox != nullptr)
	{
		// Java 1.6.4: followRange around, 10 blocks up/down (1.5.2: 16 x 4).
		const double range = getTargetDistance();
		AxisAlignedBB *search = AxisAlignedBB::getBoundingBoxFromPool(taskOwner->posX, taskOwner->posY, taskOwner->posZ,
			taskOwner->posX + 1.0, taskOwner->posY + 1.0, taskOwner->posZ + 1.0)->expand(range, 10.0, range);
		ScorePlayerTeam *targetTeam = teamOf(revengeTarget);
		const std::vector<Entity *> &nearby = taskOwner->worldObj->getEntitiesWithinAABB(typeid(*taskOwner), search);
		for (Entity *entity : nearby)
		{
			EntityLiving *living = dynamic_cast<EntityLiving *>(entity);
			if (living == nullptr || living == taskOwner || living->getAttackTarget() != nullptr)
				continue;
			// Java 1.6.4 isOnSameTeam: a helper on the attacker's team stays out of it.
			ScorePlayerTeam *helperTeam = teamOf(living);
			if (helperTeam != nullptr && helperTeam == targetTeam)
				continue;
			living->setAttackTarget(revengeTarget);
		}
	}
	EntityAITarget::startExecuting();
}
