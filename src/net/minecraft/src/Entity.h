#pragma once

#include "java/Type.h"
#include "java/String.h"
#include "java/Random.h"
#include <typeinfo>
#include <vector>
#include <cstdint>

#include "platform/PlatformConfig.h"
#include "platform/PlatformTuning.h"

#include "AxisAlignedBB.h"  // boundingBox is owned inline (by value)

class DataWatcher;
class World;
class Explosion;
class Block;
class Material;
class Vec3D;
class NBTTagCompound;
class NBTTagList;
class ItemStack;
class EntityItem;
class EntityPlayer;
class EntityLightningBolt;
class EntityLivingBase;
class EntityLiving;
class DamageSource;

// net.minecraft.src.Entity
class Entity
{
public:
	Entity(World *world);
	virtual ~Entity();

protected:
	virtual void entityInit() = 0;

	// Java calls entityInit() from the Entity constructor (virtual dispatch reaches the
	// subclass override). C++ can't virtual-dispatch from a base constructor, so each concrete
	// entity constructor must call ensureEntityInit() as its FIRST statement instead. The guard
	// makes it idempotent for delegating/multiple constructors (avoids DataWatcher duplicate-id).
	bool entityInitialized = false; // not in Java
	// Hook invoked after entityInit() once the concrete subclass vtable and DataWatcher slots exist
	// (EntityLivingBase uses this to run applyEntityAttributes() and setHealth(getMaxHealth())).
	virtual void postEntityInit() {}
	void ensureEntityInit()
	{
		if (!entityInitialized)
		{
			entityInitialized = true;
			entityInit();
			postEntityInit();
		}
	}

public:
	DataWatcher *getDataWatcher();

	bool equals(Entity *obj);
	virtual bool isEntityEqual(Entity *entity);
	int_t hashCode();

protected:
	virtual void preparePlayerToSpawn();

public:
	virtual void setEntityDead();
	virtual void setDead() { setEntityDead(); }

protected:
	virtual void setSize(float f, float f1);
	void setRotation(float f, float f1);

public:
	virtual void setPosition(double d, double d1, double d2);
	void setAngles(float f, float f1);

	virtual void onUpdate();
	virtual void onEntityUpdate();

protected:
	// Lightweight base tick used by server-authoritative remote living entities
	// on throttled PS2 multiplayer ticks. It advances interpolation history and
	// timers without querying water/lava or block collisions.
	void onRemoteMultiplayerEntityUpdateLite();
	virtual void setOnFireFromLava();
	virtual void kill();

public:
	bool isOffsetPositionInLiquid(double d, double d1, double d2);
	virtual void moveEntity(double d, double d1, double d2);
	void doBlockCollisions();

protected:
	virtual void playStepSound(int_t x, int_t y, int_t z, int_t blockId);
	virtual bool canTriggerWalking();
	virtual void updateFallState(double d, bool flag);

public:
	virtual AxisAlignedBB *getBoundingBox();

protected:
	virtual void dealFireDamage(int_t i);
	virtual void fall(float f);

public:
	bool isWet();
	void setFire(int_t seconds);
	void extinguish();
	virtual bool isInWater();
	virtual bool handleWaterMovement();
	bool isInsideOfMaterial(Material *material);
	virtual float getEyeHeight();
	virtual bool handleLavaMovement();
	void moveFlying(float f, float f1, float f2);
	virtual int_t getBrightnessForRender(float partialTick);
	virtual float getEntityBrightness(float f);
	virtual float getBrightness(float f) { return getEntityBrightness(f); }
	int_t getAir() const;
	void setAir(int_t value);
	virtual void setInWeb();
	void setWorld(World *world);
	void setPositionAndRotation(double d, double d1, double d2, float f, float f1);
	void setLocationAndAngles(double d, double d1, double d2, float f, float f1);
	void turnEntity(float yaw, float pitch);
	float getDistanceToEntity(Entity *entity);
	double getDistanceSq(double d, double d1, double d2);
	double getDistance(double d, double d1, double d2);
	double getDistanceSqToEntity(Entity *entity);
	virtual void onCollideWithPlayer(EntityPlayer *entityplayer);
	virtual void applyEntityCollision(Entity *entity);
	virtual void addVelocity(double d, double d1, double d2);

protected:
	virtual void setBeenAttacked();

public:
	virtual bool attackEntityFrom(Entity *entity, float i);
	virtual bool attackEntityFrom(const DamageSource &source, float damage);
	virtual bool canBeCollidedWith();
	// 1.7.10 Entity.canRiderInteract: false keeps the rider from aiming at its mount.
	virtual bool canRiderInteract() { return true; }
	virtual bool func_85031_j(Entity *entity) { return false; }
	virtual bool canAttackWithItem();
	virtual bool canBePushed();
	virtual void addToPlayerScore(Entity *entity, int_t i);
	virtual bool isInRangeToRenderVec3D(Vec3D *vec3d);
	virtual bool isInRangeToRenderDist(double d);
	virtual const char *getEntityTexture();
	virtual const char *getTexture();
	virtual std::vector<Entity *> getParts() const;
	bool isImmuneToFire() const;
	virtual bool isEntityInvulnerable() const { return invulnerable; }
	// Java 1.5.2 Entity.func_82146_a: this entity's view of a block's explosion resistance.
	virtual float func_82146_a(Explosion *explosion, World *world, int_t x, int_t y, int_t z, Block *block);
	virtual std::string getEntityName();
	virtual std::string getTranslatedEntityName();

	bool addEntityID(NBTTagCompound *nbttagcompound);
	void writeToNBT(NBTTagCompound *nbttagcompound);
	void readFromNBT(NBTTagCompound *nbttagcompound);

protected:
	jstring getEntityString();
	virtual void readEntityFromNBT(NBTTagCompound *nbttagcompound) = 0;
	virtual void writeEntityToNBT(NBTTagCompound *nbttagcompound) = 0;

	NBTTagList *newDoubleNBTList(const double *ad, int_t count);
	NBTTagList *newFloatNBTList(const float *af, int_t count);

public:
	virtual float getShadowSize();
	EntityItem *dropItem(int_t i, int_t j);
	EntityItem *dropItemWithOffset(int_t i, int_t j, float f);
	EntityItem *entityDropItem(ItemStack *itemstack, float f);
	virtual bool isEntityAlive();
	virtual bool isEntityInsideOpaqueBlock();
	virtual bool doesEntityNotTriggerPressurePlate() { return false; }
	virtual bool interact(EntityPlayer *entityplayer);
	virtual AxisAlignedBB *getCollisionBox(Entity *entity);
	virtual void updateRidden();
	virtual void updateRiderPosition();
	// Java 1.5.2 mounts (pig, minecart, boat) turn their rider's view with them.
	// 1.16.5 mobs such as the strider never do: the passenger's camera is its own.
	virtual bool turnsRiderView() const { return true; }
	// Java 1.9+ vehicles hold a passenger list; this engine keeps the 1.6.4 single
	// riddenByEntity (Packet39, saves, every mount). The modern boat (Java 1.16.5
	// Boat, buzon 225) adds a second seat on top of it, and these hooks let World,
	// mountEntity and updateRidden treat that seat as a rider. For every other
	// entity they do exactly what the old riddenByEntity code did.
	virtual Entity *getSecondPassenger() const { return nullptr; }
	bool isRiddenBy(const Entity *entity) const
	{
		return entity != nullptr && (riddenByEntity == entity || getSecondPassenger() == entity);
	}
	// Called when `rider` leaves this vehicle (the old code cleared riddenByEntity).
	virtual void detachRider(Entity *rider) { (void)rider; riddenByEntity = nullptr; }
	// Java 1.16.5 Entity.positionRider(passenger): updateRidden asks for the seat of
	// this one passenger; the default places riddenByEntity as 1.6.4 did.
	virtual void updatePassengerPosition(Entity *passenger) { (void)passenger; updateRiderPosition(); }
	// Java 1.16.5 Entity.turn -> vehicle.onPassengerTurned (the boat clamps the look).
	virtual void onPassengerTurned(Entity *passenger) { (void)passenger; }
	virtual double getYOffset();
	virtual double getMountedYOffset();
	virtual void mountEntity(Entity *entity);
	virtual void setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i);
	virtual float getCollisionBorderSize();
	virtual Vec3D *getLookVec();
	virtual void setInPortal();
	// Java 1.5.2 Entity portal timing/travel API (Entity.java:216-249, 306, 1272-1288, 1528).
	// Non-player entities cross immediately (getMaxInPortalTime() == 0) with a 900-tick
	// (45 s) cooldown; EntityPlayer keeps its own swirl timer in EntityPlayerSP.
	virtual int_t getMaxInPortalTime() const;
	virtual int_t getPortalCooldown() const;
	virtual void travelToDimension(int_t targetDimension);
	int_t getTeleportDirection() const { return teleportDirection; }
	void setTeleportDirection(int_t dir) { teleportDirection = dir; }
	bool isInPortal() const { return inPortal; }
	virtual void setVelocity(double d, double d1, double d2);
	virtual void handleHealthUpdate(byte_t byte0);
	virtual void func_48079_f(float yaw) {}
	virtual void performHurtAnimation();
	virtual void updateCloak();
	virtual void outfitWithItem(int_t i, int_t j, int_t k);
	virtual bool isBurning();
	bool isRiding();
	virtual bool isSneaking();
	void setSneaking(bool value);
	bool isSprinting();
	virtual void setSprinting(bool value);
	bool isEating();
	void setEating(bool value);
	virtual bool isInvisible();
	virtual void setInvisible(bool invisible);

protected:
	bool getEntityFlag(int_t i);
	void setEntityFlag(int_t i, bool flag);
	bool getFlag(int_t i) { return getEntityFlag(i); }
	void setFlag(int_t i, bool value) { setEntityFlag(i, value); }

public:
	virtual void onStruckByLightning(EntityLightningBolt *entitylightningbolt);
	virtual void onKillEntity(EntityLivingBase *entityliving);

	// O(1) instanceof replacements – no RTTI needed
	virtual bool isLiving()    const { return false; }
	virtual bool isLivingMob() const { return false; }
	virtual bool isPlayer()    const { return false; }
	virtual bool isMob()      const { return false; }
	virtual bool isAnimal()   const { return false; }
	virtual bool isWaterMob() const { return false; }
	virtual bool isAmbientCreature() const { return false; }
	virtual bool isMinecart() const { return false; }
	virtual bool hasParts() const { return false; }
	bool isAssignableTo(const std::type_info &type) const;
	// Concrete-type identity; each leaf class sets CLASS_ID and overrides this
	virtual int_t getEntityClassID() const { return 0; }
	virtual int_t getChunkRetentionRadius() const { return -1; }

#if PLATFORM_CACHE_ENTITY_CHUNK_EXISTENCE
	bool getCachedChunkExistence(int_t minChunkX, int_t minChunkZ, int_t maxChunkX, int_t maxChunkZ,
		std::uint32_t topologyVersion, bool &result) const
	{
		if (!chunkExistenceCacheValid || chunkExistenceCacheMinChunkX != minChunkX ||
			chunkExistenceCacheMinChunkZ != minChunkZ || chunkExistenceCacheMaxChunkX != maxChunkX ||
			chunkExistenceCacheMaxChunkZ != maxChunkZ || chunkExistenceCacheTopologyVersion != topologyVersion)
		{
			return false;
		}
		result = chunkExistenceCacheResult;
		return true;
	}

	void cacheChunkExistence(int_t minChunkX, int_t minChunkZ, int_t maxChunkX, int_t maxChunkZ,
		std::uint32_t topologyVersion, bool result)
	{
		chunkExistenceCacheMinChunkX = minChunkX;
		chunkExistenceCacheMinChunkZ = minChunkZ;
		chunkExistenceCacheMaxChunkX = maxChunkX;
		chunkExistenceCacheMaxChunkZ = maxChunkZ;
		chunkExistenceCacheTopologyVersion = topologyVersion;
		chunkExistenceCacheResult = result;
		chunkExistenceCacheValid = true;
	}

	void invalidateChunkExistenceCache()
	{
		chunkExistenceCacheValid = false;
	}
#endif

protected:
	void tickPortal();
	virtual bool pushOutOfBlocks(double d, double d1, double d2);

private:
	static int_t nextEntityID;

public:
	int_t entityId;
	double renderDistanceWeight;
	bool preventEntitySpawning;
	Entity *riddenByEntity;
	Entity *ridingEntity;
	World *worldObj;
	double prevPosX;
	double prevPosY;
	double prevPosZ;
	double posX;
	double posY;
	double posZ;
	double motionX;
	double motionY;
	double motionZ;
	float rotationYaw;
	float rotationPitch;
	float prevRotationYaw;
	float prevRotationPitch;
	// Owned inline: no per-entity heap allocation. boundingBox points at this and
	// keeps the existing AxisAlignedBB* API working for all call sites.
	AxisAlignedBB boundingBoxStorage;
	AxisAlignedBB *const boundingBox;
	bool onGround;
	bool isCollidedHorizontally;
	bool isCollidedVertically;
	bool isCollided;
	bool isAirBorne;
	bool beenAttacked;
	bool velocityChanged;
	bool isInWeb;
	bool field_9293_aM;
	bool isDead;
	bool invulnerable = false;
	float yOffset;
	float width;
	float height;
	float prevDistanceWalkedModified;
	float distanceWalkedModified;
	float fallDistance;
private:
	int_t nextStepDistance;
public:
	double lastTickPosX;
	double lastTickPosY;
	double lastTickPosZ;
	float ySize;
	float stepHeight;
	bool noClip;
	float entityCollisionReduction;
protected:
	Random rand;
public:
	int_t ticksExisted;
	int_t fireResistance;
	int_t fire;
protected:
	int_t maxAir;
	bool inWater;
public:
	int_t heartsLife;
	int_t air;
private:
	bool isFirstUpdate;
public:
	jstring skinUrl;
	jstring cloakUrl;
protected:
	bool immuneToFire;
	DataWatcher *dataWatcher;
public:
	float entityBrightness;
private:
	double entityRiderPitchDelta;
	double entityRiderYawDelta;
public:
	bool addedToChunk;
	int_t chunkCoordX;
	int_t chunkCoordY;
	int_t chunkCoordZ;
	int_t serverPosX;
	int_t serverPosY;
	int_t serverPosZ;
	bool ignoreFrustumCheck;
	// Java 1.5.2 Entity portal state (moved up from EntityPlayer so all entities share it).
	int_t timeUntilPortal;
protected:
	bool inPortal;
	int_t timeInPortalTicks; // Java field_82153_h
	int_t teleportDirection;

public:
	// Java 1.6.4 Entity.entityUniqueID (saved as UUIDMost/UUIDLeast). A lead tied to a
	// player is saved by the player's UUID, so it must survive save/load like in Java.
	// Generated on first use (0/0 = not yet), not in the constructor, so entities that
	// are never saved or leashed pay nothing; it never touches the world Random.
	std::int64_t getUniqueIDMost() { ensureUniqueID(); return uniqueIDMost; }
	std::int64_t getUniqueIDLeast() { ensureUniqueID(); return uniqueIDLeast; }
	bool hasUniqueID(std::int64_t most, std::int64_t least) { ensureUniqueID(); return uniqueIDMost == most && uniqueIDLeast == least; }
private:
	void ensureUniqueID();
	std::int64_t uniqueIDMost = 0;
	std::int64_t uniqueIDLeast = 0;
#if PLATFORM_CACHE_ENTITY_CHUNK_EXISTENCE
private:
	int_t chunkExistenceCacheMinChunkX;
	int_t chunkExistenceCacheMinChunkZ;
	int_t chunkExistenceCacheMaxChunkX;
	int_t chunkExistenceCacheMaxChunkZ;
	std::uint32_t chunkExistenceCacheTopologyVersion;
	bool chunkExistenceCacheResult;
	bool chunkExistenceCacheValid;
#endif
};
