#pragma once

#include "Block.h"

// net.minecraft.src.BlockDirt, with the Java 1.7.10 metadata
// (net/minecraft/block/BlockDirt.java): 0 dirt, 1 coarse dirt (dirt picture),
// 2 podzol (its own top and side, cells of /blocks164.png).
class BlockDirt : public Block
{
public:
	BlockDirt(int_t i, int_t j);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	int_t getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t side) override;
	bool usesDefaultWorldTextureLookup() const override { return false; }
	bool usesBlocks164Meta(int_t metadata) const override { return metadata == 2; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override;
	ItemStack *createStackedBlock(int_t metadata) override;
};
