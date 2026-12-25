#pragma once

#include "Entity.h"
#include "java/Type.h"

class World;
class EntityPlayer;
class ItemStack;
class NBTTagCompound;
class Material;

// net.minecraft.src.EntityItem
class EntityItem : public Entity
{
public:
	EntityItem(World *world, double d, double d1, double d2, ItemStack *itemstack);
	EntityItem(World *world);
	~EntityItem() override;

	static constexpr int_t CLASS_ID = 9;
	int_t getEntityClassID() const override { return CLASS_ID; }

protected:
	bool canTriggerWalking() override;
	void entityInit() override;

public:
	void onUpdate() override;
	bool handleWaterMovement() override;
	ItemStack *getEntityItem();
	void setEntityItemStack(ItemStack *stack);
	void setAgeToCreativeDespawnTime();
	bool combineItems(EntityItem *other);

protected:
	void dealFireDamage(int_t i) override;

public:
	bool attackEntityFrom(Entity *entity, float i) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void onCollideWithPlayer(EntityPlayer *entityplayer) override;
	bool canAttackWithItem() override;

public:
	int age;
	int delayBeforeCanPickup = 0;
	float hoverStart;
	// Java 1.7.10 EntityItem.getThrower (NBT "Thrower"): who dropped it, for diamondsToYou.
	jstring thrower;

private:
	void searchForOtherItemsNearby();
	int health;
};
