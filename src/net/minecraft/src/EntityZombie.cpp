#include "AttributeInstance.h"
#include "AttributeModifier.h"
#include "EntityZombie.h"
#include "EntityChicken.h"
#include <typeinfo>
#include "SharedMonsterAttributes.h"
#include "RangedAttribute.h"
#include "BaseAttributeMap.h"
#include "AxisAlignedBB.h"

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
	// Java 1.7.10: the door-breaking task (priority 1) is added by setCanBreakDoors.
	breakDoorTask.reset(new EntityAIBreakDoor(this));
	tasks.addTask(2, new EntityAIAttackOnCollide(this, typeid(EntityPlayer), moveSpeed, false));
	tasks.addTask(3, new EntityAIAttackOnCollide(this, typeid(EntityVillager), moveSpeed, true));
	tasks.addTask(4, new EntityAIMoveTwardsRestriction(this, moveSpeed));
	tasks.addTask(5, new EntityAIMoveThroughVillage(this, moveSpeed, false));
	tasks.addTask(6, new EntityAIWander(this, moveSpeed));
	tasks.addTask(7, new EntityAIWatchClosest(this, typeid(EntityPlayer), 8.0f));
	tasks.addTask(7, new EntityAILookIdle(this));
	// Java 1.6.4: EntityAIHurtByTarget(this, true) -- a hit zombie calls the zombies around it (1.5.2: false).
	targetTasks.addTask(1, new EntityAIHurtByTarget(this, true));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityPlayer), 16.0f, 0, true));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityVillager), 16.0f, 0, false));
}

EntityZombie::~EntityZombie()
{
}

void EntityZombie::setCanBreakDoors(bool value)
{
	if (breakDoors == value)
		return;
	breakDoors = value;
	// The task stays owned by the zombie (ownsAction = false) so it can be removed and re-added.
	if (value)
		tasks.addTask(1, breakDoorTask.get(), false);
	else
		tasks.removeTask(breakDoorTask.get());
}

int_t EntityZombie::getExperiencePoints(EntityPlayer *player)
{
	// Java 1.7.10 EntityZombie.java:123-130: baby zombies give 2.5x experience.
	if (isChild())
		experienceValue = static_cast<int_t>(static_cast<float>(experienceValue) * 2.5f);
	return EntityMob::getExperiencePoints(player);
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

	// Java 1.7.10 EntityZombie.java:180-182: a jockey steers its chicken along its own path.
	if (isRiding() && getAttackTarget() != nullptr)
		if (EntityChicken *chicken = dynamic_cast<EntityChicken *>(ridingEntity))
			if (chicken->getNavigator() != nullptr && getNavigator() != nullptr)
				chicken->getNavigator()->setPath(getNavigator()->getPath(), 1.5f);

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
	// Java 1.6.4: every zombie starts with a 0-10 % chance to call reinforcements (Hard only).
	getAttributeMap()->registerAttribute(spawnReinforcementsChance())->setAttribute(rand.nextDouble() * static_cast<double>(0.1f));
}

const Attribute *EntityZombie::spawnReinforcementsChance()
{
	static RangedAttribute *attribute = []()
	{
		RangedAttribute *a = new RangedAttribute("zombie.spawnReinforcements", 0.0, 0.0, 1.0);
		a->setDescription("Spawn Reinforcements Chance");
		return a;
	}();
	return attribute;
}

bool EntityZombie::canDespawn()
{
	// Java 1.6.4: a zombie villager being cured never despawns.
	return !isConverting();
}

bool EntityZombie::attackEntityFrom(const DamageSource &source, float damage)
{
	if (!EntityMob::attackEntityFrom(source, damage))
		return false;

	// Java 1.6.4 EntityZombie.attackEntityFrom: in Hard, with the reinforcement chance, a hurt zombie
	// spawns another one 7-40 blocks away, in the dark, which goes for the same target.
	EntityLivingBase *target = getAttackTarget();
	if (target == nullptr)
		target = EntityLivingBase::asLivingBase(getTarget());
	if (target == nullptr)
		target = EntityLivingBase::asLivingBase(source.getEntity());

	AttributeInstance *chance = getEntityAttribute(spawnReinforcementsChance());
	if (target != nullptr && worldObj->difficultySetting >= 3 && chance != nullptr &&
		static_cast<double>(rand.nextFloat()) < chance->getAttributeValue())
	{
		const int_t x = MathHelper::floor_double(posX);
		const int_t y = MathHelper::floor_double(posY);
		const int_t z = MathHelper::floor_double(posZ);
		EntityZombie *reinforcement = new EntityZombie(worldObj);
		bool spawned = false;

		for (int_t attempt = 0; attempt < 50; ++attempt)
		{
			const int_t sx = x + MathHelper::getRandomIntegerInRange(rand, 7, 40) * MathHelper::getRandomIntegerInRange(rand, -1, 1);
			const int_t sy = y + MathHelper::getRandomIntegerInRange(rand, 7, 40) * MathHelper::getRandomIntegerInRange(rand, -1, 1);
			const int_t sz = z + MathHelper::getRandomIntegerInRange(rand, 7, 40) * MathHelper::getRandomIntegerInRange(rand, -1, 1);
			if (worldObj->doesBlockHaveSolidTopSurface(sx, sy - 1, sz) && worldObj->getBlockLightValue(sx, sy, sz) < 10)
			{
				reinforcement->setPosition(static_cast<double>(sx), static_cast<double>(sy), static_cast<double>(sz));
				if (worldObj->checkIfAABBIsClear(reinforcement->boundingBox) &&
					worldObj->getCollidingBoundingBoxes(reinforcement, reinforcement->boundingBox).empty() &&
					!worldObj->isAnyLiquid(reinforcement->boundingBox))
				{
					if (worldObj->spawnEntityInWorld(reinforcement))
					{
						spawned = true;
						reinforcement->setAttackTarget(target);
						reinforcement->onSpawnWithEgg();
						// Each call costs both zombies 5 points of chance, so it dies out.
						chance->applyModifier(AttributeModifier("Zombie reinforcement caller charge", static_cast<double>(-0.05f), 0));
						if (AttributeInstance *other = reinforcement->getEntityAttribute(spawnReinforcementsChance()))
							other->applyModifier(AttributeModifier("Zombie reinforcement callee charge", static_cast<double>(-0.05f), 0));
					}
					break;
				}
			}
		}
		if (!spawned)
			delete reinforcement;
	}
	return true;
}

int_t EntityZombie::getTotalArmorValue() const
{
	// Java 1.5.2 EntityZombie.java:56-62 - zombies have 2 natural armor plus worn armor, capped at 20.
	int_t total = EntityMob::getTotalArmorValue() + 2;
	if (total > 20)
		total = 20;
	return total;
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
	villager->onSpawnWithEgg();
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
	// 1.5.2 entry point kept for the callers that still use it (village siege, mods): same as
	// onSpawnWithEgg(null) in Java 1.6.4.
	onSpawnWithEgg();
}

void EntityZombie::onSpawnWithEgg(EntityLivingData &data)
{
	// Java 1.6.4 EntityZombie.onSpawnWithEgg.
	applyRandomSpawnBonus();
	const float tension = worldObj->getLocationTensionFactor(posX, posY, posZ);
	// Loot pickup: 55 % x regional tension (1.5.2 used a fixed table per difficulty).
	setCanPickUpLoot(rand.nextFloat() < 0.55f * tension);
	if (data.kind == EntityLivingData::NONE)
	{
		// EntityZombieGroupData: the first zombie of a pack decides baby (5 %) and villager (5 %) for
		// the whole pack, so babies and zombie villagers come in groups.
		data.kind = EntityLivingData::ZOMBIE;
		data.zombieChild = worldObj->rand.nextFloat() < 0.05f;
		data.zombieVillager = worldObj->rand.nextFloat() < 0.05f;
	}
	if (data.kind == EntityLivingData::ZOMBIE)
	{
		if (data.zombieVillager)
			setVillager(true);
		if (data.zombieChild)
		{
			setChild(true);
			// Java 1.7.10 EntityZombie.java:389-403 (chicken jockey): 5 % of baby zombies take a
			// free chicken within 5/3/5 blocks, else 5 % bring their own.
			if (!worldObj->multiplayerWorld && worldObj->rand.nextFloat() < 0.05f)
			{
				AxisAlignedBB *box = boundingBox != nullptr ? boundingBox->expand(5.0, 3.0, 5.0) : nullptr;
				EntityChicken *mount = nullptr;
				if (box != nullptr)
				{
					// IEntitySelector.field_152785_b: alive and nobody riding it.
					const std::vector<Entity *> &chickens = worldObj->getEntitiesWithinAABB(typeid(EntityChicken), box);
					for (Entity *e : chickens)
						if (e != nullptr && e->isEntityAlive() && e->riddenByEntity == nullptr)
						{
							mount = static_cast<EntityChicken *>(e);
							break;
						}
				}
				if (mount != nullptr)
				{
					mount->setChickenJockey(true);
					mountEntity(mount);
				}
			}
			else if (!worldObj->multiplayerWorld && worldObj->rand.nextFloat() < 0.05f)
			{
				EntityChicken *chicken = new EntityChicken(worldObj);
				chicken->setLocationAndAngles(posX, posY, posZ, rotationYaw, 0.0f);
				chicken->onSpawnWithEgg();
				chicken->setChickenJockey(true);
				if (worldObj->spawnEntityInWorld(chicken))
					mountEntity(chicken);
				else
					delete chicken;
			}
		}
	}

	// Java 1.7.10 EntityZombie.java:407: 10 % x regional tension break doors (leaders always).
	setCanBreakDoors(rand.nextFloat() < tension * 0.1f);
	addRandomArmor();
	enchantEquipment();
	tryHalloweenPumpkin();

	if (AttributeInstance *knockback = getEntityAttribute(SharedMonsterAttributes::knockbackResistance))
		knockback->applyModifier(AttributeModifier("Random spawn bonus", rand.nextDouble() * static_cast<double>(0.05f), 0));
	// Java 1.7.10 EntityZombie.java:420-423: the follow range bonus scales with regional
	// tension and only applies above x1 (1.6.4 always added rand*1.5).
	{
		const double bonus = rand.nextDouble() * 1.5 * static_cast<double>(tension);
		if (bonus > 1.0)
			if (AttributeInstance *range = getEntityAttribute(SharedMonsterAttributes::followRange))
				range->applyModifier(AttributeModifier("Random zombie-spawn bonus", bonus, 2));
	}
	if (rand.nextFloat() < tension * 0.05f)
	{
		// Leader zombie: +50-75 % reinforcement chance and x2-x4 max health.
		if (AttributeInstance *chance = getEntityAttribute(spawnReinforcementsChance()))
			chance->applyModifier(AttributeModifier("Leader zombie bonus", rand.nextDouble() * 0.25 + 0.5, 0));
		if (AttributeInstance *health = getEntityAttribute(SharedMonsterAttributes::maxHealth))
			health->applyModifier(AttributeModifier("Leader zombie bonus", rand.nextDouble() * 3.0 + 1.0, 2));
		setCanBreakDoors(true);
	}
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
		zombie->onSpawnWithEgg();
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
	tag->setBoolean("CanBreakDoors", canBreakDoors());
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
	setCanBreakDoors(tag->getBoolean("CanBreakDoors"));
}
