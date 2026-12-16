#include "EntityGiantZombie.h"

#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"

#include "World.h"

EntityGiantZombie::EntityGiantZombie(World *world)
	: EntityMob(world)
{
	// ensureEntityInit() runs EntityGiantZombie::applyEntityAttributes() and setHealth(getMaxHealth()).
	ensureEntityInit();
	texture = "/mob/zombie.png";
	moveSpeed = 0.5f;
	attackStrength = 50;
	setHealth(getMaxHealth());
	yOffset *= 6.0f;
	setSize(width * 6.0f, height * 6.0f);
}

void EntityGiantZombie::applyEntityAttributes()
{
	EntityMob::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(100.0);
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.5);
	getEntityAttribute(SharedMonsterAttributes::attackDamage)->setAttribute(50.0);
}

float EntityGiantZombie::getBlockPathWeight(int_t i, int_t j, int_t k)
{
	return worldObj->getLightBrightness(i, j, k) - 0.5f;
}
