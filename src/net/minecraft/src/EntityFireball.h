#pragma once

#include "Entity.h"
#include "java/Type.h"

class World;
class EntityLivingBase;
class NBTTagCompound;
class MovingObjectPosition;

// net.minecraft.src.EntityFireball
class EntityFireball : public Entity
{
public:
	EntityFireball(World *world);
	EntityFireball(World *world, EntityLivingBase *shooter, double xAcceleration, double yAcceleration, double zAcceleration);
	EntityFireball(World *world, double x, double y, double z, double xAcceleration, double yAcceleration, double zAcceleration);

	bool isInRangeToRenderDist(double distance) override;

protected:
	void entityInit() override;
	virtual void onImpact(MovingObjectPosition *hit);
	virtual float getMotionFactor();

public:
	void onUpdate() override;
	void writeEntityToNBT(NBTTagCompound *compound) override;
	void readEntityFromNBT(NBTTagCompound *compound) override;
	bool canBeCollidedWith() override;
	float getCollisionBorderSize() override;
	bool attackEntityFrom(Entity *entity, float damage) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	float getShadowSize() override;
	float getBrightness(float partialTick) override;
	int_t getBrightnessForRender(float partialTick) override;

	EntityLivingBase *getShootingEntity();
	void setShootingEntity(EntityLivingBase *shooter);

public:
	bool hasShooterRecord() const { return shootingEntityId >= 0; }
	int_t getTicksInAir() const { return ticksInAir; }
	// Compatibility alias for older callers. Use getShootingEntity() for lifetime-safe access.
	EntityLivingBase *shootingEntity;
	double accelerationX;
	double accelerationY;
	double accelerationZ;

private:
	int_t xTile;
	int_t yTile;
	int_t zTile;
	int_t inTile;
	bool inGround;
	int_t ticksAlive;
	int_t ticksInAir;
	int_t shootingEntityId;
};
