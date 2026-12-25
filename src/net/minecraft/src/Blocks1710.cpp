#include "Blocks1710.h"

#include "BiomeGenBase.h"
#include "BlockTallGrass.h"
#include "Blocks164.h"
#include "ColorizerFoliage.h"
#include "ColorizerGrass.h"
#include "Config.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "IBlockAccess.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "StatList.h"
#include "World.h"
#include "java/Arithmetic.h"

namespace
{
// Biome grass colour, smoothed over 3x3 like BlockTallGrass/BlockGrass here
// (OptiFine smooth biomes), with the 1.7.10 colour at that height.
int_t grassColourAt(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	if (!Config::isSmoothBiomes())
		return iblockaccess->getBiomeGenForCoords(i, k)->getBiomeGrassColor(i, j, k);
	int_t red = 0, green = 0, blue = 0;
	for (int_t dz = -1; dz <= 1; ++dz)
		for (int_t dx = -1; dx <= 1; ++dx)
		{
			const int_t color = iblockaccess->getBiomeGenForCoords(JavaArithmetic::intAdd(i, dx),
				JavaArithmetic::intAdd(k, dz))->getBiomeGrassColor(JavaArithmetic::intAdd(i, dx), j, JavaArithmetic::intAdd(k, dz));
			red += color >> 16 & 255;
			green += color >> 8 & 255;
			blue += color & 255;
		}
	return (red / 9 & 255) << 16 | (green / 9 & 255) << 8 | blue / 9 & 255;
}

void listMetas(int_t id, int_t count, std::vector<ItemStack *> &list)
{
	for (int_t i = 0; i < count; ++i)
		list.push_back(new ItemStack(id, 1, i));
}
}

// ------------------------------------------------------------------ red sand

BlockSand1710::BlockSand1710(int_t id, int_t texture) : BlockSand(id, texture)
{
}

int_t BlockSand1710::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	return metadata == 1 ? Blocks164::CELL_RED_SAND : blockIndexInTexture;
}

void BlockSand1710::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 2, list);
}

// --------------------------------------------------------------- red flower

BlockRedFlower1710::BlockRedFlower1710(int_t id, int_t texture) : BlockFlower(id, texture)
{
}

int_t BlockRedFlower1710::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	// Java keeps poppy as meta 0 with the (1.7-redrawn) flower_rose icon, which
	// stays in terrain.png cell 12; metas past 8 fall back to poppy
	// (field_149861_N[meta % length] wraps there; nothing places them).
	if (metadata >= 1 && metadata <= 8)
		return Blocks164::CELL_FLOWER_FIRST + metadata - 1;
	return blockIndexInTexture;
}

void BlockRedFlower1710::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 9, list);
}

// --------------------------------------------------------------------- log2

BlockNewLog::BlockNewLog(int_t id) : BlockLog(id)
{
	blockIndexInTexture = Blocks164::CELL_LOG_ACACIA;
}

const char *BlockNewLog::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

int_t BlockNewLog::idDropped(int_t metadata, Random &random)
{
	(void)metadata;
	(void)random;
	return blockID;
}

int_t BlockNewLog::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	// BlockRotatedPillar.getIcon: end grain on the two faces along the axis.
	const int_t axis = metadata & 12;
	const bool darkOak = (metadata & 3) == 1;
	if ((axis == 0 && (side == 0 || side == 1)) ||
	    (axis == 4 && (side == 4 || side == 5)) ||
	    (axis == 8 && (side == 2 || side == 3)))
		return darkOak ? Blocks164::CELL_LOG_BIG_OAK_TOP : Blocks164::CELL_LOG_ACACIA_TOP;
	return darkOak ? Blocks164::CELL_LOG_BIG_OAK : Blocks164::CELL_LOG_ACACIA;
}

void BlockNewLog::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 2, list);
}

// ------------------------------------------------------------------ leaves2

BlockNewLeaf::BlockNewLeaf(int_t id) : BlockLeaves(id, Blocks164::CELL_LEAVES_ACACIA)
{
}

const char *BlockNewLeaf::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

int_t BlockNewLeaf::getRenderColor(int_t metadata)
{
	(void)metadata;
	return ColorizerFoliage::getFoliageColorBasic();
}

int_t BlockNewLeaf::colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	(void)j;
	return biomeFoliageColor(iblockaccess, i, j, k);
}

int_t BlockNewLeaf::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	// field_150129_M[fast ? 1 : 0][type]: the opaque cell follows the fancy one.
	const int_t fancy = (metadata & 3) == 1 ? Blocks164::CELL_LEAVES_BIG_OAK : Blocks164::CELL_LEAVES_ACACIA;
	return graphicsLevel ? fancy : fancy + 1;
}

void BlockNewLeaf::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 2, list);
}

// --------------------------------------------------------------- packed ice

BlockPackedIce::BlockPackedIce(int_t id) : Block164Cube(id, Blocks164::CELL_PACKED_ICE, Material::ice)
{
	slipperiness = 0.98f;
}

// ------------------------------------------------------------ stained glass

BlockStainedGlass1710::BlockStainedGlass1710(int_t id)
	: BlockBreakable(id, Blocks164::CELL_STAINED_GLASS_FIRST, Material::glass, false)
{
}

const char *BlockStainedGlass1710::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

int_t BlockStainedGlass1710::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	return Blocks164::CELL_STAINED_GLASS_FIRST + (metadata & 15);
}

void BlockStainedGlass1710::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 16, list);
}

// ------------------------------------------------------- stained glass pane

BlockStainedGlassPane1710::BlockStainedGlassPane1710(int_t id)
	: BlockPane(id, Blocks164::CELL_STAINED_GLASS_FIRST, Blocks164::CELL_STAINED_PANE_TOP_FIRST, Material::glass, false)
{
}

const char *BlockStainedGlassPane1710::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

int_t BlockStainedGlassPane1710::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	return Blocks164::CELL_STAINED_GLASS_FIRST + (metadata & 15);
}

int_t BlockStainedGlassPane1710::getSideTextureForMeta(int_t metadata) const
{
	return Blocks164::CELL_STAINED_PANE_TOP_FIRST + (metadata & 15);
}

void BlockStainedGlassPane1710::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 16, list);
}

// ------------------------------------------------------------- double plant

BlockDoublePlant::BlockDoublePlant(int_t id) : BlockFlower(id, Blocks164::CELL_DOUBLE_PLANT_FIRST)
{
	// BlockDoublePlant.setBlockBoundsBasedOnState: a full cube for the outline.
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

const char *BlockDoublePlant::getTextureFile() const
{
	return Blocks164::ATLAS_FILE;
}

void BlockDoublePlant::setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	(void)iblockaccess; (void)i; (void)j; (void)k;
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

int_t BlockDoublePlant::typeAt(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	const int_t metadata = iblockaccess->getBlockMetadata(i, j, k);
	return !isTop(metadata) ? metadata & 7 : iblockaccess->getBlockMetadata(i, j - 1, k) & 7;
}

int_t BlockDoublePlant::halfTexture(bool top, int_t type)
{
	if (type < 0 || type > 5)
		type = 0;
	return Blocks164::CELL_DOUBLE_PLANT_FIRST + type * 2 + (top ? 1 : 0);
}

bool BlockDoublePlant::canPlaceBlockAt(World *world, int_t i, int_t j, int_t k)
{
	return BlockFlower::canPlaceBlockAt(world, i, j, k) && world->isAirBlock(i, j + 1, k);
}

bool BlockDoublePlant::canBlockStay(World *world, int_t i, int_t j, int_t k)
{
	const int_t metadata = world->getBlockMetadata(i, j, k);
	if (isTop(metadata))
		return world->getBlockId(i, j - 1, k) == blockID;
	return world->getBlockId(i, j + 1, k) == blockID && BlockFlower::canBlockStay(world, i, j, k);
}

void BlockDoublePlant::checkAndDrop(World *world, int_t i, int_t j, int_t k)
{
	// BlockDoublePlant.checkAndDropBlock: the lower half drops the item and
	// clears the upper one; flag 2 in Java = no neighbour update cascade here.
	if (canBlockStay(world, i, j, k))
		return;
	const int_t metadata = world->getBlockMetadata(i, j, k);
	if (!isTop(metadata))
	{
		dropBlockAsItem(world, i, j, k, metadata);
		if (world->getBlockId(i, j + 1, k) == blockID)
			world->setBlock(i, j + 1, k, 0);
	}
	world->setBlock(i, j, k, 0);
}

void BlockDoublePlant::onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l)
{
	(void)l;
	checkAndDrop(world, i, j, k);
}

void BlockDoublePlant::updateTick(World *world, int_t i, int_t j, int_t k, Random &random)
{
	(void)random;
	checkAndDrop(world, i, j, k);
}

int_t BlockDoublePlant::idDropped(int_t metadata, Random &random, int_t fortune)
{
	(void)random;
	(void)fortune;
	if (isTop(metadata))
		return 0;
	// Double tallgrass (2) and large fern (3) drop nothing without shears.
	const int_t type = typeOf(metadata);
	return type != 3 && type != 2 ? blockID : 0;
}

int_t BlockDoublePlant::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	(void)side;
	// BlockDoublePlant.getIcon(side, meta): break particles of the upper half
	// use the sunflower bottom, as in Java.
	return isTop(metadata) ? halfTexture(false, 0) : halfTexture(false, metadata & 7);
}

int_t BlockDoublePlant::colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	const int_t type = typeAt(iblockaccess, i, j, k);
	return type != 2 && type != 3 ? 0xffffff : grassColourAt(iblockaccess, i, j, k);
}

void BlockDoublePlant::onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving)
{
	// ItemBlock put the lower half with the item damage; add the upper one
	// (BlockDoublePlant.onBlockPlacedBy: 8 | facing, the facing is unused).
	const int_t facing = ((MathHelper::floor_double((double)(entityliving->rotationYaw * 4.0f / 360.0f) + 0.5) & 3) + 2) % 4;
	world->setBlockAndMetadataWithNotify(i, j + 1, k, blockID, 8 | facing);
}

bool BlockDoublePlant::shearGrass(World *world, int_t i, int_t j, int_t k, int_t metadata, EntityPlayer *player)
{
	// func_149886_b: shears give 2 grass (tallgrass 1) or 2 ferns (tallgrass 2).
	const int_t type = typeOf(metadata);
	if (type != 3 && type != 2)
		return false;
	player->addStat(StatList::mineBlockStatArray[blockID], 1);
	dropBlockAsItem_do(world, i, j, k, new ItemStack(Block::tallGrass->blockID, 2, type == 3 ? 2 : 1));
	return true;
}

void BlockDoublePlant::harvestBlock(World *world, EntityPlayer *player, int_t i, int_t j, int_t k, int_t metadata)
{
	ItemStack *held = player != nullptr ? player->getCurrentEquippedItem() : nullptr;
	if (world->multiplayerWorld || held == nullptr || held->itemID != Item::shears->shiftedIndex ||
	    isTop(metadata) || !shearGrass(world, i, j, k, metadata, player))
		BlockFlower::harvestBlock(world, player, i, j, k, metadata);
}

void BlockDoublePlant::onBlockHarvested(World *world, int_t x, int_t y, int_t z, int_t metadata, EntityPlayer *player)
{
	// Breaking either half takes the other one with it (onBlockHarvested).
	if (isTop(metadata))
	{
		if (world->getBlockId(x, y - 1, z) == blockID)
		{
			if (!player->capabilities.isCreativeMode)
			{
				const int_t below = world->getBlockMetadata(x, y - 1, z);
				const int_t type = typeOf(below);
				if (type != 3 && type != 2)
				{
					// world.func_147480_a(x, y - 1, z, true): break with drops.
					world->playAuxSFX(2001, x, y - 1, z, blockID + (below << 12));
					dropBlockAsItem(world, x, y - 1, z, below);
					world->setBlockWithNotify(x, y - 1, z, 0);
				}
				else
				{
					ItemStack *held = player->getCurrentEquippedItem();
					if (!world->multiplayerWorld && held != nullptr && held->itemID == Item::shears->shiftedIndex)
						shearGrass(world, x, y, z, below, player);
					world->setBlockWithNotify(x, y - 1, z, 0);
				}
			}
			else
			{
				world->setBlockWithNotify(x, y - 1, z, 0);
			}
		}
	}
	else if (player->capabilities.isCreativeMode && world->getBlockId(x, y + 1, z) == blockID)
	{
		world->setBlock(x, y + 1, z, 0);
	}
	BlockFlower::onBlockHarvested(world, x, y, z, metadata, player);
}

void BlockDoublePlant::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	listMetas(id, 6, list);
}

// -------------------------------------------------------------------- items

ItemColoured1710::ItemColoured1710(int id, Block *block) : ItemCloth(id), block1710(block)
{
}

int ItemColoured1710::getIconFromDamage(int damage)
{
	return block1710->getBlockTextureFromSideAndMetadata(2, damage);
}

ItemNewLeaves::ItemNewLeaves(int id, Block *block, const char *const *names, int count)
	: ItemMultiTextureTile(id, block, names, count), leafBlock(block)
{
}

int ItemNewLeaves::getColorFromDamage(int damage, int renderPass)
{
	(void)renderPass;
	return leafBlock->getRenderColor(damage);
}

ItemDoublePlant::ItemDoublePlant(int id, Block *block, const char *const *names, int count)
	: ItemMultiTextureTile(id, block, names, count)
{
}

int ItemDoublePlant::getIconFromDamage(int damage)
{
	return BlockDoublePlant::typeOf(damage) == 0 ? Blocks164::CELL_SUNFLOWER_FRONT
		: BlockDoublePlant::halfTexture(true, BlockDoublePlant::typeOf(damage));
}

int ItemDoublePlant::getColorFromDamage(int damage, int renderPass)
{
	(void)renderPass;
	const int type = BlockDoublePlant::typeOf(damage);
	return type != 2 && type != 3 ? 0xffffff : ColorizerGrass::getGrassColor(0.5, 1.0);
}
