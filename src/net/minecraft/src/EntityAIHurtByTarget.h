#pragma once

#include "EntityAITarget.h"

// net.minecraft.src.EntityAIHurtByTarget
class EntityAIHurtByTarget : public EntityAITarget
{
public:
	EntityAIHurtByTarget(EntityLiving *owner, bool callsForHelp);

	bool shouldExecute() override;
	void startExecuting() override;

private:
	bool callsForHelp;
	// Java 1.6.4 field_142052_b: revenge stamp already acted on, so one hit = one retarget.
	int_t lastRevengeTick;
};
