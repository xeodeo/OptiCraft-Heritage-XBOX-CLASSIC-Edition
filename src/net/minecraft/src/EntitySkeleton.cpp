#include "AttributeInstance.h"
#include "EntitySkeleton.h"
#include "SharedMonsterAttributes.h"

#include <cmath>
#include "java/Math.h"

#include "EntityArrow.h"
#include "EntityAIArrowAttack.h"
#include "EntityAIAttackOnCollide.h"
#include "EntityAIFleeSun.h"
#include "EntityAIHurtByTarget.h"
#include "EntityAILookIdle.h"
#include "EntityAINearestAttackableTarget.h"
#include "EntityAIRestrictSun.h"
#include "EntityAISwimming.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityPlayer.h"
#include "AchievementList.h"
#include "DamageSource.h"
#include "Enchantment.h"
#include "EnchantmentHelper.h"
#include "Item.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"
#include "WorldProviderHell.h"
#include "NewFeatures.h"
#include "DataWatcher.h"

ItemStack *EntitySkeleton::defaultHeldItem = nullptr;

EntitySkeleton::EntitySkeleton(World *world)
	: EntityMob(world),
	  aiArrowAttack(new EntityAIArrowAttack(this, 0.25f, 20, 60, 15.0f)),
	  aiAttackOnCollide(new EntityAIAttackOnCollide(this, typeid(EntityPlayer), 0.31f, false))
{
	ensureEntityInit();
	texture = "/mob/skeleton.png";
	moveSpeed = 0.25f;
	attackStrength = 2;

	tasks.addTask(1, new EntityAISwimming(this));
	tasks.addTask(2, new EntityAIRestrictSun(this));
	tasks.addTask(3, new EntityAIFleeSun(this, moveSpeed));
	tasks.addTask(5, new EntityAIWander(this, moveSpeed));
	tasks.addTask(6, new EntityAIWatchClosest(this, typeid(EntityPlayer), 8.0f));
	tasks.addTask(6, new EntityAILookIdle(this));
	targetTasks.addTask(1, new EntityAIHurtByTarget(this, false));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityPlayer), 16.0f, 0, true));

	if (defaultHeldItem == nullptr)
	{
		defaultHeldItem = new ItemStack(Item::bow, 1);
	}

	if (world != nullptr && !world->multiplayerWorld)
	{
		setCombatTask();
	}
}

EntitySkeleton::~EntitySkeleton()
{
	tasks.removeTask(aiArrowAttack);
	tasks.removeTask(aiAttackOnCollide);
	delete aiArrowAttack;
	delete aiAttackOnCollide;
}

void EntitySkeleton::entityInit()
{
	EntityMob::entityInit();
	dataWatcher->addObject(13, static_cast<byte_t>(0));
}

int_t EntitySkeleton::getSkeletonType() const
{
	return dataWatcher->getWatchableObjectByte(13);
}

void EntitySkeleton::setSkeletonType(int_t type)
{
	dataWatcher->updateObject(13, static_cast<byte_t>(type));
	immuneToFire = (type == 1);
	if (type == 1)
	{
		setSize(0.72f, 2.34f);
		// Java 1.6.4 EntitySkeleton.onSpawnWithEgg gives wither skeletons attackDamage 4.0
		// (then the stone sword adds 5). Set here too so 1.5.2 saves, which carry no
		// "Attributes" tag, and spawn eggs/commands get the same 4 + weapon as Java.
		if (AttributeInstance *dmg = getEntityAttribute(SharedMonsterAttributes::attackDamage))
			dmg->setAttribute(4.0);
	}
	else
	{
		setSize(0.6f, 1.8f);
	}
}

const char *EntitySkeleton::getEntityTexture()
{
	return getSkeletonType() == 1 ? "/mob/skeleton_wither.png" : "/mob/skeleton.png";
}

void EntitySkeleton::setCombatTask()
{
	tasks.removeTask(aiAttackOnCollide);
	tasks.removeTask(aiArrowAttack);
	ItemStack *held = getHeldItem();
	if (held != nullptr && Item::bow != nullptr && held->itemID == Item::bow->shiftedIndex)
	{
		tasks.addTask(4, aiArrowAttack, false);
	}
	else
	{
		tasks.addTask(4, aiAttackOnCollide, false);
	}
}

void EntitySkeleton::addRandomArmor()
{
	// Java 1.5.2 EntitySkeleton.java:178-181 - random armor plus bow in hand.
	EntityMob::addRandomArmor();
	setCurrentItemOrArmor(0, new ItemStack(Item::bow));
}

void EntitySkeleton::initCreature()
{
	if (NewFeatures::enabledForWorld(worldObj) && dynamic_cast<WorldProviderHell *>(worldObj->worldProvider) != nullptr)
	{
		// 1.16.5 Nether (NewFeatures worlds): SKELETON and WITHER_SKELETON are
		// separate entity types there, so a skeleton never turns into a wither
		// skeleton by itself (no 80 % roll in soul sand valley). Wither
		// skeletons only come from the fortress spawn list
		// (WitherSkeletonSpawn1165, made with type 1 before this call), with
		// WitherSkeleton.populateDefaultEquipmentSlots' stone sword.
		const bool wither = getSkeletonType() == 1;
		if (wither)
		{
			setCurrentItemOrArmor(0, new ItemStack(Item::swordStone));
		}
		else
		{
			addRandomArmor();
			enchantEquipment();
		}
		// Java 1.6.4: loot pickup 55 % x regional tension, pumpkin on Halloween.
		setCanPickUpLoot(rand.nextFloat() < 0.55f * worldObj->getLocationTensionFactor(posX, posY, posZ));
		tryHalloweenPumpkin();
		setCombatTask();
		return;
	}
	if (dynamic_cast<WorldProviderHell *>(worldObj->worldProvider) != nullptr && rand.nextInt(5) > 0)
	{
		setSkeletonType(1);
		setCurrentItemOrArmor(0, new ItemStack(Item::swordStone));
	}
	else
	{
		setSkeletonType(0);
		addRandomArmor();
		enchantEquipment();
	}
	// Java 1.6.4 EntitySkeleton.onSpawnWithEgg: loot pickup is 55 % x regional tension (1.5.2: a fixed
	// table per difficulty), then the Halloween pumpkin.
	setCanPickUpLoot(rand.nextFloat() < 0.55f * worldObj->getLocationTensionFactor(posX, posY, posZ));
	tryHalloweenPumpkin();
	setCombatTask();
}

void EntitySkeleton::updateRidden()
{
	// Java 1.6.4 EntitySkeleton.updateRidden: a jockey turns its body with the spider it rides.
	EntityMob::updateRidden();
	if (EntityCreature *mount = dynamic_cast<EntityCreature *>(ridingEntity))
		renderYawOffset = mount->renderYawOffset;
}

void EntitySkeleton::attackEntityWithRangedAttack(EntityLivingBase *target, float distanceFactor)
{
	EntityArrow *arrow = new EntityArrow(worldObj, this, target, 1.6f, static_cast<float>(14 - worldObj->difficultySetting * 4));
	int_t power = EnchantmentHelper::getEnchantmentLevel(Enchantment::power->effectId, getHeldItem());
	int_t punch = EnchantmentHelper::getEnchantmentLevel(Enchantment::punch->effectId, getHeldItem());
	arrow->setDamage(static_cast<double>(distanceFactor * 2.0f) + rand.nextGaussian() * 0.25 + static_cast<double>(static_cast<float>(worldObj->difficultySetting) * 0.11f));
	if (power > 0)
	{
		arrow->setDamage(arrow->getDamage() + static_cast<double>(power) * 0.5 + 0.5);
	}
	if (punch > 0)
	{
		arrow->setKnockbackStrength(punch);
	}
	if (EnchantmentHelper::getEnchantmentLevel(Enchantment::flame->effectId, getHeldItem()) > 0 || getSkeletonType() == 1)
	{
		arrow->setFire(100);
	}
	worldObj->playSoundAtEntity(this, "random.bow", 1.0f, 1.0f / (rand.nextFloat() * 0.4f + 0.8f));
	worldObj->spawnEntityInWorld(arrow);
}

int_t EntitySkeleton::getAttackStrength(Entity *entity)
{
	// Java 1.5.2 EntitySkeleton.java:76-88 - wither skeletons deal 4 + weapon damage.
	if (getSkeletonType() == 1)
	{
		ItemStack *held = getHeldItem();
		int_t dmg = 4;
		if (held != nullptr)
			dmg += held->getDamageVsEntity(this);
		return dmg;
	}
	return EntityMob::getAttackStrength(entity);
}

bool EntitySkeleton::attackEntityAsMob(Entity *entity)
{
	if (EntityMob::attackEntityAsMob(entity))
	{
		if (getSkeletonType() == 1 && entity != nullptr && entity->isLiving() && Potion::wither != nullptr)
		{
			static_cast<EntityLivingBase *>(entity)->addPotionEffect(new PotionEffect(Potion::wither->id, 200, 0));
		}
		return true;
	}
	return false;
}

void EntitySkeleton::onLivingUpdate()
{
	if (worldObj->isDaytime() && !worldObj->multiplayerWorld && getSkeletonType() == 0)
	{
		float f = getEntityBrightness(1.0f);
		if (f > 0.5f && rand.nextFloat() * 30.0f < (f - 0.4f) * 2.0f &&
		    worldObj->canBlockSeeTheSky(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ)))
		{
			// Java 1.5.2 EntitySkeleton.java:102-118 - helmet/headgear blocks sun burn and takes durability damage.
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

	if (worldObj->multiplayerWorld && getSkeletonType() == 1)
	{
		setSize(0.72f, 2.34f);
	}

	EntityMob::onLivingUpdate();
}

void EntitySkeleton::onDeath(const DamageSource &source)
{
	EntityMob::onDeath(source);
	EntityArrow *arrow = dynamic_cast<EntityArrow *>(source.getSourceOfDamage());
	EntityPlayer *player = dynamic_cast<EntityPlayer *>(source.getEntity());
	if (arrow != nullptr && player != nullptr)
	{
		const double dx = player->posX - posX;
		const double dz = player->posZ - posZ;
		if (dx * dx + dz * dz >= 2500.0 && AchievementList::snipeSkeleton != nullptr)
			player->triggerAchievement(AchievementList::snipeSkeleton);
	}
}

bool EntitySkeleton::isAIEnabled()
{
	return true;
}

void EntitySkeleton::applyEntityAttributes()
{
	EntityMob::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.25);
}

jstring EntitySkeleton::getLivingSound() { return "mob.skeleton"; }
jstring EntitySkeleton::getHurtSound()   { return "mob.skeletonhurt"; }
jstring EntitySkeleton::getDeathSound()  { return "mob.skeletonhurt"; }

void EntitySkeleton::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityMob::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setByte("SkeletonType", static_cast<byte_t>(getSkeletonType()));
}

void EntitySkeleton::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityMob::readEntityFromNBT(nbttagcompound);
	if (nbttagcompound->hasKey("SkeletonType"))
	{
		setSkeletonType(nbttagcompound->getByte("SkeletonType"));
	}
	// Backwards-compat with worlds saved before equipment[5]: ensure wither skeletons keep a stone sword.
	if (getSkeletonType() == 1 && !nbttagcompound->hasKey("Equipment") && getCurrentItemOrArmor(0) == nullptr && Item::swordStone != nullptr)
	{
		setCurrentItemOrArmor(0, new ItemStack(Item::swordStone));
	}
	setCombatTask();
}

int_t EntitySkeleton::getDropItemId()
{
	return Item::arrow != nullptr ? Item::arrow->shiftedIndex : 0;
}

void EntitySkeleton::dropFewItems(bool, int_t lootingLevel)
{
	if (getSkeletonType() == 1)
	{
		int_t coalCount = rand.nextInt(3 + lootingLevel) - 1;
		for (int_t i = 0; i < coalCount; ++i)
		{
			if (Item::coal != nullptr)
				dropItem(Item::coal->shiftedIndex, 1);
		}
	}
	else
	{
		int_t arrowCount = rand.nextInt(3 + lootingLevel);
		for (int_t i = 0; i < arrowCount; ++i)
		{
			if (Item::arrow != nullptr)
				dropItem(Item::arrow->shiftedIndex, 1);
		}
	}

	int_t boneCount = rand.nextInt(3 + lootingLevel);
	for (int_t i = 0; i < boneCount; ++i)
	{
		if (Item::bone != nullptr)
			dropItem(Item::bone->shiftedIndex, 1);
	}
}

void EntitySkeleton::dropRareDrop(int_t lootingRoll)
{
	if (getSkeletonType() == 1)
	{
		if (Item::skull != nullptr)
		{
			entityDropItem(new ItemStack(Item::skull->shiftedIndex, 1, 1), 0.0f);
		}
	}
	else
	{
		if (Item::bow == nullptr)
			return;
		if (lootingRoll > 0)
		{
			ItemStack *stack = new ItemStack(Item::bow);
			EnchantmentHelper::addRandomEnchantment(rand, stack, 5);
			entityDropItem(stack, 0.0f);
		}
		else
		{
			dropItem(Item::bow->shiftedIndex, 1);
		}
	}
}

ItemStack *EntitySkeleton::getHeldItem()
{
	ItemStack *held = EntityMob::getHeldItem();
	return held != nullptr ? held : defaultHeldItem;
}

void EntitySkeleton::setCurrentItemOrArmor(int_t slot, ItemStack *stack)
{
	// Java 1.5.2 EntitySkeleton.java:272-278 - switch between bow and melee AI when slot 0 changes.
	EntityMob::setCurrentItemOrArmor(slot, stack);
	if (worldObj != nullptr && !worldObj->multiplayerWorld && slot == 0)
	{
		setCombatTask();
	}
}

EnumCreatureAttribute EntitySkeleton::getCreatureAttribute() const
{
	return EnumCreatureAttribute::UNDEAD;
}
