#include "BlockDirt.h"

#include "BlockGrass.h"
#include "Blocks164.h"
#include "IBlockAccess.h"
#include "ItemStack.h"
#include "Material.h"

BlockDirt::BlockDirt(int_t i, int_t j) : Block(i, j, Material::ground)
{
}

int_t BlockDirt::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	// BlockDirt.getIcon(side, meta) 1.7.10:21-33. Podzol draws every face from
	// /blocks164.png (its bottom is the dirt copy there), so the item cube binds
	// one texture.
	if (metadata == 2)
	{
		if (side == 1)
			return Blocks164::CELL_PODZOL_TOP;
		return side != 0 ? Blocks164::CELL_PODZOL_SIDE : Blocks164::CELL_DIRT;
	}
	return blockIndexInTexture;
}

int_t BlockDirt::getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t side)
{
	// BlockDirt.getIcon(world, ...) 1.7.10:36-55: podzol under snow shows the
	// snowy grass side; under dirt or grass, plain dirt.
	const int_t metadata = iblockaccess->getBlockMetadata(i, j, k);
	if (metadata != 2)
		return blockIndexInTexture;
	if (side == 1)
		return Blocks164::CELL_PODZOL_TOP;
	if (side == 0)
		return Blocks164::CELL_DIRT;
	Material *above = iblockaccess->getBlockMaterial(i, j + 1, k);
	if (above == Material::snow || above == Material::builtSnow)
		return Blocks164::CELL_GRASS_SIDE_SNOWED;
	const int_t aboveId = iblockaccess->getBlockId(i, j + 1, k);
	if (aboveId != Block::dirt->blockID && aboveId != Block::grass->blockID)
		return Blocks164::CELL_PODZOL_SIDE;
	return Blocks164::CELL_DIRT;
}

int_t BlockDirt::damageDropped(int_t metadata)
{
	// 1.7.10 drops plain dirt for every type (coarse dirt kept its type only in 1.8).
	(void)metadata;
	return 0;
}

ItemStack *BlockDirt::createStackedBlock(int_t metadata)
{
	// Silk touch: coarse dirt gives dirt, podzol gives podzol (createStackedBlock).
	return new ItemStack(blockID, 1, metadata == 1 ? 0 : metadata);
}

void BlockDirt::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	list.push_back(new ItemStack(id, 1, 0));
	list.push_back(new ItemStack(id, 1, 2));
}
