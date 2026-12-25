#include "BlockWood.h"
#include "ItemStack.h"

#include "Material.h"
#include "Blocks164.h"

BlockWood::BlockWood(int_t id) :
	Block(id, 4, Material::wood)
{
}

int_t BlockWood::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
	switch (metadata)
	{
	case 1: return 198;
	case 2: return 214;
	case 3: return 199;
	case 4: return Blocks164::CELL_PLANKS_ACACIA;
	case 5: return Blocks164::CELL_PLANKS_BIG_OAK;
	default: return 4;
	}
}

int_t BlockWood::damageDropped(int_t metadata)
{
	return metadata;
}

void BlockWood::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	for (int_t i = 0; i < 6; ++i)
		list.push_back(new ItemStack(id, 1, i));
}
