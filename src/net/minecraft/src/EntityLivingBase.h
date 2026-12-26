#pragma once

#include <unordered_map>
#include <vector>

#include "AttributeModifier.h"
#include "Entity.h"
#include "EnumCreatureAttribute.h"
#include "java/HashSet.h"
#include "java/String.h"
#include "java/Type.h"
#include "platform/PlatformConfig.h"

class Attribute;
class AttributeInstance;
class BaseAttributeMap;
class CombatTracker;
class DamageSource;
class EntityPlayer;
class ItemStack;
class MovingObjectPosition;
class NBTTagCompound;
class Potion;
class PotionEffect;
class ServersideAttributeMap;
class Vec3D;
class World;

// net.minecraft.src.EntityLivingBase (Java 1.6.4):
// Base class shared by EntityPlayer and EntityLiving (mobs). Owns float health in
// DataWatcher slot 6, attribute map (SharedMonsterAttributes), absorption, potions,
// combat/damage calculations, and base movement/animation state.
class EntityLivingBase : public Entity
{
public:
	static const AttributeUuid sprintingSpeedBoostModifierUUID;
	static const AttributeModifier sprintingSpeedBoostModifier;

	explicit EntityLivingBase(World *world);
	~EntityLivingBase() override;

	bool isLiving() const override { return true; }
	void func_48079_f(float yaw) override;

	static EntityLivingBase *asLivingBase(Entity *entity);

protected:
	void entityInit() override;
	void postEntityInit() override;
	virtual void applyEntityAttributes();
	void ensureAttributesInitialized();

public:
	BaseAttributeMap *getAttributeMap() const;
	AttributeInstance *getEntityAttribute(const Attribute *attribute) const;

	bool canEntityBeSeen(Entity *entity);
	const char *getEntityTexture() override;
	void setEntityTexture(const std::string &tex) { texture = tex; }
	bool canBeCollidedWith() override;
	bool canBePushed() override;
	float getEyeHeight() override;

	EntityLivingBase *getAITarget() const;
	EntityLivingBase *getLastAttackingEntity() const;
	void setLastAttackingEntity(Entity *entity);
	CombatTracker *getCombatTracker() const { return combatTracker; }
	EntityLivingBase *func_94060_bK() const;
	virtual void setRevengeTarget(EntityLivingBase *target);
	int_t getRevengeTimer() const;
	// Java 1.6.4 func_142015_aE / getLastAttackerTime: tick of the last setRevengeTarget /
	// setLastAttacker; the target tasks compare it to fire once per new hit.
	int_t getRevengeSetTick() const { return revengeSetTick; }
	int_t getLastAttackerTime() const { return lastAttackerTime; }
	Random &getRNG();
	int_t getAge() const;
	void setJumping(bool value);
	virtual void setAIMoveSpeed(float value);
	virtual float getAIMoveSpeed() const;
	virtual bool isAIEnabled();
	virtual bool canBeSteered() { return false; }
	// Mojang 1.16.5 Entity.canBeRiddenInWater: false keeps the Java 1.6.4 rule (rider is
	// dismounted in water); ChocoCraft chocobos return true.
	virtual bool canBeRiddenInWater() const { return false; }
	void setPositionAndUpdate(double x, double y, double z);
	virtual bool isChild();
	// OptiFine 1.7.10 WorldServerOF.updateEntity:216-231: the tick a far mob gets instead of
	// onUpdate (age, so it still despawns; EntityLiving also runs despawnEntity).
	virtual void farSkippedTick();
	// from Mojang 1.16.5 LivingEntity.shouldDropExperience (!isBaby); the hoglin
	// overrides it so its babies drop experience.
	virtual bool shouldDropExperience() { return !isChild(); }
	virtual bool isBlocking();
	virtual float getRenderSizeModifier();
	virtual void renderBrokenItemStack(ItemStack *itemstack);
	std::vector<PotionEffect *> getActivePotionEffects() const;
	virtual bool attackEntityAsMob(Entity *target);

	// Java 1.6.4 float health stored in DataWatcher slot 6 + absorptionAmount.
	float getHealth() const;
	float getMaxHealth() const;
	virtual int_t getTotalArmorValue() const;
	virtual void setHealth(float value);
	void setEntityHealth(float value);
	// NBT load: store without clamping to maxHealth; clamped on the next onUpdate.
	void setHealthFromNBT(float value);
	virtual float getAbsorptionAmount() const;
	virtual void setAbsorptionAmount(float value);

	int_t getArrowCountInEntity() const;
	void setArrowCountInEntity(int_t count);

	virtual EnumCreatureAttribute getCreatureAttribute() const;
	bool isEntityUndead() const;
	bool isPotionActive(int_t potionId) const;
	bool isPotionActive(Potion *potion) const;
	PotionEffect *getActivePotionEffect(Potion *potion) const;
	virtual void addPotionEffect(PotionEffect *effect);
	virtual bool isPotionApplicable(PotionEffect *effect) const;
	void removePotionEffect(int_t potionId);
	void clearActivePotions();

	void onEntityUpdate() override;
	void updateRidden() override;
	void setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i) override;
	void onUpdate() override;

	void setSprinting(bool value) override;

protected:
	void setSize(float f, float f1) override;
	void setBeenAttacked() override;
	virtual float updateBodyYaw(float targetYaw, float distanceMoved);

public:
	virtual void heal(float amount);
	bool attackEntityFrom(Entity *entity, float damage) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	void performHurtAnimation() override;

protected:
	virtual void damageEntity(float damage);
	virtual void damageEntity(const DamageSource &source, float damage);
	virtual void damageArmor(float damage);
	virtual float applyArmorCalculations(const DamageSource &source, float damage);
	virtual float applyPotionDamageCalculations(const DamageSource &source, float damage);
	virtual float getSoundVolume();
	virtual float getSoundPitch();
	virtual jstring getHurtSound();
	virtual jstring getDeathSound();

public:
	virtual void knockBack(Entity *entity, float damage, double dx, double dz);
	virtual void onDeath(Entity *entity);
	virtual void onDeath(const DamageSource &source);

protected:
	virtual void dropFewItems();
	virtual void dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel);
	virtual void dropRareDrop(int_t lootingRoll);
	virtual void dropEquipment(bool recentlyHitByPlayer, int_t lootingLevel);
	void fall(float f) override;

public:
	virtual void moveEntityWithHeading(float f, float f1);
	virtual bool isOnLadder();
	bool isOnNetherVine();

	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	bool isEntityAlive() override;
	virtual bool canBreatheUnderwater();

protected:
	virtual int_t decreaseAirSupply(int_t airSupply);
	virtual int_t getExperiencePoints(EntityPlayer *player);

public:
	virtual void onLivingUpdate();

protected:
	virtual void collideWithEntity(Entity *entity);
	virtual bool isMovementBlocked();
	virtual bool isClientWorld() const;
	virtual void jump();
	virtual void updateAITasks();
	virtual void updateAITick();
	virtual void onDeathUpdate();
	void updatePotionEffects();
	virtual void onNewPotionEffect(PotionEffect *effect);
	virtual void onChangedPotionEffect(PotionEffect *effect, bool reapplyAttributes);
	virtual void onFinishedPotionEffect(PotionEffect *effect);
	virtual float getSpeedModifier();
	virtual void updatePlayerActionState();
	virtual void updateEntityActionState();

public:
	virtual void onEntityDeath();

protected:
	void kill() override;

public:
	float getSwingProgress(float f);
	Vec3D *getPosition(float f);
	Vec3D *getLookVec() override;
	Vec3D *getLook(float f);
	MovingObjectPosition *rayTrace(double d, float f);

	virtual ItemStack *getHeldItem();
	virtual ItemStack *getCurrentItemOrArmor(int_t slot) const;
	virtual ItemStack *getCurrentArmor(int_t armorSlot) const;
	virtual void setCurrentItemOrArmor(int_t slot, ItemStack *stack);
	virtual bool hasAnyArmor() const;

	virtual std::string getCustomNameTag() const { return std::string(); }
	virtual bool hasCustomNameTag() const { return false; }
	virtual bool getAlwaysRenderNameTag() const { return false; }
	virtual bool getAlwaysRenderNameTagForRender() const { return getAlwaysRenderNameTag(); }

	void handleHealthUpdate(byte_t byte0) override;
	virtual bool isPlayerSleeping();
	virtual int_t getItemIcon(ItemStack *itemstack);
	virtual int_t getItemIcon(ItemStack *itemstack, int_t renderPass);

protected:
	void syncEquipmentAttributes(bool allowOnRemote);

public:
	int_t heartsHalvesLife;
	float renderYawOffset;
	float prevRenderYawOffset;
	float rotationYawHead;
	float prevRotationYawHead;

protected:
	float field_9362_u;
	float field_9361_v;
	float field_9360_w;
	float field_9359_x;
	jstring texture;
	float field_9353_B;
	jstring field_9351_C;
	int_t scoreValue;
	int_t experienceValue;

public:
	bool isMultiplayerEntity;
	float prevSwingProgress;
	float swingProgress;
	float prevHealth;
	int_t hurtTime;
	int_t maxHurtTime;
	float attackedAtYaw;
	int_t deathTime;
	int_t attackTime;
	int_t arrowHitTempCounter;
	int_t arrowHitTimer;
	float cameraPitch;
	float field_9328_R;
	float field_705_Q;
	float field_704_R;
	float field_703_S;

protected:
	int_t newPosRotationIncrements;
	double newPosX;
	double newPosY;
	double newPosZ;
	double newRotationYaw;
	double newRotationPitch;
	float field_9346_af; // Java 1.6.4 lastDamage
	int_t entityAge;

public:
	float moveStrafing;
	float moveForward;
	float landMovementFactor;
	float jumpMovementFactor;

protected:
	float randomYawVelocity;

public:
	bool isJumping;

private:
	int_t jumpTicks;
	float absorptionAmount;
	bool healthClampPending;
	// Xbox: ticks spent inside a solid block (a mob buried by a chunk that
	// came in late is lifted to the surface after a while; see onEntityUpdate).
	int_t insideBlockTicks;

protected:
	float aiMoveSpeed;
	int_t lastAttackingEntityId;
	int_t revengeTargetEntityId;
	int_t revengeTimer;
	int_t revengeSetTick;
	int_t lastAttackerTime;
	int_t attackingPlayerEntityId;
	int_t recentlyHit;
	CombatTracker *combatTracker;
	ItemStack *previousEquipment[5];

private:
	mutable ServersideAttributeMap *attributeMap;
	bool attributesInitialized;

	struct PotionIdHash
	{
		std::uint32_t operator()(int_t value) const
		{
			return static_cast<std::uint32_t>(value);
		}
	};

	struct PotionIdEqual
	{
		bool operator()(int_t lhs, int_t rhs) const { return lhs == rhs; }
	};

	std::unordered_map<int_t, PotionEffect *> activePotionsMap;
	JavaHashSet<int_t, PotionIdHash, PotionIdEqual> activePotionOrder;
	bool potionsNeedUpdate;
};
