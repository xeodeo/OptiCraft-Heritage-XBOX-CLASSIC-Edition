#include "BlockFence.h"
#include "ItemLeash.h"

#include "AxisAlignedBB.h"
#include "IBlockAccess.h"
#include "Material.h"
#include "World.h"

BlockFence::BlockFence(int_t id, int_t texture) :
	Block(id, texture, Material::wood)
{
}

BlockFence::BlockFence(int_t id, int_t texture, Material *material) :
	Block(id, texture, material)
{
}

bool BlockFence::canPlaceBlockAt(World *world, int_t x, int_t y, int_t z)
{
	return Block::canPlaceBlockAt(world, x, y, z);
}

void BlockFence::getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *axisalignedbb, std::vector<AxisAlignedBB *> &arraylist)
{
	const bool north = canConnectFenceTo(world, x, y, z - 1);
	const bool south = canConnectFenceTo(world, x, y, z + 1);
	const bool west = canConnectFenceTo(world, x - 1, y, z);
	const bool east = canConnectFenceTo(world, x + 1, y, z);
	float f = 6.0f / 16.0f;
	float f1 = 10.0f / 16.0f;
	float f2 = 6.0f / 16.0f;
	float f3 = 10.0f / 16.0f;
	if (north) f2 = 0.0f;
	if (south) f3 = 1.0f;
	if (north || south)
	{
		setBlockBounds(f, 0.0f, f2, f1, 1.5f, f3);
		Block::getCollidingBoundingBoxes(world, x, y, z, axisalignedbb, arraylist);
	}
	f2 = 6.0f / 16.0f;
	f3 = 10.0f / 16.0f;
	if (west) f = 0.0f;
	if (east) f1 = 1.0f;
	if (west || east || (!north && !south))
	{
		setBlockBounds(f, 0.0f, f2, f1, 1.5f, f3);
		Block::getCollidingBoundingBoxes(world, x, y, z, axisalignedbb, arraylist);
	}
	if (north) f2 = 0.0f;
	if (south) f3 = 1.0f;
	setBlockBounds(f, 0.0f, f2, f1, 1.0f, f3);
}

AxisAlignedBB *BlockFence::getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z)
{
	const bool north = canConnectFenceTo(world, x, y, z - 1);
	const bool south = canConnectFenceTo(world, x, y, z + 1);
	const bool west = canConnectFenceTo(world, x - 1, y, z);
	const bool east = canConnectFenceTo(world, x + 1, y, z);
	float minX = 6.0f / 16.0f;
	float maxX = 10.0f / 16.0f;
	float minZ = 6.0f / 16.0f;
	float maxZ = 10.0f / 16.0f;
	if (north) minZ = 0.0f;
	if (south) maxZ = 1.0f;
	if (west) minX = 0.0f;
	if (east) maxX = 1.0f;
	return AxisAlignedBB::getBoundingBoxFromPool((float)x + minX, y, (float)z + minZ,
		(float)x + maxX, (float)y + 1.5f, (float)z + maxZ);
}

void BlockFence::setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z)
{
	const bool north = canConnectFenceTo(iblockaccess, x, y, z - 1);
	const bool south = canConnectFenceTo(iblockaccess, x, y, z + 1);
	const bool west = canConnectFenceTo(iblockaccess, x - 1, y, z);
	const bool east = canConnectFenceTo(iblockaccess, x + 1, y, z);
	float minX = 6.0f / 16.0f;
	float maxX = 10.0f / 16.0f;
	float minZ = 6.0f / 16.0f;
	float maxZ = 10.0f / 16.0f;
	if (north) minZ = 0.0f;
	if (south) maxZ = 1.0f;
	if (west) minX = 0.0f;
	if (east) maxX = 1.0f;
	setBlockBounds(minX, 0.0f, minZ, maxX, 1.0f, maxZ);
}

bool BlockFence::isOpaqueCube()
{
	return false;
}

bool BlockFence::renderAsNormalBlock()
{
	return false;
}

bool BlockFence::getBlocksMovement(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z)
{
	return false;
}

int_t BlockFence::getRenderType()
{
	return 11;
}

bool BlockFence::canConnectFenceTo(IBlockAccess *iblockaccess, int_t x, int_t y, int_t z)
{
	const int_t id = iblockaccess->getBlockId(x, y, z);
	if (id == blockID || (fenceGate != nullptr && id == fenceGate->blockID))
	{
		return true;
	}
	if (id <= 0 || id >= BLOCK_REGISTRY_SIZE)
	{
		return false;
	}
	Block *block = blocksList[id];
	return block != nullptr && block->blockMaterial->getIsTranslucent() && block->renderAsNormalBlock() && block->blockMaterial != Material::pumpkin;
}

bool BlockFence::isIdAFence(int_t blockId)
{
	return (Block::fence != nullptr && blockId == Block::fence->blockID) ||
	       (Block::netherFence != nullptr && blockId == Block::netherFence->blockID);
}

bool BlockFence::blockActivated(World *world, int_t x, int_t y, int_t z, EntityPlayer *entityplayer)
{
	// Java returns true on the client for every click, which in 1.6 also stopped blocks being
	// placed against fences. Here a click only counts when it ties something, so placing on
	// fences keeps working; in multiplayer the client just predicts it (the server ties).
	if (world->multiplayerWorld)
		return ItemLeash::hasLeashedMobsNear(entityplayer, world, x, y, z);
	return ItemLeash::tieLeashedMobsToFence(entityplayer, world, x, y, z);
}
