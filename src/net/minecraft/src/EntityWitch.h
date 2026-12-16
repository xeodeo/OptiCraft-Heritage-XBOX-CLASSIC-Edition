#pragma once

#include "EntityMob.h"
#include "IRangedAttackMob.h"
#include "ItemStack.h"

class World;
class EntityLivingBase;
class DamageSource;

// net.minecraft.src.EntityWitch
class EntityWitch : public EntityMob, public IRangedAttackMob
{
public:
	explicit EntityWitch(World *world);
	~EntityWitch() override;

	void entityInit() override;
	void applyEntityAttributes() override;
	bool isAIEnabled() override { return true; }
	float getSpeedModifier() override;

	void setAggressive(bool flag);
	bool getAggressive() const;

	void onLivingUpdate() override;
	void handleHealthUpdate(byte_t byte0) override;

	void attackEntityWithRangedAttack(EntityLivingBase *target, float distanceFactor) override;

	ItemStack *getHeldItem() override;
	const char *getEntityTexture() override { return "/mob/villager/witch.png"; }

protected:
	jstring getLivingSound() override { return "mob.witch.idle"; }
	jstring getHurtSound() override { return "mob.witch.hurt"; }
	jstring getDeathSound() override { return "mob.witch.death"; }

	float applyPotionDamageCalculations(const DamageSource &source, float damage) override;
	void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;

private:
	int_t witchAttackTimer = 0;
	ItemStack *heldPotion = nullptr;
};
