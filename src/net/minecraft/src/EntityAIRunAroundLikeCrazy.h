#pragma once

#include "EntityAIBase.h"

class EntityHorse;

// net.minecraft.src.EntityAIRunAroundLikeCrazy (Java 1.6.4): an untamed horse
// with someone on its back runs around; now and then it either accepts the
// rider (chance = temper / 100) or throws it off and gets a bit tamer.
class EntityAIRunAroundLikeCrazy : public EntityAIBase
{
public:
	EntityAIRunAroundLikeCrazy(EntityHorse *horse, float speed);

	bool shouldExecute() override;
	void startExecuting() override;
	bool continueExecuting() override;
	void updateTask() override;

private:
	EntityHorse *horseHost;
	float speed;
	double targetX;
	double targetY;
	double targetZ;
};
