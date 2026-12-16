#include "EntityAIRunAroundLikeCrazy.h"

#include "EntityHorse.h"
#include "EntityPlayer.h"
#include "PathNavigate.h"
#include "RandomPositionGenerator.h"
#include "Vec3D.h"
#include "World.h"

EntityAIRunAroundLikeCrazy::EntityAIRunAroundLikeCrazy(EntityHorse *horse, float moveSpeed)
	: horseHost(horse), speed(moveSpeed), targetX(0.0), targetY(0.0), targetZ(0.0)
{
	setMutexBits(1);
}

bool EntityAIRunAroundLikeCrazy::shouldExecute()
{
	if (horseHost == nullptr || horseHost->isTame() || horseHost->riddenByEntity == nullptr)
		return false;
	Vec3D *target = RandomPositionGenerator::findRandomTarget(horseHost, 5, 4);
	if (target == nullptr)
		return false;
	targetX = target->xCoord;
	targetY = target->yCoord;
	targetZ = target->zCoord;
	return true;
}

void EntityAIRunAroundLikeCrazy::startExecuting()
{
	if (horseHost->getNavigator() != nullptr)
		horseHost->getNavigator()->tryMoveToXYZ(targetX, targetY, targetZ, speed);
}

bool EntityAIRunAroundLikeCrazy::continueExecuting()
{
	return horseHost->getNavigator() != nullptr && !horseHost->getNavigator()->noPath() &&
		horseHost->riddenByEntity != nullptr;
}

void EntityAIRunAroundLikeCrazy::updateTask()
{
	if (horseHost->getRNG().nextInt(50) != 0)
		return;
	Entity *rider = horseHost->riddenByEntity;
	if (rider == nullptr)
		return;
	if (rider->isPlayer())
	{
		const int temper = horseHost->getTemper();
		const int maxTemper = horseHost->getMaxTemper();
		if (maxTemper > 0 && horseHost->getRNG().nextInt(maxTemper) < temper)
		{
			horseHost->setTamedBy(static_cast<EntityPlayer *>(rider));
			horseHost->worldObj->setEntityState(horseHost, static_cast<byte_t>(7)); // hearts
			return;
		}
		horseHost->increaseTemper(5);
	}
	// Thrown off.
	rider->mountEntity(nullptr);
	horseHost->riddenByEntity = nullptr;
	horseHost->makeHorseRearWithSound();
	horseHost->worldObj->setEntityState(horseHost, static_cast<byte_t>(6)); // smoke
}
