#pragma once

#include <memory>
#include "EntityLiving.h"

class World;
class PathEntity;
class EntityAIBase;
class Entity;

// net.minecraft.src.EntityCreature
class EntityCreature : public EntityLiving
{
public:
	EntityCreature(World *world);
	~EntityCreature() override;

protected:
	virtual bool isMovementCeased();
	void updatePlayerActionState() override;
	virtual void updateWanderPath();
	virtual void attackEntity(Entity *entity, float f);
	virtual void attackBlockedEntity(Entity *entity, float f);
	virtual Entity *findPlayerToAttack();

public:
	virtual float getBlockPathWeight(int_t i, int_t j, int_t k);
	bool getCanSpawnHere() override;
	bool hasPath();
	void setPathToEntity(PathEntity *pathentity);
	Entity *getTarget();
	void setTarget(Entity *entity);

protected:
	float getSpeedModifier() override;

public:
	// Java 1.6.4 EntityCreature.func_110159_bB: a leashed creature is pulled to its holder
	// (body in EntityLivingLeash.cpp).
	void updateLeashedState() override;
	// The port's AI tasks take 1.5.2-style absolute speeds (buzon 202); this turns a Java 1.6.4
	// multiplier into one. EntityHorse's tasks already take multipliers and override it.
	virtual float taskSpeedForJavaMultiplier(float multiplier);
protected:
	virtual void func_142017_o(float distance) { (void)distance; } // lead stretched to `distance`

private:
	std::unique_ptr<EntityAIBase> leashRestrictionTask; // Java field_110178_bs
	bool leashTaskAdded = false;                        // Java field_110180_bt
	std::unique_ptr<PathEntity> pathToEntity;
protected:
	Entity *playerToAttack;
	bool hasAttacked;
	int_t fleeingTick;
};
