#pragma once

#include "EntityAITarget.h"

class EntityIronGolem;
class EntityLivingBase;

// net.minecraft.src.EntityAIDefendVillage
class EntityAIDefendVillage : public EntityAITarget
{
public:
	explicit EntityAIDefendVillage(EntityIronGolem *golem);

	bool shouldExecute() override;
	void startExecuting() override;

private:
	EntityLivingBase *resolveTarget() const;

	EntityIronGolem *ironGolem;
	int_t villageAggressorEntityId;
};
