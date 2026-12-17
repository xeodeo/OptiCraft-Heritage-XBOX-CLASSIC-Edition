#pragma once

#include "EntityZombie.h"

class World;
class Entity;
class NBTTagCompound;
class DamageSource;

// net.minecraft.src.EntityPigZombie
class EntityPigZombie : public EntityZombie
{
public:
	EntityPigZombie(World *world);

	static constexpr int_t CLASS_ID = 15;
	int_t getEntityClassID() const override { return CLASS_ID; }

	void onUpdate() override;
	const char *getEntityTexture() override;
	bool isAIEnabled() override;
	bool getCanSpawnHere() override;
	void onSpawnWithEgg(EntityLivingData &data) override;
	using EntityZombie::onSpawnWithEgg;
	bool interact(EntityPlayer *entityPlayer) override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;

protected:
	Entity *findPlayerToAttack() override;

public:
	void onLivingUpdate() override;
	void applyEntityAttributes() override;
	bool attackEntityFrom(Entity *entity, float i) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	int_t getAttackStrength(Entity *entity) override;

protected:
	void addRandomArmor() override;
	jstring getLivingSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDropItemId() override;
	void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
	void dropRareDrop(int_t lootingRoll) override;

public:
	ItemStack *getHeldItem() override;
	// Allows 1.16.5 Strider jockeys to hold warped_fungus_on_a_stick instead of default gold sword.
	void setHeldItemOverride(ItemStack *stack);

private:
	void becomeAngryAt(Entity *entity);

	int angerLevel;
	int randomSoundDelay;
	static ItemStack *defaultHeldItem;
};
