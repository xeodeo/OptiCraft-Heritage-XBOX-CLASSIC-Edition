#include "EntityPigZombie.h"
#include "java/Arithmetic.h"

#include "AttributeInstance.h"
#include "EntityPlayer.h"
#include "SharedMonsterAttributes.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "World.h"
#include "AxisAlignedBB.h"
#include "DamageSource.h"
#include "EnchantmentHelper.h"

ItemStack *EntityPigZombie::defaultHeldItem = nullptr;

EntityPigZombie::EntityPigZombie(World *world)
	: EntityZombie(world)
{
	angerLevel = 0;
	randomSoundDelay = 0;
	texture = "/mob/pigzombie.png";
	moveSpeed = 0.5f;
	attackStrength = 5;
	immuneToFire = true;
	applyEntityAttributes();
	setHealth(getMaxHealth());
	if (defaultHeldItem == nullptr)
	{
		defaultHeldItem = new ItemStack(Item::swordGold, 1);
	}
}

void EntityPigZombie::applyEntityAttributes()
{
	EntityZombie::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.5);
	getEntityAttribute(SharedMonsterAttributes::attackDamage)->setAttribute(5.0);
	// Java 1.6.4 EntityPigZombie.applyEntityAttributes: pigmen never call zombie reinforcements.
	if (AttributeInstance *chance = getEntityAttribute(spawnReinforcementsChance()))
		chance->setAttribute(0.0);
}

bool EntityPigZombie::isAIEnabled()
{
	return false;
}

void EntityPigZombie::onUpdate()
{
	moveSpeed = playerToAttack == nullptr ? 0.5f : 0.95f;
	if (randomSoundDelay > 0 && --randomSoundDelay == 0)
	{
		worldObj->playSoundAtEntity(this, "mob.zombiepig.zpigangry", getSoundVolume() * 2.0f, (rand.nextFloatDifference() * 0.2f + 1.0f) * 1.8f);
	}
	EntityZombie::onUpdate();
}

bool EntityPigZombie::getCanSpawnHere()
{
	return worldObj->difficultySetting > 0 && worldObj->checkIfAABBIsClear(boundingBox) && worldObj->getCollidingBoundingBoxes(this, boundingBox).size() == 0 && !worldObj->getIsAnyLiquid(boundingBox);
}

void EntityPigZombie::addRandomArmor()
{
	// Java 1.5.2 EntityPigZombie.java:137-139 - always spawns with a golden sword in slot 0.
	setCurrentItemOrArmor(0, new ItemStack(Item::swordGold));
}

void EntityPigZombie::onSpawnWithEgg(EntityLivingData &data)
{
	// Java 1.6.4 EntityPigZombie.onSpawnWithEgg: the zombie roll (babies too), but never a villager.
	EntityZombie::onSpawnWithEgg(data);
	setVillager(false);
}

int_t EntityPigZombie::getAttackStrength(Entity *)
{
	// Java 1.5.2 EntityPigZombie.java:148-156 - base 5 + held weapon damage.
	ItemStack *held = getHeldItem();
	int_t dmg = 5;
	if (held != nullptr)
		dmg += held->getDamageVsEntity(this);
	return dmg;
}

bool EntityPigZombie::interact(EntityPlayer *entityPlayer)
{
	(void)entityPlayer;
	return false;
}

void EntityPigZombie::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityZombie::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setShort("Anger", JavaArithmetic::shortFromBits(static_cast<ushort_t>(angerLevel)));
}

void EntityPigZombie::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityZombie::readEntityFromNBT(nbttagcompound);
	// Guard against worlds where a pigman was previously saved with IsVillager=1.
	setVillager(false);
	angerLevel = nbttagcompound->getShort("Anger");
}

Entity *EntityPigZombie::findPlayerToAttack()
{
	if (angerLevel == 0)
	{
		return nullptr;
	}
	return EntityZombie::findPlayerToAttack();
}

void EntityPigZombie::onLivingUpdate()
{
	EntityZombie::onLivingUpdate();
}

bool EntityPigZombie::attackEntityFrom(Entity *entity, float damage)
{
	if (entity == nullptr)
		return EntityZombie::attackEntityFrom(entity, damage);
	DamageSource source = entity->isPlayer()
		? DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity))
		: DamageSource::causeMobDamage(EntityLivingBase::asLivingBase(entity));
	return attackEntityFrom(source, damage);
}

bool EntityPigZombie::attackEntityFrom(const DamageSource &source, float damage)
{
	if (isEntityInvulnerable())
		return false;

	Entity *entity = source.getEntity();
	if (dynamic_cast<EntityPlayer *>(entity) != nullptr)
	{
		const auto &list = worldObj->getEntitiesWithinAABBExcludingEntity(this, boundingBox->expand(32.0, 32.0, 32.0));
		for (Entity *other : list)
		{
			EntityPigZombie *pigZombie = dynamic_cast<EntityPigZombie *>(other);
			if (pigZombie != nullptr)
				pigZombie->becomeAngryAt(entity);
		}
		becomeAngryAt(entity);
	}
	return EntityZombie::attackEntityFrom(source, damage);
}

void EntityPigZombie::becomeAngryAt(Entity *entity)
{
	playerToAttack = entity;
	angerLevel = 400 + rand.nextInt(400);
	randomSoundDelay = rand.nextInt(40);
	// Drop any idle wander path so newly angered pigmen turn toward the player immediately.
	setPathToEntity(nullptr);
}

// EntityZombie overrides the texture in 1.5.2 (zombie villager); the pig zombie overrides it back.
const char *EntityPigZombie::getEntityTexture() { return "/mob/pigzombie.png"; }

jstring EntityPigZombie::getLivingSound() { return "mob.zombiepig.zpig"; }
jstring EntityPigZombie::getHurtSound()   { return "mob.zombiepig.zpighurt"; }
jstring EntityPigZombie::getDeathSound()  { return "mob.zombiepig.zpigdeath"; }

int_t EntityPigZombie::getDropItemId()
{
	return Item::rottenFlesh != nullptr ? Item::rottenFlesh->shiftedIndex : 0;
}

void EntityPigZombie::dropFewItems(bool, int_t lootingLevel)
{
	int_t count = rand.nextInt(2 + lootingLevel);
	for (int_t i = 0; i < count; ++i)
		if (Item::rottenFlesh != nullptr)
			dropItem(Item::rottenFlesh->shiftedIndex, 1);
	count = rand.nextInt(2 + lootingLevel);
	for (int_t i = 0; i < count; ++i)
		if (Item::goldNugget != nullptr)
			dropItem(Item::goldNugget->shiftedIndex, 1);
}

void EntityPigZombie::dropRareDrop(int_t lootingRoll)
{
	if (lootingRoll > 0)
	{
		if (Item::swordGold == nullptr)
			return;
		ItemStack *stack = new ItemStack(Item::swordGold);
		EnchantmentHelper::addRandomEnchantment(rand, stack, 5);
		entityDropItem(stack, 0.0f);
		return;
	}
	switch (rand.nextInt(3))
	{
	case 0: if (Item::ingotGold != nullptr) dropItem(Item::ingotGold->shiftedIndex, 1); break;
	case 1: if (Item::swordGold != nullptr) dropItem(Item::swordGold->shiftedIndex, 1); break;
	case 2: if (Item::helmetGold != nullptr) dropItem(Item::helmetGold->shiftedIndex, 1); break;
	}
}

ItemStack *EntityPigZombie::getHeldItem()
{
	ItemStack *held = EntityZombie::getHeldItem();
	return held != nullptr ? held : defaultHeldItem;
}

void EntityPigZombie::setHeldItemOverride(ItemStack *stack)
{
	setCurrentItemOrArmor(0, stack);
}
