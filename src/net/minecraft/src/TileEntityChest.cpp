#include "TileEntityChest.h"

#include "Block.h"
#include "BlockChest.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "World.h"

TileEntityChest::TileEntityChest(int_t type)
	: adjacentChestChecked(false),
	  adjacentChestZNeg(nullptr),
	  adjacentChestXPos(nullptr),
	  adjacentChestXNeg(nullptr),
	  adjacentChestZPos(nullptr),
	  lidAngle(0.0f),
	  prevLidAngle(0.0f),
	  numUsingPlayers(0),
	  ticksSinceSync(0),
	  field_94046_i(type)
{
	for (int_t i = 0; i < 36; ++i)
		chestContents[i] = nullptr;
}

TileEntityChest::~TileEntityChest()
{
	for (int_t i = 0; i < 36; ++i)
	{
		delete chestContents[i];
		chestContents[i] = nullptr;
	}
}

int_t TileEntityChest::getSizeInventory()
{
	return 27;
}

ItemStack *TileEntityChest::getStackInSlot(int_t i)
{
	return i >= 0 && i < getSizeInventory() ? chestContents[i] : nullptr;
}

ItemStack *TileEntityChest::getStackInSlotOnClosing(int_t i)
{
	if (i < 0 || i >= getSizeInventory() || chestContents[i] == nullptr)
		return nullptr;

	ItemStack *stack = chestContents[i];
	chestContents[i] = nullptr;
	return stack;
}

ItemStack *TileEntityChest::decrStackSize(int_t i, int_t amount)
{
	if (i < 0 || i >= getSizeInventory() || chestContents[i] == nullptr)
		return nullptr;

	if (chestContents[i]->stackSize <= amount)
	{
		ItemStack *stack = chestContents[i];
		chestContents[i] = nullptr;
		onInventoryChanged();
		return stack;
	}

	ItemStack *stack = chestContents[i]->splitStack(amount);
	if (chestContents[i]->stackSize == 0)
	{
		delete chestContents[i];
		chestContents[i] = nullptr;
	}
	onInventoryChanged();
	return stack;
}

void TileEntityChest::setInventorySlotContents(int_t i, ItemStack *itemstack)
{
	if (i < 0 || i >= getSizeInventory())
	{
		delete itemstack;
		return;
	}

	if (chestContents[i] != itemstack)
		delete chestContents[i];
	chestContents[i] = itemstack;
	if (itemstack != nullptr && itemstack->stackSize > getInventoryStackLimit())
		itemstack->stackSize = getInventoryStackLimit();
	onInventoryChanged();
}

std::string TileEntityChest::getInvName()
{
	return isInvNameLocalized() ? customName : "container.chest";
}

bool TileEntityChest::isInvNameLocalized() const
{
	return !customName.empty();
}

void TileEntityChest::setCustomName(const std::string &name)
{
	customName = name;
}

void TileEntityChest::readFromNBT(NBTTagCompound *compound)
{
	TileEntity::readFromNBT(compound);
	for (int_t i = 0; i < 36; ++i)
	{
		delete chestContents[i];
		chestContents[i] = nullptr;
	}

	if (compound->hasKey("CustomName"))
	{
		customName = compound->getString("CustomName");
	}
	else
	{
		customName.clear();
	}

	NBTTagList *items = compound->getTagList("Items");
	for (int_t i = 0; i < items->tagCount(); ++i)
	{
		NBTTagCompound *itemTag = dynamic_cast<NBTTagCompound *>(items->tagAt(i));
		if (itemTag == nullptr)
			continue;
		int_t slot = itemTag->getByte("Slot") & 0xff;
		if (slot >= 0 && slot < getSizeInventory())
		{
			ItemStack *loaded = ItemStack::loadItemStackFromNBT(itemTag);
			delete chestContents[slot];
			chestContents[slot] = loaded;
		}
	}
}

void TileEntityChest::writeToNBT(NBTTagCompound *compound)
{
	TileEntity::writeToNBT(compound);
	NBTTagList *items = new NBTTagList();
	for (int_t i = 0; i < getSizeInventory(); ++i)
	{
		if (chestContents[i] == nullptr)
			continue;
		NBTTagCompound *itemTag = new NBTTagCompound();
		itemTag->setByte("Slot", (char)i);
		chestContents[i]->writeToNBT(itemTag);
		items->setTag(itemTag);
	}
	compound->setTag("Items", items);
	if (isInvNameLocalized())
	{
		compound->setString("CustomName", customName);
	}
}

int_t TileEntityChest::getInventoryStackLimit()
{
	return 64;
}

bool TileEntityChest::canInteractWith(EntityPlayer *player)
{
	if (worldObj == nullptr || worldObj->getBlockTileEntity(xCoord, yCoord, zCoord) != this)
		return false;
	return player->getDistanceSq((double)xCoord + 0.5, (double)yCoord + 0.5, (double)zCoord + 0.5) <= 64.0;
}

void TileEntityChest::updateContainingBlockInfo()
{
	TileEntity::updateContainingBlockInfo();
	adjacentChestChecked = false;
}

int_t TileEntityChest::func_98041_l()
{
	if (field_94046_i == -1)
	{
		if (worldObj == nullptr || dynamic_cast<BlockChest *>(getBlockType()) == nullptr)
			return 0;
		field_94046_i = static_cast<BlockChest *>(getBlockType())->isTrapped;
	}
	return field_94046_i;
}

bool TileEntityChest::func_94044_a(int_t x, int_t y, int_t z)
{
	if (worldObj == nullptr)
		return false;
	int_t id = worldObj->getBlockId(x, y, z);
	Block *b = (id >= 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
	return b != nullptr && dynamic_cast<BlockChest *>(b) != nullptr
		? (static_cast<BlockChest *>(b)->isTrapped == func_98041_l()) : false;
}

void TileEntityChest::checkForAdjacentChests()
{
	if (adjacentChestChecked || worldObj == nullptr)
		return;

	adjacentChestChecked = true;
	adjacentChestZNeg = nullptr;
	adjacentChestXPos = nullptr;
	adjacentChestXNeg = nullptr;
	adjacentChestZPos = nullptr;

	if (func_94044_a(xCoord - 1, yCoord, zCoord))
		adjacentChestXNeg = dynamic_cast<TileEntityChest *>(worldObj->getBlockTileEntity(xCoord - 1, yCoord, zCoord));
	if (func_94044_a(xCoord + 1, yCoord, zCoord))
		adjacentChestXPos = dynamic_cast<TileEntityChest *>(worldObj->getBlockTileEntity(xCoord + 1, yCoord, zCoord));
	if (func_94044_a(xCoord, yCoord, zCoord - 1))
		adjacentChestZNeg = dynamic_cast<TileEntityChest *>(worldObj->getBlockTileEntity(xCoord, yCoord, zCoord - 1));
	if (func_94044_a(xCoord, yCoord, zCoord + 1))
		adjacentChestZPos = dynamic_cast<TileEntityChest *>(worldObj->getBlockTileEntity(xCoord, yCoord, zCoord + 1));

	if (adjacentChestZNeg != nullptr)
		adjacentChestZNeg->updateContainingBlockInfo();
	if (adjacentChestZPos != nullptr)
		adjacentChestZPos->updateContainingBlockInfo();
	if (adjacentChestXPos != nullptr)
		adjacentChestXPos->updateContainingBlockInfo();
	if (adjacentChestXNeg != nullptr)
		adjacentChestXNeg->updateContainingBlockInfo();
}

void TileEntityChest::updateEntity()
{
	TileEntity::updateEntity();
	checkForAdjacentChests();
	if (worldObj == nullptr)
		return;

	++ticksSinceSync;
	if ((ticksSinceSync % 20) * 4 == 0)
		worldObj->playNoteAt(xCoord, yCoord, zCoord, 1, numUsingPlayers);

	prevLidAngle = lidAngle;
	const float speed = 0.1f;
	if (numUsingPlayers > 0 && lidAngle == 0.0f && adjacentChestZNeg == nullptr && adjacentChestXNeg == nullptr)
	{
		double soundX = (double)xCoord + 0.5;
		double soundZ = (double)zCoord + 0.5;
		if (adjacentChestZPos != nullptr)
			soundZ += 0.5;
		if (adjacentChestXPos != nullptr)
			soundX += 0.5;
		worldObj->playSoundEffect(soundX, (double)yCoord + 0.5, soundZ, "random.chestopen", 0.5f, worldObj->rand.nextFloat() * 0.1f + 0.9f);
	}

	if ((numUsingPlayers == 0 && lidAngle > 0.0f) || (numUsingPlayers > 0 && lidAngle < 1.0f))
	{
		float previous = lidAngle;
		lidAngle += numUsingPlayers > 0 ? speed : -speed;
		if (lidAngle > 1.0f)
			lidAngle = 1.0f;

		if (lidAngle < 0.5f && previous >= 0.5f && adjacentChestZNeg == nullptr && adjacentChestXNeg == nullptr)
		{
			double soundX = (double)xCoord + 0.5;
			double soundZ = (double)zCoord + 0.5;
			if (adjacentChestZPos != nullptr)
				soundZ += 0.5;
			if (adjacentChestXPos != nullptr)
				soundX += 0.5;
			worldObj->playSoundEffect(soundX, (double)yCoord + 0.5, soundZ, "random.chestclosed", 0.5f, worldObj->rand.nextFloat() * 0.1f + 0.9f);
		}
		if (lidAngle < 0.0f)
			lidAngle = 0.0f;
	}
}

void TileEntityChest::onTileEntityPowered(int_t eventId, int_t eventData)
{
	if (eventId == 1)
		numUsingPlayers = eventData;
}

void TileEntityChest::openChest()
{
	if (numUsingPlayers < 0)
		numUsingPlayers = 0;
	++numUsingPlayers;
	if (worldObj != nullptr)
	{
		worldObj->playNoteAt(xCoord, yCoord, zCoord, 1, numUsingPlayers);
		if (getBlockType() != nullptr)
		{
			worldObj->notifyBlocksOfNeighborChange(xCoord, yCoord, zCoord, getBlockType()->blockID);
			worldObj->notifyBlocksOfNeighborChange(xCoord, yCoord - 1, zCoord, getBlockType()->blockID);
		}
	}
}

void TileEntityChest::closeChest()
{
	if (getBlockType() != nullptr && dynamic_cast<BlockChest *>(getBlockType()) != nullptr)
	{
		--numUsingPlayers;
		if (worldObj != nullptr)
		{
			worldObj->playNoteAt(xCoord, yCoord, zCoord, 1, numUsingPlayers);
			worldObj->notifyBlocksOfNeighborChange(xCoord, yCoord, zCoord, getBlockType()->blockID);
			worldObj->notifyBlocksOfNeighborChange(xCoord, yCoord - 1, zCoord, getBlockType()->blockID);
		}
	}
}

void TileEntityChest::invalidate()
{
	updateContainingBlockInfo();
	checkForAdjacentChests();
	TileEntity::invalidate();
}
