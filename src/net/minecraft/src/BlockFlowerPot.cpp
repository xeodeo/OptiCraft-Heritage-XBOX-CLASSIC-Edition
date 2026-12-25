#include "BlockFlowerPot.h"
#include "Texture152Atlas.h"

#include "Block.h"
#include "BlockDeadBush.h"
#include "BlockFlower.h"
#include "BlockTallGrass.h"
#include "EntityPlayer.h"
#include "IBlockAccess.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "TileEntityFlowerPot.h"
#include "World.h"

BlockFlowerPot::BlockFlowerPot(int_t id)
	: BlockContainer(id, TEX152_BLOCK_ICON("flowerPot.png"), Material::circuits) // 1.5.2 icon: flowerPot.png
{
	setBlockBoundsForItemRender();
}

void BlockFlowerPot::setBlockBoundsForItemRender()
{
	const float size = 0.375f;
	const float half = size / 2.0f;
	setBlockBounds(0.5f - half, 0.0f, 0.5f - half, 0.5f + half, size, 0.5f + half);
}

TileEntity *BlockFlowerPot::getBlockEntity()
{
	return new TileEntityFlowerPot();
}

TileEntityFlowerPot *BlockFlowerPot::getPot(World *world, int_t i, int_t j, int_t k)
{
	return world != nullptr ? dynamic_cast<TileEntityFlowerPot *>(world->getBlockTileEntity(i, j, k)) : nullptr;
}

bool BlockFlowerPot::canHoldPlant(int_t blockId, int_t data)
{
	auto is = [blockId](Block *b) { return b != nullptr && b->blockID == blockId; };
	if (is(Block::plantYellow) || is(Block::plantRed) || is(Block::cactus) || is(Block::mushroomBrown) ||
		is(Block::mushroomRed) || is(Block::sapling) || is(Block::deadBush))
		return true;
	return is(Block::tallGrass) && data == 2;
}

void BlockFlowerPot::getPlant(IBlockAccess *access, int_t x, int_t y, int_t z, int_t &itemId, int_t &data)
{
	itemId = 0;
	data = 0;
	if (access == nullptr)
		return;
	if (TileEntityFlowerPot *pot = dynamic_cast<TileEntityFlowerPot *>(access->getBlockTileEntity(x, y, z)))
	{
		if (pot->isResolved())
		{
			itemId = pot->getFlowerPotItem();
			data = pot->getFlowerPotData();
			return;
		}
	}
	TileEntityFlowerPot::plantForLegacyMeta(access->getBlockMetadata(x, y, z), itemId, data);
}

bool BlockFlowerPot::blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer)
{
	// Java 1.7.10 BlockFlowerPot.onBlockActivated: only blocks (ItemBlock ids), into an empty pot.
	ItemStack *current = entityplayer->inventory->getCurrentItem();
	if (current == nullptr || current->itemID <= 0 || current->itemID >= 256)
		return false;
	TileEntityFlowerPot *pot = getPot(world, i, j, k);
	if (pot == nullptr || pot->getFlowerPotItem() != 0)
		return false;
	const int_t data = current->getItemDamage();
	if (!canHoldPlant(current->itemID, data))
		return false;
	pot->setPlant(current->itemID, data);
	pot->onInventoryChanged();
	// Java stores the plant data in the metadata too (setBlockMetadataWithNotify(..., data, 2)),
	// which also makes the chunk rebuild.
	world->setBlockMetadataWithNotify(i, j, k, data);
	world->markBlockNeedsUpdate(i, j, k);
	if (!entityplayer->capabilities.isCreativeMode && --current->stackSize <= 0)
		entityplayer->inventory->setInventorySlotContents(entityplayer->inventory->currentItem, nullptr);
	return true;
}

int_t BlockFlowerPot::idPicked(World *world, int_t i, int_t j, int_t k)
{
	int_t itemId = 0, data = 0;
	getPlant(world, i, j, k, itemId, data);
	if (itemId != 0)
		return itemId;
	return Item::flowerPot != nullptr ? Item::flowerPot->shiftedIndex : 390;
}

int_t BlockFlowerPot::getDamageValue(World *world, int_t i, int_t j, int_t k)
{
	int_t itemId = 0, data = 0;
	getPlant(world, i, j, k, itemId, data);
	return itemId != 0 ? data : 0;
}

bool BlockFlowerPot::canPlaceBlockAt(World *world, int_t i, int_t j, int_t k)
{
	return Block::canPlaceBlockAt(world, i, j, k) && world->doesBlockHaveSolidTopSurface(i, j - 1, k);
}

void BlockFlowerPot::onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l)
{
	(void)l;
	if (!world->doesBlockHaveSolidTopSurface(i, j - 1, k))
	{
		dropBlockAsItem(world, i, j, k, world->getBlockMetadata(i, j, k), 0);
		world->setBlockWithNotify(i, j, k, 0);
	}
}

void BlockFlowerPot::onBlockHarvested(World *world, int_t i, int_t j, int_t k, int_t metadata, EntityPlayer *entityplayer)
{
	BlockContainer::onBlockHarvested(world, i, j, k, metadata, entityplayer);
	// Java 1.7.10: breaking a pot in creative empties it first, so the plant is not dropped.
	if (entityplayer != nullptr && entityplayer->capabilities.isCreativeMode)
		if (TileEntityFlowerPot *pot = getPot(world, i, j, k))
			pot->setPlant(0, 0);
}

void BlockFlowerPot::onBlockRemoval(World *world, int_t i, int_t j, int_t k)
{
	// Java 1.7.10 BlockFlowerPot.breakBlock: drop the plant before the tile entity goes.
	if (!world->multiplayerWorld)
	{
		TileEntityFlowerPot *pot = getPot(world, i, j, k);
		if (pot != nullptr && pot->getFlowerPotItem() != 0)
			dropBlockAsItem_do(world, i, j, k, new ItemStack(pot->getFlowerPotItem(), 1, pot->getFlowerPotData()));
	}
	BlockContainer::onBlockRemoval(world, i, j, k);
}

int_t BlockFlowerPot::idDropped(int_t metadata, Random &random)
{
	(void)metadata;
	(void)random;
	return Item::flowerPot != nullptr ? Item::flowerPot->shiftedIndex : 390;
}
