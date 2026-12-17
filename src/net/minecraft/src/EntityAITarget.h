#pragma once

#include "EntityAIBase.h"
#include "java/Type.h"

class EntityLiving;
class EntityLivingBase;

// net.minecraft.src.EntityAITarget
class EntityAITarget : public EntityAIBase
{
public:
	EntityAITarget(EntityLiving *owner, float targetDistance, bool shouldCheckSight);
	EntityAITarget(EntityLiving *owner, float targetDistance, bool shouldCheckSight, bool nearbyOnly);

	bool continueExecuting() override;
	void startExecuting() override;
	void resetTask() override;

protected:
	bool isSuitableTarget(EntityLivingBase *target, bool includeInvulnerablePlayers);
	bool func_48376_a(EntityLivingBase *target, bool includeInvulnerablePlayers);
	// Java 1.6.4 EntityAITarget.getTargetDistance: the owner's followRange attribute (zombie 40,
	// others 16-32, plus the "Random spawn bonus"), 16 if it has none.
	double getTargetDistance() const;

	EntityLiving *taskOwner;
	// 1.5.2 constructor distance. Since 1.6.4 the search/keep range is getTargetDistance();
	// kept only so the 1.5.2-style constructors still compile unchanged.
	float targetDistance;
	bool shouldCheckSight;

private:
	bool canEasilyReach(EntityLivingBase *target);

	bool nearbyOnly;
	int_t targetSearchStatus;
	int_t targetSearchDelay;
	int_t unseenTicks;
};
