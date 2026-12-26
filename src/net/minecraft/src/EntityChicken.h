#pragma once

#include "EntityAnimal.h"

class World;
class NBTTagCompound;

// net.minecraft.src.EntityChicken
class EntityChicken : public EntityAnimal
{
public:
	explicit EntityChicken(World *world);

	bool isAIEnabled() override;
	void applyEntityAttributes() override;
	void onLivingUpdate() override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void updateRiderPosition() override;
	// Java 1.7.10 EntityChicken.func_152116_bZ / func_152117_i: carries a baby zombie. Lays
	// no eggs, gives 10 xp and despawns like a monster once its rider is gone.
	bool isChickenJockey() const { return chickenJockey; }
	void setChickenJockey(bool value) { chickenJockey = value; }
	EntityAnimal *spawnBabyAnimal(EntityAnimal *mate) override;
	bool isWheat(ItemStack *itemstack) const override;

protected:
	void fall(float f) override { (void)f; }
	jstring getLivingSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDropItemId() override;
	void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
	int_t getExperiencePoints(EntityPlayer *player) override;
	bool canDespawn() override;

public:
	bool field_753_a;
	float field_752_b;
	float destPos;
	float field_757_d;
	float field_756_e;
	float field_755_h;
	int_t timeUntilNextEgg;

private:
	bool chickenJockey = false;
};
