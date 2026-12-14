#pragma once

#include "TileEntity.h"
#include "Hopper.h"
#include "IInventory.h"
#include <string>

class ItemStack;
class EntityItem;

// RAII wrapper for inventories resolved by TileEntityHopper::acquireInventoryAtLocation.
// WHY: Java's BlockChest.getInventory() allocates a temporary InventoryLargeChest for
// double chests and relies on GC. On 64 MB consoles, freeing owned wrappers on scope
// exit prevents per-tick leaks while leaving TileEntity/Entity pointers unowned.
struct HopperInventoryHandle
{
	IInventory *inv = nullptr;
	bool owned = false;

	HopperInventoryHandle() = default;
	HopperInventoryHandle(IInventory *inventory, bool takeOwnership)
		: inv(inventory), owned(takeOwnership) {}
	~HopperInventoryHandle()
	{
		if (owned)
			delete inv;
	}
	HopperInventoryHandle(const HopperInventoryHandle &) = delete;
	HopperInventoryHandle &operator=(const HopperInventoryHandle &) = delete;
	HopperInventoryHandle(HopperInventoryHandle &&other) noexcept
		: inv(other.inv), owned(other.owned)
	{
		other.inv = nullptr;
		other.owned = false;
	}
	HopperInventoryHandle &operator=(HopperInventoryHandle &&other) noexcept
	{
		if (this != &other)
		{
			if (owned)
				delete inv;
			inv = other.inv;
			owned = other.owned;
			other.inv = nullptr;
			other.owned = false;
		}
		return *this;
	}

	IInventory *get() const { return inv; }
	explicit operator bool() const { return inv != nullptr; }
};

// net.minecraft.src.TileEntityHopper
class TileEntityHopper : public TileEntity, public Hopper, public IInventory
{
private:
	ItemStack *hopperItemStacks[5];
	std::string inventoryName;
	int_t transferCooldown = -1;

public:
	TileEntityHopper();
	~TileEntityHopper() override;

	void readFromNBT(NBTTagCompound *nbttagcompound) override;
	void writeToNBT(NBTTagCompound *nbttagcompound) override;

	int_t getSizeInventory() override;
	ItemStack *getStackInSlot(int_t i) override;
	ItemStack *decrStackSize(int_t i, int_t j) override;
	ItemStack *getStackInSlotOnClosing(int_t i) override;
	void setInventorySlotContents(int_t i, ItemStack *itemstack) override;
	std::string getInvName() override;
	int_t getInventoryStackLimit() override;
	void onInventoryChanged() override;
	bool canInteractWith(EntityPlayer *entityplayer) override;
	void openChest() override {}
	void closeChest() override {}
	void updateEntity() override;

	World *getWorldObj() override;
	double getXPos() override;
	double getYPos() override;
	double getZPos() override;
	IInventory *getHopperInventory() override { return this; }

	void setTransferCooldown(int_t cooldown);
	bool isCoolingDown() const;
	bool func_98045_j();

	bool isInvNameLocalized() const override;
	void setInventoryName(const std::string &name);

	static bool suckItemsIntoHopper(Hopper *hopper);
	static bool func_96114_a(IInventory *inv, EntityItem *entityItem);
	static ItemStack *insertStack(IInventory *inv, ItemStack *stack, int_t side);
	static HopperInventoryHandle acquireInventoryAtLocation(World *world, double x, double y, double z);
	static HopperInventoryHandle acquireInventoryAboveHopper(Hopper *hopper);
	static IInventory *getInventoryAtLocation(World *world, double x, double y, double z);
	static IInventory *getInventoryAboveHopper(Hopper *hopper);
	static EntityItem *func_96119_a(World *world, double x, double y, double z);

private:
	bool insertItemToInventory();
	HopperInventoryHandle getOutputInventory();
	static bool func_102012_a(Hopper *hopper, IInventory *inv, int_t slot, int_t side);
	static bool func_102015_a(IInventory *inv, ItemStack *stack, int_t slot, int_t side);
	static bool canExtractItemFromInventory(IInventory *inv, ItemStack *stack, int_t slot, int_t side);
	static ItemStack *func_102014_c(IInventory *inv, ItemStack *stack, int_t slot, int_t side);
	static bool areItemStacksEqualItem(ItemStack *a, ItemStack *b);
};
