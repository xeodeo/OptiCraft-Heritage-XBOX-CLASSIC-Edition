#pragma once

#include "Block.h"

class AxisAlignedBB;

// net.minecraft.src.BlockFence
class BlockFence : public Block
{
public:
	BlockFence(int_t id, int_t texture);
	BlockFence(int_t id, int_t texture, Material *material);

	bool canPlaceBlockAt(World *world, int_t x, int_t y, int_t z) override;
	void getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *axisalignedbb, std::vector<AxisAlignedBB *> &arraylist) override;
	AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z) override;
	void setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z) override;
	bool isOpaqueCube() override;
	bool renderAsNormalBlock() override;
	bool getBlocksMovement(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z) override;
	int_t getRenderType() override;
	// Java 1.6.4 BlockFence.onBlockActivated: ties the player's leashed mobs to the post.
	bool blockActivated(World *world, int_t x, int_t y, int_t z, EntityPlayer *entityplayer) override;
	bool canConnectFenceTo(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z);
	static bool isIdAFence(int_t blockId);
};
