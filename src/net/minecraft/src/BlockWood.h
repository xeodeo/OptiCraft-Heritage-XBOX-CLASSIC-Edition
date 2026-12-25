#pragma once

#include "Block.h"

// net.minecraft.src.BlockWood
class BlockWood : public Block
{
public:
	explicit BlockWood(int_t id);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	// Java 1.7.10 BlockWood: acacia (4) and dark oak (5) planks.
	bool usesBlocks164Meta(int_t metadata) const override { return metadata == 4 || metadata == 5; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override;
};
