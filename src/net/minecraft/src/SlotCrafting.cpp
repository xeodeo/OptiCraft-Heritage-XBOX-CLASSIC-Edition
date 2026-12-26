#include "SlotCrafting.h"

#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "IInventory.h"
#include "ItemStack.h"
#include "Block.h"
#include "Item.h"
#include "AchievementList.h"
#include "ItemHoe.h"
#include "ItemPickaxe.h"
#include "ItemSword.h"

#include <algorithm>

SlotCrafting::SlotCrafting(EntityPlayer *entityplayer, IInventory *iinventory, IInventory *iinventory1, int_t i, int_t j, int_t k) :
	Slot(iinventory1, i, j, k),
	thePlayer(entityplayer),
	craftMatrix(iinventory)
{
}

bool SlotCrafting::isItemValid(ItemStack *itemstack)
{
	return false;
}

ItemStack *SlotCrafting::decrStackSize(int_t amount)
{
	if(getHasStack())
		removeCount += std::min(amount, getStack()->stackSize);
	return Slot::decrStackSize(amount);
}

void SlotCrafting::onCrafting(ItemStack *itemstack, int_t amount)
{
	removeCount += amount;
	onCrafting(itemstack);
}

void SlotCrafting::onCrafting(ItemStack *itemstack)
{
	itemstack->onCrafting(thePlayer->worldObj, thePlayer, removeCount);
	removeCount = 0;
	// Java 1.7.10 SlotCrafting.onCrafting:49-87: independent checks, and any pickaxe / hoe / sword
	// counts (1.6 only took the wooden ones; buildBetterPickaxe = any non-wooden pickaxe).
	const int_t id = itemstack->itemID;
	Item *item = id >= 0 && id < Item::ITEM_LIST_SIZE ? Item::itemsList[id] : nullptr;
	ItemPickaxe *pickaxe = dynamic_cast<ItemPickaxe *>(item);
	if (id == Block::workbench->blockID)
		thePlayer->addStat(AchievementList::buildWorkBench, 1);
	if (pickaxe != nullptr)
		thePlayer->addStat(AchievementList::buildPickaxe, 1);
	if (id == Block::stoneOvenIdle->blockID)
		thePlayer->addStat(AchievementList::buildFurnace, 1);
	if (dynamic_cast<ItemHoe *>(item) != nullptr)
		thePlayer->addStat(AchievementList::buildHoe, 1);
	if (id == Item::bread->shiftedIndex)
		thePlayer->addStat(AchievementList::makeBread, 1);
	if (id == Item::cake->shiftedIndex)
		thePlayer->addStat(AchievementList::bakeCake, 1);
	if (pickaxe != nullptr && pickaxe->getToolMaterial() != EnumToolMaterial::WOOD)
		thePlayer->addStat(AchievementList::buildBetterPickaxe, 1);
	if (dynamic_cast<ItemSword *>(item) != nullptr)
		thePlayer->addStat(AchievementList::buildSword, 1);
	if (id == Block::enchantmentTable->blockID)
		thePlayer->addStat(AchievementList::enchantments, 1);
	if (id == Block::bookShelf->blockID)
		thePlayer->addStat(AchievementList::bookcase, 1);
}

void SlotCrafting::onPickupFromSlot(ItemStack *itemstack)
{
	onCrafting(itemstack);

	for(int_t i = 0; i < craftMatrix->getSizeInventory(); ++i)
	{
		ItemStack *ingredient = craftMatrix->getStackInSlot(i);
		if(ingredient == nullptr)
			continue;

		Item *item = ingredient->getItem();
		const bool leavesCraftingGrid = item == nullptr || item->doesContainerItemLeaveCraftingGrid(ingredient);
		ItemStack *consumed = craftMatrix->decrStackSize(i, 1);

		if(item != nullptr && item->hasContainerItem())
		{
			ItemStack *container = new ItemStack(item->getContainerItem());
			if(!leavesCraftingGrid ||
			   !thePlayer->inventory->addItemStackToInventory(container))
			{
				if(craftMatrix->getStackInSlot(i) == nullptr)
				{
					craftMatrix->setInventorySlotContents(i, container);
					container = nullptr;
				}
				else
				{
					thePlayer->dropPlayerItem(container);
					container = nullptr;
				}
			}
			delete container;
		}

		delete consumed;
	}
}
