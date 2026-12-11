#include "Slot.h"

#include "IInventory.h"
#include "ItemStack.h"

Slot::Slot(IInventory *iinventory, int_t i, int_t j, int_t k) :
	inventory(iinventory),
	slotIndex(i),
	xDisplayPosition(j),
	yDisplayPosition(k)
{
}

void Slot::onSlotChange(ItemStack *currentStack, ItemStack *originalStack)
{
	if(currentStack != nullptr && originalStack != nullptr && currentStack->itemID == originalStack->itemID)
	{
		int_t amount = originalStack->stackSize - currentStack->stackSize;
		if(amount > 0)
			onCrafting(currentStack, amount);
	}
}

void Slot::onCrafting(ItemStack *, int_t)
{
}

void Slot::onCrafting(ItemStack *)
{
}

void Slot::onPickupFromSlot(ItemStack *itemstack)
{
	onSlotChanged();
}

bool Slot::isItemValid(ItemStack *itemstack)
{
	return true;
}

ItemStack *Slot::getStack()
{
	return inventory->getStackInSlot(slotIndex);
}

bool Slot::getHasStack()
{
	return getStack() != nullptr;
}

void Slot::putStack(ItemStack *itemstack)
{
	inventory->setInventorySlotContents(slotIndex, itemstack);
	onSlotChanged();
}

ItemStack *Slot::takeStack()
{
	ItemStack *stack = inventory->getStackInSlotOnClosing(slotIndex);
	// Java empties a slot with putStack(null), which goes through
	// setInventorySlotContents. getStackInSlotOnClosing skips that, so the
	// craft grid never heard it went empty: shift-clicking (pad Y) the last
	// item out of the 2x2/3x3 left the old result in place to be taken
	// again (dupe, 11-12). The slot is already null here, so nothing is freed.
	inventory->setInventorySlotContents(slotIndex, nullptr);
	onSlotChanged();
	return stack;
}

void Slot::onSlotChanged()
{
	inventory->onInventoryChanged();
}

int_t Slot::getSlotStackLimit()
{
	return inventory->getInventoryStackLimit();
}

int_t Slot::getBackgroundIconIndex()
{
	return -1;
}

ItemStack *Slot::decrStackSize(int_t i)
{
	return inventory->decrStackSize(slotIndex, i);
}
