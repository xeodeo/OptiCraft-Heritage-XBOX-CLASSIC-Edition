#pragma once

#include "ChunkCoordinates.h"
#include "EntityAITasks.h"
#include "EntityLivingBase.h"
#include "EntityLivingData.h"

class EntityBodyHelper;
class EntityJumpHelper;
class EntityLookHelper;
class EntityMoveHelper;
class EntityPlayer;
class EntitySenses;
class Item;
class ItemStack;
class NBTTagCompound;
class PathNavigate;
class World;

// net.minecraft.src.EntityLiving (Java 1.6.4):
// AI-capable mob base class extending EntityLivingBase. Owns AI tasks, navigation/helpers,
// attack target, equipment/drop chances, despawn, and CustomName DataWatcher slots 10/11.
class EntityLiving : public EntityLivingBase
{
public:
	explicit EntityLiving(World *world);
	~EntityLiving() override;

	bool isLivingMob() const override { return true; }

	// entity as EntityLiving (mob), or nullptr when it is a player or non-living entity.
	static EntityLiving *asLiving(Entity *entity);

protected:
	void entityInit() override;
	void applyEntityAttributes() override;

public:
	EntityLookHelper *getLookHelper();
	EntityMoveHelper *getMoveHelper();
	EntityJumpHelper *getJumpHelper();
	PathNavigate *getNavigator();
	EntitySenses *getEntitySenses();
	EntitySenses *func_48090_aM();

	EntityLivingBase *getAttackTarget();
	virtual void setAttackTarget(EntityLivingBase *target);

	void setMoveForward(float value);
	void setAIMoveSpeed(float value) override;
	void func_48098_g(float value);
	float func_48101_aR() const;

	virtual void eatGrassBonus();
	virtual bool canAttackEntity(EntityLivingBase *target);
	virtual bool func_48100_a(const std::type_info &type) const;

	bool isWithinHomeDistanceCurrentPosition() const;
	bool isWithinHomeDistance(int_t x, int_t y, int_t z) const;
	void setHomeArea(int_t x, int_t y, int_t z, int_t radius);
	ChunkCoordinates getHomePosition() const;
	float getMaximumHomeDistance() const;
	void detachHome();
	bool hasHome() const;

	virtual int_t getVerticalFaceSpeed();
	virtual int_t getTalkInterval();
	virtual void playLivingSound();

	void onEntityUpdate() override;
	void spawnExplosionParticle();

protected:
	float updateBodyYaw(float targetYaw, float distanceMoved) override;
	virtual jstring getLivingSound();
	virtual int_t getDropItemId();
	void dropFewItems() override;
	void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel) override;
	int_t getExperiencePoints(EntityPlayer *player) override;

public:
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void onLivingUpdate() override;

protected:
	virtual bool canDespawn();
	virtual void despawnEntity();
public:
	void farSkippedTick() override;
protected:
	void updateAITasks() override;
	void updatePlayerActionState() override;

#if PLATFORM_CACHE_NEAREST_PLAYER
	EntityPlayer *getCachedNearestPlayer();
	float getCachedNearestPlayerDistanceSq();
#endif
#if PLATFORM_THROTTLE_ENTITY_AI
	bool shouldRunEntityDecisionAI();
#endif

public:
	void faceEntity(Entity *entity, float f, float f1);
	bool hasCurrentTarget();
	Entity *getCurrentTarget();
	void clearEntityReferences(Entity *deadEntity)
	{
		if (currentTarget == deadEntity)
			currentTarget = nullptr;
#if PLATFORM_CACHE_NEAREST_PLAYER
		if (static_cast<const void *>(cachedNearestPlayer) == static_cast<const void *>(deadEntity))
		{
			cachedNearestPlayer = nullptr;
			cachedNearestPlayerTick = -1;
		}
#endif
	}

	virtual bool getCanSpawnHere();
	virtual int_t getMaxSpawnedInChunk();

	ItemStack *getHeldItem() override;
	ItemStack *getCurrentItemOrArmor(int_t slot) const override;
	ItemStack *getCurrentArmor(int_t armorSlot) const override;
	void setCurrentItemOrArmor(int_t slot, ItemStack *stack) override;
	bool hasAnyArmor() const override;
	void setEquipmentDropChance(int_t slot, float chance);
	bool canPickUpLootEnabled() const { return canPickUpLoot; }
	void setCanPickUpLoot(bool value) { canPickUpLoot = value; }
	bool isNoDespawnRequired() const { return persistenceRequired; }
	void setPersistenceRequired(bool value) { persistenceRequired = value; }

	std::string getEntityName() override;
	void setCustomNameTag(const std::string &name);
	std::string getCustomNameTag() const override;
	bool hasCustomNameTag() const override;
	void setAlwaysRenderNameTag(bool visible);
	bool getAlwaysRenderNameTag() const override;
	void refreshCustomNameCache();

	// Java 1.6.4 EntityLiving leads (bodies in EntityLivingLeash.cpp, phase 4).
	void onUpdate() override;
	// The lead half of Java's final EntityLiving.interactFirst; EntityPlayer calls it before
	// interact(). True = the click was used by the lead.
	bool interactFirstLeash(EntityPlayer *player);
	virtual void updateLeashedState(); // func_110159_bB
	void clearLeashed(bool sendPacket, bool dropLead);
	virtual bool allowLeashing();
	bool getLeashed() const { return isLeashed; }
	Entity *getLeashedToEntity() const;
	void setLeashedToEntity(Entity *holder, bool sendPacket);
	void func_110163_bv() { persistenceRequired = true; }

	static int_t getArmorPosition(ItemStack *stack);
	static Item *getArmorItemForSlot(int_t slot, int_t tier);
	static const float enchantmentProbability[4];
	static const float armorEnchantmentProbability[4];
	static const float armorProbability[4];
	static const float pickUpLootProbability[4];

	virtual void initCreature() {}
	// Java 1.6.4 EntityLiving.onSpawnWithEgg(EntityLivingData): natural spawns, spawn eggs and spawners
	// call this; a pack passes the same `data` to every member (zombie babies/villagers and spider
	// effects come in groups). The base adds the random follow-range bonus and then runs the 1.5.2-style
	// initCreature() that most mobs still override; zombie and spider override this instead.
	virtual void onSpawnWithEgg(EntityLivingData &data);
	void onSpawnWithEgg() { EntityLivingData none; onSpawnWithEgg(none); }

protected:
	// Java 1.6.4 EntityLiving.onSpawnWithEgg body: followRange "Random spawn bonus", gaussian * 5 % (op 1).
	void applyRandomSpawnBonus();
	// Java 1.6.4 zombie/skeleton onSpawnWithEgg: on October 31 (world.getCurrentDate(), the local clock),
	// 25 % put on a pumpkin (10 % of those a jack o'lantern) that never drops.
	void tryHalloweenPumpkin();
	virtual void addRandomArmor();
	virtual void enchantEquipment();
	void dropEquipment(bool recentlyHitByPlayer, int_t lootingLevel) override;

	// Java 1.6.4 makes livingSoundTime public: EntityVillager resets it when it says yes/no.
	int_t livingSoundTime;

private:
	float updateRotation(float f, float f1, float f2);

	EntityLookHelper *lookHelper;
	EntityMoveHelper *moveHelper;
	EntityJumpHelper *jumpHelper;
	EntityBodyHelper *bodyHelper;
	PathNavigate *navigator;
	EntitySenses *entitySenses;
	ChunkCoordinates homePosition;
	float maximumHomeDistance;
	int_t attackTargetEntityId;

protected:
	float defaultPitch;
	float moveSpeed;
	// Java 1.6.4 EntityLiving equipment: 0 = held item, 1 = boots, 2 = legs, 3 = chest, 4 = helmet.
	ItemStack *equipment[5];
	float equipmentDropChances[5];
	bool canPickUpLoot;
	bool persistenceRequired;
	// Cached flag so RenderLiving::passSpecialRender skips DataWatcher map lookup on unnamed mobs every frame.
	bool customNameCached = false;

	EntityAITasks tasks;
	EntityAITasks targetTasks;

private:
	Entity *currentTarget;

	// Lead holder by entity id, not pointer: entities are deleted when they leave the world
	// (Java's GC kept them alive), so a raw pointer could dangle. Same idea as attackTargetEntityId.
	bool isLeashed = false;
	int_t leashedToEntityId = -1;
	// Java field_110170_bx: the saved "Leash" tag, resolved on the first tick (recreateLeash).
	struct PendingLeash { bool pending = false; bool hasUUID = false; std::int64_t most = 0, least = 0; bool hasXYZ = false; int_t x = 0, y = 0, z = 0; };
	PendingLeash pendingLeash;
	void recreateLeash();
	void writeLeashToNBT(NBTTagCompound *nbttagcompound);
	void readLeashFromNBT(NBTTagCompound *nbttagcompound);

protected:
	int_t numTicksToChaseTarget;

#if PLATFORM_CACHE_NEAREST_PLAYER
private:
	void refreshNearestPlayerCache();
	EntityPlayer *cachedNearestPlayer;
	int_t cachedNearestPlayerTick;
	float cachedNearestPlayerDistanceSq;
#endif
};
