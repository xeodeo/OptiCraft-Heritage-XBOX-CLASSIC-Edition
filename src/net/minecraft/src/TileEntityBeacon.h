#pragma once

#include "TileEntity.h"
#include "IInventory.h"

class Potion;

// net.minecraft.src.TileEntityBeacon
class TileEntityBeacon : public TileEntity, public IInventory
{
public:
	TileEntityBeacon();
	~TileEntityBeacon() override;

	void updateEntity() override;
	float func_82125_v_();

	int_t getLevels() const { return levels; }
	void setLevels(int_t l) { levels = l; }
	int_t getPrimaryEffect() const { return primaryEffect; }
	void setPrimaryEffect(int_t eff);
	bool isPrimaryEffectAllowed(int_t eff) const;
	int_t getSecondaryEffect() const { return secondaryEffect; }
	void setSecondaryEffect(int_t eff);

	void readFromNBT(NBTTagCompound *nbttagcompound) override;
	void writeToNBT(NBTTagCompound *nbttagcompound) override;

	int_t getSizeInventory() override { return 1; }
	ItemStack *getStackInSlot(int_t i) override;
	ItemStack *decrStackSize(int_t i, int_t j) override;
	ItemStack *getStackInSlotOnClosing(int_t i) override;
	void setInventorySlotContents(int_t i, ItemStack *itemstack) override;
	std::string getInvName() override { return isInvNameLocalized() ? customName : "container.beacon"; }
	bool isInvNameLocalized() const override { return !customName.empty(); }
	void setCustomName(const std::string &name) { customName = name; }
	int_t getInventoryStackLimit() override { return 1; }
	void onInventoryChanged() override { TileEntity::onInventoryChanged(); }
	bool canInteractWith(EntityPlayer *entityplayer) override;
	bool isStackValidForSlot(int_t slot, ItemStack *stack) override;

	static const Potion *getEffect(int tier, int index);
	static const int effectsCount[4];

private:
	void updateState();
	void addEffectsToPlayers();

	long_t field_82137_b = 0;
	float field_82138_c = 0.0f;
	bool isBeaconActive = false;
	int_t levels = -1;
	int_t primaryEffect = 0;
	int_t secondaryEffect = 0;
	ItemStack *payment = nullptr;
	std::string customName;
};
