#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"
#include "EntityPig.h"

#include "AchievementList.h"
#include "EntityAIControlledByPlayer.h"
#include "DataWatcher.h"
#include "EntityAIFollowParent.h"
#include "EntityAILookIdle.h"
#include "EntityAIMate.h"
#include "EntityAIPanic.h"
#include "EntityAISwimming.h"
#include "EntityAITempt.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityPigZombie.h"
#include "EntityPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "PathNavigate.h"
#include "World.h"

EntityPig::EntityPig(World *world)
	: EntityAnimal(world)
{
	ensureEntityInit();
	texture = "/mob/pig.png";
	setSize(0.9f, 0.9f);
	if (getNavigator() != nullptr)
		getNavigator()->setAvoidsWater(true);
	const float speed = 0.25f;
	tasks.addTask(0, new EntityAISwimming(this));
	tasks.addTask(1, new EntityAIPanic(this, 0.38f));
	tasks.addTask(2, aiControlledByPlayer = new EntityAIControlledByPlayer(this, 0.34f));
	tasks.addTask(3, new EntityAIMate(this, speed));
	if (Item::carrotOnAStick != nullptr)
		tasks.addTask(4, new EntityAITempt(this, 0.3f, Item::carrotOnAStick->shiftedIndex, false));
	tasks.addTask(4, new EntityAITempt(this, 0.3f, Item::carrot->shiftedIndex, false));
	tasks.addTask(5, new EntityAIFollowParent(this, 0.28f));
	tasks.addTask(6, new EntityAIWander(this, speed));
	tasks.addTask(7, new EntityAIWatchClosest(this, typeid(EntityPlayer), 6.0f));
	tasks.addTask(8, new EntityAILookIdle(this));
	setHealth(getMaxHealth());
}

bool EntityPig::isAIEnabled()
{
	return true;
}

bool EntityPig::canBeSteered()
{
	if (riddenByEntity != nullptr && dynamic_cast<EntityPlayer *>(riddenByEntity) != nullptr)
	{
		ItemStack *stack = ((EntityPlayer *)riddenByEntity)->getHeldItem();
		return stack != nullptr && Item::carrotOnAStick != nullptr && stack->itemID == Item::carrotOnAStick->shiftedIndex;
	}
	return false;
}

void EntityPig::applyEntityAttributes()
{
	EntityAnimal::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(10.0);
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.25);
}

void EntityPig::entityInit()
{
	EntityAnimal::entityInit();
	dataWatcher->addObject(16, (byte_t)0);
}

void EntityPig::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityAnimal::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setBoolean("Saddle", getSaddled());
}

void EntityPig::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityAnimal::readEntityFromNBT(nbttagcompound);
	setSaddled(nbttagcompound->getBoolean("Saddle"));
}

jstring EntityPig::getLivingSound() { return "mob.pig"; }
jstring EntityPig::getHurtSound() { return "mob.pig"; }
jstring EntityPig::getDeathSound() { return "mob.pigdeath"; }

bool EntityPig::interact(EntityPlayer *entityplayer)
{
	if (EntityAnimal::interact(entityplayer))
		return true;
	if (!getSaddled() || worldObj->multiplayerWorld || (riddenByEntity != nullptr && riddenByEntity != entityplayer))
		return false;
	entityplayer->mountEntity(this);
	return true;
}

int_t EntityPig::getDropItemId()
{
	return isBurning() ? Item::porkCooked->shiftedIndex : Item::porkRaw->shiftedIndex;
}

void EntityPig::dropFewItems(bool, int_t lootingLevel)
{
	const int_t count = rand.nextInt(3) + 1 + rand.nextInt(1 + lootingLevel);
	for (int_t i = 0; i < count; ++i)
	{
		if (isBurning())
			dropItem(Item::porkCooked->shiftedIndex, 1);
		else
			dropItem(Item::porkRaw->shiftedIndex, 1);
	}

	if (getSaddled() && Item::saddle != nullptr)
		dropItem(Item::saddle->shiftedIndex, 1);
}

bool EntityPig::getSaddled()
{
	return (dataWatcher->getWatchableObjectByte(16) & 1) != 0;
}

void EntityPig::setSaddled(bool flag)
{
	dataWatcher->updateObject(16, (byte_t)(flag ? 1 : 0));
}

void EntityPig::onStruckByLightning(EntityLightningBolt *entitylightningbolt)
{
	(void)entitylightningbolt;
	if (worldObj->multiplayerWorld)
		return;
	EntityPigZombie *entitypigzombie = new EntityPigZombie(worldObj);
	// Java 1.7.10 EntityPig.java:155: the pigman from a lightning strike holds a golden sword.
	if (Item::swordGold != nullptr)
		entitypigzombie->setCurrentItemOrArmor(0, new ItemStack(Item::swordGold));
	entitypigzombie->setLocationAndAngles(posX, posY, posZ, rotationYaw, rotationPitch);
	if (worldObj->entityJoinedWorld(entitypigzombie))
		setEntityDead();
	else
		delete entitypigzombie;
}

void EntityPig::fall(float f)
{
	EntityAnimal::fall(f);
	if (f > 5.0f && riddenByEntity != nullptr && riddenByEntity->isPlayer())
		((EntityPlayer *)riddenByEntity)->triggerAchievement(AchievementList::flyPig);
}

EntityAnimal *EntityPig::spawnBabyAnimal(EntityAnimal *mate)
{
	(void)mate;
	return new EntityPig(worldObj);
}

bool EntityPig::isWheat(ItemStack *itemstack) const
{
	return itemstack != nullptr && itemstack->itemID == Item::carrot->shiftedIndex;
}
