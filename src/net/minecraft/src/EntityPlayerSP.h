#pragma once

#include "EntityPlayer.h"
#include <vector>

class IInventory;
class Minecraft;
class MovementInput;
class NBTTagCompound;
class Session;
class StatBase;
class TileEntitySign;
class TileEntityFurnace;
class TileEntityDispenser;
class TileEntityBrewingStand;
class TileEntityCommandBlock;
class IMerchant;
class MerchantRecipeList;

// net.minecraft.src.EntityPlayerSP
class EntityPlayerSP : public EntityPlayer
{
public:
	EntityPlayerSP(Minecraft *minecraft, World *world, Session *session, int_t i);
	~EntityPlayerSP() override;

	void moveEntity(double d, double d1, double d2) override;
	void updatePlayerActionState() override;
	void onLivingUpdate() override;
	void updateRidden() override;
	void setSprinting(bool value) override;
	float getFOVMultiplier();
	void resetPlayerKeyState();
	void handleKeyPress(int_t i, bool flag);
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void closeScreen() override;
	void displayGUIEditSign(TileEntitySign *tileentitysign) override;
	void displayGUIHopper(TileEntityHopper *tileentityhopper) override;
	void displayGUIHopperMinecart(EntityMinecartHopper *entityminecarthopper) override;
	void displayGUIHorse(Entity *horse, IInventory *horseInventory) override;
	void displayGUIRepair(int_t x, int_t y, int_t z) override;
	void displayGUIBeacon(TileEntityBeacon *beacon) override;
	void displayGUICommandBlock(TileEntityCommandBlock *tile) override;
	void displayGUICommandBlockMinecart(class EntityMinecartCommandBlock *cart) override;
	void displayGUIBook(ItemStack *book) override;
	void displayGUIChest(IInventory *iinventory) override;
	void displayWorkbenchGUI(int_t i, int_t j, int_t k) override;
	void displayGUIFurnace(TileEntityFurnace *tileentityfurnace) override;
	void displayGUIDispenser(TileEntityDispenser *tileentitydispenser) override;
	void displayGUIEnchantment(int_t i, int_t j, int_t k) override;
	void displayGUIBrewingStand(TileEntityBrewingStand *tileentitybrewingstand) override;
	void displayGUIMerchant(IMerchant *merchant, const std::string &title = "") override;
	void displayGUIMerchant(IMerchant *merchant, MerchantRecipeList *recipes) override;
	void onCriticalHit(Entity *entity) override;
	void onEnchantmentCritical(Entity *entity) override;
	void onItemPickup(Entity *entity, int_t i) override;
	int_t getPlayerArmorValue() override;
	virtual void sendChatMessage(const std::string &s);
	bool isSneaking() override;
	// Java 1.6.4 EntityPlayerSP.setPlayerSPHealth: server health update (Packet8) with the
	// hurt flash. Kept apart from setHealth, which is now the plain setter every damage path
	// uses (overriding setHealth would recurse through damageEntity).
	virtual void setPlayerSPHealth(float hp);
	void respawnPlayer() override;
	void travelToTheEnd(int_t dimension) override;
	void handleItemUseFinish() override;
	void addChatMessage(const std::string &s) override;
	void addStat(StatBase *statbase, int_t i) override;
	void setXPStats(float progress, int_t total, int_t level);
	// Java 1.6.4 EntityPlayerSP.isRidingHorse / getHorseJumpPower (the HUD jump
	// bar replaces the XP bar while riding a horse).
	bool isRidingHorse() const;
	float getHorseJumpPower() const { return horseJumpPower; }

private:
	bool isBlockTranslucent(int_t i, int_t j, int_t k);
	bool pushOutOfBlocks(double d, double d1, double d2) override;

public:
	MovementInput *movementInput;
	int_t sprintingTicksLeft;
	float renderArmYaw;
	float renderArmPitch;
	float prevRenderArmYaw;
	float prevRenderArmPitch;

protected:
	bool isClientWorld() const override;

	// Java 1.6.4 func_110318_g: release the charged jump. Single player hands it
	// to the horse directly; Java's EntityClientPlayerMP sends Packet19 action 6.
	virtual void func_110318_g();

public:
	// Java 1.6.4 func_110322_i: inventory key while riding a horse. Single player opens the
	// screen through EntityHorse::openGUI; EntityClientPlayerMP asks the server (Packet19 7).
	virtual void func_110322_i() {}

protected:

	Minecraft *mc;
	// Biome ids walked through, for exploreAllBiomes (see updateBiomesExplored).
	std::vector<int_t> biomesExplored;
	void updateBiomesExplored();
	int_t sprintToggleTimer;

private:
	// Java 1.6.4 horseJumpPowerCounter / horseJumpPower: hold jump to charge.
	int_t horseJumpPowerCounter = 0;
	float horseJumpPower = 0.0f;
};
