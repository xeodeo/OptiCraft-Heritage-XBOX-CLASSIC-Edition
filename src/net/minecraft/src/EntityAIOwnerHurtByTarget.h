#pragma once

#include "EntityAITarget.h"

class EntityTameable;

// net.minecraft.src.EntityAIOwnerHurtByTarget
class EntityAIOwnerHurtByTarget : public EntityAITarget
{
public:
	explicit EntityAIOwnerHurtByTarget(EntityTameable *tameable);

	bool shouldExecute() override;
	void startExecuting() override;

private:
	EntityLivingBase *resolveOwnerTarget() const;

	EntityTameable *tameable;
	int_t ownerTargetEntityId;
	// Java 1.6.4 field_142050_e / field_142051_e: owner's hit stamp already answered.
	int_t lastOwnerStamp;
};
