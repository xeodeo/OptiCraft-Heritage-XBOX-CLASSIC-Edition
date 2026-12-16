#include "AttributeInstance.h"
#include "AttributeModifier.h"
#include "EntityZombie.h"
#include "SharedMonsterAttributes.h"

#include <algorithm>
#include "Item.h"
#include "ItemStack.h"
#include "EntityAIAttackOnCollide.h"
#include "EntityAIBreakDoor.h"
#include "EntityAIHurtByTarget.h"
#include "EntityAILookIdle.h"
#include "EntityAIMoveThroughVillage.h"
#include "EntityAIMoveTwardsRestriction.h"
#include "EntityAINearestAttackableTarget.h"
#include "EntityAISwimming.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "EntityVillager.h"
#include "EntityItem.h"
#include "PathNavigate.h"
#include "MathHelper.h"
#include "World.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "DataWatcher.h"
#include "NBTTagCompound.h"
#include "Block.h"
#include "DamageSource.h"

EntityZombie::EntityZombie(World *world)
	: EntityMob(world)
{
	ensureEntityInit();
	texture = "/mob/zombie.png";
	moveSpeed = 0.23f;
	attackStrength = 4;
	conversionTime = 0;

	getNavigator()->setBreakDoors(true);
	tasks.addTask(0, new EntityAISwimming(this));
	tasks.addTask(1, new EntityAIBreakDoor(this));
	tasks.addTask(2, new EntityAIAttackOnCollide(this, typeid(EntityPlayer), moveSpeed, false));
	tasks.addTask(3, new EntityAIAttackOnCollide(this, typeid(EntityVillager), moveSpeed, true));
	tasks.addTask(4, new EntityAIMoveTwardsRestriction(this, moveSpeed));
	tasks.addTask(5, new EntityAIMoveThroughVillage(this, moveSpeed, false));
	tasks.addTask(6, new EntityAIWander(this, moveSpeed));
	tasks.addTask(7, new EntityAIWatchClosest(this, typeid(EntityPlayer), 8.0f));
	tasks.addTask(7, new EntityAILookIdle(this));
	targetTasks.addTask(1, new EntityAIHurtByTarget(this, false));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityPlayer), 16.0f, 0, true));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityVillager), 16.0f, 0, false));
}

EntityZombie::~EntityZombie()
{
}

void EntityZombie::entityInit()
{
	EntityMob::entityInit();
	dataWatcher->addObject(12, static_cast<byte_t>(0));
	dataWatcher->addObject(13, static_cast<byte_t>(0));
	dataWatcher->addObject(14, static_cast<byte_t>(0));
}

void EntityZombie::onUpdate()
{
	if (!worldObj->multiplayerWorld && isConverting())
	{
		int_t boost = getConversionTimeBoost();
		conversionTime -= boost;
		if (conversionTime <= 0)
		{
			convertToVillager();
		}
	}
	EntityMob::onUpdate();
}

void EntityZombie::onLivingUpdate()
{
	// Babies (zombie and pigman) get a half-size box, also when the flag arrives from a
	// server through the data watcher; setPosition rebuilds the box after setSize.
	{
		const bool child = isChild();
		const float w = child ? 0.3f : 0.6f;
		if (width != w)
		{
			setSize(w, child ? 0.9f : 1.8f);
			setPosition(posX, posY, posZ);
		}
	}
	if (worldObj->isDaytime() && !worldObj->multiplayerWorld && !isChild())
	{
		float f = getEntityBrightness(1.0f);
		if (f > 0.5f && rand.nextFloat() * 30.0f < (f - 0.4f) * 2.0f &&
		    worldObj->canBlockSeeTheSky(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ)))
		{
			// Java 1.5.2 EntityZombie.java:94-110 - helmet/headgear blocks sun burn and takes durability damage.
			bool shouldBurn = true;
			ItemStack *helmet = getCurrentItemOrArmor(4);
			if (helmet != nullptr)
			{
				if (helmet->isItemStackDamageable())
				{
					helmet->setItemDamage(helmet->getItemDamage() + rand.nextInt(2));
					if (helmet->getItemDamage() >= helmet->getMaxDamage())
					{
						renderBrokenItemStack(helmet);
						setCurrentItemOrArmor(4, nullptr);
					}
				}
				shouldBurn = false;
			}
			if (shouldBurn)
			{
				setFire(8);
			}
		}
	}

	EntityMob::onLivingUpdate();
}

bool EntityZombie::isAIEnabled()
{
	return true;
}

void EntityZombie::applyEntityAttributes()
{
	EntityMob::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::followRange)->setAttribute(40.0);
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.23000000417232513);
	getEntityAttribute(SharedMonsterAttributes::attackDamage)->setAttribute(3.0);
}

int_t EntityZombie::getTotalArmorValue() const
{
	// Java 1.5.2 EntityZombie.java:56-62 - zombies have 2 natural armor plus worn armor, capped at 20.
	int_t total = EntityMob::getTotalArmorValue() + 2;
	if (total > 20)
		total = 20;
	return total;
}

float EntityZombie::getSpeedModifier()
{
	return EntityMob::getSpeedModifier() * (isChild() ? 1.5f : 1.0f);
}

const char *EntityZombie::getEntityTexture()
{
	return isVillager() ? "/mob/zombie_villager.png" : "/mob/zombie.png";
}

bool EntityZombie::isChild()
{
	return dataWatcher->getWatchableObjectByte(12) == 1;
}

void EntityZombie::setChild(bool child)
{
	dataWatcher->updateObject(12, static_cast<byte_t>(child ? 1 : 0));
	// Java 1.6.4 EntityZombie.babySpeedBoostModifier (+50% op 1 on movementSpeed).
	static const AttributeUuid kBabySpeedUuid = AttributeUuid::fromString("B9766B59-9566-4402-BC1F-2EE2A276D836");
	static const AttributeModifier kBabySpeedMod = AttributeModifier(kBabySpeedUuid, "Baby speed boost", 0.5, 1).setSaved(false);
	if (AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed))
	{
		speed->removeModifier(kBabySpeedMod);
		if (child)
			speed->applyModifier(kBabySpeedMod);
	}
}

bool EntityZombie::isVillager() const
{
	return dataWatcher->getWatchableObjectByte(13) == 1;
}

void EntityZombie::setVillager(bool villager)
{
	dataWatcher->updateObject(13, static_cast<byte_t>(villager ? 1 : 0));
}

bool EntityZombie::isConverting() const
{
	return dataWatcher->getWatchableObjectByte(14) == 1;
}

void EntityZombie::startConversion(int_t time)
{
	conversionTime = time;
	dataWatcher->updateObject(14, static_cast<byte_t>(1));
	removePotionEffect(Potion::weakness->id);
	addPotionEffect(new PotionEffect(Potion::damageBoost->id, time, std::min(worldObj->difficultySetting - 1, 0)));
	worldObj->setEntityState(this, static_cast<byte_t>(16));
}

void EntityZombie::convertToVillager()
{
	EntityVillager *villager = new EntityVillager(worldObj);
	villager->setLocationAndAngles(posX, posY, posZ, rotationYaw, rotationPitch);
	villager->initCreature();
	villager->func_82187_q();
	if (isChild())
	{
		villager->setGrowingAge(-24000);
	}
	setDead();
	worldObj->spawnEntityInWorld(villager);
	villager->addPotionEffect(new PotionEffect(Potion::confusion->id, 200, 0));
	worldObj->playAuxSFXAtEntity(nullptr, 1017, static_cast<int_t>(posX), static_cast<int_t>(posY), static_cast<int_t>(posZ), 0);
}

int_t EntityZombie::getConversionTimeBoost()
{
	int_t boost = 1;
	if (rand.nextFloat() < 0.01f)
	{
		int_t count = 0;
		for (int_t x = static_cast<int_t>(posX) - 4; x < static_cast<int_t>(posX) + 4 && count < 14; ++x)
		{
			for (int_t y = static_cast<int_t>(posY) - 4; y < static_cast<int_t>(posY) + 4 && count < 14; ++y)
			{
				for (int_t z = static_cast<int_t>(posZ) - 4; z < static_cast<int_t>(posZ) + 4 && count < 14; ++z)
				{
					int_t blockId = worldObj->getBlockId(x, y, z);
					if ((Block::fenceIron != nullptr && blockId == Block::fenceIron->blockID) ||
						(Block::blockBed != nullptr && blockId == Block::blockBed->blockID))
					{
						if (rand.nextFloat() < 0.3f)
						{
							boost++;
						}
						count++;
					}
				}
			}
		}
	}
	return boost;
}

void EntityZombie::addRandomArmor()
{
	// Java 1.5.2 EntityZombie.java:197-207 - random armor set plus 1% (5% Hard) iron sword/shovel.
	EntityMob::addRandomArmor();
	if (rand.nextFloat() < (worldObj->difficultySetting == 3 ? 0.05f : 0.01f))
	{
		const int_t r = rand.nextInt(3);
		if (r == 0)
			setCurrentItemOrArmor(0, new ItemStack(Item::swordSteel));
		else
			setCurrentItemOrArmor(0, new ItemStack(Item::shovelSteel));
	}
}

void EntityZombie::initCreature()
{
	// Java 1.5.2 EntityZombie.java:262-277 - loot pickup chance, villager/baby roll, random armor + enchant.
	const int_t diff = (worldObj != nullptr && worldObj->difficultySetting >= 0 && worldObj->difficultySetting < 4)
		? worldObj->difficultySetting : 0;
	setCanPickUpLoot(rand.nextFloat() < pickUpLootProbability[diff]);
	if (worldObj->rand.nextFloat() < 0.05f)
	{
		setVillager(true);
	}
	if (worldObj->rand.nextFloat() < 0.05f)
	{
		setChild(true);
	}
	addRandomArmor();
	enchantEquipment();
}

bool EntityZombie::interact(EntityPlayer *entityPlayer)
{
	ItemStack *itemstack = entityPlayer->inventory->getCurrentItem();
	if (itemstack != nullptr && Item::appleGold != nullptr && itemstack->getItem() == Item::appleGold &&
		itemstack->getItemDamage() == 0 && isVillager() && Potion::weakness != nullptr && isPotionActive(Potion::weakness))
	{
		if (!entityPlayer->capabilities.isCreativeMode)
		{
			itemstack->stackSize--;
		}
		if (itemstack->stackSize <= 0)
		{
			entityPlayer->inventory->setInventorySlotContents(entityPlayer->inventory->currentItem, nullptr);
		}
		if (!worldObj->multiplayerWorld)
		{
			startConversion(rand.nextInt(2401) + 3600);
		}
		return true;
	}
	return false;
}

void EntityZombie::onKillEntity(EntityLivingBase *entityLiving)
{
	EntityMob::onKillEntity(entityLiving);
	if (worldObj->difficultySetting >= 2 && dynamic_cast<EntityVillager *>(entityLiving) != nullptr)
	{
		if (worldObj->difficultySetting == 2 && rand.nextBoolean())
		{
			return;
		}
		EntityZombie *zombie = new EntityZombie(worldObj);
		zombie->setLocationAndAngles(entityLiving->posX, entityLiving->posY, entityLiving->posZ, entityLiving->rotationYaw, entityLiving->rotationPitch);
		entityLiving->setDead();
		zombie->initCreature();
		zombie->setVillager(true);
		if (entityLiving->isChild())
		{
			zombie->setChild(true);
		}
		worldObj->spawnEntityInWorld(zombie);
		worldObj->playAuxSFXAtEntity(nullptr, 1016, static_cast<int_t>(posX), static_cast<int_t>(posY), static_cast<int_t>(posZ), 0);
	}
}

void EntityZombie::handleHealthUpdate(byte_t byte0)
{
	if (byte0 == 16)
	{
		worldObj->playSoundEffect(posX + 0.5, posY + 0.5, posZ + 0.5, "mob.zombie.remedy", 1.0f + rand.nextFloat(), rand.nextFloat() * 0.7f + 0.3f);
	}
	else
	{
		EntityMob::handleHealthUpdate(byte0);
	}
}

bool EntityZombie::attackEntityAsMob(Entity *entity)
{
	bool result = EntityMob::attackEntityAsMob(entity);
	if (result && getHeldItem() == nullptr && isBurning() && rand.nextFloat() < static_cast<float>(worldObj->difficultySetting) * 0.3f)
	{
		entity->setFire(2 * worldObj->difficultySetting);
	}
	return result;
}

int_t EntityZombie::getAttackStrength(Entity *)
{
	// Java 1.5.2 EntityZombie.java:141-150 - base 3 + wounded bonus + held weapon damage.
	ItemStack *held = getHeldItem();
	const float missingRatio = static_cast<float>(getMaxHealth() - getHealth()) / static_cast<float>(getMaxHealth());
	int_t dmg = 3 + MathHelper::floor_float(missingRatio * 4.0f);
	if (held != nullptr)
		dmg += held->getDamageVsEntity(this);
	return dmg;
}

jstring EntityZombie::getLivingSound() { return "mob.zombie"; }
jstring EntityZombie::getHurtSound()   { return "mob.zombiehurt"; }
jstring EntityZombie::getDeathSound()  { return "mob.zombiedeath"; }

int_t EntityZombie::getDropItemId()
{
	return Item::rottenFlesh != nullptr ? Item::rottenFlesh->shiftedIndex : 0;
}

EnumCreatureAttribute EntityZombie::getCreatureAttribute() const
{
	return EnumCreatureAttribute::UNDEAD;
}

void EntityZombie::dropRareDrop(int_t)
{
	switch (rand.nextInt(3))
	{
	case 0: if (Item::ingotIron != nullptr) dropItem(Item::ingotIron->shiftedIndex, 1); break;
	case 1: if (Item::carrot != nullptr) dropItem(Item::carrot->shiftedIndex, 1); break;
	case 2: if (Item::potato != nullptr) dropItem(Item::potato->shiftedIndex, 1); break;
	}
}

void EntityZombie::writeEntityToNBT(NBTTagCompound *tag)
{
	EntityMob::writeEntityToNBT(tag);
	if (isChild())
	{
		tag->setBoolean("IsBaby", true);
	}
	if (isVillager())
	{
		tag->setBoolean("IsVillager", true);
	}
	tag->setInteger("ConversionTime", isConverting() ? conversionTime : -1);
}

void EntityZombie::readEntityFromNBT(NBTTagCompound *tag)
{
	EntityMob::readEntityFromNBT(tag);
	if (tag->getBoolean("IsBaby"))
	{
		setChild(true);
	}
	if (tag->getBoolean("IsVillager"))
	{
		setVillager(true);
	}
	if (tag->hasKey("ConversionTime") && tag->getInteger("ConversionTime") > -1)
	{
		startConversion(tag->getInteger("ConversionTime"));
	}
}
