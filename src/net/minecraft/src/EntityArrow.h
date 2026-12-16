#pragma once

#include <vector>

#include "Entity.h"
#include "java/Type.h"

class World;
class EntityLivingBase;
class EntityPlayer;
class NBTTagCompound;
class Item;
class Vec3D;
class MovingObjectPosition;

// net.minecraft.src.EntityArrow
class EntityArrow : public Entity
{
public:
	EntityArrow(World *world);
	EntityArrow(World *world, double x, double y, double z);
	EntityArrow(World *world, EntityLivingBase *shooter);
	EntityArrow(World *world, EntityLivingBase *shooter, float velocity);
	EntityArrow(World *world, EntityLivingBase *shooter, EntityLivingBase *target, float speed, float spread);

	static constexpr int_t CLASS_ID = 8;
	int_t getEntityClassID() const override { return CLASS_ID; }

protected:
	void entityInit() override;

public:
	void setArrowHeading(double x, double y, double z, float velocity, float inaccuracy);
	void setVelocity(double x, double y, double z) override;
	void onUpdate() override;
	void writeEntityToNBT(NBTTagCompound *compound) override;
	void readEntityFromNBT(NBTTagCompound *compound) override;
	void onCollideWithPlayer(EntityPlayer *player) override;
	float getShadowSize() override;
	bool canAttackWithItem() override;

	// Mojang 1.16.5 AbstractArrow hooks for its subclasses (SpectralArrow):
	// the item picked up (getPickupItem) and what a hit does to the living
	// target after the damage (doPostHurtEffects). 1.5.2 arrow: Item::arrow, nothing.
	virtual Item *getArrowItem();
	virtual void doPostHurtEffects(EntityLivingBase *target);

	// from Mojang 1.16.5 Projectile.shoot (crossbow): normalize, add the
	// gaussian spread, scale; no renormalizing as setArrowHeading does.
	void shoot1165(double x, double y, double z, float velocity, float inaccuracy);
	// from Mojang 1.16.5 AbstractArrow crossbow state: PierceLevel, the hit
	// sound (item.crossbow.hit instead of the arrow hit) and ShotFromCrossbow.
	void setPierceLevel(int_t level) { pierceLevel = level; }
	int_t getPierceLevel() const { return pierceLevel; }
	void setCrossbowHitSound(bool value) { crossbowHitSound = value; }
	void setShotFromCrossbow(bool value) { shotFromCrossbow = value; }

	void setDamage(double value);
	double getDamage() const;
	void setKnockbackStrength(int_t strength);
	EntityLivingBase *getShootingEntity();
	void setShootingEntity(EntityLivingBase *shooter);

public:
	int_t xTile;
	int_t yTile;
	int_t zTile;
	int_t inTile;
	int_t inData;
	bool inGround;
	bool doesArrowBelongToPlayer;
	int_t arrowShake;
	bool arrowCritical;
	// from Mojang 1.16.5 AbstractArrow.Pickup.CREATIVE_ONLY (crossbow extra
	// shots and creative shots): only a creative player takes it, with no item.
	bool creativeOnlyPickup = false;
	// Compatibility alias for older callers. Use getShootingEntity() for lifetime-safe access.
	EntityLivingBase *owner;

private:
	int_t ticksInGround;
	int_t ticksInAir;
	double damage;
	int_t knockbackStrength;
	int_t shootingEntityId;
	int_t pierceLevel = 0;
	bool crossbowHitSound = false;
	bool shotFromCrossbow = false;
	// AbstractArrow.piercingIgnoreEntityIds.
	std::vector<int_t> piercingIgnoreEntityIds;

	const char *hitSoundName() const;
	void onArrowHit(MovingObjectPosition *hit, EntityLivingBase *shooter);
	Entity *findHitEntity(Vec3D *start, Vec3D *end, EntityLivingBase *shooter);
};
