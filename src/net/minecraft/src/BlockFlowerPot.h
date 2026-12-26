#pragma once

#include "BlockContainer.h"

class ItemStack;
class TileEntityFlowerPot;
class IBlockAccess;

// net.minecraft.block.BlockFlowerPot (Java 1.7.10: a BlockContainer; the plant lives in a
// TileEntityFlowerPot instead of the metadata).
class BlockFlowerPot : public BlockContainer
{
public:
	explicit BlockFlowerPot(int_t id);

	void setBlockBoundsForItemRender() override;
	bool isOpaqueCube() override { return false; }
	int_t getRenderType() override { return 33; }
	bool renderAsNormalBlock() override { return false; }
	bool isFlowerPot() override { return true; }
	TileEntity *getBlockEntity() override;

	bool blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer) override;
	int_t idPicked(World *world, int_t i, int_t j, int_t k);
	int_t getDamageValue(World *world, int_t i, int_t j, int_t k);
	bool canPlaceBlockAt(World *world, int_t i, int_t j, int_t k) override;
	void onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l) override;
	void onBlockHarvested(World *world, int_t i, int_t j, int_t k, int_t metadata, EntityPlayer *entityplayer) override;
	void onBlockRemoval(World *world, int_t i, int_t j, int_t k) override;
	int_t idDropped(int_t metadata, Random &random) override;

	// Java 1.7.10 BlockFlowerPot.func_149928_a: what can be planted.
	static bool canHoldPlant(int_t blockId, int_t data);
	// Plant in the pot at (x,y,z) (item id 0 = empty), from the tile entity, or from the old
	// metadata code when there is none (pre-1.7 servers).
	static void getPlant(IBlockAccess *access, int_t x, int_t y, int_t z, int_t &itemId, int_t &data);

private:
	static TileEntityFlowerPot *getPot(World *world, int_t i, int_t j, int_t k);
};
