#pragma once

#include "BlockHalfSlab.h"

// net.minecraft.src.BlockWoodSlab
class BlockWoodSlab : public BlockHalfSlab
{
public:
	static const char *const woodType[6];
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

	BlockWoodSlab(int_t id, bool isDouble);

	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	int_t getBlockTextureFromSide(int_t side) override;
	// Java 1.7.10 BlockWoodSlab: acacia (4) and dark oak (5) slabs.
	bool usesBlocks164Meta(int_t metadata) const override { return (metadata & 7) == 4 || (metadata & 7) == 5; }
	int_t idDropped(int_t i, Random &random) override;
	std::string getFullSlabName(int_t metadata) override;

protected:
	ItemStack *createStackedBlock(int_t metadata) override;
};
