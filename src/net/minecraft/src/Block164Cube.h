#pragma once

#include "Block.h"

// Java 1.6.4 plain cubes whose icon lives in /blocks164.png (see Blocks164.h):
// hardened clay (172) and the block of coal (173) are a bare `new Block(...)`
// in Java 1.6.4 Block.java; here the subclass only changes the texture file.
class Block164Cube : public Block
{
public:
	Block164Cube(int_t id, int_t cell, Material *material);
	const char *getTextureFile() const override;
};

// Java 1.6.4 BlockColored (id 159, "clayHardenedStained"): 16 colours by
// metadata, cell = metadata in /blocks164.png, drops its own colour.
class BlockStainedClay : public Block164Cube
{
public:
	explicit BlockStainedClay(int_t id);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override;
};

// Java 1.6.4 BlockHay (id 170) / BlockRotatedPillar: render type 31 like the
// logs, axis in metadata bits 2-3 (0 up, 4 east-west, 8 north-south) taken
// from the clicked face. 1.6.4 has no reduced fall damage on hay (that is 1.10).
class BlockHay : public Block164Cube
{
public:
	explicit BlockHay(int_t id);
	int_t getRenderType() override { return 31; }
	void onBlockPlaced(World *world, int_t i, int_t j, int_t k, int_t side) override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;

protected:
	int_t damageDropped(int_t metadata) override;
	ItemStack *createStackedBlock(int_t metadata) override;
};

// Java 1.6.4 BlockCarpet (id 171): 1/16 tall, wool icons, needs a non-air
// block below (drops itself otherwise), no collision height.
class BlockCarpet : public Block
{
public:
	explicit BlockCarpet(int_t id);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k) override;
	bool isOpaqueCube() override { return false; }
	bool renderAsNormalBlock() override { return false; }
	void setBlockBoundsForItemRender() override;
	void setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k) override;
	bool canPlaceBlockAt(World *world, int_t i, int_t j, int_t k) override;
	void onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l) override;
	bool canBlockStay(World *world, int_t i, int_t j, int_t k) override;
	bool shouldSideBeRendered(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t side) override;
	bool usesDefaultFaceCulling() const override { return false; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override;
};
