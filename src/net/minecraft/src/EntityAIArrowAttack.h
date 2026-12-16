#pragma once

#include "EntityAIBase.h"
#include "java/Type.h"

class EntityLiving;
class EntityLivingBase;
class IRangedAttackMob;
class World;

// net.minecraft.src.EntityAIArrowAttack
class EntityAIArrowAttack : public EntityAIBase
{
public:
	// Legacy 1.2.5 constructor
	EntityAIArrowAttack(EntityLiving *host, float moveSpeed, int_t rangedAttackId, int_t maxAttackTime);

	// 1.5.2 constructors
	EntityAIArrowAttack(IRangedAttackMob *host, float speed, int_t attackTime, float maxDistance);
	EntityAIArrowAttack(IRangedAttackMob *host, float speed, int_t minAttackTime, int_t maxAttackTime, float maxDistance);

	bool shouldExecute() override;
	bool continueExecuting() override;
	void resetTask() override;
	void updateTask() override;

private:
	EntityLivingBase *resolveTarget() const;
	void doRangedAttack(EntityLivingBase *target, double distanceSq);

	World *worldObj;
	EntityLiving *entityHost;
	IRangedAttackMob *rangedAttackEntityHost;
	int_t targetEntityId;
	int_t rangedAttackTime;
	float moveSpeed;
	int_t seeTime;
	int_t rangedAttackId;
	int_t minRangedAttackTime;
	int_t maxRangedAttackTime;
	float maxAttackDistance;
	float maxAttackDistanceSq;
	int_t pathRecalcTicks;
	double lastPathTargetX;
	double lastPathTargetY;
	double lastPathTargetZ;
	bool hasLastPathTarget;
};
