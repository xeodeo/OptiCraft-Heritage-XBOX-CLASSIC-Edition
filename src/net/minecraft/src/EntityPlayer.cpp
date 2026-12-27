#include "IMob.h"
#include "EntityPlayer.h"
#include "mods/adminmode/AdminHooks.h"
#include "ItemAxe.h"
#include "ItemCrossbow.h"
#include "ItemShield.h"
#include "EnchantmentThorns.h"
#include "InventoryEnderChest.h"
#include "java/Math.h"
#include "java/Arithmetic.h"

#include <cmath>
#include <vector>

#include "AchievementList.h"
#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockBed.h"
#include "ChunkCoordinates.h"
#include "Container.h"
#include "ContainerPlayer.h"
#include "DataWatcher.h"
#include "Entity.h"
#include "EntityArrow.h"
#include "EntityBoat.h"
#include "EntityCreeper.h"
#include "EntityFish.h"
#include "EntityGhast.h"
#include "EntityItem.h"
#include "AttributeInstance.h"
#include "BaseAttributeMap.h"
#include "SharedMonsterAttributes.h"
#include "EntityLivingBase.h"
#include "EntityLiving.h"
#include "EntityMinecart.h"
#include "EntityMob.h"
#include "EntityPig.h"
#include "EntityWolf.h"
#include "DamageSource.h"
#include "CombatTracker.h"
#include "GuiIngame.h"
#include "scoreboard/Score.h"
#include "scoreboard/ScoreObjective.h"
#include "scoreboard/ScoreObjectiveCriteria.h"
#include "scoreboard/ScorePlayerTeam.h"
#include "scoreboard/Scoreboard.h"
#include "EnchantmentHelper.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "Vec3D.h"
#include "EnumAction.h"
#include "FoodStats.h"
#include "Minecraft.h"
#include "EnumStatus.h"
#include "IChunkProvider.h"
#include "IInventory.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "platform/PlatformTuning.h"
#include "Material.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "StatBase.h"
#include "StatList.h"
#include "EntityList.h"
#include "TileEntityDispenser.h"
#include "TileEntityFurnace.h"
#include "TileEntitySign.h"
#include "World.h"
#include "GameRules.h"
#include "mods/reiminimap/ReiMinimap.h"
#include "EnumGameType.h"
#include "WorldProvider.h"
#include "NewFeature1165Items.h"

namespace
{
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
	constexpr float kSprintExhaustionMultiplier = 4.0f;
	constexpr float kSprintJumpExhaustion = 0.35f;
#else
	constexpr float kSprintExhaustionMultiplier = 10.0f;
	constexpr float kSprintJumpExhaustion = 0.8f;
#endif

	bool isDebugKeepInventoryEnabled()
	{
		Minecraft *minecraft = Minecraft::getMinecraft();
		return minecraft != nullptr && minecraft->isDebugKeepInventoryEnabled();
	}
}

EntityPlayer::EntityPlayer(World *world)
	: EntityLivingBase(world)
{
	inventory = new InventoryPlayer(this);
	field_9371_f = 0;
	score = 0;
	field_775_e = 0.0f;
	field_774_f = 0.0f;
	isSwinging = false;
	swingProgressInt = 0;
	dimension = 0;
	field_20066_r = field_20065_s = field_20064_t = 0.0;
	field_20063_u = field_20062_v = field_20061_w = 0.0;
	sleeping = false;
	bedChunkCoordinates = nullptr;
	sleepTimer = 0;
	field_22063_x = field_22062_y = field_22061_z = 0.0f;
	playerSpawnCoordinate = nullptr;
	startMinecartRidingCoordinate = nullptr;
	timeUntilPortal = 20;
	inPortal = false;
	timeInPortal = 0.0f;
	prevTimeInPortal = 0.0f;
	damageRemainder = 0;
	flyToggleTimer = 0;
	speedOnGround = 0.1f;
	speedInAir = 0.02f;
	xpCooldown = 0;
	experienceLevel = 0;
	experienceTotal = 0;
	experience = 0.0f;
	fishEntity = nullptr;
	itemInUse = nullptr;
	itemInUseCount = 0;
	theInventoryEnderChest = new InventoryEnderChest();
	inventorySlots = new ContainerPlayer(inventory, !world->multiplayerWorld);
	craftingInventory = inventorySlots;
	yOffset = 1.62f;
	ChunkCoordinates chunkcoordinates = world->getSpawnPoint();
	setLocationAndAngles((double)chunkcoordinates.x + 0.5, (double)(chunkcoordinates.y + 1), (double)chunkcoordinates.z + 0.5, 0.0f, 0.0f);
	EntityPlayer::applyEntityAttributes();
	setHealth(getMaxHealth());
	field_9351_C = "humanoid";
	field_9353_B = 180.0f;
	fireResistance = 20;
	texture = "/mob/char.png";
}

EntityPlayer::~EntityPlayer()
{
	// craftingInventory is only borrowed: the GuiContainer that opened it deletes it. Deleting
	// it here too freed it twice when a server kicked the player with a chest open.
	delete inventorySlots;
	delete inventory;
	delete theInventoryEnderChest; theInventoryEnderChest = nullptr;
	delete bedChunkCoordinates;
	delete playerSpawnCoordinate;
	delete startMinecartRidingCoordinate;
}

void EntityPlayer::entityInit()
{
	EntityLivingBase::entityInit();
	if (!dataWatcher->hasObject(16))
		dataWatcher->addObject(16, (byte_t)0);
	// Java 1.6.4 EntityPlayer.entityInit(): slot 17 = absorptionAmount (float), slot 18 = score (int).
	if (!dataWatcher->hasObject(17))
		dataWatcher->addObject(17, 0.0f);
	if (!dataWatcher->hasObject(18))
		dataWatcher->addObject(18, static_cast<int_t>(0));
}

void EntityPlayer::applyEntityAttributes()
{
	EntityLivingBase::applyEntityAttributes();
	AttributeInstance *dmg = getAttributeMap()->registerAttribute(SharedMonsterAttributes::attackDamage);
	if (dmg != nullptr)
		dmg->setAttribute(1.0);
}

float EntityPlayer::getAbsorptionAmount() const
{
	return dataWatcher != nullptr && dataWatcher->hasObject(17)
		? dataWatcher->getWatchableObjectFloat(17)
		: EntityLivingBase::getAbsorptionAmount();
}

void EntityPlayer::setAbsorptionAmount(float value)
{
	if (value < 0.0f)
		value = 0.0f;
	if (dataWatcher != nullptr && dataWatcher->hasObject(17))
		dataWatcher->updateObject(17, value);
	EntityLivingBase::setAbsorptionAmount(value);
}

float EntityPlayer::getAIMoveSpeed() const
{
	AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	return speed != nullptr ? static_cast<float>(speed->getAttributeValue()) : speedOnGround;
}

ItemStack *EntityPlayer::getItemInUse()
{
	return itemInUse;
}

int_t EntityPlayer::getItemInUseCount() const
{
	return itemInUseCount;
}

bool EntityPlayer::isUsingItem() const
{
	return itemInUse != nullptr;
}

int_t EntityPlayer::getItemInUseDuration()
{
	return isUsingItem() ? itemInUse->getMaxItemUseDuration() - itemInUseCount : 0;
}

void EntityPlayer::stopUsingItem()
{
	if (itemInUse != nullptr)
		itemInUse->onPlayerStoppedUsing(worldObj, this, itemInUseCount);
	clearItemInUse();
}

void EntityPlayer::clearItemInUse()
{
	itemInUse = nullptr;
	itemInUseCount = 0;
	itemInUseOffhand = false;
	if (!worldObj->multiplayerWorld)
		setEating(false);
}

bool EntityPlayer::isBlockingWithShield() const
{
	// from Mojang 1.16.5 LivingEntity.isBlocking: shield blocks after 5 ticks of use.
	if (!isUsingItem() || itemInUse == nullptr || !ItemShield::isShield(itemInUse))
		return false;
	return itemInUse->getMaxItemUseDuration() - itemInUseCount >= 5;
}

bool EntityPlayer::isBlocking()
{
	if (isUsingItem() && ItemShield::isShield(itemInUse))
		return isBlockingWithShield();
	return isUsingItem() && itemInUse->getItemUseAction() == EnumAction::block;
}

void EntityPlayer::disableShield(bool guaranteed)
{
	// from Mojang 1.16.5 Player.disableShield: 25% base (+75% when guaranteed = 100%),
	// 100 ticks (5 s) cooldown, drop shield immediately and play break sound.
	float chance = 0.25f;
	if (guaranteed)
		chance += 0.75f;
	if (rand.nextFloat() < chance)
	{
		shieldCooldown = 100;
		stopUsingItem();
		worldObj->playSoundAtEntity(this, "random.break", 0.8f, 0.8f + rand.nextFloat() * 0.4f);
	}
}

bool EntityPlayer::isDamageSourceBlocked(const DamageSource &source) const
{
	// from Mojang 1.16.5 LivingEntity.isDamageSourceBlocked: piercing arrows,
	// unblockable damage, and hits from behind (> 90 deg from view) bypass the shield.
	if (!isBlockingWithShield() || source.isUnblockable())
		return false;
	Entity *direct = source.getSourceOfDamage();
	if (EntityArrow *arrow = dynamic_cast<EntityArrow *>(direct))
	{
		if (arrow->getPierceLevel() > 0)
			return false;
	}
	double srcX = 0.0, srcY = 0.0, srcZ = 0.0;
	if (!source.getSourcePosition(srcX, srcY, srcZ))
		return false;
	const double pitchRad = static_cast<double>(rotationPitch) * (3.14159265358979323846 / 180.0);
	const double yawRad = static_cast<double>(-rotationYaw) * (3.14159265358979323846 / 180.0);
	const double viewX = std::sin(yawRad) * std::cos(pitchRad);
	const double viewZ = std::cos(yawRad) * std::cos(pitchRad);
	const double dx = posX - srcX;
	const double dy = (posY - static_cast<double>(yOffset)) - srcY;
	const double dz = posZ - srcZ;
	const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
	if (len <= 1.0e-6)
		return false;
	const double dot = (dx / len) * viewX + (dz / len) * viewZ;
	return dot < 0.0;
}

void EntityPlayer::hurtCurrentlyUsedShield(float damage)
{
	// from Mojang 1.16.5 Player.hurtCurrentlyUsedShield: hits of 3+ damage cost
	// 1 + floor(damage) durability; breaking clears whichever hand held it.
	if (itemInUse == nullptr || !ItemShield::isShield(itemInUse))
		return;
	if (damage >= 3.0f)
	{
		const int_t shieldDamage = 1 + MathHelper::floor_float(damage);
		const bool wasOffhand = itemInUseOffhand;
		ItemStack *used = itemInUse;
		used->damageItem(shieldDamage, this);
		if (used->stackSize <= 0)
		{
			ItemStack *&slot = wasOffhand ? inventory->offhandInventory : inventory->mainInventory[inventory->currentItem];
			if (slot == used)
			{
				delete slot;
				slot = nullptr;
			}
			clearItemInUse();
		}
	}
}

void EntityPlayer::blockUsingShield(EntityLivingBase *attacker)
{
	if (attacker == nullptr)
		return;
	// from Mojang 1.16.5 LivingEntity.blockedByShield: knock attacker back 0.5.
	const double dx = posX - attacker->posX;
	const double dz = posZ - attacker->posZ;
	const float dist = MathHelper::sqrt_double(dx * dx + dz * dz);
	if (dist > 0.0f)
	{
		attacker->isAirBorne = true;
		attacker->motionX = attacker->motionX * 0.5 - (dx / static_cast<double>(dist)) * 0.5;
		attacker->motionZ = attacker->motionZ * 0.5 - (dz / static_cast<double>(dist)) * 0.5;
		if (attacker->onGround)
		{
			attacker->motionY = attacker->motionY * 0.5 + 0.4;
			if (attacker->motionY > 0.4)
				attacker->motionY = 0.4;
		}
	}
	// from Mojang 1.16.5 Player.blockUsingShield: an axe disables the shield.
	ItemStack *weapon = attacker->getHeldItem();
	if (weapon != nullptr && dynamic_cast<ItemAxe *>(weapon->getItem()) != nullptr)
		disableShield(true);
}

void EntityPlayer::onUpdate()
{
	if (itemInUse != nullptr)
	{
		ItemStack *current = itemInUseOffhand ? inventory->offhandInventory : inventory->getCurrentItem();
		if (current != itemInUse)
		{
			clearItemInUse();
		}
		else
		{
			// from Mojang 1.16.5 LivingEntity.updatingUsingItem: onUseTick with the
			// remaining ticks first; a useOnRelease item (crossbow) never completes,
			// its count keeps going down until it is released.
			Item *usedItem = current->getItem();
			if (usedItem != nullptr)
				usedItem->onUsingItemTick(current, worldObj, this, itemInUseCount);
			if (itemInUse == current)
			{
				if (itemInUseCount <= 25 && itemInUseCount % 4 == 0)
					updateItemUse(current, 5);
				if (--itemInUseCount == 0 && !worldObj->multiplayerWorld &&
				    (usedItem == nullptr || !usedItem->useOnRelease(current)))
					handleItemUseFinish();
			}
		}
	}

	if (xpCooldown > 0)
		--xpCooldown;
	if (shieldCooldown > 0)
		--shieldCooldown;

	if (isPlayerSleeping())
	{
		sleepTimer++;
		if (sleepTimer > 100)
		{
			sleepTimer = 100;
		}
		if (!worldObj->multiplayerWorld)
		{
			if (!isInBed())
			{
				wakeUpPlayer(true, true, false);
			}
			else if (worldObj->isDaytime())
			{
				wakeUpPlayer(false, true, true);
			}
		}
	}
	else if (sleepTimer > 0)
	{
		sleepTimer++;
		if (sleepTimer >= 110)
		{
			sleepTimer = 0;
		}
	}
	EntityLivingBase::onUpdate();
	if (!worldObj->multiplayerWorld && craftingInventory != nullptr && !craftingInventory->isUsableByPlayer(this))
	{
		closeScreen();
		craftingInventory = inventorySlots;
	}
	if (isBurning() && capabilities.disableDamage)
		extinguish();
	field_20066_r = field_20063_u;
	field_20065_s = field_20062_v;
	field_20064_t = field_20061_w;
	double d  = posX - field_20063_u;
	double d1 = posY - field_20062_v;
	double d2 = posZ - field_20061_w;
	double d3 = 10.0;
	if (d  >  d3) { field_20066_r = field_20063_u = posX; }
	if (d2 >  d3) { field_20064_t = field_20061_w = posZ; }
	if (d1 >  d3) { field_20065_s = field_20062_v = posY; }
	if (d  < -d3) { field_20066_r = field_20063_u = posX; }
	if (d2 < -d3) { field_20064_t = field_20061_w = posZ; }
	if (d1 < -d3) { field_20065_s = field_20062_v = posY; }
	field_20063_u += d  * 0.25;
	field_20061_w += d2 * 0.25;
	field_20062_v += d1 * 0.25;
	addStat(StatList::minutesPlayedStat, 1);
	if (ridingEntity == nullptr)
	{
		// Java dropped the reference and let GC reclaim it.
		delete startMinecartRidingCoordinate;
		startMinecartRidingCoordinate = nullptr;
	}
	if (!worldObj->multiplayerWorld)
		foodStats.onUpdate(this);

	// Update Java 1.5.2/1.6.4 scoreboard 'health' objectives when player health changes
	const int_t curScoreHealth = MathHelper::ceiling_float_int(getHealth());
	if (worldObj != nullptr && !worldObj->multiplayerWorld && worldObj->getScoreboard() != nullptr && curScoreHealth != lastScoreboardHealth)
	{
		lastScoreboardHealth = curScoreHealth;
		Scoreboard *board = worldObj->getScoreboard();
		const auto healthObjs = board->getObjectivesByCriteria(ScoreObjectiveCriteria::HEALTH);
		if (!healthObjs.empty())
		{
			std::vector<EntityPlayer *> selfList{this};
			for (ScoreObjective *obj : healthObjs)
			{
				Score *sc = board->getValueFromObjective(username, obj);
				if (sc != nullptr)
					sc->updateFromCriteria(selfList);
			}
		}
	}
}

std::string EntityPlayer::getEntityName()
{
	return username;
}

std::string EntityPlayer::getTranslatedEntityName()
{
	return ScorePlayerTeam::formatPlayerName(getTeam(), username);
}

ScorePlayerTeam *EntityPlayer::getTeam() const
{
	if (worldObj == nullptr || worldObj->getScoreboard() == nullptr)
		return nullptr;
	return worldObj->getScoreboard()->getPlayersTeam(username);
}

bool EntityPlayer::isOnSameTeam(EntityPlayer *other) const
{
	if (other == nullptr)
		return false;
	ScorePlayerTeam *myTeam = getTeam();
	return myTeam != nullptr && myTeam == other->getTeam();
}

bool EntityPlayer::canAttackPlayer(EntityPlayer *other) const
{
	if (other == nullptr)
		return true;
	// LCE host option "Player vs Player" (split screen players hitting each other).
	if (worldObj != nullptr && !worldObj->getGameRules().getGameRuleBooleanValue("pvp"))
		return false;
	ScorePlayerTeam *myTeam = getTeam();
	ScorePlayerTeam *otherTeam = other->getTeam();
	return myTeam == nullptr || myTeam != otherTeam || myTeam->getAllowFriendlyFire();
}

void EntityPlayer::handleHealthUpdate(byte_t state)
{
	if (state == 9)
		handleItemUseFinish();
	else
		EntityLivingBase::handleHealthUpdate(state);
}

void EntityPlayer::onItemUseFinish()
{
	handleItemUseFinish();
}

void EntityPlayer::updateItemUse(ItemStack *itemstack, int_t count)
{
	if (itemstack == nullptr)
		return;

	EnumAction action = itemstack->getItemUseAction();
	if (action == EnumAction::drink)
	{
		worldObj->playSoundAtEntity(this, "random.drink", 0.5f, worldObj->rand.nextFloat() * 0.1f + 0.9f);
	}
	else if (action == EnumAction::eat)
	{
		for (int_t i = 0; i < count; ++i)
		{
			Vec3D *velocity = Vec3D::createVector(((double)rand.nextFloat() - 0.5) * 0.1, Math::random() * 0.1 + 0.1, 0.0);
			velocity->rotateAroundX(-rotationPitch * 3.14159265358979323846f / 180.0f);
			velocity->rotateAroundY(-rotationYaw * 3.14159265358979323846f / 180.0f);
			const float positionXRandom = rand.nextFloat();
			const float positionYRandom = rand.nextFloat();
			Vec3D *position = Vec3D::createVector(((double)positionXRandom - 0.5) * 0.3, (double)(-positionYRandom) * 0.6 - 0.3, 0.6);
			position->rotateAroundX(-rotationPitch * 3.14159265358979323846f / 180.0f);
			position->rotateAroundY(-rotationYaw * 3.14159265358979323846f / 180.0f);
			Vec3D *worldPosition = position->addVector(posX, posY + (double)getEyeHeight(), posZ);
			Item *item = itemstack->getItem();
			int_t shiftedIndex = item != nullptr ? item->shiftedIndex : itemstack->itemID;
			worldObj->spawnParticle("iconcrack_" + std::to_string(shiftedIndex), worldPosition->xCoord, worldPosition->yCoord, worldPosition->zCoord, velocity->xCoord, velocity->yCoord + 0.05, velocity->zCoord);
		}

		const int_t volumeRandom = rand.nextInt(2);
		const float pitchRandom = rand.nextFloatDifference();
		worldObj->playSoundAtEntity(this, "random.eat", 0.5f + 0.5f * (float)volumeRandom, pitchRandom * 0.2f + 1.0f);
	}
}

void EntityPlayer::func_6420_o()
{
}

void EntityPlayer::handleItemUseFinish()
{
	if (itemInUse == nullptr)
		return;

	updateItemUse(itemInUse, 16);
	int_t oldSize = itemInUse->stackSize;
	ItemStack *oldStack = itemInUse;
	ItemStack *result = itemInUse->onFoodEaten(worldObj, this);

	if (result != oldStack || (result != nullptr && result->stackSize != oldSize))
	{
		ItemStack *&slot = itemInUseOffhand ? inventory->offhandInventory : inventory->mainInventory[inventory->currentItem];
		if (result != oldStack)
		{
			delete slot;
			slot = result;
		}
		if (slot != nullptr && slot->stackSize == 0)
		{
			delete slot;
			slot = nullptr;
		}
	}

	clearItemInUse();
}

bool EntityPlayer::isMovementBlocked()
{
	return getHealth() <= 0.0f || isPlayerSleeping();
}

void EntityPlayer::closeScreen()
{
	craftingInventory = inventorySlots;
}

void EntityPlayer::updateCloak()
{
	playerCloakUrl = "http://s3.amazonaws.com/MinecraftCloaks/" + username + ".png";
	cloakUrl = playerCloakUrl;
}

void EntityPlayer::updateRidden()
{
	double d  = posX;
	double d1 = posY;
	double d2 = posZ;
	EntityLivingBase::updateRidden();
	field_775_e = field_774_f;
	field_774_f = 0.0f;
	addMountedMovementStat(posX - d, posY - d1, posZ - d2);
}

void EntityPlayer::preparePlayerToSpawn()
{
	yOffset = 1.62f;
	setSize(0.6f, 1.8f);
	EntityLivingBase::preparePlayerToSpawn();
	setHealth(getMaxHealth());
	deathTime = 0;
}

int_t EntityPlayer::getSwingSpeedModifier()
{
	if (isPotionActive(Potion::digSpeed))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::digSpeed);
		return effect != nullptr ? 6 - (effect->getAmplifier() + 1) : 6;
	}
	if (isPotionActive(Potion::digSlowdown))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::digSlowdown);
		return effect != nullptr ? 6 + (effect->getAmplifier() + 1) * 2 : 6;
	}
	return 6;
}

void EntityPlayer::updateEntityActionState()
{
	const int_t swingSpeed = getSwingSpeedModifier();
	if (isSwinging)
	{
		++swingProgressInt;
		if (swingProgressInt >= swingSpeed)
		{
			swingProgressInt = 0;
			isSwinging = false;
		}
	}
	else
	{
		swingProgressInt = 0;
	}
	swingProgress = (float)swingProgressInt / (float)swingSpeed;
}

void EntityPlayer::updatePlayerActionState()
{
	updateEntityActionState();
}

void EntityPlayer::onLivingUpdate()
{
	if (flyToggleTimer > 0)
		--flyToggleTimer;

	if (worldObj->difficultySetting == 0 && getHealth() < getMaxHealth() && (ticksExisted % 20) * 12 == 0)
	{
		heal(1.0f);
	}
	inventory->decrementAnimations();
	field_775_e = field_774_f;
	Mojang1165SoulSpeed::tick(this);
	EntityLivingBase::onLivingUpdate();
	// Java 1.6.4 EntityPlayer.onLivingUpdate: drive movementSpeed attribute from capabilities/walk speed
	// (+ Mojang 1.16.5 Soul Speed addition), then read modified value (which includes sprint & Speed/Slowness potions).
	AttributeInstance *speedAttr = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	const float baseSpeed = speedOnGround + Mojang1165SoulSpeed::speedBonus(this);
	if (speedAttr != nullptr)
	{
		speedAttr->setAttribute(static_cast<double>(baseSpeed));
		landMovementFactor = static_cast<float>(speedAttr->getAttributeValue());
	}
	else
	{
		landMovementFactor = baseSpeed;
	}
	jumpMovementFactor = speedInAir;
	if (isSprinting())
	{
		jumpMovementFactor = static_cast<float>(static_cast<double>(jumpMovementFactor) + static_cast<double>(speedInAir) * 0.3);
	}
	setAIMoveSpeed(landMovementFactor);
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
	const float motionXf = static_cast<float>(motionX);
	const float motionYf = static_cast<float>(motionY);
	const float motionZf = static_cast<float>(motionZ);
	float f = MathHelper::sqrt_float(motionXf * motionXf + motionZf * motionZf);
	float f1 = std::atan(-motionYf * 0.2f) * 15.0f;
#else
	float f = MathHelper::sqrt_double(motionX * motionX + motionZ * motionZ);
	float f1 = (float)std::atan(-motionY * 0.20000000298023224) * 15.0f;
#endif
	if (f > 0.1f)
	{
		f = 0.1f;
	}
	if (!onGround || getHealth() <= 0.0f)
	{
		f = 0.0f;
	}
	if (onGround || getHealth() <= 0.0f)
	{
		f1 = 0.0f;
	}
	field_774_f += (f - field_774_f) * 0.4f;
	field_9328_R += (f1 - field_9328_R) * 0.8f;
	if (getHealth() > 0.0f)
	{
		const std::vector<Entity *> list = worldObj->getEntitiesWithinAABBExcludingEntity(this, boundingBox->expand(1.0, 0.0, 1.0));
		for (size_t i = 0; i < list.size(); i++)
		{
			Entity *entity = list[i];
			if (!entity->isDead)
			{
				collideWithPlayer(entity);
			}
		}
	}
}

void EntityPlayer::collideWithPlayer(Entity *entity)
{
	entity->onCollideWithPlayer(this);
}

int_t EntityPlayer::getScore()
{
	return score;
}

void EntityPlayer::onDeath(Entity *entity)
{
	if (entity != nullptr && entity->isPlayer())
	{
		onDeath(DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity)));
		return;
	}
	if (entity != nullptr && entity->isLiving())
	{
		onDeath(DamageSource::causeMobDamage(static_cast<EntityLivingBase *>(entity)));
		return;
	}
	onDeath(DamageSource::generic);
}

void EntityPlayer::onDeath(const DamageSource &source)
{
	EntityLivingBase::onDeath(source);
	setSize(0.2f, 0.2f);
	setPosition(posX, posY, posZ);
	motionY = 0.10000000149011612;
	if (username == "Notch")
		dropPlayerItemWithRandomChoice(new ItemStack(Item::appleRed, 1), true);
	const bool keepInv = isDebugKeepInventoryEnabled() ||
		(worldObj != nullptr && worldObj->getGameRules().getGameRuleBooleanValue("keepInventory"));
	if (!keepInv)
		inventory->dropAllItems();
	motionX = -MathHelper::cos(((attackedAtYaw + rotationYaw) * 3.1415927f) / 180.0f) * 0.1f;
	motionZ = -MathHelper::sin(((attackedAtYaw + rotationYaw) * 3.1415927f) / 180.0f) * 0.1f;
	yOffset = 0.1f;
	addStat(StatList::deathsStat, 1);
	// Java 1.7.10 EntityPlayerMP.onDeath:352: "<mob> killed you" stat for the last attacker.
	if (EntityLivingBase *killer = func_94060_bK())
		if (StatBase *stat = StatList::getEntityKilledByStat(EntityList::getEntityID(killer)))
			addStat(stat, 1);
	ReiMinimap::getInstance().onPlayerDeath(this);

	if (worldObj != nullptr && !worldObj->multiplayerWorld)
	{
		// Increment scoreboard deathCount objectives (Java 1.5.2)
		if (Scoreboard *board = worldObj->getScoreboard())
		{
			for (ScoreObjective *obj : board->getObjectivesByCriteria(ScoreObjectiveCriteria::DEATH_COUNT))
			{
				Score *sc = board->getValueFromObjective(username, obj);
				if (sc != nullptr)
					sc->incrementScore();
			}
			// Sync health objective to 0 on death
			lastScoreboardHealth = 0;
			std::vector<EntityPlayer *> selfList{this};
			for (ScoreObjective *obj : board->getObjectivesByCriteria(ScoreObjectiveCriteria::HEALTH))
			{
				Score *sc = board->getValueFromObjective(username, obj);
				if (sc != nullptr)
					sc->setScorePoints(0);
			}
		}

		// Broadcast Java 1.5.2 CombatTracker death message to chat
		const std::string deathMsg = (combatTracker != nullptr)
			? combatTracker->getDeathMessage()
			: source.getDeathMessage(this);
		if (!deathMsg.empty())
		{
			Minecraft *mcInst = Minecraft::getMinecraft();
			if (mcInst != nullptr && mcInst->ingameGUI != nullptr)
				mcInst->ingameGUI->addChatMessage(deathMsg);
		}
		if (combatTracker != nullptr)
			combatTracker->reset();
	}
}

void EntityPlayer::addToPlayerScore(Entity *entity, int_t i)
{
	score += i;
	if (entity == nullptr)
	{
		return;
	}
	if (entity->isPlayer())
	{
		addStat(StatList::playerKillsStat, 1);
	}
	else
	{
		addStat(StatList::mobKillsStat, 1);
	}

	if (worldObj != nullptr && !worldObj->multiplayerWorld)
	{
		if (Scoreboard *board = worldObj->getScoreboard())
		{
			ScoreObjectiveCriteria *killCrit = entity->isPlayer()
				? ScoreObjectiveCriteria::PLAYER_KILL_COUNT
				: ScoreObjectiveCriteria::TOTAL_KILL_COUNT;
			for (ScoreObjective *obj : board->getObjectivesByCriteria(killCrit))
			{
				Score *sc = board->getValueFromObjective(username, obj);
				if (sc != nullptr)
					sc->incrementScore();
			}
			if (entity->isPlayer())
			{
				for (ScoreObjective *obj : board->getObjectivesByCriteria(ScoreObjectiveCriteria::TOTAL_KILL_COUNT))
				{
					Score *sc = board->getValueFromObjective(username, obj);
					if (sc != nullptr)
						sc->incrementScore();
				}
			}
		}
	}
}

void EntityPlayer::dropCurrentItem()
{
	(void)dropOneItem();
}

EntityItem *EntityPlayer::dropOneItem()
{
	return dropPlayerItemWithRandomChoice(inventory->decrStackSize(inventory->currentItem, 1), false);
}

EntityItem *EntityPlayer::dropPlayerItem(ItemStack *itemstack)
{
	return dropPlayerItemWithRandomChoice(itemstack, false);
}

EntityItem *EntityPlayer::dropPlayerItemWithRandomChoice(ItemStack *itemstack, bool flag)
{
	if (itemstack == nullptr)
		return nullptr;
	EntityItem *entityitem = new EntityItem(worldObj, posX, (posY - 0.30000001192092896) + (double)getEyeHeight(), posZ, itemstack);
	entityitem->delayBeforeCanPickup = 40;
	float f = 0.1f;
	if (flag)
	{
		float f2 = rand.nextFloat() * 0.5f;
		float f4 = rand.nextFloat() * 3.1415927f * 2.0f;
		entityitem->motionX = -MathHelper::sin(f4) * f2;
		entityitem->motionZ =  MathHelper::cos(f4) * f2;
		entityitem->motionY = 0.20000000298023224;
	}
	else
	{
		float f1 = 0.3f;
		entityitem->motionX = -MathHelper::sin((rotationYaw / 180.0f) * 3.1415927f) * MathHelper::cos((rotationPitch / 180.0f) * 3.1415927f) * f1;
		entityitem->motionZ =  MathHelper::cos((rotationYaw / 180.0f) * 3.1415927f) * MathHelper::cos((rotationPitch / 180.0f) * 3.1415927f) * f1;
		entityitem->motionY = -MathHelper::sin((rotationPitch / 180.0f) * 3.1415927f) * f1 + 0.1f;
		f1 = 0.02f;
		float f3 = rand.nextFloat() * 3.1415927f * 2.0f;
		f1 *= rand.nextFloat();
		entityitem->motionX += JavaMath::cos(f3) * (double)f1;
		entityitem->motionY += (double)(rand.nextFloatDifference() * 0.1f);
		entityitem->motionZ += JavaMath::sin(f3) * (double)f1;
	}
	// Java 1.7.10 EntityPlayer.func_146097_a: items thrown on purpose remember the thrower.
	if (!flag)
		entityitem->thrower = username;
	joinEntityItemWithWorld(entityitem);
	addStat(StatList::dropStat, 1);
	return entityitem;
}

void EntityPlayer::joinEntityItemWithWorld(EntityItem *entityitem)
{
	worldObj->entityJoinedWorld(entityitem);
}

float EntityPlayer::getCurrentPlayerStrVsBlock(Block *block)
{
	Potion::initPotions();
	float baseStrength = inventory->getStrVsBlock(block);
	float strength = baseStrength;

	const int_t efficiency = EnchantmentHelper::getEfficiencyModifier(inventory);
	if (efficiency > 0 && inventory->canHarvestBlock(block))
		strength = baseStrength + (float)(efficiency * efficiency + 1);

	if (isPotionActive(Potion::digSpeed))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::digSpeed);
		if (effect != nullptr)
			strength *= 1.0f + (float)(effect->getAmplifier() + 1) * 0.2f;
	}
	if (isPotionActive(Potion::digSlowdown))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::digSlowdown);
		if (effect != nullptr)
			strength *= 1.0f - (float)(effect->getAmplifier() + 1) * 0.2f;
	}
	if (isInsideOfMaterial(Material::water) && !EnchantmentHelper::getAquaAffinityModifier(inventory))
		strength /= 5.0f;
	if (!onGround)
		strength /= 5.0f;
	return strength;
}

bool EntityPlayer::canHarvestBlock(Block *block)
{
	return inventory->canHarvestBlock(block);
}

void EntityPlayer::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityLivingBase::readEntityFromNBT(nbttagcompound);
	NBTTagList *nbttaglist = nbttagcompound->getTagList("Inventory");
	inventory->readFromNBT(nbttaglist);
	dimension = nbttagcompound->getInteger("Dimension");
	sleeping = nbttagcompound->getBoolean("Sleeping");
	sleepTimer = nbttagcompound->getShort("SleepTimer");
	if (sleeping)
	{
		delete bedChunkCoordinates;
		bedChunkCoordinates = new ChunkCoordinates(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
		wakeUpPlayer(true, true, false);
	}
	if (nbttagcompound->hasKey("SpawnX") && nbttagcompound->hasKey("SpawnY") && nbttagcompound->hasKey("SpawnZ"))
	{
		delete playerSpawnCoordinate;
		playerSpawnCoordinate = new ChunkCoordinates(nbttagcompound->getInteger("SpawnX"), nbttagcompound->getInteger("SpawnY"), nbttagcompound->getInteger("SpawnZ"));
		spawnForced = nbttagcompound->getBoolean("SpawnForced");
	}
	playerGameType = nbttagcompound->hasKey("playerGameType") ? nbttagcompound->getInteger("playerGameType") : EnumGameType::NOT_SET;
	experience = nbttagcompound->getFloat("XpP");
	experienceLevel = nbttagcompound->getInteger("XpLevel");
	experienceTotal = nbttagcompound->getInteger("XpTotal");
	foodStats.readNBT(nbttagcompound);
	capabilities.readCapabilitiesFromNBT(nbttagcompound);
	if (nbttagcompound->hasKey("EnderItems") && theInventoryEnderChest != nullptr)
	{
		theInventoryEnderChest->loadInventoryFromNBT(nbttagcompound->getTagList("EnderItems"));
	}
}

void EntityPlayer::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityLivingBase::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setTag("Inventory", inventory->writeToNBT(new NBTTagList()));
	if (theInventoryEnderChest != nullptr)
	{
		nbttagcompound->setTag("EnderItems", theInventoryEnderChest->saveInventoryToNBT());
	}
	nbttagcompound->setInteger("Dimension", dimension);
	nbttagcompound->setBoolean("Sleeping", sleeping);
	nbttagcompound->setShort("SleepTimer", JavaArithmetic::shortFromBits(static_cast<ushort_t>(sleepTimer)));
	if (playerSpawnCoordinate != nullptr)
	{
		nbttagcompound->setInteger("SpawnX", playerSpawnCoordinate->x);
		nbttagcompound->setInteger("SpawnY", playerSpawnCoordinate->y);
		nbttagcompound->setInteger("SpawnZ", playerSpawnCoordinate->z);
		nbttagcompound->setBoolean("SpawnForced", spawnForced);
	}
	if (playerGameType != EnumGameType::NOT_SET)
		nbttagcompound->setInteger("playerGameType", playerGameType);
	nbttagcompound->setFloat("XpP", experience);
	nbttagcompound->setInteger("XpLevel", experienceLevel);
	nbttagcompound->setInteger("XpTotal", experienceTotal);
	foodStats.writeNBT(nbttagcompound);
	capabilities.writeCapabilitiesToNBT(nbttagcompound);
}

void EntityPlayer::displayGUIChest(IInventory *iinventory)
{
}

void EntityPlayer::displayWorkbenchGUI(int_t i, int_t j, int_t k)
{
}

void EntityPlayer::displayGUIEnchantment(int_t i, int_t j, int_t k)
{
}

void EntityPlayer::onItemPickup(Entity *entity, int_t i)
{
}

float EntityPlayer::getEyeHeight()
{
	return 0.12f;
}

void EntityPlayer::resetHeight()
{
	yOffset = 1.62f;
}

bool EntityPlayer::attackEntityFrom(Entity *entity, float damage)
{
	if (EntityArrow *arrow = dynamic_cast<EntityArrow *>(entity))
	{
		DamageSource source = DamageSource::causeArrowDamage(arrow, arrow->getShootingEntity());
		return attackEntityFrom(source, damage);
	}
	if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(entity))
	{
		DamageSource source = DamageSource::causePlayerDamage(player);
		return attackEntityFrom(source, damage);
	}
	if (EntityLivingBase *living = EntityLivingBase::asLivingBase(entity))
	{
		DamageSource source = DamageSource::causeMobDamage(living);
		return attackEntityFrom(source, damage);
	}
	return EntityLivingBase::attackEntityFrom(entity, damage);
}

bool EntityPlayer::attackEntityFrom(const DamageSource &source, float damage)
{
	if (capabilities.disableDamage && !source.canHarmInCreative())
		return false;
	entityAge = 0;
	if (getHealth() <= 0.0f)
		return false;
	if (isPlayerSleeping() && !worldObj->multiplayerWorld)
		wakeUpPlayer(true, true, false);

	Entity *attacker = source.getEntity();
	if (EntityPlayer *attackerPlayer = dynamic_cast<EntityPlayer *>(attacker))
	{
		if (attackerPlayer != this && !attackerPlayer->canAttackPlayer(this))
			return false;
	}
	if (source.isDifficultyScaled() || dynamic_cast<EntityMob *>(attacker) != nullptr ||
	    dynamic_cast<EntityArrow *>(attacker) != nullptr || dynamic_cast<EntityArrow *>(source.getSourceOfDamage()) != nullptr)
	{
		if (worldObj->difficultySetting == 0) damage = 0.0f;
		if (worldObj->difficultySetting == 1) damage = damage / 2.0f + 1.0f;
		if (worldObj->difficultySetting == 3) damage = damage * 3.0f / 2.0f;
	}
	if (damage == 0.0f)
		return false;

	// from Mojang 1.16.5 LivingEntity.hurt: block frontal damage with a raised
	// shield (after 5-tick warmup), wear it, knock back melee attackers and let
	// axes disable it for 100 ticks. Returns false so arrows bounce off.
	if (!worldObj->multiplayerWorld && damage > 0.0f && isDamageSourceBlocked(source))
	{
		hurtCurrentlyUsedShield(damage);
		if (!source.isProjectile())
		{
			EntityLivingBase *attackerLiving = EntityLivingBase::asLivingBase(source.getSourceOfDamage());
			if (attackerLiving != nullptr)
				blockUsingShield(attackerLiving);
		}
		if (static_cast<float>(heartsLife) <= static_cast<float>(heartsHalvesLife) / 2.0f)
		{
			field_9346_af = 0.0f;
			heartsLife = heartsHalvesLife;
			worldObj->playSoundAtEntity(this, "item.shield.block", 1.0f, 0.8f + rand.nextFloat() * 0.4f);
		}
		return false;
	}

	Entity *responsible = attacker;
	if (EntityArrow *arrow = dynamic_cast<EntityArrow *>(source.getSourceOfDamage()))
	{
		if (arrow->getShootingEntity() != nullptr)
			responsible = arrow->getShootingEntity();
	}
	if (EntityLivingBase *living = EntityLivingBase::asLivingBase(responsible))
		alertWolves(living, false);

	addStat(StatList::damageTakenStat, MathHelper::ceiling_float_int(damage));
	return EntityLivingBase::attackEntityFrom(source, damage);
}

int_t EntityPlayer::decreaseAirSupply(int_t airSupply)
{
	const int_t respiration = EnchantmentHelper::getRespiration(inventory);
	return respiration > 0 && rand.nextInt(respiration + 1) > 0 ? airSupply : EntityLivingBase::decreaseAirSupply(airSupply);
}

bool EntityPlayer::isPVPEnabled()
{
	return false;
}

bool EntityPlayer::shouldWolvesAttackPlayers()
{
	return isPVPEnabled();
}

void EntityPlayer::alertWolves(EntityLivingBase *entityliving, bool flag)
{
	if (dynamic_cast<EntityCreeper*>(entityliving) != nullptr || dynamic_cast<EntityGhast*>(entityliving) != nullptr)
	{
		return;
	}
	EntityWolf *wolfCheck = dynamic_cast<EntityWolf*>(entityliving);
	if (wolfCheck != nullptr)
	{
		if (wolfCheck->isWolfTamed() && username == wolfCheck->getWolfOwner())
		{
			return;
		}
	}
	if (entityliving->isPlayer() && !shouldWolvesAttackPlayers())
	{
		return;
	}
	const auto& list = worldObj->getEntitiesWithinAABB(typeid(EntityWolf), AxisAlignedBB::getBoundingBoxFromPool(posX, posY, posZ, posX + 1.0, posY + 1.0, posZ + 1.0)->expand(16.0, 4.0, 16.0));
	for (size_t i = 0; i < list.size(); i++)
	{
		Entity *entity = list[i];
		EntityWolf *entitywolf1 = static_cast<EntityWolf*>(entity);
		if (entitywolf1->isWolfTamed() && entitywolf1->getAttackTarget() == nullptr && username == entitywolf1->getWolfOwner() && (!flag || !entitywolf1->isWolfSitting()))
		{
			entitywolf1->setWolfSitting(false);
			entitywolf1->setAttackTarget(entityliving);
		}
	}
}

void EntityPlayer::damageArmor(float damage)
{
	// Java 1.6.4 InventoryPlayer.damageArmor(float): (int)max(damage / 4, 1); flooring first
	// gives the same integer as the int overload divides it.
	inventory->damageArmor(MathHelper::floor_float(damage));
}

int_t EntityPlayer::getTotalArmorValue() const
{
	return inventory != nullptr ? inventory->getTotalArmorValue() : 0;
}


float EntityPlayer::applyPotionDamageCalculations(const DamageSource &source, float damage)
{
	damage = EntityLivingBase::applyPotionDamageCalculations(source, damage);
	if (damage <= 0.0f)
		return 0.0f;
	int_t enchantmentModifier = EnchantmentHelper::getEnchantmentModifierDamage(inventory, source);
	if (enchantmentModifier > 20)
		enchantmentModifier = 20;
	if (enchantmentModifier > 0)
	{
		const int_t armorFactor = 25 - enchantmentModifier;
		damage = (damage * static_cast<float>(armorFactor)) / 25.0f;
	}
	return damage;
}

void EntityPlayer::damageEntity(float damage)
{
	damageEntity(DamageSource::generic, damage);
}

void EntityPlayer::damageEntity(const DamageSource &source, float damage)
{
	if (isEntityInvulnerable())
		return;
	if (!source.isUnblockable() && isBlocking() && damage > 0.0f)
		damage = (1.0f + damage) * 0.5f;
	damage = applyArmorCalculations(source, damage);
	damage = applyPotionDamageCalculations(source, damage);
	const float absBefore = getAbsorptionAmount();
	const float remaining = std::max(damage - absBefore, 0.0f);
	setAbsorptionAmount(absBefore - (damage - remaining));
	if (remaining != 0.0f)
	{
		addExhaustion(source.getHungerDamage());
		const float oldHealth = getHealth();
		setHealth(oldHealth - remaining);
		if (combatTracker != nullptr)
			combatTracker->recordDamage(source, oldHealth, remaining);
	}
}

void EntityPlayer::displayGUIFurnace(TileEntityFurnace *tileentityfurnace) {}
void EntityPlayer::displayGUIBrewingStand(TileEntityBrewingStand *tileentitybrewingstand) {}
void EntityPlayer::displayGUIDispenser(TileEntityDispenser *tileentitydispenser) {}
void EntityPlayer::displayGUIEditSign(TileEntitySign *tileentitysign) {}
void EntityPlayer::displayGUIHopper(TileEntityHopper *tileentityhopper) { (void)tileentityhopper; }
void EntityPlayer::displayGUIHopperMinecart(EntityMinecartHopper *entityminecarthopper) { (void)entityminecarthopper; }
void EntityPlayer::displayGUIHorse(Entity *, IInventory *) {}
void EntityPlayer::displayGUIRepair(int_t, int_t, int_t) {}
void EntityPlayer::displayGUIBeacon(TileEntityBeacon *) {}
void EntityPlayer::displayGUICommandBlock(TileEntityCommandBlock *) {}
void EntityPlayer::displayGUIBook(ItemStack *) {}
void EntityPlayer::displayGUIMerchant(IMerchant *, const std::string &) {}
void EntityPlayer::displayGUIMerchant(IMerchant *merchant, MerchantRecipeList *) { displayGUIMerchant(merchant, ""); }

void EntityPlayer::useCurrentItemOnEntity(Entity *entity)
{
	if (entity == nullptr)
	{
		return;
	}
	// Java 1.6.4 EntityLiving.interactFirst (final): the lead is handled before the mob's own
	// interact(), so a lead ties a cow instead of e.g. milking it.
	if (EntityLiving *mob = EntityLiving::asLiving(entity))
	{
		if (mob->interactFirstLeash(this))
		{
			ItemStack *held = getCurrentEquippedItem();
			if (held != nullptr && held->stackSize <= 0)
				destroyCurrentEquippedItem();
			return;
		}
	}
	if (entity->interact(this))
	{
		return;
	}
	ItemStack *itemstack = getCurrentEquippedItem();
	EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
	if (itemstack != nullptr && living != nullptr)
	{
		// Java 1.6.4 EntityPlayer.interactWith: in creative the item is used on a copy, so a
		// name tag (or saddle, dye...) is not used up.
		if (capabilities.isCreativeMode)
		{
			ItemStack *copy = itemstack->copy();
			copy->useItemOnEntity(living);
			delete copy;
			return;
		}
		itemstack->useItemOnEntity(living);
		if (itemstack->stackSize <= 0)
		{
			itemstack->onItemDestroyedByUse(this);
			destroyCurrentEquippedItem();
		}
	}
}

ItemStack *EntityPlayer::getCurrentEquippedItem()
{
	return inventory->getCurrentItem();
}

ItemStack *EntityPlayer::getHeldItem()
{
	return inventory != nullptr ? inventory->getCurrentItem() : nullptr;
}

ItemStack *EntityPlayer::getCurrentItemOrArmor(int_t slot) const
{
	if (inventory == nullptr)
		return nullptr;
	if (slot == 0)
		return inventory->getCurrentItem();
	if (slot >= 1 && slot <= 4)
		return inventory->armorInventory[slot - 1];
	return nullptr;
}

ItemStack *EntityPlayer::getCurrentArmor(int_t armorSlot) const
{
	if (inventory == nullptr || armorSlot < 0 || armorSlot >= 4)
		return nullptr;
	return inventory->armorInventory[armorSlot];
}

void EntityPlayer::destroyCurrentEquippedItem()
{
	inventory->setInventorySlotContents(inventory->currentItem, nullptr);
}

double EntityPlayer::getYOffset()
{
	return (double)(yOffset - 0.5f);
}

void EntityPlayer::swingItem()
{
	if (AdminHooks::onFor(AdminHooks::NoSwing, this))
		return;
	if (!isSwinging || swingProgressInt >= getSwingSpeedModifier() / 2 || swingProgressInt < 0)
	{
		swingProgressInt = -1;
		isSwinging = true;
	}
}

void EntityPlayer::attackTargetEntityWithCurrentItem(Entity *entity)
{
	if (entity == nullptr || !entity->canAttackWithItem())
		return;

	Potion::initPotions();
	// Ensure hotbar item attribute modifiers are up to date even on the same tick a slot changed.
	syncEquipmentAttributes(true);

	// Java 1.6.4 EntityPlayer.attackTargetEntityWithCurrentItem: base 1.0 + weapon/tool + Strength/Weakness modifiers.
	AttributeInstance *dmgAttr = getEntityAttribute(SharedMonsterAttributes::attackDamage);
	float damage = dmgAttr != nullptr ? static_cast<float>(dmgAttr->getAttributeValue()) : 1.0f;

	EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
	int_t knockback = 0;
	float enchantmentDamage = 0.0f;
	if (living != nullptr)
	{
		enchantmentDamage = static_cast<float>(EnchantmentHelper::getEnchantmentModifierLiving(inventory, living));
		knockback = EnchantmentHelper::getKnockbackModifier(inventory, living);
	}
	if (isSprinting())
		knockback = JavaArithmetic::intAdd(knockback, 1);

	if (damage <= 0.0f && enchantmentDamage <= 0.0f)
		return;

	bool critical = fallDistance > 0.0f && !onGround && !isOnLadder() && !isInWater() &&
		!isPotionActive(Potion::blindness) && ridingEntity == nullptr && living != nullptr;
	if (critical && damage > 0.0f)
		damage *= 1.5f;
	damage += enchantmentDamage;

	bool setFireEarly = false;
	const int_t fireAspect = living != nullptr ? EnchantmentHelper::getFireAspectModifier(inventory, living) : 0;
	if (living != nullptr && fireAspect > 0 && !entity->isBurning())
	{
		setFireEarly = true;
		entity->setFire(1);
	}

	bool hit = entity->attackEntityFrom(DamageSource::causePlayerDamage(this), damage);
	if (hit)
	{
		if (knockback > 0)
		{
			entity->addVelocity(static_cast<double>(-MathHelper::sin(rotationYaw * 3.1415927f / 180.0f) * static_cast<float>(knockback) * 0.5f),
				0.1, static_cast<double>(MathHelper::cos(rotationYaw * 3.1415927f / 180.0f) * static_cast<float>(knockback) * 0.5f));
			motionX *= 0.6;
			motionZ *= 0.6;
			setSprinting(false);
		}
		if (critical)
			onCriticalHit(entity);
		if (enchantmentDamage > 0.0f)
			onEnchantmentCritical(entity);
		if (damage >= 18.0f)
			triggerAchievement(AchievementList::overkill);
		setLastAttackingEntity(entity);
		if (living != nullptr)
			EnchantmentThorns::func_92096_a(this, living, rand);
	}
	else if (setFireEarly)
	{
		entity->extinguish();
	}

	ItemStack *itemstack = getCurrentEquippedItem();
	if (itemstack != nullptr && living != nullptr)
	{
		itemstack->hitEntity(living, this);
		if (itemstack->stackSize <= 0)
		{
			itemstack->onItemDestroyedByUse(this);
			destroyCurrentEquippedItem();
		}
	}

	if (living != nullptr)
	{
		if (entity->isEntityAlive())
			alertWolves(living, true);
		addStat(StatList::damageDealtStat, MathHelper::floor_float(damage * 10.0f + 0.5f));
		if (fireAspect > 0 && hit)
			entity->setFire(JavaArithmetic::intMul(fireAspect, 4));
	}
	addExhaustion(0.3f);
}

void EntityPlayer::onCriticalHit(Entity *)
{
}

void EntityPlayer::onEnchantmentCritical(Entity *)
{
}

void EntityPlayer::respawnPlayer()
{
}

void EntityPlayer::onItemStackChanged(ItemStack *itemstack)
{
}

void EntityPlayer::setEntityDead()
{
	EntityLivingBase::setEntityDead();
	if (inventorySlots != nullptr)
		inventorySlots->onCraftGuiClosed(this);
	if (craftingInventory != nullptr && craftingInventory != inventorySlots)
		craftingInventory->onCraftGuiClosed(this);
}

void EntityPlayer::setDead()
{
	setEntityDead();
}

bool EntityPlayer::isEntityInsideOpaqueBlock()
{
	return !sleeping && Entity::isEntityInsideOpaqueBlock();
}

EnumStatus EntityPlayer::sleepInBedAt(int_t i, int_t j, int_t k)
{
	if (!worldObj->multiplayerWorld)
	{
		if (isPlayerSleeping() || !isEntityAlive())
		{
			return EnumStatus::OTHER_PROBLEM;
		}
		if (worldObj->worldProvider == nullptr || !worldObj->worldProvider->func_48217_e())
		{
			return EnumStatus::NOT_POSSIBLE_HERE;
		}
		if (worldObj->isDaytime())
		{
			return EnumStatus::NOT_POSSIBLE_NOW;
		}
		if (std::abs(posX - (double)i) > 3.0 || std::abs(posY - (double)j) > 2.0 || std::abs(posZ - (double)k) > 3.0)
		{
			return EnumStatus::TOO_FAR_AWAY;
		}

		AxisAlignedBB *dangerArea = AxisAlignedBB::getBoundingBoxFromPool(
			(double)i - 8.0, (double)j - 5.0, (double)k - 8.0,
			(double)i + 8.0, (double)j + 5.0, (double)k + 8.0);
		const std::vector<Entity *> &hostiles = worldObj->getEntitiesWithinAABB(typeid(EntityMob), dangerArea);
		if (!hostiles.empty())
			return EnumStatus::NOT_SAFE;
	}
	setSize(0.2f, 0.2f);
	yOffset = 0.2f;
	if (worldObj->blockExists(i, j, k))
	{
		int_t l = worldObj->getBlockMetadata(i, j, k);
		int_t i1 = BlockBed::getDirectionFromMetadata(l);
		float f  = 0.5f;
		float f1 = 0.5f;
		switch (i1)
		{
			case 0: f1 = 0.9f; break;
			case 2: f1 = 0.1f; break;
			case 1: f  = 0.1f; break;
			case 3: f  = 0.9f; break;
		}
		setRenderOffsetForSleep(i1);
		setPosition((double)((float)i + f), (double)((float)j + 0.9375f), (double)((float)k + f1));
	}
	else
	{
		setPosition((double)((float)i + 0.5f), (double)((float)j + 0.9375f), (double)((float)k + 0.5f));
	}
	sleeping = true;
	sleepTimer = 0;
	delete bedChunkCoordinates;
	bedChunkCoordinates = new ChunkCoordinates(i, j, k);
	motionX = motionZ = motionY = 0.0;
	if (!worldObj->multiplayerWorld)
	{
		worldObj->updateAllPlayersSleepingFlag();
	}
	return EnumStatus::OK;
}

void EntityPlayer::setRenderOffsetForSleep(int_t i)
{
	field_22063_x = 0.0f;
	field_22061_z = 0.0f;
	switch (i)
	{
		case 0: field_22061_z = -1.8f; break;
		case 2: field_22061_z =  1.8f; break;
		case 1: field_22063_x =  1.8f; break;
		case 3: field_22063_x = -1.8f; break;
	}
}

void EntityPlayer::wakeUpPlayer(bool flag, bool flag1, bool flag2)
{
	setSize(0.6f, 1.8f);
	resetHeight();
	ChunkCoordinates *chunkcoordinates = bedChunkCoordinates;
	if (chunkcoordinates != nullptr && worldObj->getBlockId(chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z) == Block::blockBed->blockID)
	{
		BlockBed::setBedOccupied(worldObj, chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z, false);
		ChunkCoordinates *chunkcoordinates2 = BlockBed::getNearestEmptyChunkCoordinates(worldObj, chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z, 0);
		if (chunkcoordinates2 == nullptr)
		{
			chunkcoordinates2 = new ChunkCoordinates(chunkcoordinates->x, chunkcoordinates->y + 1, chunkcoordinates->z);
		}
		setPosition((double)((float)chunkcoordinates2->x + 0.5f), (double)((float)chunkcoordinates2->y + yOffset + 0.1f), (double)((float)chunkcoordinates2->z + 0.5f));
		delete chunkcoordinates2;
	}
	sleeping = false;
	if (!worldObj->multiplayerWorld && flag1)
	{
		worldObj->updateAllPlayersSleepingFlag();
	}
	sleepTimer = flag ? 0 : 100;
	if (flag2)
	{
		setPlayerSpawnCoordinate(bedChunkCoordinates);
	}
}

bool EntityPlayer::isInBed()
{
	return worldObj->getBlockId(bedChunkCoordinates->x, bedChunkCoordinates->y, bedChunkCoordinates->z) == Block::blockBed->blockID;
}

ChunkCoordinates *EntityPlayer::getNearestBedSpawnLocation(World *world, ChunkCoordinates *chunkcoordinates)
{
	IChunkProvider *ichunkprovider = world->getIChunkProvider();
	const int_t minX = JavaArithmetic::intSub(chunkcoordinates->x, 3);
	const int_t maxX = JavaArithmetic::intAdd(chunkcoordinates->x, 3);
	const int_t minZ = JavaArithmetic::intSub(chunkcoordinates->z, 3);
	const int_t maxZ = JavaArithmetic::intAdd(chunkcoordinates->z, 3);
	ichunkprovider->loadChunk(JavaArithmetic::intShr(minX, 4), JavaArithmetic::intShr(minZ, 4));
	ichunkprovider->loadChunk(JavaArithmetic::intShr(maxX, 4), JavaArithmetic::intShr(minZ, 4));
	ichunkprovider->loadChunk(JavaArithmetic::intShr(minX, 4), JavaArithmetic::intShr(maxZ, 4));
	ichunkprovider->loadChunk(JavaArithmetic::intShr(maxX, 4), JavaArithmetic::intShr(maxZ, 4));
	if (world->getBlockId(chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z) != Block::blockBed->blockID)
	{
		return nullptr;
	}
	return BlockBed::getNearestEmptyChunkCoordinates(world, chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z, 0);
}

ChunkCoordinates *EntityPlayer::verifyRespawnCoordinates(World *world, ChunkCoordinates *chunkcoordinates)
{
	return getNearestBedSpawnLocation(world, chunkcoordinates);
}

float EntityPlayer::getBedOrientationInDegrees()
{
	if (bedChunkCoordinates != nullptr)
	{
		int_t i = worldObj->getBlockMetadata(bedChunkCoordinates->x, bedChunkCoordinates->y, bedChunkCoordinates->z);
		int_t j = BlockBed::getDirectionFromMetadata(i);
		switch (j)
		{
			case 0: return 90.0f;
			case 1: return 0.0f;
			case 2: return 270.0f;
			case 3: return 180.0f;
		}
	}
	return 0.0f;
}

bool EntityPlayer::isPlayerSleeping()
{
	return sleeping;
}

bool EntityPlayer::isPlayerFullyAsleep()
{
	return sleeping && sleepTimer >= 100;
}

int_t EntityPlayer::getSleepTimer()
{
	return sleepTimer;
}

void EntityPlayer::addChatMessage(const std::string &s)
{
}

ChunkCoordinates *EntityPlayer::getPlayerSpawnCoordinate()
{
	return playerSpawnCoordinate;
}

void EntityPlayer::setPlayerSpawnCoordinate(ChunkCoordinates *chunkcoordinates)
{
	delete playerSpawnCoordinate;
	playerSpawnCoordinate = nullptr;
	if (chunkcoordinates != nullptr)
	{
		playerSpawnCoordinate = new ChunkCoordinates(chunkcoordinates);
	}
}

ChunkCoordinates *EntityPlayer::getSpawnChunk()
{
	return getPlayerSpawnCoordinate();
}

void EntityPlayer::setSpawnChunk(ChunkCoordinates *chunkcoordinates, bool forced)
{
	setPlayerSpawnCoordinate(chunkcoordinates);
	spawnForced = (chunkcoordinates != nullptr) && forced;
}

void EntityPlayer::triggerAchievement(StatBase *statbase)
{
	addStat(statbase, 1);
}

void EntityPlayer::addStat(StatBase *statbase, int_t i)
{
}

void EntityPlayer::jump()
{
	EntityLivingBase::jump();
	addStat(StatList::jumpStat, 1);
	addExhaustion(isSprinting() ? kSprintJumpExhaustion : 0.2f);
}

void EntityPlayer::moveEntityWithHeading(float f, float f1)
{
	double d  = posX;
	double d1 = posY;
	double d2 = posZ;
	if (capabilities.isFlying)
	{
		const double previousMotionY = motionY;
		const float previousJumpMovementFactor = jumpMovementFactor;
		jumpMovementFactor = 0.05f;
		EntityLivingBase::moveEntityWithHeading(f, f1);
		motionY = previousMotionY * 0.6;
		jumpMovementFactor = previousJumpMovementFactor;
	}
	else
	{
		EntityLivingBase::moveEntityWithHeading(f, f1);
	}
	addMovementStat(posX - d, posY - d1, posZ - d2);
}

void EntityPlayer::addMovementStat(double d, double d1, double d2)
{
	if (ridingEntity != nullptr)
	{
		return;
	}
	if (isInsideOfMaterial(Material::water))
	{
		int_t i = JavaArithmetic::roundFloat(MathHelper::sqrt_double(d * d + d1 * d1 + d2 * d2) * 100.0f);
		if (i > 0)
		{
			addStat(StatList::distanceDoveStat, i);
			addExhaustion(0.015f * (float)i * 0.01f);
		}
	}
	else if (isInWater())
	{
		int_t j = JavaArithmetic::roundFloat(MathHelper::sqrt_double(d * d + d2 * d2) * 100.0f);
		if (j > 0)
		{
			addStat(StatList::distanceSwumStat, j);
			addExhaustion(0.015f * (float)j * 0.01f);
		}
	}
	else if (isOnLadder())
	{
		if (d1 > 0.0)
		{
			addStat(StatList::distanceClimbedStat, JavaArithmetic::longToInt(JavaArithmetic::roundDouble(d1 * 100.0)));
		}
	}
	else if (onGround)
	{
		int_t k = JavaArithmetic::roundFloat(MathHelper::sqrt_double(d * d + d2 * d2) * 100.0f);
		if (k > 0)
		{
			addStat(StatList::distanceWalkedStat, k);
			if (isSprinting())
				addExhaustion(kSprintExhaustionMultiplier * 0.01f * (float)k * 0.01f);
			else
				addExhaustion(0.01f * (float)k * 0.01f);
		}
	}
	else
	{
		int_t l = JavaArithmetic::roundFloat(MathHelper::sqrt_double(d * d + d2 * d2) * 100.0f);
		if (l > 25)
		{
			addStat(StatList::distanceFlownStat, l);
		}
	}
}

void EntityPlayer::addMountedMovementStat(double d, double d1, double d2)
{
	if (ridingEntity != nullptr)
	{
		int_t i = JavaArithmetic::roundFloat(MathHelper::sqrt_double(d * d + d1 * d1 + d2 * d2) * 100.0f);
		if (i > 0)
		{
			if (dynamic_cast<EntityMinecart*>(ridingEntity) != nullptr)
			{
				addStat(StatList::distanceByMinecartStat, i);
				if (startMinecartRidingCoordinate == nullptr)
				{
					startMinecartRidingCoordinate = new ChunkCoordinates(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
				}
				else if (startMinecartRidingCoordinate->getEuclideanDistanceTo(MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ)) >= 1000.0)
				{
					addStat(AchievementList::onARail, 1);
				}
			}
			else if (dynamic_cast<EntityBoat*>(ridingEntity) != nullptr)
			{
				addStat(StatList::distanceByBoatStat, i);
			}
			else if (dynamic_cast<EntityPig*>(ridingEntity) != nullptr)
			{
				addStat(StatList::distanceByPigStat, i);
			}
		}
	}
}

void EntityPlayer::fall(float f)
{
	// from Mojang 1.16.5 LivingEntity.checkFallDamage: landing re-checks soul speed.
	Mojang1165SoulSpeed::landed(this);
	if (ridingEntity != nullptr)
	{
		fallDistance = 0.0f;
		return;
	}
	if (f >= 2.0f)
	{
		addStat(StatList::distanceFallenStat, JavaArithmetic::longToInt(JavaArithmetic::roundDouble((double)f * 100.0)));
	}
	EntityLivingBase::fall(f);
}

int_t EntityPlayer::getExperiencePoints(EntityPlayer *player)
{
	(void)player;
	if (worldObj != nullptr && worldObj->getGameRules().getGameRuleBooleanValue("keepInventory"))
		return 0;
	const int_t value = JavaArithmetic::intMul(experienceLevel, 7);
	return value > 100 ? 100 : value;
}

void EntityPlayer::onKillEntity(EntityLivingBase *entityliving)
{
	// EntityPlayer.onKillEntity: "if (par1EntityLiving instanceof IMob)".
	if (entityliving != nullptr && (entityliving->isMob() || dynamic_cast<IMob *>(entityliving) != nullptr))
	{
		triggerAchievement(AchievementList::killEnemy);
	}
	// Java 1.7.10 EntityPlayer.onKillEntity:1351: per-mob kill stat (Mobs tab).
	if (entityliving != nullptr)
		if (StatBase *stat = StatList::getKillEntityStat(EntityList::getEntityID(entityliving)))
			addStat(stat, 1);
}

int_t EntityPlayer::getItemIcon(ItemStack *itemstack)
{
	return getItemIcon(itemstack, 0);
}

int_t EntityPlayer::getItemIcon(ItemStack *itemstack, int_t renderPass)
{
	int_t icon = EntityLivingBase::getItemIcon(itemstack, renderPass);
	if (itemstack->itemID == Item::fishingRod->shiftedIndex && fishEntity != nullptr)
	{
		return itemstack->getIconIndex() + 16;
	}

	Item *item = itemstack->getItem();
	if (item != nullptr && item->func_46058_c())
	{
		return item->func_46057_a(itemstack->getItemDamage(), renderPass);
	}

	// from Mojang 1.16.5 ItemProperties for the crossbow, with this player as holder.
	if (ItemCrossbow::isCrossbow(itemstack))
		return ItemCrossbow::iconFor(itemstack, this);

	if (itemInUse == itemstack && itemstack->itemID == Item::bow->shiftedIndex)
	{
		int_t useTicks = itemstack->getMaxItemUseDuration() - itemInUseCount;
		if (useTicks >= 18)
			return 133;
		if (useTicks > 13)
			return 117;
		if (useTicks > 0)
			return 101;
	}

	return icon;
}

void EntityPlayer::setInPortal()
{
	if (timeUntilPortal > 0)
	{
		timeUntilPortal = 10;
		return;
	}
	inPortal = true;
}

void EntityPlayer::addExperience(int_t amount)
{
	score = JavaArithmetic::intAdd(score, amount);
	const int_t remaining = JavaArithmetic::intSub(0x7fffffff, experienceTotal);
	if (amount > remaining)
		amount = remaining;

	experience += (float)amount / (float)xpBarCap();
	experienceTotal = JavaArithmetic::intAdd(experienceTotal, amount);
	while (experience >= 1.0f)
	{
		experience = (experience - 1.0f) * (float)xpBarCap();
		increaseLevel();
		experience /= (float)xpBarCap();
	}
}

void EntityPlayer::increaseLevel()
{
	experienceLevel = JavaArithmetic::intAdd(experienceLevel, 1);
}

void EntityPlayer::removeExperience(int_t amount)
{
	experienceLevel = JavaArithmetic::intSub(experienceLevel, amount);
	if (experienceLevel < 0)
		experienceLevel = 0;
}

int_t EntityPlayer::xpBarCap() const
{
	// Java 1.5.2 EntityPlayer.java:1314-1320 (1.3.1+ curve: 17 up to lvl 15,
	// +3/lvl up to 30, +7/lvl thereafter). Existing saves keep their stored
	// experienceLevel / experienceTotal unchanged.
	if (experienceLevel >= 30)
		return JavaArithmetic::intAdd(62, JavaArithmetic::intMul(experienceLevel - 30, 7));
	if (experienceLevel >= 15)
		return JavaArithmetic::intAdd(17, JavaArithmetic::intMul(experienceLevel - 15, 3));
	return 17;
}

void EntityPlayer::addExhaustion(float exhaustion)
{
	if (!capabilities.disableDamage && !worldObj->multiplayerWorld)
		foodStats.addExhaustion(exhaustion);
}

FoodStats *EntityPlayer::getFoodStats()
{
	return &foodStats;
}

bool EntityPlayer::canEat(bool alwaysEdible)
{
	return (alwaysEdible || foodStats.needFood()) && !capabilities.disableDamage;
}

bool EntityPlayer::shouldHeal() const
{
	return getHealth() > 0.0f && getHealth() < getMaxHealth();
}

void EntityPlayer::setItemInUse(ItemStack *itemstack, int_t duration)
{
	if (itemstack == itemInUse)
		return;
	itemInUse = itemstack;
	itemInUseCount = duration;
	if (!worldObj->multiplayerWorld)
		setEating(true);
}

bool EntityPlayer::isCurrentToolAdventureModeExempt(int_t x, int_t y, int_t z) const
{
	if (capabilities.allowEdit)
		return true;
	if (worldObj == nullptr)
		return false;
	const int_t blockId = worldObj->getBlockId(x, y, z);
	if (blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[blockId] != nullptr)
	{
		Block *block = Block::blocksList[blockId];
		if (block->blockMaterial != nullptr && block->blockMaterial->isAlwaysHarvested())
			return true;
		ItemStack *held = (inventory != nullptr) ? inventory->getCurrentItem() : nullptr;
		if (held != nullptr && (held->canHarvestBlock(block) || held->getStrVsBlock(block) > 1.0f))
			return true;
	}
	return false;
}

bool EntityPlayer::canPlayerEdit(int_t, int_t, int_t) const
{
	return capabilities.allowEdit;
}

bool EntityPlayer::canPlayerEdit(int_t, int_t, int_t, int_t, ItemStack *) const
{
	return capabilities.allowEdit;
}

void EntityPlayer::travelToTheEnd(int_t)
{
}

void EntityPlayer::copyPlayer(EntityPlayer *player)
{
	if (player == nullptr)
		return;
	inventory->copyInventory(player->inventory);
	setHealth(player->getHealth());
	foodStats = player->foodStats;
	experienceLevel = player->experienceLevel;
	experienceTotal = player->experienceTotal;
	experience = player->experience;
	score = player->score;
	if (player->theInventoryEnderChest != nullptr && theInventoryEnderChest != nullptr)
	{
		NBTTagList *list = player->theInventoryEnderChest->saveInventoryToNBT();
		theInventoryEnderChest->loadInventoryFromNBT(list);
		delete list;
	}
}

bool EntityPlayer::canTriggerWalking()
{
	return !capabilities.isFlying;
}

void EntityPlayer::func_50009_aI()
{
}

InventoryEnderChest *EntityPlayer::getInventoryEnderChest()
{
	return theInventoryEnderChest;
}
