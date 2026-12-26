#include "EntityHorse.h"
#include "EntityPlayerSP.h"
#include "Packet.h"

#include <algorithm>
#include <limits>

#include "AnimalChest.h"
#include "AttributeInstance.h"
#include "AxisAlignedBB.h"
#include "BaseAttributeMap.h"
#include "Block.h"
#include "BlockGrass.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EntityAIFollowParent.h"
#include "EntityAILookIdle.h"
#include "EntityAIMate.h"
#include "EntityAIPanic.h"
#include "EntityAIRunAroundLikeCrazy.h"
#include "EntityAISwimming.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "PathEntity.h"
#include "PathNavigate.h"
#include "PlayerCapabilities.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "RangedAttribute.h"
#include "SharedMonsterAttributes.h"
#include "SpawnerAnimals.h"
#include "StatCollector.h"
#include "StepSound.h"
#include "World.h"

namespace
{
// Java 1.6.4 EntityHorse data watcher 16 bits (getHorseWatchableBoolean).
constexpr int kTameBit = 2;
constexpr int kSaddleBit = 4;
constexpr int kChestBit = 8;
constexpr int kBredBit = 16;
constexpr int kEatingBit = 32;
constexpr int kRearingBit = 64;
constexpr int kMouthBit = 128;

// Java 1.6.4 EntityHorseGroupData: a natural spawn pack shares type and coat
// (each member still rolls its own markings). Java threads it through
// onSpawnWithEgg's return value; here SpawnerAnimals numbers the packs
// (currentPack) and the last horse of the pack leaves its data behind.
struct HorsePackData
{
	int_t pack = 0;
	int type = 0;
	int variant = 0;
};
HorsePackData s_lastHorsePack;
}

const Attribute *EntityHorse::horseJumpStrength()
{
	// Java: new RangedAttribute("horse.jumpStrength", 0.7, 0.0, 2.0)
	//         .func_111117_a("Jump Strength").setShouldWatch(true)
	// A function-local static: built on first use, after the attribute
	// statics it does not depend on, and shared by every horse.
	static RangedAttribute *attribute = []()
	{
		RangedAttribute *a = new RangedAttribute("horse.jumpStrength", 0.7, 0.0, 2.0);
		a->setDescription("Jump Strength");
		a->setShouldWatch(true);
		return a;
	}();
	return attribute;
}

EntityHorse::EntityHorse(World *world)
	: EntityAnimal(world),
	  field_110278_bp(0), field_110279_bq(0), horseJumping(false), temper(0), jumpPower(0.0f),
	  eatingHaystackCounter(0), openMouthCounter(0), jumpRearingCounter(0), horseChest(nullptr),
	  hasReproduced(false), field_110294_bI(false), headLean(0.0f), prevHeadLean(0.0f),
	  rearingAmount(0.0f), prevRearingAmount(0.0f), mouthOpenness(0.0f), prevMouthOpenness(0.0f),
	  field_110285_bP(0)
{
	ensureEntityInit();
	setSize(1.4f, 1.6f);
	immuneToFire = false;
	setChested(false);
	if (getNavigator() != nullptr)
		getNavigator()->setAvoidsWater(true);
	// Java 1.6.4 passes speed multipliers of the movementSpeed attribute
	// (1.2 panic, 1.0 mate/follow, 0.7 wander); setAIMoveSpeed below turns
	// them into real speeds, because every horse has its own inherited speed.
	tasks.addTask(0, new EntityAISwimming(this));
	tasks.addTask(1, new EntityAIPanic(this, 1.2f));
	tasks.addTask(1, new EntityAIRunAroundLikeCrazy(this, 1.2f));
	tasks.addTask(2, new EntityAIMate(this, 1.0f));
	tasks.addTask(4, new EntityAIFollowParent(this, 1.0f));
	tasks.addTask(6, new EntityAIWander(this, 0.7f));
	tasks.addTask(7, new EntityAIWatchClosest(this, typeid(EntityPlayer), 6.0f));
	tasks.addTask(8, new EntityAILookIdle(this));
	func_110226_cD();
}

EntityHorse::~EntityHorse()
{
	delete horseChest;
	horseChest = nullptr;
}

void EntityHorse::entityInit()
{
	EntityAnimal::entityInit();
	dataWatcher->addObject(16, static_cast<int_t>(0));
	dataWatcher->addObject(19, static_cast<byte_t>(0));
	dataWatcher->addObject(20, static_cast<int_t>(0));
	dataWatcher->addObject(21, std::string());
	dataWatcher->addObject(22, static_cast<int_t>(0));
}

void EntityHorse::applyEntityAttributes()
{
	EntityAnimal::applyEntityAttributes();
	getAttributeMap()->registerAttribute(horseJumpStrength());
	getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(53.0);
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.22499999403953552);
}

// ---------------------------------------------------------------------------
// Data watcher state
// ---------------------------------------------------------------------------

int EntityHorse::getHorseType()
{
	return dataWatcher->getWatchableObjectByte(19);
}

void EntityHorse::setHorseType(int type)
{
	dataWatcher->updateObject(19, static_cast<byte_t>(type));
	// Java func_110230_cF drops the cached texture key here; RenderHorse
	// builds the key from these values every frame, so there is nothing to drop.
}

int EntityHorse::getHorseVariant()
{
	return dataWatcher->getWatchableObjectInt(20);
}

void EntityHorse::setHorseVariant(int variant)
{
	dataWatcher->updateObject(20, static_cast<int_t>(variant));
}

bool EntityHorse::getHorseWatchableBoolean(int mask)
{
	return (dataWatcher->getWatchableObjectInt(16) & mask) != 0;
}

bool EntityHorse::getHorseWatchableBooleanConst(int mask) const
{
	return (dataWatcher->getWatchableObjectInt(16) & mask) != 0;
}

void EntityHorse::setHorseWatchableBoolean(int mask, bool value)
{
	const int_t flags = dataWatcher->getWatchableObjectInt(16);
	dataWatcher->updateObject(16, static_cast<int_t>(value ? (flags | mask) : (flags & ~mask)));
}

bool EntityHorse::isAdultHorse() { return !isChild(); }
bool EntityHorse::isTame() { return getHorseWatchableBoolean(kTameBit); }
void EntityHorse::setHorseTamed(bool tamed) { setHorseWatchableBoolean(kTameBit, tamed); }
bool EntityHorse::isHorseSaddled() { return getHorseWatchableBoolean(kSaddleBit); }
void EntityHorse::setHorseSaddled(bool saddled) { setHorseWatchableBoolean(kSaddleBit, saddled); }
bool EntityHorse::isChested() { return getHorseWatchableBoolean(kChestBit); }
void EntityHorse::setChested(bool chested) { setHorseWatchableBoolean(kChestBit, chested); }
bool EntityHorse::func_110205_ce() { return getHorseWatchableBoolean(kBredBit); }
void EntityHorse::func_110242_l(bool bred) { setHorseWatchableBoolean(kBredBit, bred); }
bool EntityHorse::isEatingHaystack() { return getHorseWatchableBoolean(kEatingBit); }
bool EntityHorse::isRearing() { return getHorseWatchableBoolean(kRearingBit); }

void EntityHorse::setEatingHaystack(bool eating)
{
	// Java setEatingHaystack -> setEating (overridden to this bit).
	setHorseWatchableBoolean(kEatingBit, eating);
}

void EntityHorse::setRearing(bool rearing)
{
	if (rearing)
		setEatingHaystack(false);
	setHorseWatchableBoolean(kRearingBit, rearing);
}

int EntityHorse::func_110241_cb()
{
	return dataWatcher->getWatchableObjectInt(22);
}

int EntityHorse::armorIndexConst() const
{
	return dataWatcher->getWatchableObjectInt(22);
}

void EntityHorse::func_110236_r(int armorIndex)
{
	dataWatcher->updateObject(22, static_cast<int_t>(armorIndex));
}

std::string EntityHorse::getOwnerName()
{
	return dataWatcher->getWatchableObjectString(21);
}

void EntityHorse::setOwnerName(const std::string &name)
{
	dataWatcher->updateObject(21, name);
}

float EntityHorse::getHorseSize()
{
	const int_t age = getGrowingAge();
	return age >= 0 ? 1.0f : 0.5f + static_cast<float>(-24000 - age) / -24000.0f * 0.5f;
}

void EntityHorse::setScaleForAge(bool child)
{
	// Java 1.6.4: a foal grows smoothly (0.5 -> 1) instead of the 0.5/1 jump.
	if (child)
		setScale(getHorseSize());
	else
		setScale(1.0f);
}

int EntityHorse::increaseTemper(int amount)
{
	const int value = MathHelper::clamp_int(getTemper() + amount, 0, getMaxTemper());
	setTemper(value);
	return value;
}

double EntityHorse::getHorseJumpStrength()
{
	return getEntityAttribute(horseJumpStrength())->getAttributeValue();
}

bool EntityHorse::func_110256_cu()
{
	const int type = getHorseType();
	return type == 3 || type == 4;
}

bool EntityHorse::func_110222_cv()
{
	return func_110256_cu() || getHorseType() == 2;
}

int EntityHorse::getHorseArmorIndex(ItemStack *stack)
{
	return stack == nullptr ? 0 : IHorse::getHorseArmorIndex(stack->itemID);
}

std::string EntityHorse::getEntityName()
{
	if (hasCustomNameTag())
		return getCustomNameTag();
	switch (getHorseType())
	{
	case 1: return StatCollector::translateToLocal("entity.donkey.name");
	case 2: return StatCollector::translateToLocal("entity.mule.name");
	case 3: return StatCollector::translateToLocal("entity.zombiehorse.name");
	case 4: return StatCollector::translateToLocal("entity.skeletonhorse.name");
	default: return StatCollector::translateToLocal("entity.horse.name");
	}
}

float EntityHorse::getGrassEatingAmount(float f)
{
	return prevHeadLean + (headLean - prevHeadLean) * f;
}

float EntityHorse::getRearingAmount(float f)
{
	return prevRearingAmount + (rearingAmount - prevRearingAmount) * f;
}

float EntityHorse::func_110201_q(float f)
{
	return prevMouthOpenness + (mouthOpenness - prevMouthOpenness) * f;
}

// ---------------------------------------------------------------------------
// Inventory (saddle, armour, donkey/mule chest)
// ---------------------------------------------------------------------------

int EntityHorse::func_110225_cC()
{
	const int type = getHorseType();
	return isChested() && (type == 1 || type == 2) ? 17 : 2;
}

void EntityHorse::func_110226_cD()
{
	// Java rebuilds the AnimalChest (2 slots, or 17 with a chest) and copies
	// what fits. Java lets the old one be collected; here it is deleted. It is
	// only rebuilt from the constructor, on putting a chest on and on loading,
	// never with the horse screen open.
	AnimalChest *old = horseChest;
	horseChest = new AnimalChest("HorseChest", func_110225_cC());
	horseChest->func_110133_a(getEntityName());
	if (old != nullptr)
	{
		old->removeInventoryChangeCallback(this);
		const int_t count = std::min(old->getSizeInventory(), horseChest->getSizeInventory());
		for (int_t i = 0; i < count; ++i)
		{
			ItemStack *stack = old->getStackInSlot(i);
			if (stack != nullptr)
				horseChest->setInventorySlotContents(i, stack->copy());
		}
		delete old;
	}
	horseChest->addInventoryChangeCallback(this);
	func_110232_cE();
}

void EntityHorse::func_110232_cE()
{
	if (worldObj->multiplayerWorld || horseChest == nullptr)
		return;
	setHorseSaddled(horseChest->getStackInSlot(0) != nullptr);
	if (func_110259_cr())
		func_110236_r(getHorseArmorIndex(horseChest->getStackInSlot(1)));
}

void EntityHorse::onInventoryChanged(IInventory *inventory)
{
	(void)inventory;
	const int oldArmor = func_110241_cb();
	const bool wasSaddled = isHorseSaddled();
	func_110232_cE();
	if (ticksExisted > 20)
	{
		// Java 1.7.10 EntityHorse.java:403-408: the clank plays on any armour change (1.6.4 only
		// when armour went on a bare horse).
		if (oldArmor != func_110241_cb())
			worldObj->playSoundAtEntity(this, "mob.horse.armor", 0.5f, 1.0f);
		if (!wasSaddled && isHorseSaddled())
			worldObj->playSoundAtEntity(this, "mob.horse.leather", 0.5f, 1.0f);
	}
}

void EntityHorse::openGUI(EntityPlayer *player)
{
	if (player == nullptr || worldObj->multiplayerWorld || horseChest == nullptr)
		return;
	if ((riddenByEntity == nullptr || riddenByEntity == player) && isTame())
	{
		horseChest->func_110133_a(getEntityName());
		player->displayGUIHorse(this, horseChest);
	}
}

bool EntityHorse::handleInventoryKeyWhileRiding(EntityPlayer *player)
{
	if (player == nullptr || player->worldObj == nullptr)
		return false;
	EntityHorse *horse = dynamic_cast<EntityHorse *>(player->ridingEntity);
	if (horse == nullptr)
		return false;
	if (player->worldObj->multiplayerWorld)
	{
		// Java 1.6.4 Minecraft.runTick: on a horse the key always goes to func_110322_i
		// (Packet19 action 7 on protocol 78). A 1.5.2-dialect server knows no horse
		// inventory, so there the normal inventory opens as before. Translators that
		// deliver horses (1.8+ servers) answer Packet19 action 7 like a 1.6.4 server.
		if (!Packet::hasHorseWire())
			return false;
		if (EntityPlayerSP *sp = dynamic_cast<EntityPlayerSP *>(player))
			sp->func_110322_i();
		return true;
	}
	horse->openGUI(player);
	return true;
}

void EntityHorse::dropChests()
{
	if (!worldObj->multiplayerWorld && isChested())
	{
		dropItem(Block::chest->blockID, 1);
		setChested(false);
	}
}

void EntityHorse::dropItemsInChest(AnimalChest *chest)
{
	if (chest == nullptr || worldObj->multiplayerWorld)
		return;
	for (int_t i = 0; i < chest->getSizeInventory(); ++i)
	{
		// Java drops the very stack and leaves it in the chest of a dead horse;
		// the dropped EntityItem owns its stack here, so it is taken out first.
		ItemStack *stack = chest->getStackInSlotOnClosing(i);
		if (stack != nullptr)
			entityDropItem(stack, 0.0f);
	}
}

void EntityHorse::dropChestItems()
{
	dropItemsInChest(horseChest);
	dropChests();
}

// ---------------------------------------------------------------------------
// Damage, sounds, drops
// ---------------------------------------------------------------------------

bool EntityHorse::attackEntityFrom(const DamageSource &source, float damage)
{
	// Java: the rider cannot hurt its own horse.
	Entity *attacker = source.getEntity();
	if (riddenByEntity != nullptr && attacker == riddenByEntity)
		return false;
	return EntityAnimal::attackEntityFrom(source, damage);
}

bool EntityHorse::attackEntityFrom(Entity *entity, float damage)
{
	if (riddenByEntity != nullptr && entity == riddenByEntity)
		return false;
	return EntityAnimal::attackEntityFrom(entity, damage);
}

int_t EntityHorse::getTotalArmorValue() const
{
	return IHorse::armorValue(armorIndexConst());
}

bool EntityHorse::canBePushed()
{
	return riddenByEntity == nullptr;
}

bool EntityHorse::getCanSpawnHere()
{
	// Java prepareChunkForSpawn only asks for the biome (loads it); the answer
	// is EntityAnimal's grass + light rule.
	worldObj->getBiomeGenForCoords(MathHelper::floor_double(posX), MathHelper::floor_double(posZ));
	return EntityAnimal::getCanSpawnHere();
}

void EntityHorse::func_110266_cB()
{
	openHorseMouth();
	// Java plays "eating", a name 1.6.4 has no sound for, so it is silent there
	// too; kept literally.
	worldObj->playSoundAtEntity(this, "eating", 1.0f, 1.0f + (rand.nextFloat() - rand.nextFloat()) * 0.2f);
}

void EntityHorse::fall(float distance)
{
	if (distance > 1.0f)
		worldObj->playSoundAtEntity(this, "mob.horse.land", 0.4f, 1.0f);

	// Java 1.6.4: half the fall damage of other mobs (and the rider gets the
	// same). Does not call EntityLivingBase.fall.
	const int_t damage = MathHelper::ceiling_float_int(distance * 0.5f - 3.0f);
	if (damage > 0)
	{
		attackEntityFrom(DamageSource::fall, static_cast<float>(damage));
		if (riddenByEntity != nullptr)
			riddenByEntity->attackEntityFrom(DamageSource::fall, static_cast<float>(damage));
		// Java reads the block at posY - 0.2 - prevRotationYaw (a 1.6.4 slip for
		// yOffset); kept as it is, it only picks which landing sound plays.
		const int_t blockId = worldObj->getBlockId(MathHelper::floor_double(posX),
			MathHelper::floor_double(posY - 0.2 - static_cast<double>(prevRotationYaw)),
			MathHelper::floor_double(posZ));
		if (blockId > 0 && Block::blocksList[blockId] != nullptr)
		{
			StepSound *sound = Block::blocksList[blockId]->stepSound;
			worldObj->playSoundAtEntity(this, sound->getStepSound(), sound->getVolume() * 0.5f, sound->getPitch() * 0.75f);
		}
	}
}

jstring EntityHorse::getDeathSound()
{
	openHorseMouth();
	const int type = getHorseType();
	if (type == 3) return "mob.horse.zombie.death";
	if (type == 4) return "mob.horse.skeleton.death";
	return type == 1 || type == 2 ? "mob.horse.donkey.death" : "mob.horse.death";
}

jstring EntityHorse::getHurtSound()
{
	openHorseMouth();
	if (rand.nextInt(3) == 0)
		makeHorseRear();
	const int type = getHorseType();
	if (type == 3) return "mob.horse.zombie.hit";
	if (type == 4) return "mob.horse.skeleton.hit";
	return type == 1 || type == 2 ? "mob.horse.donkey.hit" : "mob.horse.hit";
}

jstring EntityHorse::getLivingSound()
{
	openHorseMouth();
	if (rand.nextInt(10) == 0 && !isMovementBlocked())
		makeHorseRear();
	const int type = getHorseType();
	if (type == 3) return "mob.horse.zombie.idle";
	if (type == 4) return "mob.horse.skeleton.idle";
	return type == 1 || type == 2 ? "mob.horse.donkey.idle" : "mob.horse.idle";
}

jstring EntityHorse::getAngrySoundName()
{
	openHorseMouth();
	makeHorseRear();
	const int type = getHorseType();
	if (type == 3 || type == 4)
		return nullptr;
	return type == 1 || type == 2 ? "mob.horse.donkey.angry" : "mob.horse.angry";
}

void EntityHorse::makeHorseRearWithSound()
{
	makeHorseRear();
	jstring sound = getAngrySoundName();
	if (!sound.empty())
		worldObj->playSoundAtEntity(this, sound, getSoundVolume(), getSoundPitch());
}

void EntityHorse::playStepSound(int_t x, int_t y, int_t z, int_t blockId)
{
	Block *block = blockId > 0 ? Block::blocksList[blockId] : nullptr;
	if (block == nullptr)
		return;
	StepSound *sound = block->stepSound;
	if (Block::snow != nullptr && worldObj->getBlockId(x, y + 1, z) == Block::snow->blockID)
		sound = Block::snow->stepSound;
	if (block->blockMaterial->isLiquid())
		return;

	const int type = getHorseType();
	if (riddenByEntity != nullptr && type != 1 && type != 2)
	{
		// Ridden horses walk a few steps, then gallop (and breathe now and then).
		++field_110285_bP;
		if (field_110285_bP > 5 && field_110285_bP % 3 == 0)
		{
			worldObj->playSoundAtEntity(this, "mob.horse.gallop", sound->getVolume() * 0.15f, sound->getPitch());
			if (type == 0 && rand.nextInt(10) == 0)
				worldObj->playSoundAtEntity(this, "mob.horse.breathe", sound->getVolume() * 0.6f, sound->getPitch());
		}
		else if (field_110285_bP <= 5)
		{
			worldObj->playSoundAtEntity(this, "mob.horse.wood", sound->getVolume() * 0.15f, sound->getPitch());
		}
	}
	// Java 1.7.10 EntityHorse.java:536-541 swaps the 1.6.4 mix-up: wood sounds on wood, soft
	// steps everywhere else.
	else if (sound == Block::soundWoodFootstep)
	{
		worldObj->playSoundAtEntity(this, "mob.horse.wood", sound->getVolume() * 0.15f, sound->getPitch());
	}
	else
	{
		worldObj->playSoundAtEntity(this, "mob.horse.soft", sound->getVolume() * 0.15f, sound->getPitch());
	}
}

int_t EntityHorse::getDropItemId()
{
	const bool nothing = rand.nextInt(4) == 0;
	const int type = getHorseType();
	if (type == 4)
		return Item::bone->shiftedIndex;
	if (type == 3)
		return nothing ? 0 : Item::rottenFlesh->shiftedIndex;
	return Item::leather->shiftedIndex;
}

void EntityHorse::onDeath(const DamageSource &source)
{
	EntityAnimal::onDeath(source);
	if (!worldObj->multiplayerWorld)
		dropChestItems();
}

// ---------------------------------------------------------------------------
// Interaction: feeding, taming, saddling, chests, mounting
// ---------------------------------------------------------------------------

void EntityHorse::spawnLoveHearts()
{
	// Java func_110196_bT sends entity state 18 (love hearts on the client);
	// single player draws them here, as EntityAnimal::interact does for wheat.
	for (int_t i = 0; i < 7; ++i)
	{
		const double mx = rand.nextGaussian() * 0.02;
		const double my = rand.nextGaussian() * 0.02;
		const double mz = rand.nextGaussian() * 0.02;
		worldObj->spawnParticle("heart",
			posX + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			posY + 0.5 + static_cast<double>(rand.nextFloat() * height),
			posZ + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			mx, my, mz);
	}
}

bool EntityHorse::interact(EntityPlayer *player)
{
	if (player == nullptr || player->inventory == nullptr)
		return false;
	ItemStack *held = player->inventory->getCurrentItem();
	if (held != nullptr && Item::monsterPlacer != nullptr && held->itemID == Item::monsterPlacer->shiftedIndex)
		return EntityAnimal::interact(player);
	if (!isTame() && func_110256_cu())
		return false;
	if (isTame() && isAdultHorse() && player->isSneaking())
	{
		openGUI(player);
		return true;
	}
	if (func_110253_bW() && riddenByEntity != nullptr)
		return EntityAnimal::interact(player);

	if (held != nullptr)
	{
		bool used = false;
		if (func_110259_cr())
		{
			int armor = -1;
			if (held->itemID == Item::horseArmorIron->shiftedIndex)
				armor = 1;
			else if (held->itemID == Item::horseArmorGold->shiftedIndex)
				armor = 2;
			else if (held->itemID == Item::horseArmorDiamond->shiftedIndex)
				armor = 3;
			if (armor >= 0)
			{
				if (!isTame())
				{
					makeHorseRearWithSound();
					return true;
				}
				openGUI(player);
				return true;
			}
		}

		if (!used && !func_110256_cu())
		{
			// Java 1.6.4 food table: health, growth (seconds), temper.
			float healAmount = 0.0f;
			int growth = 0;
			int temperGain = 0;
			const int_t id = held->itemID;
			if (id == Item::wheat->shiftedIndex)
			{
				healAmount = 2.0f; growth = 60; temperGain = 3;
			}
			else if (id == Item::sugar->shiftedIndex)
			{
				healAmount = 1.0f; growth = 30; temperGain = 3;
			}
			else if (id == Item::bread->shiftedIndex)
			{
				healAmount = 7.0f; growth = 180; temperGain = 3;
			}
			else if (Block::hay != nullptr && id == Block::hay->blockID)
			{
				healAmount = 20.0f; growth = 180;
			}
			else if (id == Item::appleRed->shiftedIndex)
			{
				healAmount = 3.0f; growth = 60; temperGain = 3;
			}
			else if (Item::goldenCarrot != nullptr && id == Item::goldenCarrot->shiftedIndex)
			{
				healAmount = 4.0f; growth = 60; temperGain = 5;
				if (isTame() && getGrowingAge() == 0)
				{
					used = true;
					setInLove(600);
					playerToAttack = nullptr;
					spawnLoveHearts();
				}
			}
			else if (id == Item::appleGold->shiftedIndex)
			{
				healAmount = 10.0f; growth = 240; temperGain = 10;
				if (isTame() && getGrowingAge() == 0)
				{
					used = true;
					setInLove(600);
					playerToAttack = nullptr;
					spawnLoveHearts();
				}
			}

			if (getHealth() < getMaxHealth() && healAmount > 0.0f)
			{
				heal(healAmount);
				used = true;
			}
			if (!isAdultHorse() && growth > 0)
			{
				addGrowth(growth);
				used = true;
			}
			if (temperGain > 0 && (used || !isTame()) && temperGain < getMaxTemper())
			{
				used = true;
				increaseTemper(temperGain);
			}
			if (used)
				func_110266_cB();
		}

		if (!isTame() && !used)
		{
			// Java 1.6.4: the item acts on the horse first (ItemStack.func_111282_a),
			// so a named tag names a wild horse instead of making it rear.
			if (tryNameTag(held))
				return true;
			makeHorseRearWithSound();
			return true;
		}

		if (!used && func_110229_cs() && !isChested() && held->itemID == Block::chest->blockID)
		{
			setChested(true);
			worldObj->playSoundAtEntity(this, "mob.chickenplop", 1.0f, (rand.nextFloat() - rand.nextFloat()) * 0.2f + 1.0f);
			used = true;
			func_110226_cD();
		}

		if (!used && func_110253_bW() && !isHorseSaddled() && held->itemID == Item::saddle->shiftedIndex)
		{
			openGUI(player);
			return true;
		}

		if (used)
		{
			if (!player->capabilities.isCreativeMode && --held->stackSize == 0)
				player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
			return true;
		}
	}

	if (!func_110253_bW() || riddenByEntity != nullptr)
		return EntityAnimal::interact(player);
	// Java 1.6.4: a named tag names the tame horse instead of mounting it.
	if (tryNameTag(player->inventory->getCurrentItem()))
		return true;
	func_110237_h(player);
	return true;
}

bool EntityHorse::tryNameTag(ItemStack *held)
{
	// Java ItemNameTag.itemInteractionForEntity returns false for an unnamed
	// tag, and the horse then carries on (rears or gets mounted).
	if (held == nullptr || Item::nameTag == nullptr || held->itemID != Item::nameTag->itemID || !held->hasDisplayName())
		return false;
	held->useItemOnEntity(this);
	return true;
}

void EntityHorse::func_110237_h(EntityPlayer *player)
{
	// Mount: the rider looks where the horse looks.
	player->rotationYaw = rotationYaw;
	player->rotationPitch = rotationPitch;
	setEatingHaystack(false);
	setRearing(false);
	if (!worldObj->multiplayerWorld)
		player->mountEntity(this);
}

bool EntityHorse::setTamedBy(EntityPlayer *player)
{
	setOwnerName(player != nullptr ? static_cast<const std::string &>(player->username) : std::string());
	setHorseTamed(true);
	return true;
}

bool EntityHorse::isMovementBlocked()
{
	// A saddled horse with a rider is steered by moveEntityWithHeading, not AI.
	if (riddenByEntity != nullptr && isHorseSaddled())
		return true;
	return isEatingHaystack() || isRearing();
}

// ---------------------------------------------------------------------------
// Breeding
// ---------------------------------------------------------------------------

bool EntityHorse::func_110200_cJ() const
{
	EntityHorse *self = const_cast<EntityHorse *>(this);
	return riddenByEntity == nullptr && ridingEntity == nullptr && self->isTame() && self->isAdultHorse() &&
		!self->func_110222_cv() && getHealth() >= getMaxHealth();
}

bool EntityHorse::canMateWith(EntityAnimal *mate) const
{
	// Java 1.6.4 does not ask for love here (EntityAIMate does): two tame,
	// healthy adults of the same kind, or a horse with a donkey (-> mule).
	if (mate == this || mate == nullptr)
		return false;
	EntityHorse *other = dynamic_cast<EntityHorse *>(mate);
	if (other == nullptr)
		return false;
	if (!func_110200_cJ() || !other->func_110200_cJ())
		return false;
	const int a = const_cast<EntityHorse *>(this)->getHorseType();
	const int b = other->getHorseType();
	return a == b || (a == 0 && b == 1) || (a == 1 && b == 0);
}

EntityAnimal *EntityHorse::spawnBabyAnimal(EntityAnimal *mate)
{
	// Java 1.6.4 createChild.
	EntityHorse *other = dynamic_cast<EntityHorse *>(mate);
	if (other == nullptr)
		return nullptr;
	EntityHorse *child = new EntityHorse(worldObj);
	const int typeA = getHorseType();
	const int typeB = other->getHorseType();
	int childType = 0;
	if (typeA == typeB)
		childType = typeA;
	else if ((typeA == 0 && typeB == 1) || (typeA == 1 && typeB == 0))
		childType = 2; // horse + donkey = mule

	if (childType == 0)
	{
		// Coat: 4/9 this parent, 4/9 the other, 1/9 random.
		const int coatRoll = rand.nextInt(9);
		int variant;
		if (coatRoll < 4)
			variant = getHorseVariant() & 0xFF;
		else if (coatRoll < 8)
			variant = other->getHorseVariant() & 0xFF;
		else
			variant = rand.nextInt(7);
		// Markings: Java 1.7.10 EntityHorse.java:1188-1195 fixes the 1.6.4 test (< 4 / < 8 on a
		// nextInt(5), never the other parent): 2/5 this parent, 2/5 the other, 1/5 random.
		const int markRoll = rand.nextInt(5);
		if (markRoll < 2)
			variant |= getHorseVariant() & 0xFF00;
		else if (markRoll < 4)
			variant |= other->getHorseVariant() & 0xFF00;
		else
			variant |= rand.nextInt(5) << 8 & 0xFF00;
		child->setHorseVariant(variant);
	}
	child->setHorseType(childType);

	// Inherited stats: the mean of both parents and one fresh random roll.
	const double health = getEntityAttribute(SharedMonsterAttributes::maxHealth)->getBaseValue() +
		other->getEntityAttribute(SharedMonsterAttributes::maxHealth)->getBaseValue() +
		static_cast<double>(func_110267_cL());
	child->getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(health / 3.0);
	const double jump = getEntityAttribute(horseJumpStrength())->getBaseValue() +
		other->getEntityAttribute(horseJumpStrength())->getBaseValue() + func_110245_cM();
	child->getEntityAttribute(horseJumpStrength())->setAttribute(jump / 3.0);
	const double speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed)->getBaseValue() +
		other->getEntityAttribute(SharedMonsterAttributes::movementSpeed)->getBaseValue() + func_110203_cN();
	child->getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(speed / 3.0);
	// The foal was built with the default 53 health; start it at its own
	// (inherited) maximum, which is what the health clamp gives it anyway.
	child->setHealth(child->getMaxHealth());
	return child;
}

float EntityHorse::func_110267_cL()
{
	return 15.0f + static_cast<float>(rand.nextInt(8)) + static_cast<float>(rand.nextInt(9));
}

double EntityHorse::func_110245_cM()
{
	return 0.4000000059604645 + rand.nextDouble() * 0.2 + rand.nextDouble() * 0.2 + rand.nextDouble() * 0.2;
}

double EntityHorse::func_110203_cN()
{
	return (0.44999998807907104 + rand.nextDouble() * 0.3 + rand.nextDouble() * 0.3 + rand.nextDouble() * 0.3) * 0.25;
}

int EntityHorse::s_eggForcedType = -1;

void EntityHorse::initCreature()
{
	// Java 1.6.4 onSpawnWithEgg. The first horse of a natural pack picks type
	// and coat (1 in 10 packs are donkeys); the rest of the pack copy them.
	EntityAnimal::initCreature();
	int type = 0;
	int variant = 0;
	const int_t pack = SpawnerAnimals::currentPack;
	if (pack != 0 && s_lastHorsePack.pack == pack)
	{
		type = s_lastHorsePack.type;
		variant = (s_lastHorsePack.variant & 0xFF) | rand.nextInt(5) << 8;
	}
	else
	{
		if (rand.nextInt(10) == 0)
		{
			type = 1;
		}
		else
		{
			const int coat = rand.nextInt(7);
			const int markings = rand.nextInt(5);
			type = 0;
			variant = coat | markings << 8;
		}
		s_lastHorsePack.pack = pack;
		s_lastHorsePack.type = type;
		s_lastHorsePack.variant = variant;
	}
	if (s_eggForcedType >= 0)
	{
		// LCE TU19 IUIScene_CreativeMenu: separate horse/donkey/mule eggs.
		// Donkeys and mules have no coat variants.
		type = s_eggForcedType;
		if (type != 0)
			variant = 0;
	}

	setHorseType(type);
	setHorseVariant(variant);
	if (rand.nextInt(5) == 0)
		setGrowingAge(-24000);

	if (type != 4 && type != 3)
	{
		getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(static_cast<double>(func_110267_cL()));
		if (type == 0)
			getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(func_110203_cN());
		else
			getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.17499999701976776);
	}
	else
	{
		getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(15.0);
		getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.20000000298023224);
	}

	if (type != 2 && type != 1)
		getEntityAttribute(horseJumpStrength())->setAttribute(func_110245_cM());
	else
		getEntityAttribute(horseJumpStrength())->setAttribute(0.5);

	setHealth(getMaxHealth());
	// The chest/inventory title follows the type (donkey/horse).
	if (horseChest != nullptr)
		horseChest->func_110133_a(getEntityName());
}

// ---------------------------------------------------------------------------
// Ticking
// ---------------------------------------------------------------------------

EntityHorse *EntityHorse::getClosestHorse(Entity *entity, double range)
{
	// Java horseBreedingSelector (EntityHorseBredSelector): horses marked Bred.
	double best = std::numeric_limits<double>::max();
	EntityHorse *closest = nullptr;
	const std::vector<Entity *> &list = worldObj->getEntitiesWithinAABBExcludingEntity(entity,
		entity->boundingBox->addCoord(range, range, range));
	for (Entity *e : list)
	{
		EntityHorse *horse = dynamic_cast<EntityHorse *>(e);
		if (horse == nullptr || !horse->func_110205_ce())
			continue;
		const double d = horse->getDistanceSq(entity->posX, entity->posY, entity->posZ);
		if (d < best)
		{
			closest = horse;
			best = d;
		}
	}
	return closest;
}

void EntityHorse::onLivingUpdate()
{
	if (rand.nextInt(200) == 0)
		func_110210_cH();

	EntityAnimal::onLivingUpdate();
	if (worldObj->multiplayerWorld)
		return;

	if (rand.nextInt(900) == 0 && deathTime == 0)
		heal(1.0f);

	// Grazing: now and then on grass, never with a rider.
	if (!isEatingHaystack() && riddenByEntity == nullptr && rand.nextInt(300) == 0 &&
		worldObj->getBlockId(MathHelper::floor_double(posX), MathHelper::floor_double(posY) - 1,
			MathHelper::floor_double(posZ)) == Block::grass->blockID)
	{
		setEatingHaystack(true);
	}
	if (isEatingHaystack() && ++eatingHaystackCounter > 50)
	{
		eatingHaystackCounter = 0;
		setEatingHaystack(false);
	}

	if (func_110205_ce() && !isAdultHorse() && !isEatingHaystack())
	{
		EntityHorse *parent = getClosestHorse(this, 16.0);
		if (parent != nullptr && getDistanceSqToEntity(parent) > 4.0)
		{
			PathEntity *path = worldObj->getPathEntityToEntity(this, parent, 16.0f, true, false, false, true);
			setPathToEntity(path);
		}
	}
}

void EntityHorse::onUpdate()
{
	EntityAnimal::onUpdate();

	if (openMouthCounter > 0 && ++openMouthCounter > 30)
	{
		openMouthCounter = 0;
		setHorseWatchableBoolean(kMouthBit, false);
	}
	if (!worldObj->multiplayerWorld && jumpRearingCounter > 0 && ++jumpRearingCounter > 20)
	{
		jumpRearingCounter = 0;
		setRearing(false);
	}
	if (field_110278_bp > 0 && ++field_110278_bp > 8)
		field_110278_bp = 0;
	if (field_110279_bq > 0)
	{
		++field_110279_bq;
		if (field_110279_bq > 300)
			field_110279_bq = 0;
	}

	prevHeadLean = headLean;
	if (isEatingHaystack())
	{
		headLean += (1.0f - headLean) * 0.4f + 0.05f;
		if (headLean > 1.0f)
			headLean = 1.0f;
	}
	else
	{
		headLean += (0.0f - headLean) * 0.4f - 0.05f;
		if (headLean < 0.0f)
			headLean = 0.0f;
	}

	prevRearingAmount = rearingAmount;
	if (isRearing())
	{
		prevHeadLean = headLean = 0.0f;
		rearingAmount += (1.0f - rearingAmount) * 0.4f + 0.05f;
		if (rearingAmount > 1.0f)
			rearingAmount = 1.0f;
	}
	else
	{
		field_110294_bI = false;
		rearingAmount += (0.8f * rearingAmount * rearingAmount * rearingAmount - rearingAmount) * 0.6f - 0.05f;
		if (rearingAmount < 0.0f)
			rearingAmount = 0.0f;
	}

	prevMouthOpenness = mouthOpenness;
	if (getHorseWatchableBoolean(kMouthBit))
	{
		mouthOpenness += (1.0f - mouthOpenness) * 0.7f + 0.05f;
		if (mouthOpenness > 1.0f)
			mouthOpenness = 1.0f;
	}
	else
	{
		mouthOpenness += (0.0f - mouthOpenness) * 0.7f - 0.05f;
		if (mouthOpenness < 0.0f)
			mouthOpenness = 0.0f;
	}
}

void EntityHorse::openHorseMouth()
{
	if (!worldObj->multiplayerWorld)
	{
		openMouthCounter = 1;
		setHorseWatchableBoolean(kMouthBit, true);
	}
}

void EntityHorse::makeHorseRear()
{
	if (!worldObj->multiplayerWorld)
	{
		jumpRearingCounter = 1;
		setRearing(true);
	}
}

void EntityHorse::setJumpPower(int power)
{
	if (!isHorseSaddled())
		return;
	if (power < 0)
	{
		power = 0;
	}
	else
	{
		field_110294_bI = true;
		makeHorseRear();
	}
	// 90+ (a full bar) is the strongest jump; less scales 0.4..0.8.
	if (power >= 90)
		jumpPower = 1.0f;
	else
		jumpPower = 0.4f + 0.4f * static_cast<float>(power) / 90.0f;
}

void EntityHorse::setAIMoveSpeed(float value)
{
	// The AI tasks above pass Java 1.6.4 multipliers and EntityMoveHelper
	// scales them by movementSpeed value/base (the 1.5.2 tasks' convention, see
	// EntityMoveHelper::onUpdateMoveHelper). Times the base gives Java's
	// multiplier * movementSpeed. The ridden path calls EntityAnimal's setter
	// with the attribute itself, as Java does.
	AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	EntityAnimal::setAIMoveSpeed(speed != nullptr ? value * static_cast<float>(speed->getBaseValue()) : value);
}

void EntityHorse::moveEntityWithHeading(float strafe, float forward)
{
	EntityLivingBase *rider = EntityLivingBase::asLivingBase(riddenByEntity);
	if (rider == nullptr || !isHorseSaddled())
	{
		stepHeight = 0.5f;
		jumpMovementFactor = 0.02f;
		EntityAnimal::moveEntityWithHeading(strafe, forward);
		return;
	}

	// A 1.9+ server (through a translator) does not move a horse ridden by a player: the
	// client that rides it simulates it, as single player does, and sends Vehicle Move
	// (Packet::clientDrivesVehicle). Only this client's own player; a horse ridden by
	// someone else keeps following the server.
	const bool drivenHere = !worldObj->multiplayerWorld ||
	                        (Packet::clientDrivesVehicle() && dynamic_cast<EntityPlayerSP *>(rider) != nullptr);

	// Steered by the rider: face where the rider looks, walk with its stick.
	prevRotationYaw = rotationYaw = rider->rotationYaw;
	rotationPitch = rider->rotationPitch * 0.5f;
	setRotation(rotationYaw, rotationPitch);
	rotationYawHead = renderYawOffset = rotationYaw;
	strafe = rider->moveStrafing * 0.5f;
	forward = rider->moveForward;
	if (forward <= 0.0f)
	{
		forward *= 0.25f; // backing up is slow
		field_110285_bP = 0;
	}

	// Standing on its hind legs (not from a jump): no walking.
	if (onGround && jumpPower == 0.0f && isRearing() && !field_110294_bI)
	{
		strafe = 0.0f;
		forward = 0.0f;
	}

	if (jumpPower > 0.0f && !isHorseJumping() && onGround)
	{
		motionY = getHorseJumpStrength() * static_cast<double>(jumpPower);
		Potion::initPotions();
		if (Potion::jump != nullptr && isPotionActive(Potion::jump))
			motionY += static_cast<double>(static_cast<float>(getActivePotionEffect(Potion::jump)->getAmplifier() + 1) * 0.1f);
		setHorseJumping(true);
		isAirBorne = true;
		if (forward > 0.0f)
		{
			const float s = MathHelper::sin(rotationYaw * 3.1415927f / 180.0f);
			const float c = MathHelper::cos(rotationYaw * 3.1415927f / 180.0f);
			motionX += static_cast<double>(-0.4f * s * jumpPower);
			motionZ += static_cast<double>(0.4f * c * jumpPower);
			worldObj->playSoundAtEntity(this, "mob.horse.jump", 0.4f, 1.0f);
		}
		jumpPower = 0.0f;
	}

	stepHeight = 1.0f;
	jumpMovementFactor = getAIMoveSpeed() * 0.1f;
	if (drivenHere)
	{
		EntityAnimal::setAIMoveSpeed(static_cast<float>(getEntityAttribute(SharedMonsterAttributes::movementSpeed)->getAttributeValue()));
		EntityAnimal::moveEntityWithHeading(strafe, forward);
	}

	if (onGround)
	{
		jumpPower = 0.0f;
		setHorseJumping(false);
	}

	// Java animates the legs again here. On the 1.6.4 client (what the player
	// sees) the super call above does not run, so this is the only update; in
	// single player here the super call already did it and doing it twice
	// would make the legs run double speed. The same when this client drives it.
	if (!drivenHere)
	{
		field_705_Q = field_704_R;
		const double dx = posX - prevPosX;
		const double dz = posZ - prevPosZ;
		float swing = MathHelper::sqrt_double(dx * dx + dz * dz) * 4.0f;
		if (swing > 1.0f)
			swing = 1.0f;
		field_704_R += (swing - field_704_R) * 0.4f;
		field_703_S += field_704_R;
	}
}

void EntityHorse::updateRiderPosition()
{
	EntityAnimal::updateRiderPosition();
	if (riddenByEntity != nullptr && prevRearingAmount > 0.0f)
	{
		// The rider leans back with a rearing horse.
		const float s = MathHelper::sin(renderYawOffset * 3.1415927f / 180.0f);
		const float c = MathHelper::cos(renderYawOffset * 3.1415927f / 180.0f);
		const float back = 0.7f * prevRearingAmount;
		const float up = 0.15f * prevRearingAmount;
		riddenByEntity->setPosition(posX + static_cast<double>(back * s),
			posY + getMountedYOffset() + riddenByEntity->getYOffset() + static_cast<double>(up),
			posZ - static_cast<double>(back * c));
		if (EntityLivingBase *living = EntityLivingBase::asLivingBase(riddenByEntity))
			living->renderYawOffset = renderYawOffset;
	}
}

void EntityHorse::spawnHorseParticles(bool hearts)
{
	const char *name = hearts ? "heart" : "smoke";
	for (int_t i = 0; i < 7; ++i)
	{
		const double mx = rand.nextGaussian() * 0.02;
		const double my = rand.nextGaussian() * 0.02;
		const double mz = rand.nextGaussian() * 0.02;
		worldObj->spawnParticle(name,
			posX + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			posY + 0.5 + static_cast<double>(rand.nextFloat() * height),
			posZ + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			mx, my, mz);
	}
}

void EntityHorse::handleHealthUpdate(byte_t state)
{
	// 7 = tamed (hearts), 6 = threw the rider off (smoke).
	if (state == 7)
		spawnHorseParticles(true);
	else if (state == 6)
		spawnHorseParticles(false);
	else
		EntityAnimal::handleHealthUpdate(state);
}

// ---------------------------------------------------------------------------
// NBT (Java 1.6.4 keys, so worlds move between Java and this port)
// ---------------------------------------------------------------------------

void EntityHorse::writeEntityToNBT(NBTTagCompound *tag)
{
	EntityAnimal::writeEntityToNBT(tag);
	tag->setBoolean("EatingHaystack", isEatingHaystack());
	tag->setBoolean("ChestedHorse", isChested());
	tag->setBoolean("HasReproduced", getHasReproduced());
	tag->setBoolean("Bred", func_110205_ce());
	tag->setInteger("Type", getHorseType());
	tag->setInteger("Variant", getHorseVariant());
	tag->setInteger("Temper", getTemper());
	tag->setBoolean("Tame", isTame());
	tag->setString("OwnerName", getOwnerName());
	if (isChested())
	{
		NBTTagList *items = new NBTTagList();
		for (int_t i = 2; i < horseChest->getSizeInventory(); ++i)
		{
			ItemStack *stack = horseChest->getStackInSlot(i);
			if (stack != nullptr)
			{
				NBTTagCompound *entry = new NBTTagCompound();
				entry->setByte("Slot", static_cast<byte_t>(i));
				stack->writeToNBT(entry);
				items->appendTag(entry);
			}
		}
		tag->setTag("Items", items);
	}
	if (ItemStack *armor = horseChest->getStackInSlot(1))
		tag->setTag("ArmorItem", armor->writeToNBT(new NBTTagCompound("ArmorItem")));
	if (ItemStack *saddle = horseChest->getStackInSlot(0))
		tag->setTag("SaddleItem", saddle->writeToNBT(new NBTTagCompound("SaddleItem")));
}

void EntityHorse::readEntityFromNBT(NBTTagCompound *tag)
{
	EntityAnimal::readEntityFromNBT(tag);
	setEatingHaystack(tag->getBoolean("EatingHaystack"));
	func_110242_l(tag->getBoolean("Bred"));
	setChested(tag->getBoolean("ChestedHorse"));
	setHasReproduced(tag->getBoolean("HasReproduced"));
	setHorseType(tag->getInteger("Type"));
	setHorseVariant(tag->getInteger("Variant"));
	setTemper(tag->getInteger("Temper"));
	setHorseTamed(tag->getBoolean("Tame"));
	if (tag->hasKey("OwnerName"))
		setOwnerName(tag->getString("OwnerName"));

	// Java: horses saved by the 13w snapshots had a "Speed" attribute in other units.
	if (AttributeInstance *legacy = getAttributeMap()->getAttributeInstanceByName("Speed"))
		getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(legacy->getBaseValue() * 0.25);

	// The size and the title of the inventory depend on type and chest: rebuild it.
	func_110226_cD();
	if (isChested())
	{
		NBTTagList *items = tag->getTagList("Items");
		for (int_t i = 0; items != nullptr && i < items->tagCount(); ++i)
		{
			NBTTagCompound *entry = dynamic_cast<NBTTagCompound *>(items->tagAt(i));
			if (entry == nullptr)
				continue;
			const int_t slot = entry->getByte("Slot") & 255;
			if (slot >= 2 && slot < horseChest->getSizeInventory())
				horseChest->setInventorySlotContents(slot, ItemStack::loadItemStackFromNBT(entry));
		}
	}

	if (tag->hasKey("ArmorItem"))
	{
		ItemStack *armor = ItemStack::loadItemStackFromNBT(tag->getCompoundTag("ArmorItem"));
		if (armor != nullptr && IHorse::func_110211_v(armor->itemID))
			horseChest->setInventorySlotContents(1, armor);
		else
			delete armor;
	}
	if (tag->hasKey("SaddleItem"))
	{
		ItemStack *saddle = ItemStack::loadItemStackFromNBT(tag->getCompoundTag("SaddleItem"));
		if (saddle != nullptr && saddle->itemID == Item::saddle->shiftedIndex)
			horseChest->setInventorySlotContents(0, saddle);
		else
			delete saddle;
	}
	else if (tag->getBoolean("Saddle"))
	{
		// 13w snapshot horses stored only a flag.
		horseChest->setInventorySlotContents(0, new ItemStack(Item::saddle));
	}
	func_110232_cE();
}
