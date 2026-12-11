#include "EntityAITempt.h"

#include <cmath>

#include "EntityCreature.h"
#include "EntityLookHelper.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "PathNavigate.h"
#include "World.h"
#include "MathHelper.h"
#include "platform/Log.h"

EntityAITempt::EntityAITempt(EntityCreature *entity, float speed, int_t itemId, bool scared)
	: temptedEntity(entity), moveSpeed(speed), targetX(0.0), targetY(0.0), targetZ(0.0), targetPitch(0.0), targetYaw(0.0),
	  temptingPlayerEntityId(-1), delayTemptCounter(0), running(false), breedingFood(itemId),
	  scaredByPlayerMovement(scared), oldAvoidsWater(false)
{
	setMutexBits(3);
}

EntityPlayer *EntityAITempt::resolvePlayer() const
{
	if (temptedEntity == nullptr || temptedEntity->worldObj == nullptr || temptingPlayerEntityId < 0)
		return nullptr;
	return dynamic_cast<EntityPlayer *>(temptedEntity->worldObj->getEntityByID(temptingPlayerEntityId));
}

bool EntityAITempt::playerHoldsTemptItem(EntityPlayer *player) const
{
	ItemStack *itemstack = player != nullptr ? player->getCurrentEquippedItem() : nullptr;
	return itemstack != nullptr && itemstack->itemID == breedingFood;
}

bool EntityAITempt::shouldExecute()
{
	if (temptedEntity == nullptr || temptedEntity->worldObj == nullptr)
		return false;
	if (delayTemptCounter > 0)
	{
		--delayTemptCounter;
		return false;
	}

	EntityPlayer *player = temptedEntity->worldObj->getClosestPlayerToEntity(temptedEntity, 10.0);
	if (!playerHoldsTemptItem(player))
	{
		temptingPlayerEntityId = -1;
		return false;
	}
	temptingPlayerEntityId = player->entityId;
	return true;
}

bool EntityAITempt::continueExecuting()
{
	EntityPlayer *player = resolvePlayer();
	if (temptedEntity == nullptr || player == nullptr || !player->isEntityAlive())
		return false;

	if (scaredByPlayerMovement)
	{
#if PLATFORM_XBOX || PLATFORM_PS2
		// Java/LCE give up the moment the player drifts 0.1 block or turns
		// 5 degrees. With an analog pad that is hard to hold: the console log
		// (11-12) showed tempts dropped at 0.13 blocks and 7.7 degrees while
		// the player was trying to stand still, so the ocelot never stayed
		// tempted long enough to take the fish. Allow a pad-sized wobble.
		const double maxMoveSq = 0.35 * 0.35;
		const tempt_math_t maxTurn = static_cast<tempt_math_t>(15.0);
#else
		const double maxMoveSq = 0.01;
		const tempt_math_t maxTurn = static_cast<tempt_math_t>(5.0);
#endif
		if (temptedEntity->getDistanceSqToEntity(player) < 36.0)
		{
			if (player->getDistanceSq(targetX, targetY, targetZ) > maxMoveSq)
			{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
				MC_LOG_INFO("ai", "tempt stopped: player moved %.3f\n", player->getDistanceSq(targetX, targetY, targetZ));
#endif
				return false;
			}
			const tempt_math_t pitchDelta = static_cast<tempt_math_t>(player->rotationPitch) - targetPitch;
			// The pad turns the camera without wrapping, so yaw can be any
			// multiple of 360 away from the stored one while facing the same
			// way; compare the wrapped difference.
			const tempt_math_t yawDelta = static_cast<tempt_math_t>(MathHelper::wrapAngleTo180_double(
				static_cast<double>(player->rotationYaw) - static_cast<double>(targetYaw)));
			if (std::fabs(pitchDelta) > maxTurn ||
				std::fabs(yawDelta) > maxTurn)
			{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
				MC_LOG_INFO("ai", "tempt stopped: player turned (pitch %.1f yaw %.1f)\n", (double)pitchDelta, (double)yawDelta);
#endif
				return false;
			}
		}
		else
		{
			targetX = player->posX;
			targetY = player->posY;
			targetZ = player->posZ;
		}
		targetPitch = static_cast<tempt_math_t>(player->rotationPitch);
		targetYaw = static_cast<tempt_math_t>(player->rotationYaw);
	}

	EntityPlayer *closest = temptedEntity->worldObj->getClosestPlayerToEntity(temptedEntity, 10.0);
	if (!playerHoldsTemptItem(closest))
	{
		temptingPlayerEntityId = -1;
		return false;
	}
	temptingPlayerEntityId = closest->entityId;
	return true;
}

void EntityAITempt::startExecuting()
{
	EntityPlayer *player = resolvePlayer();
	if (temptedEntity == nullptr || player == nullptr)
		return;
	targetX = player->posX;
	targetY = player->posY;
	targetZ = player->posZ;
	// Java leaves the stored look angles from the last run (or 0), so a
	// tempt that starts with the player already within 6 blocks fails its
	// first look check and backs off 5 s, again and again: the cat never
	// stays tempted long enough to take the fish (11-12). Start from the
	// player's current look instead.
	targetPitch = static_cast<tempt_math_t>(player->rotationPitch);
	targetYaw = static_cast<tempt_math_t>(player->rotationYaw);
	running = true;
	if (temptedEntity->getNavigator() != nullptr)
	{
		oldAvoidsWater = temptedEntity->getNavigator()->getAvoidsWater();
		temptedEntity->getNavigator()->setAvoidsWater(false);
	}
}

void EntityAITempt::resetTask()
{
	temptingPlayerEntityId = -1;
	if (temptedEntity != nullptr && temptedEntity->getNavigator() != nullptr)
	{
		temptedEntity->getNavigator()->clearPathEntity();
		temptedEntity->getNavigator()->setAvoidsWater(oldAvoidsWater);
	}
	delayTemptCounter = 100;
	running = false;
}

void EntityAITempt::updateTask()
{
	EntityPlayer *player = resolvePlayer();
	if (temptedEntity == nullptr || player == nullptr)
		return;
	if (temptedEntity->getLookHelper() != nullptr)
		temptedEntity->getLookHelper()->setLookPositionWithEntity(player, 30.0f, (float)temptedEntity->getVerticalFaceSpeed());
	if (temptedEntity->getNavigator() == nullptr)
		return;
	if (temptedEntity->getDistanceSqToEntity(player) < 6.25)
		temptedEntity->getNavigator()->clearPathEntity();
	else
		temptedEntity->getNavigator()->tryMoveToEntityLiving(player, moveSpeed);
}

bool EntityAITempt::isRunning() const
{
	return running;
}

bool EntityAITempt::func_48270_h() const
{
	return isRunning();
}
