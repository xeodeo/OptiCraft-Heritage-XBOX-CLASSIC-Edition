#pragma once

#include "EntityAgeable.h"

class World;
class NBTTagCompound;
class EntityPlayer;
class ItemStack;

// net.minecraft.src.EntityAnimal
class EntityAnimal : public EntityAgeable
{
public:
	explicit EntityAnimal(World *world);

	bool isAnimal() const override { return true; }
	void onLivingUpdate() override;
	bool attackEntityFrom(Entity *entity, float damage) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	bool getCanSpawnHere() override;
	int_t getTalkInterval() override { return 120; }
	bool interact(EntityPlayer *entityplayer) override;
	// Java 1.6.4 EntityAnimal.handleHealthUpdate(18): love hearts sent by a 1.6.4 server when an
	// animal is fed (single player still draws them in interact()).
	void handleHealthUpdate(byte_t state) override;

	EntityAgeable *createChild(EntityAgeable *other) override { return spawnBabyAnimal(dynamic_cast<EntityAnimal *>(other)); }
	virtual EntityAnimal *spawnBabyAnimal(EntityAnimal *mate);
	virtual bool isWheat(ItemStack *itemstack) const;
	bool isInLove() const;
	// from Mojang 1.16.5 Animal.setInLove / getInLoveTime (Brain mobs breed through AnimalMakeLove).
	void setInLove(int_t ticks) { inLove = ticks; }
	int_t getInLove() const { return inLove; }
	void resetInLove();
	virtual bool canMateWith(EntityAnimal *mate) const;

protected:
	void updateAITick() override;
	void attackEntity(Entity *entity, float distance) override;
	void attackBlockedEntity(Entity *entity, float distance) override;
	Entity *findPlayerToAttack() override;
	float getBlockPathWeight(int_t i, int_t j, int_t k) override;
	bool canDespawn() override;
	int_t getExperiencePoints(EntityPlayer *player) override;

private:
	void procreate(EntityAnimal *mate);

	int_t inLove;
	int_t breeding;
};
