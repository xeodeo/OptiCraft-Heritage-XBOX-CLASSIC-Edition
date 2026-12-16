#pragma once

class EntityLivingBase;

// net.minecraft.src.IRangedAttackMob
class IRangedAttackMob
{
public:
	virtual ~IRangedAttackMob() = default;
	virtual void attackEntityWithRangedAttack(EntityLivingBase *target, float distanceFactor) = 0;
};
