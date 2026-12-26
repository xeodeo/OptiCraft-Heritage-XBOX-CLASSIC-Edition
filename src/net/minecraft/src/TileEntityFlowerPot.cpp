#include "TileEntityFlowerPot.h"

#include "Block.h"
#include "BlockDeadBush.h"
#include "BlockFlower.h"
#include "BlockTallGrass.h"
#include "NBTTagCompound.h"
#include "World.h"

void TileEntityFlowerPot::plantForLegacyMeta(int_t meta, int_t &itemId, int_t &data)
{
	// Java 1.7.10 BlockFlowerPot.createNewTileEntity: the 1.4-1.6 metadata codes (12/13 = the
	// 1.7 saplings, written by nothing older but listed there too).
	Block *block = nullptr;
	data = 0;
	switch (meta)
	{
	case 1: block = Block::plantRed; break;
	case 2: block = Block::plantYellow; break;
	case 3: case 4: case 5: case 6: block = Block::sapling; data = meta - 3; break;
	case 7: block = Block::mushroomRed; break;
	case 8: block = Block::mushroomBrown; break;
	case 9: block = Block::cactus; break;
	case 10: block = Block::deadBush; break;
	case 11: block = Block::tallGrass; data = 2; break;
	case 12: case 13: block = Block::sapling; data = meta - 8; break;
	default: break;
	}
	itemId = block != nullptr ? block->blockID : 0;
}

void TileEntityFlowerPot::resolveFromWorld()
{
	if (resolved || worldObj == nullptr)
		return;
	plantForLegacyMeta(worldObj->getBlockMetadata(xCoord, yCoord, zCoord), flowerPotItem, flowerPotData);
	resolved = true;
}

void TileEntityFlowerPot::writeToNBT(NBTTagCompound *nbttagcompound)
{
	resolveFromWorld();
	TileEntity::writeToNBT(nbttagcompound);
	nbttagcompound->setInteger("Item", flowerPotItem);
	nbttagcompound->setInteger("Data", flowerPotData);
}

void TileEntityFlowerPot::readFromNBT(NBTTagCompound *nbttagcompound)
{
	TileEntity::readFromNBT(nbttagcompound);
	flowerPotItem = nbttagcompound->getInteger("Item");
	flowerPotData = nbttagcompound->getInteger("Data");
	resolved = true;
}

void TileEntityFlowerPot::setPlant(int_t itemId, int_t data)
{
	flowerPotItem = itemId;
	flowerPotData = data;
	resolved = true;
}

int_t TileEntityFlowerPot::getFlowerPotItem()
{
	resolveFromWorld();
	return flowerPotItem;
}

int_t TileEntityFlowerPot::getFlowerPotData()
{
	resolveFromWorld();
	return flowerPotData;
}
