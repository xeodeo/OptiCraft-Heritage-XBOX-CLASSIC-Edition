#include "EntityLivingBase.h"
#include "EntityMob.h"
#include "EntityPlayerSP.h"
#include "Packet.h"
#include "mods/adminmode/AdminHooks.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "AttributeInstance.h"
#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockVine.h"
#include "CombatTracker.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EnchantmentHelper.h"
#include "EntityPlayer.h"
#include "EntityWolf.h"
#include "EntityXPOrb.h"
#include "GameRules.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "MovingObjectPosition.h"
#include "NBTBase.h"
#include "NBTTagCompound.h"
#include "NBTTagFloat.h"
#include "NBTTagList.h"
#include "NBTTagShort.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "ServersideAttributeMap.h"
#include "SharedMonsterAttributes.h"
#include "StepSound.h"
#include "Vec3D.h"
#include "World.h"
#include "java/Arithmetic.h"
#include "java/Math.h"
#include "platform/PlatformTuning.h"
#if PLATFORM_PS2
#include "ps2/diagnostics/Ps2OptimizationValidation.h"
#endif

// Java 1.6.4 EntityLivingBase.sprintingSpeedBoostModifier (EntityLivingBase.java:11-13).
const AttributeUuid EntityLivingBase::sprintingSpeedBoostModifierUUID =
	AttributeUuid::fromString("662A6B8D-DA3E-4C1C-8813-96EA6097278D");
const AttributeModifier EntityLivingBase::sprintingSpeedBoostModifier =
	AttributeModifier(EntityLivingBase::sprintingSpeedBoostModifierUUID, "Sprinting speed boost", 0.30000001192092896, 2).setSaved(false);

#if PLATFORM_LIMIT_ENTITY_PUSH_COLLISIONS
namespace
{
bool isEntityPushCollisionRelevant(const EntityLivingBase *entity)
{
	if (entity == nullptr || entity->worldObj == nullptr || entity->worldObj->playerEntities.empty())
		return true;

	const float radius = PLATFORM_ENTITY_PUSH_COLLISION_RADIUS_BLOCKS;
	const float radiusSq = radius * radius;
	for (EntityPlayer *player : entity->worldObj->playerEntities)
	{
		if (player == nullptr)
			continue;
		const float dx = static_cast<float>(entity->posX - player->posX);
		const float dz = static_cast<float>(entity->posZ - player->posZ);
		if (dx * dx + dz * dz <= radiusSq)
			return true;
	}
	return false;
}
}
#endif

#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
namespace
{
constexpr unsigned kRemoteLivingPhysicsDivisor = PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR;
static_assert((kRemoteLivingPhysicsDivisor & (kRemoteLivingPhysicsDivisor - 1U)) == 0U,
	"Remote living physics divisor must be a power of two");

bool isRemoteMultiplayerLiving(const EntityLivingBase *entity)
{
	if (entity == nullptr || entity->worldObj == nullptr ||
	    !entity->worldObj->multiplayerWorld || !entity->isMultiplayerEntity)
		return false;
	// A horse this client drives (1.9+ server through a translator, see
	// Packet::clientDrivesVehicle) is simulated here like the player itself: with its
	// physics only every 4th tick it crawled at a quarter of its speed.
	if (Packet::clientDrivesVehicle() && entity->riddenByEntity != nullptr &&
	    dynamic_cast<EntityPlayerSP *>(entity->riddenByEntity) != nullptr)
		return false;
	return true;
}

bool isRemoteLivingPhysicsTick(const EntityLivingBase *entity, int_t tick)
{
	const unsigned phase = static_cast<unsigned>(tick) + static_cast<unsigned>(entity->entityId);
	return (phase & (kRemoteLivingPhysicsDivisor - 1U)) == 0U;
}
}
#endif

EntityLivingBase::EntityLivingBase(World *world)
	: Entity(world)
{
	heartsHalvesLife = 20;
	renderYawOffset = 0.0f;
	prevRenderYawOffset = 0.0f;
	rotationYawHead = 0.0f;
	prevRotationYawHead = 0.0f;
	field_9362_u = 0.0f;
	field_9361_v = 0.0f;
	field_9360_w = 0.0f;
	field_9359_x = 0.0f;
	texture = "/mob/char.png";
	field_9353_B = 0.0f;
	field_9351_C = jstring();
	scoreValue = 0;
	experienceValue = 0;
	isMultiplayerEntity = false;
	prevSwingProgress = 0.0f;
	swingProgress = 0.0f;
	prevHealth = 0.0f;
	hurtTime = 0;
	maxHurtTime = 0;
	attackedAtYaw = 0.0f;
	deathTime = 0;
	attackTime = 0;
	arrowHitTempCounter = 0;
	arrowHitTimer = 0;
	cameraPitch = 0.0f;
	field_9328_R = 0.0f;
	field_705_Q = 0.0f;
	field_704_R = 0.0f;
	field_703_S = 0.0f;
	newPosRotationIncrements = 0;
	newPosX = newPosY = newPosZ = 0.0;
	newRotationYaw = newRotationPitch = 0.0;
	field_9346_af = 0.0f;
	entityAge = 0;
	isJumping = false;
	jumpTicks = 0;
	absorptionAmount = 0.0f;
	healthClampPending = false;
	insideBlockTicks = 0;
	moveStrafing = 0.0f;
	moveForward = 0.0f;
	landMovementFactor = 0.1f;
	jumpMovementFactor = 0.02f;
	randomYawVelocity = 0.0f;
	aiMoveSpeed = 0.0f;
	lastAttackingEntityId = -1;
	revengeTargetEntityId = -1;
	revengeTimer = 0;
	revengeSetTick = 0;
	lastAttackerTime = 0;
	attackingPlayerEntityId = -1;
	recentlyHit = 0;
	combatTracker = new CombatTracker(this);
	for (int_t i = 0; i < 5; ++i)
		previousEquipment[i] = nullptr;
	attributeMap = new ServersideAttributeMap();
	attributesInitialized = false;
	potionsNeedUpdate = true;

	// Register base attributes immediately so getMaxHealth()/getEntityAttribute() are always valid
	// even if a subclass constructor queries them before ensureEntityInit() runs.
	EntityLivingBase::applyEntityAttributes();

	// Java 1.6.4 EntityLivingBase.entityInit(): slot 6=health(float), 7=potionColor(int), 8=ambient(byte), 9=arrowCount(byte).
	if (!dataWatcher->hasObject(6))
		dataWatcher->addObject(6, 20.0f);
	if (!dataWatcher->hasObject(7))
		dataWatcher->addObject(7, static_cast<int_t>(0));
	if (!dataWatcher->hasObject(8))
		dataWatcher->addObject(8, static_cast<byte_t>(0));
	if (!dataWatcher->hasObject(9))
		dataWatcher->addObject(9, static_cast<byte_t>(0));

	preventEntitySpawning = true;
	setPosition(posX, posY, posZ);
	rotationYaw = static_cast<float>(Math::random() * 3.1415927410125732 * 2.0);
	rotationYawHead = rotationYaw;
	stepHeight = 0.5f;
}

EntityLivingBase::~EntityLivingBase()
{
	for (int_t i = 0; i < 5; ++i)
	{
		delete previousEquipment[i];
		previousEquipment[i] = nullptr;
	}
	for (auto &entry : activePotionsMap)
		delete entry.second;
	activePotionsMap.clear();
	activePotionOrder.clear();
	delete combatTracker;
	combatTracker = nullptr;
	delete attributeMap;
	attributeMap = nullptr;
}

EntityLivingBase *EntityLivingBase::asLivingBase(Entity *entity)
{
	return entity != nullptr && entity->isLiving() ? static_cast<EntityLivingBase *>(entity) : nullptr;
}

void EntityLivingBase::entityInit()
{
	if (!dataWatcher->hasObject(6))
		dataWatcher->addObject(6, 1.0f);
	if (!dataWatcher->hasObject(7))
		dataWatcher->addObject(7, static_cast<int_t>(0));
	if (!dataWatcher->hasObject(8))
		dataWatcher->addObject(8, static_cast<byte_t>(0));
	if (!dataWatcher->hasObject(9))
		dataWatcher->addObject(9, static_cast<byte_t>(0));
}

void EntityLivingBase::postEntityInit()
{
	ensureAttributesInitialized();
}

void EntityLivingBase::applyEntityAttributes()
{
	getAttributeMap()->registerAttribute(SharedMonsterAttributes::maxHealth);
	getAttributeMap()->registerAttribute(SharedMonsterAttributes::knockbackResistance);
	getAttributeMap()->registerAttribute(SharedMonsterAttributes::movementSpeed);
	if (!isAIEnabled())
	{
		AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
		if (speed != nullptr)
			speed->setAttribute(0.10000000149011612);
	}
}

void EntityLivingBase::ensureAttributesInitialized()
{
	if (!attributesInitialized)
	{
		attributesInitialized = true;
		applyEntityAttributes();
		setHealth(getMaxHealth());
	}
}

BaseAttributeMap *EntityLivingBase::getAttributeMap() const
{
	if (attributeMap == nullptr)
		attributeMap = new ServersideAttributeMap();
	return attributeMap;
}

AttributeInstance *EntityLivingBase::getEntityAttribute(const Attribute *attribute) const
{
	return getAttributeMap()->getAttributeInstance(attribute);
}

EntityLivingBase *EntityLivingBase::func_94060_bK() const
{
	if (combatTracker != nullptr)
	{
		EntityLivingBase *best = combatTracker->getBestAttacker();
		if (best != nullptr)
			return best;
	}
	if (worldObj != nullptr && attackingPlayerEntityId >= 0)
	{
		Entity *e = worldObj->getEntityByID(attackingPlayerEntityId);
		if (e != nullptr && e->isLiving())
			return static_cast<EntityLivingBase *>(e);
	}
	if (worldObj != nullptr && revengeTargetEntityId >= 0)
	{
		Entity *e = worldObj->getEntityByID(revengeTargetEntityId);
		if (e != nullptr && e->isLiving())
			return static_cast<EntityLivingBase *>(e);
	}
	return nullptr;
}

bool EntityLivingBase::canEntityBeSeen(Entity *entity)
{
	if (entity == nullptr || worldObj == nullptr)
		return false;
	// rayTraceBlocks returns a heap MovingObjectPosition: free it, or every blocked line of
	// sight leaks one on the 64 MB Xbox.
	MovingObjectPosition *mop = worldObj->rayTraceBlocks(
	    Vec3D::createVector(posX, posY + (double)getEyeHeight(), posZ),
	    Vec3D::createVector(entity->posX, entity->posY + (double)entity->getEyeHeight(), entity->posZ));
	bool clear = (mop == nullptr);
	delete mop;
	return clear;
}

const char *EntityLivingBase::getEntityTexture()
{
	return texture.c_str();
}

bool EntityLivingBase::canBeCollidedWith()
{
	return !isDead;
}

bool EntityLivingBase::canBePushed()
{
	return !isDead;
}

float EntityLivingBase::getEyeHeight()
{
	return height * 0.85f;
}

Random &EntityLivingBase::getRNG()
{
	return rand;
}

EntityLivingBase *EntityLivingBase::getAITarget() const
{
	if (worldObj == nullptr || revengeTargetEntityId < 0)
		return nullptr;
	return asLivingBase(worldObj->getEntityByID(revengeTargetEntityId));
}

EntityLivingBase *EntityLivingBase::getLastAttackingEntity() const
{
	if (worldObj == nullptr || lastAttackingEntityId < 0)
		return nullptr;
	return asLivingBase(worldObj->getEntityByID(lastAttackingEntityId));
}

void EntityLivingBase::setLastAttackingEntity(Entity *entity)
{
	EntityLivingBase *living = asLivingBase(entity);
	lastAttackingEntityId = living != nullptr ? living->entityId : -1;
	// Java 1.6.4 EntityLivingBase.setLastAttacker: stamps the tick so EntityAIOwnerHurtTarget
	// only reacts once per new hit of the owner (getLastAttackerTime).
	lastAttackerTime = ticksExisted;
}

void EntityLivingBase::setRevengeTarget(EntityLivingBase *target)
{
	revengeTargetEntityId = target != nullptr ? target->entityId : -1;
	// Java 1.7.10 EntityLivingBase.java:245-251: the revenge target is dropped 100 ticks after
	// the last hit (the countdown below).
	revengeTimer = target != nullptr ? 100 : 0;
	// Java 1.6.4 keeps revengeTimer = ticksExisted (func_142015_aE). Our revengeTimer is still the
	// 1.5.2 countdown that expires the target, so the 1.6.4 stamp lives in its own field.
	revengeSetTick = ticksExisted;
}

int_t EntityLivingBase::getRevengeTimer() const
{
	return revengeTimer;
}

int_t EntityLivingBase::getAge() const
{
	return entityAge;
}

void EntityLivingBase::setJumping(bool value)
{
	isJumping = value;
}

void EntityLivingBase::setAIMoveSpeed(float value)
{
	aiMoveSpeed = value;
	landMovementFactor = value;
}

float EntityLivingBase::getAIMoveSpeed() const
{
	// Kept as the 1.5.2 getter (raw AI speed): moveEntityWithHeading picks the non-AI
	// 0.1 path itself, and the pig/strider steering code saves and restores this value.
	return aiMoveSpeed;
}

bool EntityLivingBase::isAIEnabled()
{
	return false;
}

bool EntityLivingBase::isChild()
{
	return false;
}

bool EntityLivingBase::isBlocking()
{
	return false;
}

float EntityLivingBase::getRenderSizeModifier()
{
	return 1.0f;
}

std::vector<PotionEffect *> EntityLivingBase::getActivePotionEffects() const
{
	std::vector<PotionEffect *> result;
	const std::vector<int_t> orderedIds = activePotionOrder.valuesInIterationOrder();
	result.reserve(orderedIds.size());
	for (int_t id : orderedIds)
	{
		auto it = activePotionsMap.find(id);
		if (it != activePotionsMap.end() && it->second != nullptr)
			result.push_back(it->second);
	}
	return result;
}

void EntityLivingBase::renderBrokenItemStack(ItemStack *itemstack)
{
	if (worldObj == nullptr || itemstack == nullptr || itemstack->getItem() == nullptr)
		return;

	worldObj->playSoundAtEntity(this, "random.break", 0.8f, 0.8f + worldObj->rand.nextFloat() * 0.4f);
	for (int_t i = 0; i < 5; ++i)
	{
		Vec3D *motion = Vec3D::createVector(((double)rand.nextFloat() - 0.5) * 0.1,
			Math::random() * 0.1 + 0.1, 0.0);
		motion->rotateAroundX(-rotationPitch * 3.1415927410125732f / 180.0f);
		motion->rotateAroundY(-rotationYaw * 3.1415927410125732f / 180.0f);

		const float positionRandomX = rand.nextFloat();
		const float positionRandomY = rand.nextFloat();
		Vec3D *position = Vec3D::createVector(((double)positionRandomX - 0.5) * 0.3,
			(double)(-positionRandomY) * 0.6 - 0.3, 0.6);
		position->rotateAroundX(-rotationPitch * 3.1415927410125732f / 180.0f);
		position->rotateAroundY(-rotationYaw * 3.1415927410125732f / 180.0f);
		position = position->addVector(posX, posY + (double)getEyeHeight(), posZ);

		worldObj->spawnParticle("iconcrack_" + String::toString(itemstack->getItem()->shiftedIndex),
			position->xCoord, position->yCoord, position->zCoord,
			motion->xCoord, motion->yCoord + 0.05, motion->zCoord);
	}
}

bool EntityLivingBase::attackEntityAsMob(Entity *target)
{
	setLastAttackingEntity(target);
	return false;
}

float EntityLivingBase::getHealth() const
{
	return dataWatcher != nullptr && dataWatcher->hasObject(6) ? dataWatcher->getWatchableObjectFloat(6) : 0.0f;
}

float EntityLivingBase::getMaxHealth() const
{
	AttributeInstance *attr = getEntityAttribute(SharedMonsterAttributes::maxHealth);
	return attr != nullptr ? static_cast<float>(attr->getAttributeValue()) : 20.0f;
}

int_t EntityLivingBase::getTotalArmorValue() const
{
	int_t total = 0;
	for (int_t slot = 1; slot < 5; ++slot)
	{
		ItemStack *stack = getCurrentItemOrArmor(slot);
		if (stack != nullptr)
		{
			if (ItemArmor *armor = dynamic_cast<ItemArmor *>(stack->getItem()))
				total += armor->damageReduceAmount;
		}
	}
	return total;
}

void EntityLivingBase::setHealth(float value)
{
	if (dataWatcher == nullptr)
		return;
	const float maxHp = getMaxHealth();
	if (value < 0.0f)
		value = 0.0f;
	else if (value > maxHp)
		value = maxHp;
	dataWatcher->updateObject(6, value);
}

void EntityLivingBase::setEntityHealth(float value)
{
	setHealth(value);
}

void EntityLivingBase::setHealthFromNBT(float value)
{
	if (dataWatcher == nullptr)
		return;
	dataWatcher->updateObject(6, value > 0.0f ? value : 0.0f);
	healthClampPending = true;
}

float EntityLivingBase::getAbsorptionAmount() const
{
	return absorptionAmount;
}

void EntityLivingBase::setAbsorptionAmount(float value)
{
	if (value < 0.0f)
		value = 0.0f;
	absorptionAmount = value;
}

int_t EntityLivingBase::getArrowCountInEntity() const
{
	return dataWatcher != nullptr && dataWatcher->hasObject(9) ? static_cast<int_t>(dataWatcher->getWatchableObjectByte(9)) : 0;
}

void EntityLivingBase::setArrowCountInEntity(int_t count)
{
	if (dataWatcher != nullptr && dataWatcher->hasObject(9))
		dataWatcher->updateObject(9, static_cast<byte_t>(count));
}

EnumCreatureAttribute EntityLivingBase::getCreatureAttribute() const
{
	return EnumCreatureAttribute::UNDEFINED;
}

bool EntityLivingBase::isEntityUndead() const
{
	return getCreatureAttribute() == EnumCreatureAttribute::UNDEAD;
}

bool EntityLivingBase::isPotionActive(int_t potionId) const
{
	return activePotionsMap.find(potionId) != activePotionsMap.end();
}

bool EntityLivingBase::isPotionActive(Potion *potion) const
{
	return potion != nullptr && activePotionsMap.find(potion->getId()) != activePotionsMap.end();
}

PotionEffect *EntityLivingBase::getActivePotionEffect(Potion *potion) const
{
	if (potion == nullptr)
		return nullptr;
	auto it = activePotionsMap.find(potion->getId());
	return it != activePotionsMap.end() ? it->second : nullptr;
}

void EntityLivingBase::addPotionEffect(PotionEffect *effect)
{
	if (effect == nullptr)
		return;
	if (!isPotionApplicable(effect))
	{
		delete effect;
		return;
	}

	const int_t id = effect->getPotionID();
	auto it = activePotionsMap.find(id);
	if (it != activePotionsMap.end())
	{
		it->second->combine(*effect);
		delete effect;
		onChangedPotionEffect(it->second, true);
	}
	else
	{
		activePotionsMap[id] = effect;
		activePotionOrder.add(id);
		onNewPotionEffect(effect);
	}
}

bool EntityLivingBase::isPotionApplicable(PotionEffect *effect) const
{
	if (effect == nullptr)
		return false;
	Potion::initPotions();
	if (getCreatureAttribute() == EnumCreatureAttribute::UNDEAD)
	{
		int_t id = effect->getPotionID();
		if ((Potion::regeneration != nullptr && id == Potion::regeneration->id) ||
		    (Potion::poison != nullptr && id == Potion::poison->id))
			return false;
	}
	return true;
}

void EntityLivingBase::removePotionEffect(int_t potionId)
{
	auto it = activePotionsMap.find(potionId);
	if (it != activePotionsMap.end())
	{
		PotionEffect *effect = it->second;
		activePotionsMap.erase(it);
		activePotionOrder.remove(potionId);
		onFinishedPotionEffect(effect);
		delete effect;
	}
}

void EntityLivingBase::clearActivePotions()
{
	// Java 1.6.4 EntityLivingBase.clearActivePotions: only the server removes effects; a
	// multiplayer client waits for Packet42RemoveEntityEffect.
	if (worldObj != nullptr && worldObj->multiplayerWorld)
		return;
	const std::vector<int_t> potionIds = activePotionOrder.valuesInIterationOrder();
	for (int_t potionId : potionIds)
	{
		auto it = activePotionsMap.find(potionId);
		if (it != activePotionsMap.end())
		{
			PotionEffect *effect = it->second;
			activePotionsMap.erase(it);
			activePotionOrder.remove(potionId);
			onFinishedPotionEffect(effect);
			delete effect;
		}
	}
}

void EntityLivingBase::setSprinting(bool value)
{
	Entity::setSprinting(value);
	AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	if (speed != nullptr)
	{
		if (speed->getModifier(sprintingSpeedBoostModifierUUID) != nullptr)
			speed->removeModifier(sprintingSpeedBoostModifier);
		if (value)
			speed->applyModifier(sprintingSpeedBoostModifier);
	}
}

void EntityLivingBase::setBeenAttacked()
{
	AttributeInstance *kb = getEntityAttribute(SharedMonsterAttributes::knockbackResistance);
	const double resist = kb != nullptr ? kb->getAttributeValue() : 0.0;
	velocityChanged = rand.nextDouble() >= resist;
}

void EntityLivingBase::onEntityUpdate()
{
	prevSwingProgress = swingProgress;
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
	const bool ps2RemoteLiving = isRemoteMultiplayerLiving(this);
	const bool ps2FullRemotePhysics = !ps2RemoteLiving ||
		isRemoteLivingPhysicsTick(this, JavaArithmetic::intAdd(ticksExisted, 1));
#ifdef PS2_OPTIMIZATION_VALIDATION
	if (ps2RemoteLiving)
		Ps2OptimizationValidation::remoteLivingPhysics(ps2FullRemotePhysics);
#endif
	if (ps2RemoteLiving && !ps2FullRemotePhysics)
	{
		Entity::onRemoteMultiplayerEntityUpdateLite();
	}
	else
#endif
	{
		Entity::onEntityUpdate();
	}
	if (combatTracker != nullptr && worldObj != nullptr && !worldObj->multiplayerWorld)
	{
		combatTracker->updateFallState();
	}
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
	if (ps2FullRemotePhysics && isEntityAlive() && isEntityInsideOpaqueBlock())
#else
	if (isEntityAlive() && isEntityInsideOpaqueBlock())
#endif
	{
		attackEntityFrom(DamageSource::inWall, 1.0f);
#if PLATFORM_XBOX
		// A mob (never the player) stuck in solid ground for two seconds was
		// buried, e.g. placed while its chunk was still coming in. Lift it to
		// the top of its column; stuck, each one also cost ~12 ms a tick.
		if (!isPlayer() && !worldObj->multiplayerWorld && ++insideBlockTicks > 40)
		{
			insideBlockTicks = 0;
			const int_t bx = MathHelper::floor_double(posX);
			const int_t bz = MathHelper::floor_double(posZ);
			const int_t top = worldObj->getTopSolidOrLiquidBlock(bx, bz);
			if (top > 0)
				setPosition(posX, static_cast<double>(top), posZ);
		}
	}
	else
	{
		insideBlockTicks = 0;
#endif
	}
	if (immuneToFire || worldObj->multiplayerWorld)
	{
		fire = 0;
	}
	Potion::initPotions();
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
	if (!ps2RemoteLiving || ps2FullRemotePhysics)
#endif
	{
		const bool creativeInvuln = isPlayer() && static_cast<EntityPlayer *>(this)->capabilities.disableDamage;
		if (isEntityAlive() && isInsideOfMaterial(Material::water))
		{
			if (!canBreatheUnderwater() && !isPotionActive(Potion::waterBreathing) && !creativeInvuln)
			{
				int_t currentAir = decreaseAirSupply(getAir());
				setAir(currentAir);
				if (currentAir == -20)
				{
					setAir(0);
					for (int_t i = 0; i < 8; i++)
					{
						float f = rand.nextFloatDifference();
						float f1 = rand.nextFloatDifference();
						float f2 = rand.nextFloatDifference();
						worldObj->spawnParticle("bubble", posX + (double)f, posY + (double)f1, posZ + (double)f2, motionX, motionY, motionZ);
					}
					attackEntityFrom(DamageSource::drown, 2.0f);
				}
			}
			fire = 0;
			// Java 1.6.4: a rider leaves a living mount (horse, pig) in water. ChocoCraft
			// chocobos swim with their rider in our 1.5.2 port, so they opt out.
			if (!worldObj->multiplayerWorld && isRiding() && ridingEntity != nullptr && ridingEntity->isLiving() &&
				!static_cast<EntityLivingBase *>(ridingEntity)->canBeRiddenInWater())
			{
				mountEntity(nullptr);
			}
		}
		else
		{
			setAir(maxAir);
		}
		// Java 1.7.10 EntityLivingBase.java:214-216: rain or any water puts the fire out, not only
		// having the head under water.
		// fire > 0 first: same result (extinguish only clears fire), skips the rain lookup.
		if (fire > 0 && isEntityAlive() && isWet())
			extinguish();
	}
	cameraPitch = field_9328_R;
	if (attackTime > 0)
		attackTime--;
	if (hurtTime > 0)
		hurtTime--;
	if (heartsLife > 0)
		heartsLife--;
	if (getHealth() <= 0.0f)
		onDeathUpdate();
	if (recentlyHit > 0)
		--recentlyHit;
	else
		attackingPlayerEntityId = -1;

	EntityLivingBase *lastAttacker = getLastAttackingEntity();
	if (lastAttackingEntityId >= 0 && (lastAttacker == nullptr || !lastAttacker->isEntityAlive()))
		lastAttackingEntityId = -1;

	EntityLivingBase *revengeTarget = getAITarget();
	if (revengeTarget != nullptr)
	{
		if (!revengeTarget->isEntityAlive())
			setRevengeTarget(nullptr);
		else if (revengeTimer > 0)
			--revengeTimer;
		else
			setRevengeTarget(nullptr);
	}
	else if (revengeTargetEntityId >= 0 || revengeTimer > 0)
	{
		setRevengeTarget(nullptr);
	}

	updatePotionEffects();
	field_9359_x = field_9360_w;
	prevRenderYawOffset = renderYawOffset;
	prevRotationYawHead = rotationYawHead;
	prevRotationYaw = rotationYaw;
	prevRotationPitch = rotationPitch;
}

void EntityLivingBase::onDeathUpdate()
{
	++deathTime;
	if (deathTime == 20)
	{
		if (worldObj != nullptr && !worldObj->multiplayerWorld && (recentlyHit > 0 || isPlayer()) && shouldDropExperience() &&
		    (isPlayer() || worldObj->getGameRules().getGameRuleBooleanValue("doMobLoot")))
		{
			EntityPlayer *attackingPlayer = nullptr;
			if (attackingPlayerEntityId >= 0)
				attackingPlayer = dynamic_cast<EntityPlayer *>(worldObj->getEntityByID(attackingPlayerEntityId));

			int_t experience = getExperiencePoints(attackingPlayer);
			while (experience > 0)
			{
				const int_t split = EntityXPOrb::getXPSplit(experience);
				experience -= split;
				EntityXPOrb *orb = new EntityXPOrb(worldObj, posX, posY, posZ, split);
				if (!worldObj->spawnEntityInWorld(orb))
					delete orb;
			}
		}

		onEntityDeath();
		setEntityDead();
		for (int_t i = 0; i < 20; ++i)
		{
			const double mx = rand.nextGaussian() * 0.02;
			const double my = rand.nextGaussian() * 0.02;
			const double mz = rand.nextGaussian() * 0.02;
			const double px = posX + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width);
			const double py = posY + static_cast<double>(rand.nextFloat() * height);
			const double pz = posZ + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width);
			worldObj->spawnParticle("explode", px, py, pz, mx, my, mz);
		}
	}
}

int_t EntityLivingBase::getExperiencePoints(EntityPlayer *player)
{
	(void)player;
	return experienceValue;
}

void EntityLivingBase::updateRidden()
{
	Entity::updateRidden();
	field_9362_u = field_9361_v;
	field_9361_v = 0.0f;
	fallDistance = 0.0f;
}

void EntityLivingBase::setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i)
{
	yOffset = 0.0f;
	newPosX = d;
	newPosY = d1;
	newPosZ = d2;
	newRotationYaw = f;
	newRotationPitch = f1;
	newPosRotationIncrements = i;
}

void EntityLivingBase::syncEquipmentAttributes(bool allowOnRemote)
{
	if (worldObj == nullptr)
		return;
	if (worldObj->multiplayerWorld && !allowOnRemote)
		return;

	BaseAttributeMap *map = getAttributeMap();
	for (int_t slot = 0; slot < 5; ++slot)
	{
		ItemStack *prev = previousEquipment[slot];
		ItemStack *cur = getCurrentItemOrArmor(slot);
		if (!ItemStack::areItemStacksEqual(cur, prev))
		{
			if (prev != nullptr)
				map->removeAttributeModifiers(prev->getAttributeModifiers());
			if (cur != nullptr)
				map->applyAttributeModifiers(cur->getAttributeModifiers());
			delete prev;
			previousEquipment[slot] = cur != nullptr ? cur->copy() : nullptr;
		}
	}
}

void EntityLivingBase::onUpdate()
{
	Entity::onUpdate();
	if (healthClampPending)
	{
		healthClampPending = false;
		setHealth(getHealth());
	}
	if (worldObj != nullptr && !worldObj->multiplayerWorld)
	{
		const int_t arrows = getArrowCountInEntity();
		if (arrows > 0)
		{
			if (arrowHitTimer <= 0)
				arrowHitTimer = 20 * (30 - arrows);
			--arrowHitTimer;
			if (arrowHitTimer <= 0)
				setArrowCountInEntity(arrows - 1);
		}
	}
	if (arrowHitTempCounter > 0)
	{
		if (arrowHitTimer <= 0)
			arrowHitTimer = 60;
		--arrowHitTimer;
		if (arrowHitTimer <= 0)
			--arrowHitTempCounter;
	}

	// Java 1.6.4 EntityLivingBase.onUpdate: update held weapon/equipment attribute modifiers.
	// Also run for local player in proto-61 multiplayer so attackDamage reflects held sword.
	syncEquipmentAttributes(isPlayer());

	onLivingUpdate();
#if PLATFORM_FLOAT_ENTITY_AI_MATH
	const float d = static_cast<float>(posX - prevPosX);
	const float d1 = static_cast<float>(posZ - prevPosZ);
	float f = MathHelper::sqrt_float(d * d + d1 * d1);
#else
	double d = posX - prevPosX;
	double d1 = posZ - prevPosZ;
	float f = MathHelper::sqrt_double(d * d + d1 * d1);
#endif
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
	if (isRemoteMultiplayerLiving(this) && !isRemoteLivingPhysicsTick(this, ticksExisted))
	{
		field_705_Q = field_704_R;
		float limbSpeed = f * 4.0f;
		if (limbSpeed > 1.0f)
			limbSpeed = 1.0f;
		field_704_R += (limbSpeed - field_704_R) * 0.4f;
		field_703_S += field_704_R;
	}
#endif
	float f1 = renderYawOffset;
	float f2 = 0.0f;
	field_9362_u = field_9361_v;
	float f3 = 0.0f;
	if (f > 0.05f)
	{
		f3 = 1.0f;
		f2 = f * 3.0f;
#if PLATFORM_FLOAT_ENTITY_AI_MATH
		f1 = (std::atan2(d1, d) * 180.0f) / 3.1415927f - 90.0f;
#else
		f1 = (static_cast<float>(JavaMath::atan2(d1, d)) * 180.0f) / 3.1415927f - 90.0f;
#endif
	}
	if (swingProgress > 0.0f)
		f1 = rotationYaw;
	if (!onGround)
		f3 = 0.0f;
	field_9361_v = field_9361_v + (f3 - field_9361_v) * 0.3f;
	f2 = updateBodyYaw(f1, f2);
	for (; rotationYaw - prevRotationYaw < -180.0f; prevRotationYaw -= 360.0f) {}
	for (; rotationYaw - prevRotationYaw >= 180.0f; prevRotationYaw += 360.0f) {}
	for (; renderYawOffset - prevRenderYawOffset < -180.0f; prevRenderYawOffset -= 360.0f) {}
	for (; renderYawOffset - prevRenderYawOffset >= 180.0f; prevRenderYawOffset += 360.0f) {}
	for (; rotationPitch - prevRotationPitch < -180.0f; prevRotationPitch -= 360.0f) {}
	for (; rotationPitch - prevRotationPitch >= 180.0f; prevRotationPitch += 360.0f) {}
	for (; rotationYawHead - prevRotationYawHead < -180.0f; prevRotationYawHead -= 360.0f) {}
	for (; rotationYawHead - prevRotationYawHead >= 180.0f; prevRotationYawHead += 360.0f) {}
	field_9360_w += f2;
}

float EntityLivingBase::updateBodyYaw(float targetYaw, float distanceMoved)
{
	float f4;
	for (f4 = targetYaw - renderYawOffset; f4 < -180.0f; f4 += 360.0f) {}
	for (; f4 >= 180.0f; f4 -= 360.0f) {}
	renderYawOffset += f4 * 0.3f;
	float f5;
	for (f5 = rotationYaw - renderYawOffset; f5 < -180.0f; f5 += 360.0f) {}
	for (; f5 >= 180.0f; f5 -= 360.0f) {}
	const bool reverse = f5 < -90.0f || f5 >= 90.0f;
	if (f5 < -75.0f) f5 = -75.0f;
	if (f5 >= 75.0f) f5 = 75.0f;
	renderYawOffset = rotationYaw - f5;
	if (f5 * f5 > 2500.0f)
		renderYawOffset += f5 * 0.2f;
	if (reverse)
		distanceMoved *= -1.0f;
	return distanceMoved;
}

void EntityLivingBase::setSize(float f, float f1)
{
	Entity::setSize(f, f1);
}

void EntityLivingBase::heal(float amount)
{
	const float hp = getHealth();
	if (hp > 0.0f)
	{
		setHealth(hp + amount);
		heartsLife = heartsHalvesLife / 2;
	}
}

bool EntityLivingBase::attackEntityFrom(Entity *entity, float damage)
{
	if (entity != nullptr && entity->isPlayer())
		return attackEntityFrom(DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity)), damage);
	if (EntityLivingBase *living = asLivingBase(entity))
		return attackEntityFrom(DamageSource::causeMobDamage(living), damage);
	return attackEntityFrom(DamageSource::generic, damage);
}

bool EntityLivingBase::attackEntityFrom(const DamageSource &source, float damage)
{
	Potion::initPotions();
	if (isEntityInvulnerable())
		return false;
	if (worldObj->multiplayerWorld)
		return false;
	entityAge = 0;
	if (getHealth() <= 0.0f)
		return false;
	if (source.fireDamage() && isPotionActive(Potion::fireResistance))
		return false;

	if ((source.getDamageType() == DamageSource::anvil.getDamageType() ||
	     source.getDamageType() == DamageSource::fallingBlock.getDamageType()) &&
	    getCurrentItemOrArmor(4) != nullptr)
	{
		getCurrentItemOrArmor(4)->damageItem(static_cast<int_t>(damage * 4.0f + rand.nextFloat() * damage * 2.0f), this);
		damage *= 0.75f;
	}

	field_704_R = 1.5f;
	bool fullHurt = true;
	if (static_cast<float>(heartsLife) > static_cast<float>(heartsHalvesLife) / 2.0f)
	{
		if (damage <= field_9346_af)
			return false;
		damageEntity(source, damage - field_9346_af);
		field_9346_af = damage;
		fullHurt = false;
	}
	else
	{
		field_9346_af = damage;
		prevHealth = getHealth();
		heartsLife = heartsHalvesLife;
		damageEntity(source, damage);
		hurtTime = maxHurtTime = 10;
	}

	attackedAtYaw = 0.0f;
	Entity *attacker = source.getEntity();
	if (attacker != nullptr)
	{
		if (EntityLivingBase *living = asLivingBase(attacker))
			setRevengeTarget(living);
		if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(attacker))
		{
			recentlyHit = 100;
			attackingPlayerEntityId = player->entityId;
		}
		else if (EntityWolf *wolf = dynamic_cast<EntityWolf *>(attacker))
		{
			if (wolf->isTamed())
			{
				recentlyHit = 100;
				attackingPlayerEntityId = -1;
			}
		}
	}

	if (fullHurt)
	{
		worldObj->setEntityState(this, static_cast<unsigned char>(2));
		if (source.getDamageType() != DamageSource::drown.getDamageType())
			setBeenAttacked();
		if (attacker != nullptr)
		{
			double dx = attacker->posX - posX;
			double dz = attacker->posZ - posZ;
			while (dx * dx + dz * dz < 0.0001)
			{
				const double dxFirst = Math::random();
				const double dxSecond = Math::random();
				const double dzFirst = Math::random();
				const double dzSecond = Math::random();
				dx = (dxFirst - dxSecond) * 0.01;
				dz = (dzFirst - dzSecond) * 0.01;
			}
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
			attackedAtYaw = (std::atan2(static_cast<float>(dz), static_cast<float>(dx)) * 180.0f) / 3.14159274f - rotationYaw;
#else
			attackedAtYaw = static_cast<float>((JavaMath::atan2(dz, dx) * 180.0) / 3.1415927410125732) - rotationYaw;
#endif
			knockBack(attacker, damage, dx, dz);
		}
		else
		{
			attackedAtYaw = static_cast<float>(static_cast<int_t>(Math::random() * 2.0) * 180);
		}
	}

	if (getHealth() <= 0.0f)
	{
		if (fullHurt)
			worldObj->playSoundAtEntity(this, getDeathSound(), getSoundVolume(), getSoundPitch());
		onDeath(source);
	}
	else if (fullHurt)
	{
		worldObj->playSoundAtEntity(this, getHurtSound(), getSoundVolume(), getSoundPitch());
	}
	return true;
}

void EntityLivingBase::performHurtAnimation()
{
	hurtTime = maxHurtTime = 10;
	attackedAtYaw = 0.0f;
}

void EntityLivingBase::damageEntity(float damage)
{
	setHealth(getHealth() - damage);
}

void EntityLivingBase::damageArmor(float)
{
}

float EntityLivingBase::applyArmorCalculations(const DamageSource &source, float damage)
{
	// Java 1.6.4 EntityLivingBase.applyArmorCalculations: float division replaces integer carryoverDamage.
	if (!source.isUnblockable())
	{
		const int_t armorFactor = 25 - getTotalArmorValue();
		const float scaled = damage * static_cast<float>(armorFactor);
		damageArmor(damage);
		damage = scaled / 25.0f;
	}
	return damage;
}

float EntityLivingBase::applyPotionDamageCalculations(const DamageSource &source, float damage)
{
	Potion::initPotions();
	if (isPotionActive(Potion::resistance) && source.getDamageType() != DamageSource::outOfWorld.getDamageType())
	{
		PotionEffect *effect = getActivePotionEffect(Potion::resistance);
		if (effect != nullptr)
		{
			const int_t reduction = (effect->getAmplifier() + 1) * 5;
			const int_t factor = 25 - reduction;
			damage = (damage * static_cast<float>(factor)) / 25.0f;
		}
	}
	if (damage <= 0.0f)
		return 0.0f;

	if (!isPlayer())
	{
		ItemStack *worn[4] = {
			getCurrentItemOrArmor(1), getCurrentItemOrArmor(2),
			getCurrentItemOrArmor(3), getCurrentItemOrArmor(4)
		};
		int_t enchMod = EnchantmentHelper::getEnchantmentModifierDamage(worn, 4, source);
		if (enchMod > 20)
			enchMod = 20;
		if (enchMod > 0)
		{
			const int_t factor = 25 - enchMod;
			damage = (damage * static_cast<float>(factor)) / 25.0f;
		}
	}
	return damage;
}

void EntityLivingBase::damageEntity(const DamageSource &source, float damage)
{
	if (isEntityInvulnerable())
		return;
	damage = applyArmorCalculations(source, damage);
	damage = applyPotionDamageCalculations(source, damage);
	// Java 1.6.4 EntityLivingBase.damageEntity: subtract absorption hearts before real health.
	const float absBefore = getAbsorptionAmount();
	const float remaining = std::max(damage - absBefore, 0.0f);
	setAbsorptionAmount(absBefore - (damage - remaining));
	if (remaining != 0.0f)
	{
		const float oldHealth = getHealth();
		setHealth(oldHealth - remaining);
		if (combatTracker != nullptr)
			combatTracker->recordDamage(source, oldHealth, remaining);
	}
}

float EntityLivingBase::getSoundVolume()
{
	return 1.0f;
}

float EntityLivingBase::getSoundPitch()
{
	return isChild() ? rand.nextFloatDifference() * 0.2f + 1.5f : rand.nextFloatDifference() * 0.2f + 1.0f;
}

jstring EntityLivingBase::getHurtSound()
{
	return "damage.hurtflesh";
}

jstring EntityLivingBase::getDeathSound()
{
	return "damage.hurtflesh";
}

void EntityLivingBase::knockBack(Entity *, float, double d, double d1)
{
	if (AdminHooks::onFor(AdminHooks::NoFlinch, this))
		return;
	AttributeInstance *kb = getEntityAttribute(SharedMonsterAttributes::knockbackResistance);
	if (kb != nullptr && rand.nextDouble() < kb->getAttributeValue())
		return;

	isAirBorne = true;
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
	const float df = static_cast<float>(d);
	const float d1f = static_cast<float>(d1);
	const float f = MathHelper::sqrt_float(df * df + d1f * d1f);
#else
	float f = MathHelper::sqrt_double(d * d + d1 * d1);
#endif
	float f1 = 0.4f;
	motionX /= 2.0;
	motionY /= 2.0;
	motionZ /= 2.0;
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
	if (f > 0.0f)
	{
		motionX -= static_cast<double>((df / f) * f1);
		motionZ -= static_cast<double>((d1f / f) * f1);
	}
#else
	if (f > 0.0f)
	{
		motionX -= (d / static_cast<double>(f)) * static_cast<double>(f1);
		motionZ -= (d1 / static_cast<double>(f)) * static_cast<double>(f1);
	}
#endif
	motionY += 0.40000000596046448;
	if (motionY > 0.40000000596046448)
		motionY = 0.40000000596046448;
}

void EntityLivingBase::onDeath(Entity *entity)
{
	if (scoreValue >= 0 && entity != nullptr)
		entity->addToPlayerScore(this, scoreValue);
	if (entity != nullptr)
		entity->onKillEntity(this);
	if (!worldObj->multiplayerWorld && worldObj->getGameRules().getGameRuleBooleanValue("doMobLoot"))
		dropFewItems();
	worldObj->setEntityState(this, static_cast<unsigned char>(3));
}

void EntityLivingBase::onDeath(const DamageSource &source)
{
	Entity *attacker = source.getEntity();
	EntityLivingBase *bestKiller = func_94060_bK();
	if (scoreValue >= 0 && bestKiller != nullptr)
		bestKiller->addToPlayerScore(this, scoreValue);
	if (attacker != nullptr)
		attacker->onKillEntity(this);

	if (!worldObj->multiplayerWorld && worldObj->getGameRules().getGameRuleBooleanValue("doMobLoot"))
	{
		int_t looting = 0;
		if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(attacker))
			looting = EnchantmentHelper::getLootingModifier(player->inventory);
		// Java 1.7.10 EntityLivingBase.java:730 (func_146066_aG): babies drop nothing, except
		// hostile mobs (EntityMob overrides it), so baby zombies now drop loot.
		if (shouldDropExperience())
		{
			dropFewItems(recentlyHit > 0, looting);
			dropEquipment(recentlyHit > 0, looting);
			if (recentlyHit > 0)
			{
				int_t rareRoll = rand.nextInt(200) - looting;
				if (rareRoll < 5)
					dropRareDrop(rareRoll <= 0 ? 1 : 0);
			}
		}
	}
	worldObj->setEntityState(this, static_cast<unsigned char>(3));
}

void EntityLivingBase::dropFewItems()
{
}

void EntityLivingBase::dropFewItems(bool, int_t)
{
}

void EntityLivingBase::dropRareDrop(int_t)
{
}

void EntityLivingBase::dropEquipment(bool, int_t)
{
}

void EntityLivingBase::fall(float f)
{
	Entity::fall(f);
	// Java 1.6.4 EntityLivingBase.fall: Jump Boost lowers the fall threshold by (amplifier + 1).
	Potion::initPotions();
	PotionEffect *jumpEffect = getActivePotionEffect(Potion::jump);
	const float jumpBonus = jumpEffect != nullptr ? static_cast<float>(jumpEffect->getAmplifier() + 1) : 0.0f;
	int_t i = MathHelper::ceiling_float_int(f - 3.0f - jumpBonus);
	if (i > 0)
	{
		if (i > 4)
			worldObj->playSoundAtEntity(this, "damage.fallbig", 1.0f, 1.0f);
		else
			worldObj->playSoundAtEntity(this, "damage.fallsmall", 1.0f, 1.0f);
		attackEntityFrom(DamageSource::fall, static_cast<float>(i));
		int_t j = worldObj->getBlockId(
			MathHelper::floor_double(posX),
			MathHelper::floor_double(posY - 0.20000000298023224 - static_cast<double>(yOffset)),
			MathHelper::floor_double(posZ));
		if (j > 0)
		{
			StepSound *stepsound = Block::blocksList[j]->stepSound;
			// getFallSound: step sound for 1.5.2 blocks, SoundType fall event for 1.16.5 ones (LivingEntity.playBlockFallSound).
			worldObj->playSoundAtEntity(this, stepsound->getFallSound(), stepsound->getVolume() * 0.5f, stepsound->getPitch() * 0.75f);
		}
	}
}

void EntityLivingBase::moveEntityWithHeading(float f, float f1)
{
	if (isInWater() && (!isPlayer() || !static_cast<EntityPlayer *>(this)->capabilities.isFlying))
	{
		double d = posY;
		// Admin mode Water: swim twice as fast (the 0.04 that AI mobs already use).
		moveFlying(f, f1, (isAIEnabled() || AdminHooks::onFor(AdminHooks::Water, this)) ? 0.04f : 0.02f);
		moveEntity(motionX, motionY, motionZ);
		motionX *= 0.80000001192092896;
		motionY *= 0.80000001192092896;
		motionZ *= 0.80000001192092896;
		motionY -= 0.02;
		if (isCollidedHorizontally && isOffsetPositionInLiquid(motionX, ((motionY + 0.60000002384185791) - posY) + d, motionZ))
			motionY = 0.30000001192092896;
	}
	else if (handleLavaMovement() && (!isPlayer() || !static_cast<EntityPlayer *>(this)->capabilities.isFlying))
	{
		double d1 = posY;
		moveFlying(f, f1, 0.02f);
		moveEntity(motionX, motionY, motionZ);
		motionX *= 0.5;
		motionY *= 0.5;
		motionZ *= 0.5;
		motionY -= 0.02;
		if (isCollidedHorizontally && isOffsetPositionInLiquid(motionX, ((motionY + 0.60000002384185791) - posY) + d1, motionZ))
			motionY = 0.30000001192092896;
	}
	else
	{
		float f2 = 0.91f;
		if (onGround)
		{
			f2 = 546.0f * 0.1f * 0.1f * 0.1f;
			int_t i = worldObj->getBlockId(MathHelper::floor_double(posX), MathHelper::floor_double(boundingBox->minY) - 1, MathHelper::floor_double(posZ));
			if (i > 0)
				f2 = Block::blocksList[i]->slipperiness * 0.91f;
		}
		float f3 = 0.16277136f / (f2 * f2 * f2);
		float groundSpeed;
		if (isAIEnabled())
		{
			groundSpeed = aiMoveSpeed;
		}
		else if (isPlayer())
		{
			groundSpeed = landMovementFactor;
		}
		else
		{
			// Non-AI mobs (slime, spider, old AI): getSpeedModifier() is the movementSpeed attribute
			// ratio (Speed/Slowness) and EntityCreature doubles it while fleeing, as 1.5.2 did.
			groundSpeed = landMovementFactor * getSpeedModifier();
		}
		float movementFactor = onGround ? groundSpeed * f3 : jumpMovementFactor;
		moveFlying(f, f1, movementFactor);
		f2 = 0.91f;
		if (onGround)
		{
			f2 = 546.0f * 0.1f * 0.1f * 0.1f;
			int_t j = worldObj->getBlockId(MathHelper::floor_double(posX), MathHelper::floor_double(boundingBox->minY) - 1, MathHelper::floor_double(posZ));
			if (j > 0)
				f2 = Block::blocksList[j]->slipperiness * 0.91f;
		}
		if (isOnLadder())
		{
			float f4 = 0.15f;
			if (motionX < static_cast<double>(-f4)) motionX = -f4;
			if (motionX > static_cast<double>(f4)) motionX = f4;
			if (motionZ < static_cast<double>(-f4)) motionZ = -f4;
			if (motionZ > static_cast<double>(f4)) motionZ = f4;
			fallDistance = 0.0f;
			if (motionY < -0.14999999999999999)
				motionY = -0.14999999999999999;
			const bool sneakingPlayer = isSneaking() && isPlayer();
			if (sneakingPlayer && motionY < 0.0)
				motionY = 0.0;
		}
		moveEntity(motionX, motionY, motionZ);
		if ((isCollidedHorizontally || (isJumping && isOnNetherVine())) && isOnLadder())
			motionY = 0.2;
		motionY -= 0.08;
		motionY *= 0.98000001907348633;
		motionX *= f2;
		motionZ *= f2;
	}
	field_705_Q = field_704_R;
#if PLATFORM_FLOAT_ENTITY_AI_MATH
	const float d2 = static_cast<float>(posX - prevPosX);
	const float d3 = static_cast<float>(posZ - prevPosZ);
	float f5 = MathHelper::sqrt_float(d2 * d2 + d3 * d3) * 4.0f;
#else
	double d2 = posX - prevPosX;
	double d3 = posZ - prevPosZ;
	float f5 = MathHelper::sqrt_double(d2 * d2 + d3 * d3) * 4.0f;
#endif
	if (f5 > 1.0f) f5 = 1.0f;
	field_704_R += (f5 - field_704_R) * 0.4f;
	field_703_S += field_704_R;
}

bool EntityLivingBase::isOnNetherVine()
{
	// Mojang 1.16.5 LivingEntity: a climbable is climbed when pushing into a
	// wall OR holding jump. The 1.5.2 ladder only had the wall case, which a
	// vine hanging in the air never gives (user 07-12: could not climb them).
	// Kept to the Nether vines so the 1.5.2 ladder/vine behave as before.
	const int_t blockId = worldObj->getBlockId(MathHelper::floor_double(posX),
		MathHelper::floor_double(boundingBox->minY), MathHelper::floor_double(posZ));
	Block *const vines[] = { Block::weepingVines, Block::twistingVines,
	                         Block::weepingVinesPlant, Block::twistingVinesPlant };
	for (Block *block : vines)
	{
		if (block != nullptr && blockId == block->blockID)
			return true;
	}
	return false;
}

bool EntityLivingBase::isOnLadder()
{
	int_t i = MathHelper::floor_double(posX);
	int_t j = MathHelper::floor_double(boundingBox->minY);
	int_t k = MathHelper::floor_double(posZ);
	int_t blockId = worldObj->getBlockId(i, j, k);
	if (blockId == Block::ladder->blockID || (Block::vine != nullptr && blockId == Block::vine->blockID))
		return true;
	// Mojang 1.16.5 BlockTags.CLIMBABLE also has the Nether vines (user 07-12:
	// they could not be climbed). The blocks only exist with NewFeatures.
	Block *const climbable[] = { Block::weepingVines, Block::twistingVines,
	                             Block::weepingVinesPlant, Block::twistingVinesPlant };
	for (Block *block : climbable)
	{
		if (block != nullptr && blockId == block->blockID)
			return true;
	}
	return false;
}

void EntityLivingBase::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	// Java 1.6.4 EntityLivingBase.writeEntityToNBT:
	// write BOTH "HealF" (float) and legacy short "Health" = ceil(health) so 1.5.2 can
	// still open worlds saved by 1.6.4 (shared Title ID 0xFFFF4F43).
	const float hp = getHealth();
	nbttagcompound->setFloat("HealF", hp);
	nbttagcompound->setShort("Health", static_cast<short_t>(MathHelper::ceiling_float_int(hp)));
	nbttagcompound->setShort("HurtTime", JavaArithmetic::shortFromBits(static_cast<ushort_t>(hurtTime)));
	nbttagcompound->setShort("DeathTime", JavaArithmetic::shortFromBits(static_cast<ushort_t>(deathTime)));
	nbttagcompound->setShort("AttackTime", JavaArithmetic::shortFromBits(static_cast<ushort_t>(attackTime)));
	nbttagcompound->setFloat("AbsorptionAmount", getAbsorptionAmount());

	// Temporarily strip active equipment modifiers before serializing Attributes (Java 1.6.4:315-327)
	// so held weapon/armor modifiers are not baked permanently into saved NBT.
	BaseAttributeMap *map = getAttributeMap();
	for (int_t i = 0; i < 5; ++i)
	{
		if (previousEquipment[i] != nullptr)
			map->removeAttributeModifiers(previousEquipment[i]->getAttributeModifiers());
	}
	nbttagcompound->setTag("Attributes", SharedMonsterAttributes::writeBaseAttributeMapToNBT(map));
	for (int_t i = 0; i < 5; ++i)
	{
		if (previousEquipment[i] != nullptr)
			map->applyAttributeModifiers(previousEquipment[i]->getAttributeModifiers());
	}

	if (!activePotionsMap.empty())
	{
		NBTTagList *effects = new NBTTagList();
		const std::vector<int_t> potionIds = activePotionOrder.valuesInIterationOrder();
		for (int_t potionId : potionIds)
		{
			auto it = activePotionsMap.find(potionId);
			PotionEffect *effect = it != activePotionsMap.end() ? it->second : nullptr;
			if (effect == nullptr)
				continue;
			NBTTagCompound *tag = new NBTTagCompound();
			tag->setByte("Id", JavaArithmetic::byteFromBits(static_cast<ubyte_t>(effect->getPotionID())));
			tag->setByte("Amplifier", JavaArithmetic::byteFromBits(static_cast<ubyte_t>(effect->getAmplifier())));
			tag->setInteger("Duration", effect->getDuration());
			tag->setBoolean("Ambient", effect->getIsAmbient());
			effects->appendTag(tag);
		}
		nbttagcompound->setTag("ActiveEffects", effects);
	}
}

void EntityLivingBase::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	ensureAttributesInitialized();

	setAbsorptionAmount(nbttagcompound->getFloat("AbsorptionAmount"));
	const bool hadSavedAttributes = nbttagcompound->hasKey("Attributes");
	if (hadSavedAttributes && (worldObj == nullptr || !worldObj->multiplayerWorld))
	{
		SharedMonsterAttributes::readBaseAttributeMapFromNBT(getAttributeMap(), nbttagcompound->getTagList("Attributes"));
	}

	for (auto &entry : activePotionsMap)
		delete entry.second;
	activePotionsMap.clear();
	activePotionOrder.clear();
	if (nbttagcompound->hasKey("ActiveEffects"))
	{
		NBTTagList *effects = nbttagcompound->getTagList("ActiveEffects");
		if (effects != nullptr)
		{
			Potion::initPotions();
			for (int_t i = 0; i < effects->tagCount(); ++i)
			{
				NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(effects->tagAt(i));
				if (tag == nullptr)
					continue;
				int_t id = static_cast<int_t>(tag->getByte("Id"));
				int_t amplifier = static_cast<int_t>(tag->getByte("Amplifier"));
				int_t duration = tag->getInteger("Duration");
				PotionEffect *loaded = new PotionEffect(id, duration, amplifier, tag->getBoolean("Ambient"));
				auto existing = activePotionsMap.find(id);
				if (existing != activePotionsMap.end())
				{
					delete existing->second;
					existing->second = loaded;
				}
				else
				{
					activePotionsMap[id] = loaded;
					activePotionOrder.add(id);
				}
				// World loaded from 1.5.2 (no "Attributes" tag): re-apply potion attribute modifiers.
				if (!hadSavedAttributes)
				{
					if (Potion *p = Potion::getPotion(id))
						p->applyAttributesModifiersToEntity(this, getAttributeMap(), amplifier);
				}
			}
		}
	}

	// Java 1.6.4 EntityLivingBase.readEntityFromNBT: read HealF if present, else fall back to 1.5.2 short Health.
	// Unlike Java the value is stored unclamped and clamped on the first tick: subclasses raise
	// maxHealth later in their own readEntityFromNBT (tamed wolf 8 -> 20, chocobo colour), and a
	// 1.5.2 save has no "Attributes" to restore it first (Java 1.6.4 cut such wolves to 8 hearts).
	if (nbttagcompound->hasKey("HealF"))
	{
		setHealthFromNBT(nbttagcompound->getFloat("HealF"));
	}
	else
	{
		NBTBase *healthTag = nbttagcompound->getTag("Health");
		if (healthTag == nullptr)
		{
			setHealth(getMaxHealth());
		}
		else if (healthTag->getType() == 5)
		{
			setHealthFromNBT(static_cast<NBTTagFloat *>(healthTag)->floatValue);
		}
		else if (healthTag->getType() == 2)
		{
			setHealthFromNBT(static_cast<float>(static_cast<NBTTagShort *>(healthTag)->shortValue));
		}
		else
		{
			setHealthFromNBT(static_cast<float>(nbttagcompound->getShort("Health")));
		}
	}

	hurtTime = nbttagcompound->getShort("HurtTime");
	deathTime = nbttagcompound->getShort("DeathTime");
	attackTime = nbttagcompound->getShort("AttackTime");
	potionsNeedUpdate = true;
}

bool EntityLivingBase::isEntityAlive()
{
	return !isDead && getHealth() > 0.0f;
}

bool EntityLivingBase::canBreatheUnderwater()
{
	return false;
}

int_t EntityLivingBase::decreaseAirSupply(int_t airSupply)
{
	const int_t resp = EnchantmentHelper::getRespiration(this);
	return resp > 0 && rand.nextInt(resp + 1) > 0 ? airSupply : airSupply - 1;
}

void EntityLivingBase::onLivingUpdate()
{
	if (jumpTicks > 0)
		--jumpTicks;

	if (newPosRotationIncrements > 0)
	{
		double d = posX + (newPosX - posX) / static_cast<double>(newPosRotationIncrements);
		double d1 = posY + (newPosY - posY) / static_cast<double>(newPosRotationIncrements);
		double d2 = posZ + (newPosZ - posZ) / static_cast<double>(newPosRotationIncrements);
		double d3;
		for (d3 = newRotationYaw - static_cast<double>(rotationYaw); d3 < -180.0; d3 += 360.0) {}
		for (; d3 >= 180.0; d3 -= 360.0) {}
		rotationYaw += static_cast<float>(d3 / static_cast<double>(newPosRotationIncrements));
		rotationPitch += static_cast<float>((newRotationPitch - static_cast<double>(rotationPitch)) / static_cast<double>(newPosRotationIncrements));
		newPosRotationIncrements--;
		setPosition(d, d1, d2);
		setRotation(rotationYaw, rotationPitch);
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
		const bool ps2RemoteInterpolation = isRemoteMultiplayerLiving(this);
		const bool ps2ResolveInterpolationCollision = !ps2RemoteInterpolation ||
			isRemoteLivingPhysicsTick(this, ticksExisted) || newPosRotationIncrements == 0;
#ifdef PS2_OPTIMIZATION_VALIDATION
		if (ps2RemoteInterpolation)
			Ps2OptimizationValidation::remoteInterpolationQuery(ps2ResolveInterpolationCollision);
#endif
		if (ps2ResolveInterpolationCollision)
#endif
		{
			const std::vector<AxisAlignedBB *> &list1 = worldObj->getCollidingBoundingBoxes(this, boundingBox->contract(0.03125, 0.0, 0.03125));
			if (!list1.empty())
			{
				double d4 = 0.0;
				for (size_t j = 0; j < list1.size(); j++)
				{
					if (list1[j]->maxY > d4)
						d4 = list1[j]->maxY;
				}
				d1 += d4 - boundingBox->minY;
				setPosition(d, d1, d2);
			}
		}
	}
	if (isMovementBlocked())
	{
		isJumping = false;
		moveStrafing = 0.0f;
		moveForward = 0.0f;
		randomYawVelocity = 0.0f;
	}
	else if (isClientWorld())
	{
		if (isAIEnabled())
		{
			updateAITasks();
		}
		else
		{
			updatePlayerActionState();
			rotationYawHead = rotationYaw;
		}
	}
#if PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR > 1
	if (isRemoteMultiplayerLiving(this) && !isRemoteLivingPhysicsTick(this, ticksExisted))
	{
		moveStrafing *= 0.98f;
		moveForward *= 0.98f;
		randomYawVelocity *= 0.9f;
		if (!isJumping)
			jumpTicks = 0;
		return;
	}
#endif
	const bool inWater = isInWater();
	const bool inLava = handleLavaMovement();
	if (isJumping)
	{
		if (inWater || inLava)
		{
			motionY += 0.039999999105930328;
		}
		else if (onGround && jumpTicks == 0)
		{
			jump();
			jumpTicks = 10;
		}
	}
	else
	{
		jumpTicks = 0;
	}
	moveStrafing *= 0.98f;
	moveForward *= 0.98f;
	randomYawVelocity *= 0.9f;
	moveEntityWithHeading(moveStrafing, moveForward);
#if PLATFORM_LIMIT_ENTITY_PUSH_COLLISIONS
	if (!isEntityPushCollisionRelevant(this))
		return;
#endif
	const auto &list = worldObj->getEntitiesWithinAABBExcludingEntity(this, boundingBox->expand(0.20000000298023224, 0.0, 0.20000000298023224));
	for (size_t i = 0; i < list.size(); i++)
	{
		Entity *entity = list[i];
		if (entity->canBePushed())
			collideWithEntity(entity);
	}
}

void EntityLivingBase::collideWithEntity(Entity *entity)
{
	if (entity != nullptr)
		entity->applyEntityCollision(this);
}

void EntityLivingBase::updatePotionEffects()
{
	const std::vector<int_t> potionIds = activePotionOrder.valuesInIterationOrder();
	for (int_t potionId : potionIds)
	{
		auto it = activePotionsMap.find(potionId);
		if (it == activePotionsMap.end())
			continue;
		PotionEffect *effect = it->second;
		if (effect == nullptr || (!effect->onUpdate(this) && !worldObj->multiplayerWorld))
		{
			if (effect != nullptr)
				onFinishedPotionEffect(effect);
			delete effect;
			activePotionsMap.erase(it);
			activePotionOrder.remove(potionId);
		}
		else if (effect != nullptr && effect->getDuration() % 600 == 0)
		{
			onChangedPotionEffect(effect, false);
		}
	}

	if (potionsNeedUpdate)
	{
		if (!worldObj->multiplayerWorld)
		{
			int_t color = 0;
			bool ambient = false;
			bool invisible = false;
			Potion::initPotions();
			invisible = isPotionActive(Potion::invisibility);
			if (!activePotionsMap.empty())
			{
				float red = 0.0f;
				float green = 0.0f;
				float blue = 0.0f;
				float weight = 0.0f;
				const std::vector<int_t> colorPotionIds = activePotionOrder.valuesInIterationOrder();
				for (int_t potionId : colorPotionIds)
				{
					auto it = activePotionsMap.find(potionId);
					PotionEffect *effect = it != activePotionsMap.end() ? it->second : nullptr;
					Potion *potion = effect != nullptr ? Potion::getPotion(effect->getPotionID()) : nullptr;
					if (potion == nullptr)
						continue;
					ambient = ambient || effect->getIsAmbient();
					int_t liquid = potion->getLiquidColor();
					for (int_t i = 0; i <= effect->getAmplifier(); ++i)
					{
						red += static_cast<float>((liquid >> 16) & 255) / 255.0f;
						green += static_cast<float>((liquid >> 8) & 255) / 255.0f;
						blue += static_cast<float>(liquid & 255) / 255.0f;
						weight += 1.0f;
					}
				}
				if (weight > 0.0f)
				{
					int_t r = static_cast<int_t>(red / weight * 255.0f);
					int_t g = static_cast<int_t>(green / weight * 255.0f);
					int_t b = static_cast<int_t>(blue / weight * 255.0f);
					color = (r << 16) | (g << 8) | b;
				}
			}
			// Java 1.6.4 slots: 7 = potionColor (int), 8 = hideParticles/ambient (byte).
			dataWatcher->updateObject(7, color);
			dataWatcher->updateObject(8, static_cast<byte_t>(ambient ? 1 : 0));
			setInvisible(invisible);
		}
		potionsNeedUpdate = false;
	}

	const bool invisible = isInvisible();
	bool emitParticle = invisible ? rand.nextInt(15) == 0 : rand.nextBoolean();
	const bool ambient = dataWatcher->getWatchableObjectByte(8) > 0;
	if (ambient)
		emitParticle = emitParticle && rand.nextInt(5) == 0;
	if (emitParticle)
	{
		int_t color = dataWatcher->getWatchableObjectInt(7);
		if (color > 0)
		{
			double red = static_cast<double>((color >> 16) & 255) / 255.0;
			double green = static_cast<double>((color >> 8) & 255) / 255.0;
			double blue = static_cast<double>(color & 255) / 255.0;
			const double particleX = posX + (rand.nextDouble() - 0.5) * static_cast<double>(width);
			const double particleY = posY + rand.nextDouble() * static_cast<double>(height) - static_cast<double>(yOffset);
			const double particleZ = posZ + (rand.nextDouble() - 0.5) * static_cast<double>(width);
			worldObj->spawnParticle(ambient ? "mobSpellAmbient" : "mobSpell", particleX, particleY, particleZ, red, green, blue);
		}
	}
}

void EntityLivingBase::onNewPotionEffect(PotionEffect *effect)
{
	potionsNeedUpdate = true;
	if (effect == nullptr)
		return;
	// Apply potion attribute modifiers on SP and also on proto-61 multiplayer clients
	// (proto 61 has no Packet44UpdateAttributes yet; phase 9 switches MP to server-driven attributes).
	if (Potion *potion = Potion::getPotion(effect->getPotionID()))
		potion->applyAttributesModifiersToEntity(this, getAttributeMap(), effect->getAmplifier());
}

void EntityLivingBase::onChangedPotionEffect(PotionEffect *effect, bool reapplyAttributes)
{
	potionsNeedUpdate = true;
	if (effect == nullptr || !reapplyAttributes)
		return;
	if (Potion *potion = Potion::getPotion(effect->getPotionID()))
	{
		potion->removeAttributesModifiersFromEntity(this, getAttributeMap(), effect->getAmplifier());
		potion->applyAttributesModifiersToEntity(this, getAttributeMap(), effect->getAmplifier());
	}
}

void EntityLivingBase::onFinishedPotionEffect(PotionEffect *effect)
{
	potionsNeedUpdate = true;
	if (effect == nullptr)
		return;
	if (Potion *potion = Potion::getPotion(effect->getPotionID()))
		potion->removeAttributesModifiersFromEntity(this, getAttributeMap(), effect->getAmplifier());
}

float EntityLivingBase::getSpeedModifier()
{
	// Reflect active movementSpeed attribute modifiers (Speed/Slowness/etc.) for legacy callers.
	if (AttributeInstance *speedAttr = getEntityAttribute(SharedMonsterAttributes::movementSpeed))
	{
		const double baseVal = speedAttr->getBaseValue();
		if (baseVal > 0.0)
			return static_cast<float>(speedAttr->getAttributeValue() / baseVal);
	}
	return 1.0f;
}

bool EntityLivingBase::isMovementBlocked()
{
	return getHealth() <= 0.0f;
}

bool EntityLivingBase::isClientWorld() const
{
	return worldObj != nullptr && !worldObj->multiplayerWorld;
}

void EntityLivingBase::jump()
{
	motionY = 0.41999998688697815;
	if (AdminHooks::onFor(AdminHooks::HighJump, this))
		motionY *= static_cast<double>(AdminHooks::highJumpFactor());
	Potion::initPotions();
	PotionEffect *jumpEffect = getActivePotionEffect(Potion::jump);
	if (jumpEffect != nullptr)
		motionY += static_cast<double>(static_cast<float>(jumpEffect->getAmplifier() + 1) * 0.1f);

	if (isSprinting())
	{
		float yawRadians = rotationYaw * (3.1415927410125732f / 180.0f);
		motionX -= static_cast<double>(MathHelper::sin(yawRadians) * 0.2f);
		motionZ += static_cast<double>(MathHelper::cos(yawRadians) * 0.2f);
	}

	isAirBorne = true;
}

void EntityLivingBase::updateAITasks()
{
}

void EntityLivingBase::updateAITick()
{
}

void EntityLivingBase::updatePlayerActionState()
{
	++entityAge;
}

void EntityLivingBase::updateEntityActionState()
{
	updatePlayerActionState();
}

void EntityLivingBase::onEntityDeath()
{
}

void EntityLivingBase::kill()
{
	attackEntityFrom(DamageSource::outOfWorld, 4.0f);
}

float EntityLivingBase::getSwingProgress(float f)
{
	float f1 = swingProgress - prevSwingProgress;
	if (f1 < 0.0f)
		f1++;
	return prevSwingProgress + f1 * f;
}

Vec3D *EntityLivingBase::getPosition(float f)
{
	if (f == 1.0f)
		return Vec3D::createVector(posX, posY, posZ);
	double d = prevPosX + (posX - prevPosX) * static_cast<double>(f);
	double d1 = prevPosY + (posY - prevPosY) * static_cast<double>(f);
	double d2 = prevPosZ + (posZ - prevPosZ) * static_cast<double>(f);
	return Vec3D::createVector(d, d1, d2);
}

Vec3D *EntityLivingBase::getLookVec()
{
	return getLook(1.0f);
}

Vec3D *EntityLivingBase::getLook(float f)
{
#if PLATFORM_PS2
	// From erluza 1237fddf: this vector drives the crosshair ray, block
	// selection and arrows. PS2's MathHelper sine table has 64 entries
	// (5.625-degree steps), so use real trigonometry there.
	{
		float pitch = rotationPitch;
		float yaw = rotationYaw;
		if (f != 1.0f)
		{
			pitch = prevRotationPitch + (rotationPitch - prevRotationPitch) * f;
			yaw = prevRotationYaw + (rotationYaw - prevRotationYaw) * f;
		}
		const float yawRad = yaw * 0.017453292f;
		const float pitchRad = pitch * 0.017453292f;
		const float cosPitch = std::cos(pitchRad);
		return Vec3D::createVector(-std::sin(yawRad) * cosPitch, -std::sin(pitchRad), std::cos(yawRad) * cosPitch);
	}
#endif
	if (f == 1.0f)
	{
		float f1 = MathHelper::cos(-rotationYaw * 0.017453292f - 3.1415927f);
		float f3 = MathHelper::sin(-rotationYaw * 0.017453292f - 3.1415927f);
		float f5 = -MathHelper::cos(-rotationPitch * 0.017453292f);
		float f7 = MathHelper::sin(-rotationPitch * 0.017453292f);
		return Vec3D::createVector(f3 * f5, f7, f1 * f5);
	}
	float f2 = prevRotationPitch + (rotationPitch - prevRotationPitch) * f;
	float f4 = prevRotationYaw + (rotationYaw - prevRotationYaw) * f;
	float f6 = MathHelper::cos(-f4 * 0.017453292f - 3.1415927f);
	float f8 = MathHelper::sin(-f4 * 0.017453292f - 3.1415927f);
	float f9 = -MathHelper::cos(-f2 * 0.017453292f);
	float f10 = MathHelper::sin(-f2 * 0.017453292f);
	return Vec3D::createVector(f8 * f9, f10, f6 * f9);
}

MovingObjectPosition *EntityLivingBase::rayTrace(double d, float f)
{
	Vec3D *vec3d = getPosition(f);
	Vec3D *vec3d1 = getLook(f);
	Vec3D *vec3d2 = vec3d->addVector(vec3d1->xCoord * d, vec3d1->yCoord * d, vec3d1->zCoord * d);
	return worldObj->rayTraceBlocks(vec3d, vec3d2);
}

ItemStack *EntityLivingBase::getHeldItem()
{
	return nullptr;
}

ItemStack *EntityLivingBase::getCurrentItemOrArmor(int_t) const
{
	return nullptr;
}

ItemStack *EntityLivingBase::getCurrentArmor(int_t) const
{
	return nullptr;
}

void EntityLivingBase::setCurrentItemOrArmor(int_t, ItemStack *stack)
{
	delete stack;
}

bool EntityLivingBase::hasAnyArmor() const
{
	return getCurrentItemOrArmor(1) != nullptr || getCurrentItemOrArmor(2) != nullptr ||
		getCurrentItemOrArmor(3) != nullptr || getCurrentItemOrArmor(4) != nullptr;
}

void EntityLivingBase::handleHealthUpdate(byte_t byte0)
{
	if (byte0 == 2)
	{
		field_704_R = 1.5f;
		heartsLife = heartsHalvesLife;
		hurtTime = maxHurtTime = 10;
		attackedAtYaw = 0.0f;
		worldObj->playSoundAtEntity(this, getHurtSound(), getSoundVolume(), rand.nextFloatDifference() * 0.2f + 1.0f);
		attackEntityFrom(DamageSource::generic, 0.0f);
	}
	else if (byte0 == 3)
	{
		worldObj->playSoundAtEntity(this, getDeathSound(), getSoundVolume(), rand.nextFloatDifference() * 0.2f + 1.0f);
		setHealth(0.0f);
		onDeath(DamageSource::generic);
	}
	else
	{
		Entity::handleHealthUpdate(byte0);
	}
}

bool EntityLivingBase::isPlayerSleeping()
{
	return false;
}

int_t EntityLivingBase::getItemIcon(ItemStack *itemstack)
{
	return getItemIcon(itemstack, 0);
}

int_t EntityLivingBase::getItemIcon(ItemStack *itemstack, int_t renderPass)
{
	(void)renderPass;
	return itemstack->getIconIndex();
}

void EntityLivingBase::func_48079_f(float yaw)
{
	rotationYawHead = yaw;
}

void EntityLivingBase::setPositionAndUpdate(double x, double y, double z)
{
	setLocationAndAngles(x, y, z, rotationYaw, rotationPitch);
}

void EntityLivingBase::farSkippedTick()
{
	++entityAge;
	// Monsters in light age three times faster, as EntityMob.onLivingUpdate does.
	if (dynamic_cast<EntityMob *>(this) != nullptr && getBrightness(1.0f) > 0.5f)
		entityAge += 2;
}
