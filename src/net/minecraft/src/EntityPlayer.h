#pragma once

#include "EntityLivingBase.h"
#include "java/Type.h"
#include "java/String.h"
#include "PlayerCapabilities.h"
#include "FoodStats.h"

class World;
class InventoryPlayer;
class InventoryEnderChest;
class Container;
class ChunkCoordinates;
class Entity;
class EntityItem;
class EntityFish;
class EntityLivingBase;
class EntityLiving;
class ItemStack;
class Block;
class NBTTagCompound;
class IInventory;
class TileEntityFurnace;
class TileEntityBrewingStand;
class TileEntityDispenser;
class TileEntitySign;
class TileEntityHopper;
class TileEntityBeacon;
class TileEntityCommandBlock;
class IMerchant;
class MerchantRecipeList;
class EntityMinecartHopper;
class StatBase;
class ScorePlayerTeam;
enum class EnumStatus;

// net.minecraft.src.EntityPlayer
class EntityPlayer : public EntityLivingBase
{
public:
	EntityPlayer(World *world);
	~EntityPlayer() override;

	bool isPlayer() const override { return true; }
	std::string getEntityName() override;
	std::string getTranslatedEntityName() override;
	ScorePlayerTeam *getTeam() const;
	bool isOnSameTeam(EntityPlayer *other) const;
	bool canAttackPlayer(EntityPlayer *other) const;

protected:
	void entityInit() override;
	void applyEntityAttributes() override;

public:
	void onUpdate() override;
	void handleHealthUpdate(byte_t state) override;
	ItemStack *getItemInUse();
	int_t getItemInUseCount() const;
	bool isUsingItem() const;
	// Minecraft::clickMouse: the use that just started came from the offhand.
	void markItemInUseOffhand(const ItemStack *stack) { if (itemInUse != nullptr && itemInUse == stack) itemInUseOffhand = true; }
	bool isUsingOffhand() const { return itemInUse != nullptr && itemInUseOffhand; }
	bool isBlockingWithShield() const;
	bool isShieldOnCooldown() const { return shieldCooldown > 0; }
	int_t getShieldCooldown() const { return shieldCooldown; }
	// from Mojang 1.16.5 Player.disableShield: axe hit disables shield for 100 ticks.
	void disableShield(bool guaranteed);
	int_t getItemInUseDuration();
	void stopUsingItem();
	void clearItemInUse();
	bool isBlocking() override;

protected:
	bool isMovementBlocked() override;
	void onItemUseFinish();

public:
	virtual void closeScreen();
	void updateCloak() override;
	void updateRidden() override;
	void preparePlayerToSpawn() override;

protected:
	void updatePlayerActionState() override;
	void updateEntityActionState();

public:
	void onLivingUpdate() override;

private:
	void collideWithPlayer(Entity *entity);

public:
	int_t getScore();
	void onDeath(Entity *entity) override;
	void onDeath(const DamageSource &source) override;
	void addToPlayerScore(Entity *entity, int_t i) override;
	virtual void dropCurrentItem();
	virtual EntityItem *dropOneItem();
	EntityItem *dropPlayerItem(ItemStack *itemstack);
	EntityItem *dropPlayerItemWithRandomChoice(ItemStack *itemstack, bool flag);

protected:
	virtual void joinEntityItemWithWorld(EntityItem *entityitem);

public:
	float getCurrentPlayerStrVsBlock(Block *block);
	bool canHarvestBlock(Block *block);

	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;

	virtual void displayGUIChest(IInventory *iinventory);
	virtual void displayWorkbenchGUI(int_t i, int_t j, int_t k);
	virtual void displayGUIEnchantment(int_t i, int_t j, int_t k);
	virtual void onItemPickup(Entity *entity, int_t i);

	float getEyeHeight() override;

protected:
	virtual void resetHeight();

public:
	bool attackEntityFrom(Entity *entity, float i) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;

protected:
	int_t decreaseAirSupply(int_t airSupply) override;
	virtual bool isPVPEnabled();
	virtual bool shouldWolvesAttackPlayers();
	virtual void alertWolves(EntityLivingBase *entityliving, bool flag);
	void damageArmor(float damage) override;
	int_t getTotalArmorValue() const override;
	float applyPotionDamageCalculations(const DamageSource &source, float damage) override;
	void damageEntity(float i) override;
	void damageEntity(const DamageSource &source, float damage) override;

public:
	virtual void displayGUIFurnace(TileEntityFurnace *tileentityfurnace);
	virtual void displayGUIBrewingStand(TileEntityBrewingStand *tileentitybrewingstand);
	virtual void displayGUIDispenser(TileEntityDispenser *tileentitydispenser);
	virtual void displayGUIEditSign(TileEntitySign *tileentitysign);
	virtual void displayGUIHopper(TileEntityHopper *tileentityhopper);
	virtual void displayGUIHopperMinecart(EntityMinecartHopper *entityminecarthopper);
	// Java 1.6.4 EntityPlayer.displayGUIHorse(EntityHorse, IInventory): the horse
	// inventory (saddle, armour, donkey chest). `horse` is the EntityHorse; it is
	// an Entity here so this builds before EntityHorse exists (buzon-xbox 204).
	virtual void displayGUIHorse(Entity *horse, IInventory *horseInventory);
	virtual void displayGUIRepair(int_t x, int_t y, int_t z);
	virtual void displayGUIBeacon(TileEntityBeacon *beacon);
	virtual void displayGUICommandBlock(TileEntityCommandBlock *tile);
	virtual void displayGUICommandBlockMinecart(class EntityMinecartCommandBlock *cart) { (void)cart; }
	virtual void displayGUIBook(ItemStack *book);
	virtual void displayGUIMerchant(IMerchant *merchant, const std::string &title = "");
	virtual void displayGUIMerchant(IMerchant *merchant, MerchantRecipeList *recipes);
	void useCurrentItemOnEntity(Entity *entity);
	ItemStack *getCurrentEquippedItem();
	// Java EntityPlayer.getHeldItem: the hotbar item (EntityLiving's is for mobs).
	ItemStack *getHeldItem() override;
	ItemStack *getCurrentItemOrArmor(int_t slot) const override;
	ItemStack *getCurrentArmor(int_t armorSlot) const override;
	void destroyCurrentEquippedItem();
	double getYOffset() override;
	virtual void swingItem();
	void attackTargetEntityWithCurrentItem(Entity *entity);
	virtual void onCriticalHit(Entity *entity);
	virtual void onEnchantmentCritical(Entity *entity);
	virtual void respawnPlayer();
	virtual void func_6420_o();
	virtual void handleItemUseFinish();
	virtual void onItemStackChanged(ItemStack *itemstack);
	void setEntityDead() override;
	void setDead() override;
	bool isEntityInsideOpaqueBlock() override;
	EnumStatus sleepInBedAt(int_t i, int_t j, int_t k);

private:
	void setRenderOffsetForSleep(int_t i);

public:
	void wakeUpPlayer(bool flag, bool flag1, bool flag2);

private:
	bool isInBed();

public:
	static ChunkCoordinates *getNearestBedSpawnLocation(World *world, ChunkCoordinates *chunkcoordinates);
	static ChunkCoordinates *verifyRespawnCoordinates(World *world, ChunkCoordinates *chunkcoordinates);
	float getBedOrientationInDegrees();
	bool isPlayerSleeping() override;
	bool isPlayerFullyAsleep();
	int_t getSleepTimer();
	int_t getSleepTimer() const { return sleepTimer; }
	virtual void addChatMessage(const std::string &s);
	ChunkCoordinates *getPlayerSpawnCoordinate();
	void setPlayerSpawnCoordinate(ChunkCoordinates *chunkcoordinates);
	ChunkCoordinates *getSpawnChunk();
	void setSpawnChunk(ChunkCoordinates *chunkcoordinates, bool forced = false);
	bool isSpawnForced() const { return spawnForced; }
	int_t getPlayerGameType() const { return playerGameType; }
	void setPlayerGameTypeField(int_t gameType) { playerGameType = gameType; }
	void triggerAchievement(StatBase *statbase);
	virtual void addStat(StatBase *statbase, int_t i);

protected:
	void jump() override;
	bool canTriggerWalking() override;

public:
	void moveEntityWithHeading(float f, float f1) override;

private:
	void addMovementStat(double d, double d1, double d2);
	void addMountedMovementStat(double d, double d1, double d2);

protected:
	void fall(float f) override;
	int_t getExperiencePoints(EntityPlayer *player) override;

public:
	void onKillEntity(EntityLivingBase *entityliving) override;
	int_t getItemIcon(ItemStack *itemstack) override;
	int_t getItemIcon(ItemStack *itemstack, int_t renderPass) override;
	void setInPortal() override;

	virtual int_t getPlayerArmorValue() { return 0; }
	float getAbsorptionAmount() const override;
	void setAbsorptionAmount(float value) override;
	float getAIMoveSpeed() const override;
	void addExperience(int_t amount);
	void removeExperience(int_t amount);
	void increaseLevel();
	void addExperienceLevel(int_t level) { experienceLevel += level; if (experienceLevel < 0) experienceLevel = 0; }
	int_t xpBarCap() const;
	void addExhaustion(float exhaustion);
	FoodStats *getFoodStats();
	bool canEat(bool alwaysEdible);
	bool shouldHeal() const;
	void setItemInUse(ItemStack *itemstack, int_t duration);
	bool canPlayerEdit(int_t x, int_t y, int_t z) const;
	bool canPlayerEdit(int_t x, int_t y, int_t z, int_t side, ItemStack *itemstack) const;
	bool isCurrentToolAdventureModeExempt(int_t x, int_t y, int_t z) const;
	bool canCurrentToolHarvestBlock(int_t x, int_t y, int_t z) const { return isCurrentToolAdventureModeExempt(x, y, z); }
	virtual void travelToTheEnd(int_t dimension);
	virtual void copyPlayer(EntityPlayer *player);
	virtual void func_50009_aI();
	InventoryEnderChest *getInventoryEnderChest();

	InventoryPlayer *inventory;
	InventoryEnderChest *theInventoryEnderChest;
	Container *inventorySlots;
	Container *craftingInventory;
	byte_t  field_9371_f;
	int_t   score;
	float   field_775_e;
	float   field_774_f;
	bool    isSwinging;
	int_t   swingProgressInt;
	jstring username;
	int_t   dimension;
	jstring playerCloakUrl;
	double  field_20066_r;
	double  field_20065_s;
	double  field_20064_t;
	double  field_20063_u;
	double  field_20062_v;
	double  field_20061_w;
protected:
	bool    sleeping;
public:
	ChunkCoordinates *bedChunkCoordinates;
private:
	int_t   sleepTimer;
public:
	float   field_22063_x;
	float   field_22062_y;
	float   field_22061_z;
private:
	ChunkCoordinates *playerSpawnCoordinate;
	bool spawnForced = false;
	int_t playerGameType = -1;
	ChunkCoordinates *startMinecartRidingCoordinate;
public:
	// timeUntilPortal and inPortal are inherited from Entity (Java 1.5.2).
	float   timeInPortal;
	float   prevTimeInPortal;
private:
	int_t   damageRemainder;
	int_t   lastScoreboardHealth = -999999;
protected:
	int_t   flyToggleTimer;
 	float   speedOnGround;
	float   speedInAir;
public:
	PlayerCapabilities capabilities;
	int_t xpCooldown;
	int_t experienceLevel;
	int_t experienceTotal;
	float experience;
	FoodStats foodStats;
	EntityFish *fishEntity;
	// Mojang 1.16.5 soul speed (Mojang1165SoulSpeed): the transient "Soul
	// speed boost" MOVEMENT_SPEED modifier (0 = none) and LivingEntity.lastPos.
	float soulSpeedBoost = 0.0f;
	int_t soulSpeedLastX = 0x7fffffff;
	int_t soulSpeedLastY = 0x7fffffff;
	int_t soulSpeedLastZ = 0x7fffffff;
private:
	ItemStack *itemInUse;
	int_t itemInUseCount;
	// The item in use came from the offhand (1.16.5 LivingEntity.usingItemHand).
	bool itemInUseOffhand = false;
	// from Mojang 1.16.5 Player.cooldowns for Items.SHIELD (100 ticks after axe disable).
	int_t shieldCooldown = 0;

	bool isDamageSourceBlocked(const DamageSource &source) const;
	void hurtCurrentlyUsedShield(float damage);
	void blockUsingShield(EntityLivingBase *attacker);

protected:
	void updateItemUse(ItemStack *itemstack, int_t count);

private:
	int_t getSwingSpeedModifier();
};
