#include "EntityLiving.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <vector>

#include "AttributeInstance.h"
#include "AttributeModifier.h"
#include "BaseAttributeMap.h"
#include "Block.h"
#include "DataWatcher.h"
#include "EnchantmentHelper.h"
#include "EntityBodyHelper.h"
#include "EntityCreeper.h"
#include "EntityGhast.h"
#include "EntityItem.h"
#include "AchievementList.h"
#include "EntityJumpHelper.h"
#include "EntityLookHelper.h"
#include "EntityMoveHelper.h"
#include "EntityPlayer.h"
#include "EntitySenses.h"
#include "GameRules.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemStack.h"
#include "ItemSword.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "NBTTagFloat.h"
#include "NBTTagList.h"
#include "PathNavigate.h"
#include "SharedMonsterAttributes.h"
#include "World.h"
#include "java/Arithmetic.h"
#include "java/Math.h"
#include "platform/PlatformTuning.h"

// Java 1.5.2/1.6.4 EntityLiving difficulty-scaled probabilities [Peaceful, Easy, Normal, Hard].
const float EntityLiving::enchantmentProbability[4]      = { 0.0f, 0.0f, 0.1f,  0.2f  };
const float EntityLiving::armorEnchantmentProbability[4] = { 0.0f, 0.0f, 0.25f, 0.5f  };
const float EntityLiving::armorProbability[4]            = { 0.0f, 0.0f, 0.05f, 0.07f };
const float EntityLiving::pickUpLootProbability[4]       = { 0.0f, 0.1f, 0.15f, 0.45f };

EntityLiving::EntityLiving(World *world)
	: EntityLivingBase(world)
{
	livingSoundTime = 0;
	defaultPitch = 0.0f;
	moveSpeed = 0.7f;
	lookHelper = new EntityLookHelper(this);
	moveHelper = new EntityMoveHelper(this);
	jumpHelper = new EntityJumpHelper(this);
	bodyHelper = new EntityBodyHelper(this);
	navigator = new PathNavigate(this, world, 16.0f);
	entitySenses = new EntitySenses(this);
	homePosition = ChunkCoordinates(0, 0, 0);
	maximumHomeDistance = -1.0f;
	attackTargetEntityId = -1;
	for (int_t i = 0; i < 5; ++i)
	{
		equipment[i] = nullptr;
		equipmentDropChances[i] = 0.085f;
	}
	canPickUpLoot = false;
	persistenceRequired = false;
	customNameCached = false;
	currentTarget = nullptr;
	numTicksToChaseTarget = 0;
#if PLATFORM_CACHE_NEAREST_PLAYER
	cachedNearestPlayer = nullptr;
	cachedNearestPlayerTick = -1;
	cachedNearestPlayerDistanceSq = 0.0f;
#endif

	// Register mob followRange attribute immediately (Java 1.6.4 EntityLiving.applyEntityAttributes).
	EntityLiving::applyEntityAttributes();

	// Java 1.6.4 EntityLiving.entityInit(): slot 10 = CustomName (string), slot 11 = CustomNameVisible (byte).
	if (!dataWatcher->hasObject(10))
		dataWatcher->addObject(10, std::string());
	if (!dataWatcher->hasObject(11))
		dataWatcher->addObject(11, static_cast<byte_t>(0));
}

EntityLiving::~EntityLiving()
{
	for (int_t i = 0; i < 5; ++i)
	{
		delete equipment[i];
		equipment[i] = nullptr;
	}
	delete lookHelper;
	delete moveHelper;
	delete jumpHelper;
	delete bodyHelper;
	delete navigator;
	delete entitySenses;
}

EntityLiving *EntityLiving::asLiving(Entity *entity)
{
	return entity != nullptr && entity->isLivingMob() ? static_cast<EntityLiving *>(entity) : nullptr;
}

void EntityLiving::entityInit()
{
	EntityLivingBase::entityInit();
	if (!dataWatcher->hasObject(10))
		dataWatcher->addObject(10, std::string());
	if (!dataWatcher->hasObject(11))
		dataWatcher->addObject(11, static_cast<byte_t>(0));
}

void EntityLiving::applyEntityAttributes()
{
	EntityLivingBase::applyEntityAttributes();
	AttributeInstance *follow = getAttributeMap()->registerAttribute(SharedMonsterAttributes::followRange);
	if (follow != nullptr)
		follow->setAttribute(16.0);
}

EntityLookHelper *EntityLiving::getLookHelper()
{
	return lookHelper;
}

EntityMoveHelper *EntityLiving::getMoveHelper()
{
	return moveHelper;
}

EntityJumpHelper *EntityLiving::getJumpHelper()
{
	return jumpHelper;
}

PathNavigate *EntityLiving::getNavigator()
{
	return navigator;
}

EntitySenses *EntityLiving::getEntitySenses()
{
	return entitySenses;
}

EntitySenses *EntityLiving::func_48090_aM()
{
	return entitySenses;
}

EntityLivingBase *EntityLiving::getAttackTarget()
{
	if (worldObj == nullptr || attackTargetEntityId < 0)
		return nullptr;
	return asLivingBase(worldObj->getEntityByID(attackTargetEntityId));
}

void EntityLiving::setAttackTarget(EntityLivingBase *target)
{
	attackTargetEntityId = target != nullptr ? target->entityId : -1;
}

void EntityLiving::setMoveForward(float value)
{
	moveForward = value;
}

void EntityLiving::setAIMoveSpeed(float value)
{
	EntityLivingBase::setAIMoveSpeed(value);
	setMoveForward(value);
}

void EntityLiving::func_48098_g(float value)
{
	setAIMoveSpeed(value);
}

float EntityLiving::func_48101_aR() const
{
	return getAIMoveSpeed();
}

void EntityLiving::eatGrassBonus()
{
}

bool EntityLiving::canAttackEntity(EntityLivingBase *target)
{
	return target != nullptr && func_48100_a(typeid(*target));
}

bool EntityLiving::func_48100_a(const std::type_info &type) const
{
	return type != typeid(EntityCreeper) && type != typeid(EntityGhast);
}

bool EntityLiving::isWithinHomeDistanceCurrentPosition() const
{
	return isWithinHomeDistance(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
}

bool EntityLiving::isWithinHomeDistance(int_t x, int_t y, int_t z) const
{
	if (maximumHomeDistance == -1.0f)
		return true;
	return homePosition.getDistanceSquared(x, y, z) < maximumHomeDistance * maximumHomeDistance;
}

void EntityLiving::setHomeArea(int_t x, int_t y, int_t z, int_t radius)
{
	homePosition.set(x, y, z);
	maximumHomeDistance = static_cast<float>(radius);
}

ChunkCoordinates EntityLiving::getHomePosition() const
{
	return homePosition;
}

float EntityLiving::getMaximumHomeDistance() const
{
	return maximumHomeDistance;
}

void EntityLiving::detachHome()
{
	maximumHomeDistance = -1.0f;
}

bool EntityLiving::hasHome() const
{
	return maximumHomeDistance != -1.0f;
}

int_t EntityLiving::getVerticalFaceSpeed()
{
	return 40;
}

void EntityLiving::applyRandomSpawnBonus()
{
	if (AttributeInstance *range = getEntityAttribute(SharedMonsterAttributes::followRange))
		range->applyModifier(AttributeModifier("Random spawn bonus", rand.nextGaussian() * 0.05, 1));
}

void EntityLiving::tryHalloweenPumpkin()
{
	if (getCurrentItemOrArmor(4) != nullptr)
		return;
	const time_t now = time(nullptr);
	const tm *date = localtime(&now);
	// Calendar.MONTH + 1 == 10 && DAY_OF_MONTH == 31; tm_mon counts from 0 like Calendar.
	if (date != nullptr && date->tm_mon + 1 == 10 && date->tm_mday == 31 && rand.nextFloat() < 0.25f)
	{
		Block *head = rand.nextFloat() < 0.1f ? Block::pumpkinLantern : Block::pumpkin;
		if (head != nullptr)
		{
			setCurrentItemOrArmor(4, new ItemStack(head));
			equipmentDropChances[4] = 0.0f;
		}
	}
}

void EntityLiving::onSpawnWithEgg(EntityLivingData &data)
{
	(void)data;
	applyRandomSpawnBonus();
	initCreature();
}

int_t EntityLiving::getTalkInterval()
{
	return 80;
}

void EntityLiving::playLivingSound()
{
	jstring s = getLivingSound();
	if (!s.empty()) // jstring != nullptr compiles to strlen(NULL): zombie groan crashed the 1.6.4 (16-12)
		worldObj->playSoundAtEntity(this, s, getSoundVolume(), getSoundPitch());
}

void EntityLiving::onEntityUpdate()
{
	EntityLivingBase::onEntityUpdate();
	if (isEntityAlive() && rand.nextInt(1000) < livingSoundTime++)
	{
		livingSoundTime = -getTalkInterval();
		playLivingSound();
	}
}

void EntityLiving::spawnExplosionParticle()
{
	for (int_t i = 0; i < 20; i++)
	{
		double d = rand.nextGaussian() * 0.02;
		double d1 = rand.nextGaussian() * 0.02;
		double d2 = rand.nextGaussian() * 0.02;
		double d3 = 10.0;
		const double particleX = (posX + static_cast<double>(rand.nextFloat() * width * 2.0f)) - static_cast<double>(width) - d * d3;
		const double particleY = (posY + static_cast<double>(rand.nextFloat() * height)) - d1 * d3;
		const double particleZ = (posZ + static_cast<double>(rand.nextFloat() * width * 2.0f)) - static_cast<double>(width) - d2 * d3;
		worldObj->spawnParticle("explode", particleX, particleY, particleZ, d, d1, d2);
	}
}

float EntityLiving::updateBodyYaw(float targetYaw, float distanceMoved)
{
	if (isAIEnabled() && bodyHelper != nullptr)
	{
		bodyHelper->updateRenderAngles();
		return distanceMoved;
	}
	return EntityLivingBase::updateBodyYaw(targetYaw, distanceMoved);
}

jstring EntityLiving::getLivingSound()
{
	return jstring(nullptr);
}

int_t EntityLiving::getDropItemId()
{
	return 0;
}

void EntityLiving::dropFewItems()
{
	int_t i = getDropItemId();
	if (i > 0)
	{
		int_t j = rand.nextInt(3);
		for (int_t k = 0; k < j; k++)
			dropItem(i, 1);
	}
}

void EntityLiving::dropFewItems(bool, int_t lootingLevel)
{
	int_t i = getDropItemId();
	if (i > 0)
	{
		int_t j = rand.nextInt(3);
		if (lootingLevel > 0)
			j += rand.nextInt(lootingLevel + 1);
		for (int_t k = 0; k < j; k++)
			dropItem(i, 1);
	}
}

int_t EntityLiving::getExperiencePoints(EntityPlayer *player)
{
	(void)player;
	if (experienceValue > 0)
	{
		int_t xp = experienceValue;
		for (int_t i = 0; i < 5; ++i)
		{
			if (equipment[i] != nullptr && equipmentDropChances[i] <= 1.0f)
				xp += 1 + rand.nextInt(3);
		}
		return xp;
	}
	return experienceValue;
}

void EntityLiving::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityLivingBase::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setBoolean("CanPickUpLoot", canPickUpLoot);
	nbttagcompound->setBoolean("PersistenceRequired", persistenceRequired);
	{
		NBTTagList *eqList = new NBTTagList();
		for (int_t i = 0; i < 5; ++i)
		{
			NBTTagCompound *slotTag = new NBTTagCompound();
			if (equipment[i] != nullptr)
				equipment[i]->writeToNBT(slotTag);
			eqList->appendTag(slotTag);
		}
		nbttagcompound->setTag("Equipment", eqList);
	}
	{
		NBTTagList *chancesList = new NBTTagList();
		for (int_t i = 0; i < 5; ++i)
			chancesList->appendTag(new NBTTagFloat(equipmentDropChances[i]));
		nbttagcompound->setTag("DropChances", chancesList);
	}
	nbttagcompound->setString("CustomName", getCustomNameTag());
	nbttagcompound->setBoolean("CustomNameVisible", getAlwaysRenderNameTag());
	writeLeashToNBT(nbttagcompound);
}

void EntityLiving::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityLivingBase::readEntityFromNBT(nbttagcompound);
	setCanPickUpLoot(nbttagcompound->getBoolean("CanPickUpLoot"));
	persistenceRequired = nbttagcompound->getBoolean("PersistenceRequired");
	if (nbttagcompound->hasKey("CustomName"))
	{
		const std::string savedName = nbttagcompound->getString("CustomName");
		if (!savedName.empty())
			setCustomNameTag(savedName);
	}
	setAlwaysRenderNameTag(nbttagcompound->getBoolean("CustomNameVisible"));
	if (nbttagcompound->hasKey("Equipment"))
	{
		NBTTagList *eqList = nbttagcompound->getTagList("Equipment");
		if (eqList != nullptr)
		{
			const int_t count = std::min<int_t>(5, eqList->tagCount());
			for (int_t i = 0; i < count; ++i)
			{
				NBTTagCompound *slotTag = dynamic_cast<NBTTagCompound *>(eqList->tagAt(i));
				setCurrentItemOrArmor(i, slotTag != nullptr ? ItemStack::loadItemStackFromNBT(slotTag) : nullptr);
			}
		}
	}
	if (nbttagcompound->hasKey("DropChances"))
	{
		NBTTagList *chancesList = nbttagcompound->getTagList("DropChances");
		if (chancesList != nullptr)
		{
			const int_t count = std::min<int_t>(5, chancesList->tagCount());
			for (int_t i = 0; i < count; ++i)
			{
				if (NBTTagFloat *fTag = dynamic_cast<NBTTagFloat *>(chancesList->tagAt(i)))
					equipmentDropChances[i] = fTag->floatValue;
			}
		}
	}
	readLeashFromNBT(nbttagcompound);
}

void EntityLiving::onLivingUpdate()
{
	EntityLivingBase::onLivingUpdate();

	// Java 1.6.4 EntityLiving.onLivingUpdate - pick up dropped weapons/armor when CanPickUpLoot is enabled.
	if (!worldObj->multiplayerWorld && canPickUpLoot && !isDead && getHealth() > 0.0f &&
	    worldObj->getGameRules().getGameRuleBooleanValue("mobGriefing"))
	{
		std::vector<Entity *> items = worldObj->getEntitiesWithinAABB(typeid(EntityItem), boundingBox->expand(1.0, 0.0, 1.0));
		for (Entity *ent : items)
		{
			EntityItem *itemEnt = dynamic_cast<EntityItem *>(ent);
			if (itemEnt == nullptr || itemEnt->isDead || itemEnt->getEntityItem() == nullptr)
				continue;
			ItemStack *groundStack = itemEnt->getEntityItem();
			const int_t slot = getArmorPosition(groundStack);
			if (slot < 0 || slot >= 5)
				continue;

			bool shouldEquip = true;
			ItemStack *current = getCurrentItemOrArmor(slot);
			if (current != nullptr)
			{
				if (slot == 0)
				{
					ItemSword *groundSword = dynamic_cast<ItemSword *>(groundStack->getItem());
					ItemSword *curSword = dynamic_cast<ItemSword *>(current->getItem());
					if (groundSword != nullptr && curSword == nullptr)
					{
						shouldEquip = true;
					}
					else if (groundSword != nullptr && curSword != nullptr)
					{
						const int_t gDmg = groundSword->getDamageVsEntity(this);
						const int_t cDmg = curSword->getDamageVsEntity(this);
						if (gDmg == cDmg)
							shouldEquip = groundStack->getItemDamage() > current->getItemDamage() ||
							              (groundStack->hasTagCompound() && !current->hasTagCompound());
						else
							shouldEquip = gDmg > cDmg;
					}
					else
					{
						shouldEquip = false;
					}
				}
				else
				{
					ItemArmor *groundArmor = dynamic_cast<ItemArmor *>(groundStack->getItem());
					ItemArmor *curArmor = dynamic_cast<ItemArmor *>(current->getItem());
					if (groundArmor != nullptr && curArmor == nullptr)
					{
						shouldEquip = true;
					}
					else if (groundArmor != nullptr && curArmor != nullptr)
					{
						if (groundArmor->damageReduceAmount == curArmor->damageReduceAmount)
							shouldEquip = groundStack->getItemDamage() > current->getItemDamage() ||
							              (groundStack->hasTagCompound() && !current->hasTagCompound());
						else
							shouldEquip = groundArmor->damageReduceAmount > curArmor->damageReduceAmount;
					}
					else
					{
						shouldEquip = false;
					}
				}
			}

			if (shouldEquip)
			{
				if (current != nullptr && rand.nextFloat() - 0.1f < equipmentDropChances[slot])
				{
					equipment[slot] = nullptr;
					entityDropItem(current, 0.0f);
				}
				// Java 1.7.10 EntityLiving.onLivingUpdate:354-359: a mob taking a thrown diamond
				// also gives its thrower diamondsToYou.
				if (groundStack->itemID == Item::diamond->shiftedIndex && !itemEnt->thrower.empty() &&
				    AchievementList::diamondsToYou != nullptr)
					if (EntityPlayer *thrower = worldObj->getPlayerEntityByName(itemEnt->thrower))
						thrower->triggerAchievement(AchievementList::diamondsToYou);
				ItemStack *picked = groundStack->copy();
				setCurrentItemOrArmor(slot, picked);
				equipmentDropChances[slot] = 2.0f;
				persistenceRequired = true;
				itemEnt->setDead();
			}
		}
	}
}

bool EntityLiving::canDespawn()
{
	return true;
}

#if PLATFORM_CACHE_NEAREST_PLAYER
void EntityLiving::refreshNearestPlayerCache()
{
	if (cachedNearestPlayerTick == ticksExisted)
		return;

	cachedNearestPlayerTick = ticksExisted;
	cachedNearestPlayer = nullptr;
	cachedNearestPlayerDistanceSq = 0.0f;
	if (worldObj == nullptr || worldObj->playerEntities.empty())
		return;

	float nearestDistanceSq = 0.0f;
	for (EntityPlayer *player : worldObj->playerEntities)
	{
		if (player == nullptr)
			continue;
		const float dx = static_cast<float>(player->posX - posX);
		const float dy = static_cast<float>(player->posY - posY);
		const float dz = static_cast<float>(player->posZ - posZ);
		const float distanceSq = dx * dx + dy * dy + dz * dz;
		if (cachedNearestPlayer == nullptr || distanceSq < nearestDistanceSq)
		{
			cachedNearestPlayer = player;
			nearestDistanceSq = distanceSq;
		}
	}
	cachedNearestPlayerDistanceSq = nearestDistanceSq;
}

EntityPlayer *EntityLiving::getCachedNearestPlayer()
{
	refreshNearestPlayerCache();
	return cachedNearestPlayer;
}

float EntityLiving::getCachedNearestPlayerDistanceSq()
{
	refreshNearestPlayerCache();
	return cachedNearestPlayerDistanceSq;
}
#endif

#if PLATFORM_THROTTLE_ENTITY_AI
bool EntityLiving::shouldRunEntityDecisionAI()
{
	int_t aiTickDivisor = 1;
	EntityPlayer *nearestPlayer = getCachedNearestPlayer();
	if (nearestPlayer != nullptr)
	{
		const float playerDistanceSq = getCachedNearestPlayerDistanceSq();
		const float farRadius = PLATFORM_ENTITY_AI_FAR_RADIUS_BLOCKS;
		const float nearRadius = PLATFORM_ENTITY_AI_NEAR_RADIUS_BLOCKS;
		if (playerDistanceSq > farRadius * farRadius)
			aiTickDivisor = PLATFORM_ENTITY_AI_FAR_TICK_DIVISOR;
		else if (playerDistanceSq > nearRadius * nearRadius)
			aiTickDivisor = PLATFORM_ENTITY_AI_MID_TICK_DIVISOR;
	}

	return aiTickDivisor <= 1 ||
		((JavaArithmetic::intAdd(ticksExisted, entityId)) & (aiTickDivisor - 1)) == 0;
}
#endif

void EntityLiving::despawnEntity()
{
	if (persistenceRequired)
	{
		entityAge = 0;
		return;
	}
#if PLATFORM_CACHE_NEAREST_PLAYER
	EntityPlayer *entityplayer = getCachedNearestPlayer();
#else
	EntityPlayer *entityplayer = worldObj->getClosestPlayerToEntity(this, -1.0);
#endif
	if (entityplayer != nullptr)
	{
#if PLATFORM_FLOAT_ENTITY_AI_MATH
#if PLATFORM_CACHE_NEAREST_PLAYER
		const float d3 = getCachedNearestPlayerDistanceSq();
#else
		const float d = static_cast<float>(entityplayer->posX - posX);
		const float d1 = static_cast<float>(entityplayer->posY - posY);
		const float d2 = static_cast<float>(entityplayer->posZ - posZ);
		const float d3 = d * d + d1 * d1 + d2 * d2;
#endif
#else
		double d = entityplayer->posX - posX;
		double d1 = entityplayer->posY - posY;
		double d2 = entityplayer->posZ - posZ;
		double d3 = d * d + d1 * d1 + d2 * d2;
#endif
		if (canDespawn() && d3 > 16384.0)
			setEntityDead();
		if (entityAge > 600 && rand.nextInt(800) == 0 && d3 > 1024.0 && canDespawn())
			setEntityDead();
		else if (d3 < 1024.0)
			entityAge = 0;
	}
}

void EntityLiving::updateAITasks()
{
	++entityAge;
	despawnEntity();
	if (entitySenses != nullptr)
		entitySenses->clearSensingCache();
#if PLATFORM_THROTTLE_ENTITY_AI
	const bool evaluateTransitions = shouldRunEntityDecisionAI();
#else
	const bool evaluateTransitions = true;
#endif
	targetTasks.onUpdateTasks(evaluateTransitions);
	tasks.onUpdateTasks(evaluateTransitions);
	if (navigator != nullptr)
		navigator->onUpdateNavigation();
	updateAITick();
	if (moveHelper != nullptr)
		moveHelper->onUpdateMoveHelper();
	if (lookHelper != nullptr)
		lookHelper->onUpdateLook();
	if (jumpHelper != nullptr)
		jumpHelper->doJump();
}

void EntityLiving::updatePlayerActionState()
{
	entityAge++;
#if !PLATFORM_CACHE_NEAREST_PLAYER
	(void)worldObj->getClosestPlayerToEntity(this, -1.0);
#endif
	despawnEntity();
	moveStrafing = 0.0f;
	moveForward = 0.0f;
	float f = 8.0f;
	if (rand.nextFloat() < 0.02f)
	{
#if PLATFORM_CACHE_NEAREST_PLAYER
		EntityPlayer *entityplayer1 = getCachedNearestPlayerDistanceSq() < f * f ? getCachedNearestPlayer() : nullptr;
#else
		EntityPlayer *entityplayer1 = worldObj->getClosestPlayerToEntity(this, f);
#endif
		if (entityplayer1 != nullptr)
		{
			currentTarget = entityplayer1;
			numTicksToChaseTarget = 10 + rand.nextInt(20);
		}
		else
		{
			randomYawVelocity = (rand.nextFloat() - 0.5f) * 20.0f;
		}
	}
	if (currentTarget != nullptr)
	{
		faceEntity(currentTarget, 10.0f, static_cast<float>(getVerticalFaceSpeed()));
#if PLATFORM_FLOAT_ENTITY_AI_MATH
		const float targetDx = static_cast<float>(currentTarget->posX - posX);
		const float targetDy = static_cast<float>(currentTarget->posY - posY);
		const float targetDz = static_cast<float>(currentTarget->posZ - posZ);
		const float targetDistanceSq = targetDx * targetDx + targetDy * targetDy + targetDz * targetDz;
		if (numTicksToChaseTarget-- <= 0 || currentTarget->isDead || targetDistanceSq > f * f)
#else
		if (numTicksToChaseTarget-- <= 0 || currentTarget->isDead || currentTarget->getDistanceSqToEntity(this) > static_cast<double>(f * f))
#endif
		{
			currentTarget = nullptr;
		}
	}
	else
	{
		if (rand.nextFloat() < 0.05f)
			randomYawVelocity = (rand.nextFloat() - 0.5f) * 20.0f;
		rotationYaw += randomYawVelocity;
		rotationPitch = defaultPitch;
	}
	if (isInWater() || handleLavaMovement())
		isJumping = rand.nextFloat() < 0.8f;
}

void EntityLiving::faceEntity(Entity *entity, float f, float f1)
{
#if PLATFORM_FLOAT_ENTITY_AI_MATH
	const float d = static_cast<float>(entity->posX - posX);
	const float d2 = static_cast<float>(entity->posZ - posZ);
	float d1;
	if (entity->isLiving())
	{
		EntityLivingBase *entityliving = static_cast<EntityLivingBase *>(entity);
		d1 = static_cast<float>((posY + static_cast<double>(getEyeHeight())) -
			(entityliving->posY + static_cast<double>(entityliving->getEyeHeight())));
	}
	else
	{
		d1 = static_cast<float>(((entity->boundingBox->minY + entity->boundingBox->maxY) * 0.5) -
			(posY + static_cast<double>(getEyeHeight())));
	}
	const float d3 = MathHelper::sqrt_float(d * d + d2 * d2);
	const float f2 = (std::atan2(d2, d) * 180.0f) / 3.14159274f - 90.0f;
	const float f3 = -(std::atan2(d1, d3) * 180.0f) / 3.14159274f;
#else
	double d = entity->posX - posX;
	double d2 = entity->posZ - posZ;
	double d1;
	if (entity->isLiving())
	{
		EntityLivingBase *entityliving = static_cast<EntityLivingBase *>(entity);
		d1 = (posY + static_cast<double>(getEyeHeight())) - (entityliving->posY + static_cast<double>(entityliving->getEyeHeight()));
	}
	else
	{
		d1 = (entity->boundingBox->minY + entity->boundingBox->maxY) / 2.0 - (posY + static_cast<double>(getEyeHeight()));
	}
	double d3 = MathHelper::sqrt_double(d * d + d2 * d2);
	float f2 = static_cast<float>((JavaMath::atan2(d2, d) * 180.0) / 3.1415927410125732) - 90.0f;
	float f3 = static_cast<float>(-((JavaMath::atan2(d1, d3) * 180.0) / 3.1415927410125732));
#endif
	rotationPitch = -updateRotation(rotationPitch, f3, f1);
	rotationYaw = updateRotation(rotationYaw, f2, f);
}

bool EntityLiving::hasCurrentTarget()
{
	return currentTarget != nullptr;
}

Entity *EntityLiving::getCurrentTarget()
{
	return currentTarget;
}

float EntityLiving::updateRotation(float f, float f1, float f2)
{
	float f3;
	for (f3 = f1 - f; f3 < -180.0f; f3 += 360.0f) {}
	for (; f3 >= 180.0f; f3 -= 360.0f) {}
	if (f3 > f2) f3 = f2;
	if (f3 < -f2) f3 = -f2;
	return f + f3;
}

bool EntityLiving::getCanSpawnHere()
{
	return worldObj->checkIfAABBIsClear(boundingBox) &&
		worldObj->getCollidingBoundingBoxes(this, boundingBox).empty() &&
		!worldObj->getIsAnyLiquid(boundingBox);
}

int_t EntityLiving::getMaxSpawnedInChunk()
{
	return 4;
}

ItemStack *EntityLiving::getHeldItem()
{
	return equipment[0];
}

ItemStack *EntityLiving::getCurrentItemOrArmor(int_t slot) const
{
	return (slot >= 0 && slot < 5) ? equipment[slot] : nullptr;
}

ItemStack *EntityLiving::getCurrentArmor(int_t armorSlot) const
{
	return (armorSlot >= 0 && armorSlot < 4) ? equipment[armorSlot + 1] : nullptr;
}

void EntityLiving::setCurrentItemOrArmor(int_t slot, ItemStack *stack)
{
	if (slot < 0 || slot >= 5)
	{
		delete stack;
		return;
	}
	if (equipment[slot] != stack)
		delete equipment[slot];
	equipment[slot] = stack;
}

bool EntityLiving::hasAnyArmor() const
{
	return equipment[1] != nullptr || equipment[2] != nullptr || equipment[3] != nullptr || equipment[4] != nullptr;
}

void EntityLiving::setEquipmentDropChance(int_t slot, float chance)
{
	if (slot >= 0 && slot < 5)
		equipmentDropChances[slot] = chance;
}

std::string EntityLiving::getEntityName()
{
	return hasCustomNameTag() ? getCustomNameTag() : Entity::getEntityName();
}

void EntityLiving::setCustomNameTag(const std::string &name)
{
	if (dataWatcher == nullptr)
		return;
	customNameCached = !name.empty();
	// Java 1.6.4 EntityLiving: CustomName moved from slot 5 (1.5.2) to slot 10 (1.6.4).
	if (name.size() > 64)
		dataWatcher->updateObject(10, name.substr(0, 64));
	else
		dataWatcher->updateObject(10, name);
}

std::string EntityLiving::getCustomNameTag() const
{
	if (!customNameCached && (worldObj == nullptr || !worldObj->multiplayerWorld))
		return std::string();
	return dataWatcher != nullptr && dataWatcher->hasObject(10) ? dataWatcher->getWatchableObjectString(10) : std::string();
}

bool EntityLiving::hasCustomNameTag() const
{
	if (customNameCached)
		return true;
	if (worldObj == nullptr || !worldObj->multiplayerWorld)
		return false;
	return !getCustomNameTag().empty();
}

void EntityLiving::setAlwaysRenderNameTag(bool visible)
{
	if (dataWatcher != nullptr && dataWatcher->hasObject(11))
		dataWatcher->updateObject(11, static_cast<byte_t>(visible ? 1 : 0));
}

bool EntityLiving::getAlwaysRenderNameTag() const
{
	return dataWatcher != nullptr && dataWatcher->hasObject(11) && dataWatcher->getWatchableObjectByte(11) == 1;
}

void EntityLiving::refreshCustomNameCache()
{
	customNameCached = dataWatcher != nullptr && dataWatcher->hasObject(10) &&
		!dataWatcher->getWatchableObjectString(10).empty();
}

int_t EntityLiving::getArmorPosition(ItemStack *stack)
{
	if (stack == nullptr)
		return 0;
	if ((Block::pumpkin != nullptr && stack->itemID == Block::pumpkin->blockID) ||
	    (Item::skull != nullptr && stack->itemID == Item::skull->shiftedIndex))
	{
		return 4;
	}
	if (ItemArmor *armor = dynamic_cast<ItemArmor *>(stack->getItem()))
	{
		switch (armor->armorType)
		{
		case 0: return 4;
		case 1: return 3;
		case 2: return 2;
		case 3: return 1;
		}
	}
	return 0;
}

Item *EntityLiving::getArmorItemForSlot(int_t slot, int_t tier)
{
	switch (slot)
	{
	case 4:
		if (tier == 0) return Item::helmetLeather;
		if (tier == 1) return Item::helmetGold;
		if (tier == 2) return Item::helmetChain;
		if (tier == 3) return Item::helmetSteel;
		if (tier == 4) return Item::helmetDiamond;
		return nullptr;
	case 3:
		if (tier == 0) return Item::plateLeather;
		if (tier == 1) return Item::plateGold;
		if (tier == 2) return Item::plateChain;
		if (tier == 3) return Item::plateSteel;
		if (tier == 4) return Item::plateDiamond;
		return nullptr;
	case 2:
		if (tier == 0) return Item::legsLeather;
		if (tier == 1) return Item::legsGold;
		if (tier == 2) return Item::legsChain;
		if (tier == 3) return Item::legsSteel;
		if (tier == 4) return Item::legsDiamond;
		return nullptr;
	case 1:
		if (tier == 0) return Item::bootsLeather;
		if (tier == 1) return Item::bootsGold;
		if (tier == 2) return Item::bootsChain;
		if (tier == 3) return Item::bootsSteel;
		if (tier == 4) return Item::bootsDiamond;
		return nullptr;
	default:
		return nullptr;
	}
}

void EntityLiving::addRandomArmor()
{
	const int_t diff = (worldObj != nullptr && worldObj->difficultySetting >= 0 && worldObj->difficultySetting < 4)
		? worldObj->difficultySetting : 0;
	if (rand.nextFloat() < armorProbability[diff])
	{
		int_t tier = rand.nextInt(2);
		const float stopChance = (diff == 3) ? 0.1f : 0.25f;
		if (rand.nextFloat() < 0.095f) ++tier;
		if (rand.nextFloat() < 0.095f) ++tier;
		if (rand.nextFloat() < 0.095f) ++tier;

		for (int_t armorIdx = 3; armorIdx >= 0; --armorIdx)
		{
			ItemStack *existing = getCurrentArmor(armorIdx);
			if (armorIdx < 3 && rand.nextFloat() < stopChance)
				break;
			if (existing == nullptr)
			{
				Item *armorItem = getArmorItemForSlot(armorIdx + 1, tier);
				if (armorItem != nullptr)
					setCurrentItemOrArmor(armorIdx + 1, new ItemStack(armorItem));
			}
		}
	}
}

void EntityLiving::enchantEquipment()
{
	const int_t diff = (worldObj != nullptr && worldObj->difficultySetting >= 0 && worldObj->difficultySetting < 4)
		? worldObj->difficultySetting : 0;
	if (getHeldItem() != nullptr && rand.nextFloat() < enchantmentProbability[diff])
		EnchantmentHelper::addRandomEnchantment(rand, getHeldItem(), 5 + diff * rand.nextInt(6));
	for (int_t i = 0; i < 4; ++i)
	{
		ItemStack *piece = getCurrentArmor(i);
		if (piece != nullptr && rand.nextFloat() < armorEnchantmentProbability[diff])
			EnchantmentHelper::addRandomEnchantment(rand, piece, 5 + diff * rand.nextInt(6));
	}
}

void EntityLiving::dropEquipment(bool recentlyHitByPlayer, int_t lootingLevel)
{
	for (int_t slot = 0; slot < 5; ++slot)
	{
		ItemStack *stack = equipment[slot];
		const bool guaranteed = equipmentDropChances[slot] > 1.0f;
		if (stack != nullptr && (recentlyHitByPlayer || guaranteed) &&
		    rand.nextFloat() - static_cast<float>(lootingLevel) * 0.01f < equipmentDropChances[slot])
		{
			if (!guaranteed && stack->isItemStackDamageable())
			{
				const int_t maxDmg = stack->getMaxDamage();
				const int_t cap = std::max<int_t>(maxDmg - 25, 1);
				int_t dmg = maxDmg - rand.nextInt(rand.nextInt(cap) + 1);
				if (dmg > cap) dmg = cap;
				if (dmg < 1) dmg = 1;
				stack->setItemDamage(dmg);
			}
			equipment[slot] = nullptr;
			entityDropItem(stack, 0.0f);
		}
	}
}

void EntityLiving::farSkippedTick()
{
	EntityLivingBase::farSkippedTick();
	despawnEntity();
}
