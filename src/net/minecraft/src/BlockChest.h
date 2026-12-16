#pragma once

#include "BlockContainer.h"
#include "java/Random.h"

class EntityLivingBase;
class EntityPlayer;
class IInventory;
class TileEntityChest;

// net.minecraft.src.BlockChest
class BlockChest : public BlockContainer
{
public:
	BlockChest(int_t i, int_t isTrapped = 0);

	bool isOpaqueCube() override;
	bool renderAsNormalBlock() override;
	int_t getRenderType() override;
	void onBlockAdded(World *world, int_t i, int_t j, int_t k) override;
	void onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving) override;
	void unifyAdjacentChests(World *world, int_t i, int_t j, int_t k);
	bool usesDefaultWorldTextureLookup() const override { return false; }
	int_t getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l) override;
	int_t getBlockTextureFromSide(int_t i) override;
	bool canPlaceBlockAt(World *world, int_t i, int_t j, int_t k) override;
	void onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l) override;
	void onBlockRemoval(World *world, int_t i, int_t j, int_t k) override;
	bool hasComparatorInputOverride() override;
	int_t getComparatorInputOverride(World *world, int_t i, int_t j, int_t k, int_t side) override;
	// Java 1.5.2 BlockChest.getInventory: resolves single or double chest
	// (InventoryLargeChest) and returns nullptr if blocked by a solid block or
	// sitting ocelot. Sets *outOwned=true when a new InventoryLargeChest was allocated.
	IInventory *getInventory(World *world, int_t i, int_t j, int_t k, bool *outOwned = nullptr);
	bool blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer) override;

	bool canProvidePower() override;
	int_t isProvidingWeakPower(IBlockAccess *world, int_t i, int_t j, int_t k, int_t side) override;
	int_t isProvidingStrongPower(IBlockAccess *world, int_t i, int_t j, int_t k, int_t side) override;

	const int_t isTrapped;

protected:
	TileEntity *getBlockEntity() override;

private:
	bool isThereANeighborChest(World *world, int_t i, int_t j, int_t k);
	static bool isOcelotBlockingChest(World *world, int_t i, int_t j, int_t k);
	static bool isOpaqueBlockId(int_t blockId);

	Random random;
};
