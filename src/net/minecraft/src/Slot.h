#pragma once

#include "java/Type.h"

class IInventory;
class ItemStack;
class EntityPlayer;

// net.minecraft.src.Slot
class Slot
{
public:
	Slot(IInventory *iinventory, int_t i, int_t j, int_t k);
	virtual ~Slot() = default;

	void onSlotChange(ItemStack *currentStack, ItemStack *originalStack);
	virtual void onPickupFromSlot(ItemStack *itemstack);
	virtual void onPickupFromSlot(EntityPlayer *player, ItemStack *itemstack) { onPickupFromSlot(itemstack); }
	virtual bool canTakeStack(EntityPlayer *player) { return true; }
	virtual bool isItemValid(ItemStack *itemstack);
	virtual ItemStack *getStack();
	virtual bool getHasStack();
	virtual void putStack(ItemStack *itemstack);
	ItemStack *takeStack();
	virtual void onSlotChanged();
	virtual int_t getSlotStackLimit();
	// Sentinel returned by getBackgroundIconIndex() for the 1.16.5 offhand slot:
	// 1.5.2 /gui/items.png has no shield slot silhouette, so GuiContainer draws
	// the 16x16 Mojang 1.16.5 empty_armor_slot_shield outline procedurally.
	static constexpr int_t kOffhandBackgroundIcon = -2;
	virtual int_t getBackgroundIconIndex();
	virtual ItemStack *decrStackSize(int_t i);
	virtual bool isSlotInInventory(IInventory *inv, int_t slot) { return inv == inventory && slot == slotIndex; }
	int_t getSlotIndex() const { return slotIndex; }

	// Not in Java: Container::usesInventory() needs to know which IInventory a
	// slot is backed by so an open container can be closed before that inventory
	// (a TileEntity) is deleted. Java never had to ask -- the GC kept the object
	// alive for as long as the Slot referenced it.
	IInventory *getInventory() const { return inventory; }

protected:
	virtual void onCrafting(ItemStack *itemstack, int_t amount);
	virtual void onCrafting(ItemStack *itemstack);

private:
	const int_t slotIndex;
	IInventory * const inventory;

public:
	int_t slotNumber = 0;
	int_t xDisplayPosition;
	int_t yDisplayPosition;
};
