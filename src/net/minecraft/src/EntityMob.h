#pragma once

#include "EntityCreature.h"
#include "IMob.h"

class World;
class Entity;
class NBTTagCompound;
class DamageSource;

// net.minecraft.src.EntityMob
class EntityMob : public EntityCreature, public IMob
{
public:
	explicit EntityMob(World *world);

	bool isMob() const override { return true; }
	// Java 1.7.10 EntityMob.java:171 (func_146066_aG): baby hostile mobs drop loot and experience.
	bool shouldDropExperience() override { return true; }
	void onLivingUpdate() override;
	void onUpdate() override;
	bool attackEntityFrom(Entity *entity, float damage) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	bool attackEntityAsMob(Entity *target) override;
	// Legacy helper kept for non-1.6.4 subclasses; vanilla mobs now configure SharedMonsterAttributes::attackDamage.
	virtual int_t getAttackStrength(Entity *entity) { (void)entity; return attackStrength; }
	void writeEntityToNBT(NBTTagCompound *tag) override { EntityCreature::writeEntityToNBT(tag); }
	void readEntityFromNBT(NBTTagCompound *tag) override { EntityCreature::readEntityFromNBT(tag); }
	bool getCanSpawnHere() override;

protected:
	void applyEntityAttributes() override;
	Entity *findPlayerToAttack() override;
	void attackEntity(Entity *entity, float distance) override;
	float getBlockPathWeight(int_t x, int_t y, int_t z) override;
	virtual bool isValidLightLevel();

	int_t attackStrength;
};
