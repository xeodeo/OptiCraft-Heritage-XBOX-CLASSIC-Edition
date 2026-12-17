#pragma once

#include "EntityAITarget.h"

class EntityTameable;

// net.minecraft.src.EntityAIOwnerHurtTarget
class EntityAIOwnerHurtTarget : public EntityAITarget
{
public:
	explicit EntityAIOwnerHurtTarget(EntityTameable *tameable);

	bool shouldExecute() override;
	void startExecuting() override;

private:
	EntityLivingBase *resolveOwnerTarget() const;

	EntityTameable *tameable;
	int_t ownerTargetEntityId;
	// Java 1.6.4 field_142050_e / field_142051_e: owner's hit stamp already answered.
	int_t lastOwnerStamp;
};
