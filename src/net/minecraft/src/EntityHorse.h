#pragma once

#include <string>

#include "EntityAnimal.h"
#include "IHorse.h"
#include "IInvBasic.h"

class AnimalChest;
class Attribute;
class DamageSource;
class EntityPlayer;
class IInventory;
class ItemStack;
class NBTTagCompound;
class World;

// net.minecraft.src.EntityHorse (Java 1.6.4): horses (type 0), donkeys (1),
// mules (2), zombie (3) and skeleton (4) horses.
//
// IHorse is what ModelHorse/RenderHorse/ContainerHorseInventory/
// GuiScreenHorseInventory read (part A of buzon-xbox 204 was built against it
// before this class existed); IInvBasic is Java's "implements IInvBasic": the
// horse hears its own AnimalChest change to update saddle/armour.
//
// Method names are the Java 1.6.4 MCP ones; obfuscated ones keep their func_
// name and say what they are, so the Java file can be read next to this one.
class EntityHorse : public EntityAnimal, public IInvBasic, public IHorse
{
public:
	explicit EntityHorse(World *world);
	~EntityHorse() override;

	// Java 1.6.4 EntityHorse.horseJumpStrength ("horse.jumpStrength", 0.7, 0..2,
	// watched). One instance for every horse, like Java's static final.
	static const Attribute *horseJumpStrength();

	// --- IHorse (data watcher values, see entityInit) ---
	int getHorseType() override;
	int getHorseVariant() override;
	bool isAdultHorse() override;
	bool isTame() override;
	bool isHorseSaddled() override;
	bool isChested() override;
	int func_110241_cb() override;
	float getHorseSize() override;
	float getGrassEatingAmount(float partialTicks) override;
	float getRearingAmount(float partialTicks) override;
	float func_110201_q(float partialTicks) override;
	bool isTailWagging() override { return field_110278_bp != 0; }

	void setHorseType(int type);
	void setHorseVariant(int variant);
	void setHorseTamed(bool tamed);
	void setChested(bool chested);
	void setHorseSaddled(bool saddled);
	// func_110236_r: armour index in data watcher 22.
	void func_110236_r(int armorIndex);
	// func_110242_l / func_110205_ce: the "Bred" NBT flag (foals follow such horses).
	void func_110242_l(bool bred);
	bool func_110205_ce();
	bool getHasReproduced() const { return hasReproduced; }
	void setHasReproduced(bool value) { hasReproduced = value; }
	bool isEatingHaystack();
	void setEatingHaystack(bool eating);
	bool isRearing();
	void setRearing(bool rearing);
	bool isHorseJumping() const { return horseJumping; }
	void setHorseJumping(bool jumping) { horseJumping = jumping; }
	std::string getOwnerName();
	void setOwnerName(const std::string &name);
	int getTemper() const { return temper; }
	void setTemper(int value) { temper = value; }
	int increaseTemper(int amount);
	int getMaxTemper() const { return 100; }
	double getHorseJumpStrength();
	// func_110253_bW: only adults can be ridden.
	bool func_110253_bW() { return isAdultHorse(); }
	// func_110256_cu: zombie and skeleton horses (cannot be tamed by hand).
	bool func_110256_cu();
	// func_110222_cv: undead horses and mules cannot breed.
	bool func_110222_cv();
	int getHorseArmorIndex(ItemStack *stack);

	// Java setTamedBy: EntityAIRunAroundLikeCrazy calls it when the rider wins.
	bool setTamedBy(EntityPlayer *player);
	void makeHorseRearWithSound();
	// Java openGUI: the saddle/armour/chest screen, for a tame horse only.
	void openGUI(EntityPlayer *player);
	// Java setJumpPower (from EntityPlayerSP's charged jump; on a 1.6.4 server
	// it arrives as Packet19EntityAction action 6 with the power in auxData).
	void setJumpPower(int power);
	void dropChestItems();
	void dropChests();

	// Inventory key while riding a horse (Java 1.6.4 Minecraft.runTick:
	// playerController.func_110738_j -> thePlayer.func_110322_i): true when the
	// key belongs to the horse, whether or not a screen opened (an untamed horse
	// opens nothing, as in Java). Single player only: protocol 61 has no
	// Packet19 action 7, so in multiplayer the normal inventory opens instead.
	static bool handleInventoryKeyWhileRiding(EntityPlayer *player);
	// LCE TU19 donkey/mule spawn eggs (damage 100 | (type + 1) << 12): set by
	// ItemMonsterPlacer around initCreature(); -1 = Java's random type.
	static int s_eggForcedType;
	bool tryNameTag(ItemStack *held);

	// IInvBasic: Java onInventoryChanged(InventoryBasic).
	void onInventoryChanged(IInventory *inventory) override;

	// --- Entity / EntityLiving overrides ---
	std::string getEntityName() override;
	bool attackEntityFrom(Entity *entity, float damage) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	int_t getTotalArmorValue() const override;
	bool canBePushed() override;
	bool getCanSpawnHere() override;
	int_t getMaxSpawnedInChunk() override { return 6; }
	int_t getTalkInterval() override { return 400; }
	bool interact(EntityPlayer *player) override;
	bool isWheat(ItemStack *itemstack) const override { (void)itemstack; return false; }
	bool canMateWith(EntityAnimal *mate) const override;
	EntityAnimal *spawnBabyAnimal(EntityAnimal *mate) override;
	void onDeath(const DamageSource &source) override;
	void onLivingUpdate() override;
	void onUpdate() override;
	void moveEntityWithHeading(float strafe, float forward) override;
	void setAIMoveSpeed(float value) override;
	// Java 1.6.4 leads: undead horses cannot be leashed; a stretched lead stops haystack eating.
	bool allowLeashing() override { return !func_110256_cu() && EntityAnimal::allowLeashing(); }
	// The horse tasks already take Java multipliers (setAIMoveSpeed scales them).
	float taskSpeedForJavaMultiplier(float multiplier) override { return multiplier; }
protected:
	void func_142017_o(float distance) override
	{
		if (distance > 6.0f && isEatingHaystack())
			setEatingHaystack(false);
	}
public:
	void writeEntityToNBT(NBTTagCompound *tag) override;
	void readEntityFromNBT(NBTTagCompound *tag) override;
	// Java onSpawnWithEgg (natural spawning, world generation and spawn eggs).
	void initCreature() override;
	bool isAIEnabled() override { return true; }
	void handleHealthUpdate(byte_t state) override;
	void updateRiderPosition() override;
	bool isOnLadder() override { return false; }
	// The horse turns with its rider (moveEntityWithHeading copies the rider's
	// yaw), never the rider with the horse.
	bool turnsRiderView() const override { return false; }
	void setScaleForAge(bool child) override;

	// Public as in Java: EntityAIRunAroundLikeCrazy and ModelHorse read them.
	int field_110278_bp; // tail wag timer (0 = still)
	int field_110279_bq;

protected:
	void entityInit() override;
	void applyEntityAttributes() override;
	void fall(float distance) override;
	jstring getDeathSound() override;
	jstring getHurtSound() override;
	jstring getLivingSound() override;
	jstring getAngrySoundName();
	int_t getDropItemId() override;
	float getSoundVolume() override { return 0.8f; }
	void playStepSound(int_t x, int_t y, int_t z, int_t blockId) override;
	bool isMovementBlocked() override;

	bool horseJumping;
	int temper;
	float jumpPower;

private:
	bool getHorseWatchableBoolean(int mask);
	bool getHorseWatchableBooleanConst(int mask) const;
	void setHorseWatchableBoolean(int mask, bool value);
	int armorIndexConst() const;
	void func_110266_cB();
	int func_110225_cC();
	void func_110226_cD();
	void func_110232_cE();
	EntityHorse *getClosestHorse(Entity *entity, double range);
	void func_110237_h(EntityPlayer *player);
	void func_110210_cH() { field_110278_bp = 1; }
	void openHorseMouth();
	bool func_110200_cJ() const;
	void makeHorseRear();
	void dropItemsInChest(AnimalChest *chest);
	void spawnHorseParticles(bool hearts);
	void spawnLoveHearts();
	float func_110267_cL();
	double func_110245_cM();
	double func_110203_cN();

	int eatingHaystackCounter;
	int openMouthCounter;
	int jumpRearingCounter;
	AnimalChest *horseChest;
	bool hasReproduced;
	bool field_110294_bI; // reared because of a jump
	float headLean;
	float prevHeadLean;
	float rearingAmount;
	float prevRearingAmount;
	float mouthOpenness;
	float prevMouthOpenness;
	int field_110285_bP; // gallop sound step counter
};
