#pragma once

#include "EntityMob.h"

#include <memory>

class World;
class NBTTagCompound;
class ItemStack;
class EntityLivingBase;
class EntityPlayer;
class DamageSource;
class EntityAIBreakDoor;

// net.minecraft.src.EntityZombie
class EntityZombie : public EntityMob
{
public:
	explicit EntityZombie(World *world);
	~EntityZombie() override;

	void onUpdate() override;
	void onLivingUpdate() override;
	bool isAIEnabled() override;
	void applyEntityAttributes() override;
	int_t getTotalArmorValue() const override;
	const char *getEntityTexture() override;
	bool isChild() override;
	void setChild(bool child);
	bool isVillager() const;
	void setVillager(bool villager);
	bool isConverting() const;
	void startConversion(int_t time);
	void initCreature() override;
	void onSpawnWithEgg(EntityLivingData &data) override;
	using EntityLiving::onSpawnWithEgg; // keep the no-data overload (Java onSpawnWithEgg(null))
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	using EntityMob::attackEntityFrom;
	bool canDespawn() override;
	// Java 1.6.4 EntityZombie.field_110186_bp: RangedAttribute "zombie.spawnReinforcements" (0..1),
	// description "Spawn Reinforcements Chance". Shared by every zombie, built on first use.
	static const class Attribute *spawnReinforcementsChance();
	bool interact(EntityPlayer *entityPlayer) override;
	void onKillEntity(EntityLivingBase *entityLiving) override;
	void handleHealthUpdate(byte_t byte0) override;
	bool attackEntityAsMob(Entity *entity) override;
	int_t getAttackStrength(Entity *entity) override;
	EnumCreatureAttribute getCreatureAttribute() const override;
	void writeEntityToNBT(NBTTagCompound *tag) override;
	void readEntityFromNBT(NBTTagCompound *tag) override;

protected:
	void entityInit() override;
	void addRandomArmor() override;
	jstring getLivingSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDropItemId() override;
	void dropRareDrop(int_t lootingRoll) override;
	void convertToVillager();
	int_t getConversionTimeBoost();

public:
	// Java 1.7.10 func_146072_bX / func_146070_a: only some zombies break doors (NBT CanBreakDoors).
	bool canBreakDoors() const { return breakDoors; }
	void setCanBreakDoors(bool value);

protected:
	int_t getExperiencePoints(EntityPlayer *player) override;

private:
	int_t conversionTime;
	bool breakDoors = false;
	std::unique_ptr<EntityAIBreakDoor> breakDoorTask;
};
