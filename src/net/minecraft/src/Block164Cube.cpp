#include "Block164Cube.h"

#include "AxisAlignedBB.h"
#include "Blocks164.h"
#include "IBlockAccess.h"
#include "ItemStack.h"
#include "Material.h"
#include "World.h"

Block164Cube::Block164Cube(int_t id, int_t cell, Material *material) : Block(id, cell, material)
{
}

const char *Block164Cube::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

// ---------------------------------------------------------------- stained clay

BlockStainedClay::BlockStainedClay(int_t id)
	: Block164Cube(id, Blocks164::CELL_STAINED_CLAY_FIRST, Material::rock)
{
}

int_t BlockStainedClay::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	// Java: iconArray[meta % 16]; the atlas keeps the cells in metadata order.
	return Blocks164::CELL_STAINED_CLAY_FIRST + (metadata & 15);
}

int_t BlockStainedClay::damageDropped(int_t metadata)
{
	return metadata;
}

void BlockStainedClay::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	for (int_t i = 0; i < 16; ++i)
		list.push_back(new ItemStack(id, 1, i));
}

// ------------------------------------------------------------------- hay bale

BlockHay::BlockHay(int_t id) : Block164Cube(id, Blocks164::CELL_HAY_SIDE, Material::grassMaterial)
{
}

void BlockHay::onBlockPlaced(World *world, int_t i, int_t j, int_t k, int_t side)
{
	// Java 1.6.4 BlockRotatedPillar.onBlockPlaced: keep the item's low bits,
	// add the axis of the clicked face (same as our BlockLog).
	const int_t type = world->getBlockMetadata(i, j, k) & 3;
	int_t axis = 0;
	if (side == 2 || side == 3)
		axis = 8;
	else if (side == 4 || side == 5)
		axis = 4;
	world->setBlockMetadataWithNotify(i, j, k, type | axis);
}

int_t BlockHay::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	// Java 1.6.4 BlockRotatedPillar.getIcon: the end (top) icon on the two
	// faces along the axis, the side icon elsewhere; axis 12 is side all round.
	const int_t axis = metadata & 12;
	if ((axis == 0 && (side == 0 || side == 1)) ||
	    (axis == 4 && (side == 4 || side == 5)) ||
	    (axis == 8 && (side == 2 || side == 3)))
		return Blocks164::CELL_HAY_TOP;
	return Blocks164::CELL_HAY_SIDE;
}

int_t BlockHay::damageDropped(int_t metadata)
{
	return metadata & 3;
}

ItemStack *BlockHay::createStackedBlock(int_t metadata)
{
	return new ItemStack(blockID, 1, metadata & 3);
}

// --------------------------------------------------------------------- carpet

BlockCarpet::BlockCarpet(int_t id) : Block(id, Material::carpet)
{
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.0625f, 1.0f);
	setTickRandomly(true);
}

int_t BlockCarpet::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	// Java 1.6.4: Block.cloth.getIcon(side, meta), the wool cells of terrain.png.
	return Block::cloth->getBlockTextureFromSideAndMetadata(side, metadata);
}

AxisAlignedBB *BlockCarpet::getCollisionBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k)
{
	(void)world;
	// Java 1.6.4 returns a box of height 0 * 1/16: entities walk through the
	// carpet's thickness as if it were the floor below.
	return AxisAlignedBB::getBoundingBoxFromPool((double)i + minX, (double)j + minY, (double)k + minZ,
	                                             (double)i + maxX, (double)j, (double)k + maxZ);
}

void BlockCarpet::setBlockBoundsForItemRender()
{
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.0625f, 1.0f);
}

void BlockCarpet::setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	(void)iblockaccess; (void)i; (void)j; (void)k;
	// Java func_111047_d(meta): always 1/16 in 1.6.4 (the layer count is 0).
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.0625f, 1.0f);
}

bool BlockCarpet::canPlaceBlockAt(World *world, int_t i, int_t j, int_t k)
{
	return Block::canPlaceBlockAt(world, i, j, k) && canBlockStay(world, i, j, k);
}

void BlockCarpet::onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l)
{
	(void)l;
	if (!canBlockStay(world, i, j, k))
	{
		dropBlockAsItem(world, i, j, k, world->getBlockMetadata(i, j, k));
		world->setBlockWithNotify(i, j, k, 0);
	}
}

bool BlockCarpet::canBlockStay(World *world, int_t i, int_t j, int_t k)
{
	// Java 1.6.4: any block below will do (even a torch or another carpet).
	return !world->isAirBlock(i, j - 1, k);
}

bool BlockCarpet::shouldSideBeRendered(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t side)
{
	// The top is 15/16 below the next block, so it is always drawn.
	return side == 1 ? true : Block::shouldSideBeRendered(iblockaccess, i, j, k, side);
}

int_t BlockCarpet::damageDropped(int_t metadata)
{
	return metadata;
}

void BlockCarpet::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	for (int_t i = 0; i < 16; ++i)
		list.push_back(new ItemStack(id, 1, i));
}
