#pragma once

#include "EntityMob.h"

class World;
class NBTTagCompound;
class DamageSource;
class EntityLightningBolt;
class Entity;

// net.minecraft.src.EntityCreeper
class EntityCreeper : public EntityMob
{
public:
	EntityCreeper(World *world);

	static constexpr int_t CLASS_ID = 5;
	int_t getEntityClassID() const override { return CLASS_ID; }

	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void onUpdate() override;
	bool isAIEnabled() override;
	bool attackEntityAsMob(Entity *target) override;
	void onDeath(Entity *entity) override;
	void onDeath(const DamageSource &source) override;
	bool getPowered();
	int_t getCreeperState();
	void setCreeperState(int_t state);
	float setCreeperFlashTime(float f);
	void onStruckByLightning(EntityLightningBolt *entitylightningbolt) override;
	bool interact(EntityPlayer *entityplayer) override;
	// Java 1.7.10 func_146078_ca / func_146079_cb: lit with flint and steel (watcher 18); an
	// ignited creeper stays primed until it explodes.
	bool isIgnited();
	void ignite();

	int_t timeSinceIgnited;
	int_t lastActiveTime;
	int_t fuseTime;
	int_t explosionRadius;

protected:
	void entityInit() override;
	void fall(float dist) override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDropItemId() override;

protected:
	void applyEntityAttributes() override;

};
