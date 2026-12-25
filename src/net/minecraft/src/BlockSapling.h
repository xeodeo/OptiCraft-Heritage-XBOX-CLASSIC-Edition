#pragma once

#include "BlockFlower.h"

// net.minecraft.src.BlockSapling
class BlockSapling : public BlockFlower
{
public:
	BlockSapling(int_t i, int_t j);
	void updateTick(World *world, int_t i, int_t j, int_t k, Random &random) override;
	int_t getBlockTextureFromSideAndMetadata(int_t i, int_t j) override;
	// Java 1.7.10: type in bits 0-2 (4 acacia, 5 dark oak), growth stage bit 3.
	bool usesBlocks164Meta(int_t metadata) const override { return (metadata & 7) == 4 || (metadata & 7) == 5; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
	// Java 1.5.2 BlockSapling.java:30 - two-stage sapling growth (bit 8) shared by updateTick and bonemeal.
	void markOrGrowMarked(World *world, int_t i, int_t j, int_t k, Random &random);
	void growTree(World *world, int_t i, int_t j, int_t k, Random &random);
	bool isSameSapling(World *world, int_t i, int_t j, int_t k, int_t metadata);

protected:
	int_t damageDropped(int_t i) override;
};
