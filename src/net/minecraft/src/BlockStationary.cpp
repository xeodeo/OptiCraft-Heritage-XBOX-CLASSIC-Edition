#include "BlockStationary.h"
#include "Material.h"
#include "World.h"
#include "Block.h"
#include "BlockFire.h"
#include "NewFeatures.h"
#include "platform/Log.h"
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
// Log builds: name the block lava set on fire. Every fire is a full light
// flood on the Xbox, so a Nether block that should be fireproof shows here.
#define LAVA_FIRE_LOG(world, x, y, z, what) \
	MC_LOG_INFO("world", "lava fire at %d %d %d (%s) below=%d\n", (int)(x), (int)(y), (int)(z), what, \
	            (int)(world)->getBlockId((x), (y) - 1, (z)))
#else
#define LAVA_FIRE_LOG(world, x, y, z, what) ((void)0)
#endif

BlockStationary::BlockStationary(int_t i, Material *material) : BlockFluid(i, material)
{
	setTickOnLoad(false);
	if (material == Material::lava)
	{
		setTickOnLoad(true);
	}
}

void BlockStationary::onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l)
{
	BlockFluid::onNeighborBlockChange(world, i, j, k, l);
	if (world->getBlockId(i, j, k) == blockID)
	{
		getLiquidMaterial(world, i, j, k);
	}
}

void BlockStationary::getLiquidMaterial(World *world, int_t i, int_t j, int_t k)
{
	int_t l = world->getBlockMetadata(i, j, k);
	world->editingBlocks = true;
	world->setBlockAndMetadata(i, j, k, blockID - 1, l);
	world->markBlocksDirty(i, j, k, i, j, k);
	world->scheduleBlockUpdate(i, j, k, blockID - 1, tickRate());
	world->editingBlocks = false;
}

void BlockStationary::updateTick(World *world, int_t i, int_t j, int_t k, Random &random)
{
	if (blockMaterial != Material::lava)
		return;

	int_t attempts = random.nextInt(3);
	int_t attempt = 0;
	while (true)
	{
		if (attempt >= attempts)
		{
			if (attempts == 0)
			{
				int_t baseX = i;
				int_t baseZ = k;
				for (int_t lateralAttempt = 0; lateralAttempt < 3; ++lateralAttempt)
				{
					i = baseX + random.nextInt(3) - 1;
					k = baseZ + random.nextInt(3) - 1;
					if (!world->blockExists(i, j, k))
						return;
					if (world->isAirBlock(i, j + 1, k) && getIsStationary(world, i, j, k))
					{
						LAVA_FIRE_LOG(world, i, j + 1, k, "side");
						world->setBlockWithNotify(i, j + 1, k, Block::fire->blockID);
					}
				}
			}
			break;
		}

		i += random.nextInt(3) - 1;
		++j;
		k += random.nextInt(3) - 1;
		// 1.16.5 LavaFluid.randomTick: "if (!level.isLoaded(pos)) return". Our
		// getBlockId loads (or generates) a missing chunk, so lava on a chunk
		// edge paid a chunk load inside the random tick (50-100 ms on the Xbox).
		if (!world->blockExists(i, j, k))
			return;
		int_t blockId = world->getBlockId(i, j, k);
		if (blockId == 0)
		{
			if (getIsStationary(world, i - 1, j, k) || getIsStationary(world, i + 1, j, k) ||
			    getIsStationary(world, i, j, k - 1) || getIsStationary(world, i, j, k + 1) ||
			    getIsStationary(world, i, j - 1, k) || getIsStationary(world, i, j + 1, k))
			{
				LAVA_FIRE_LOG(world, i, j, k, "up");
				world->setBlockWithNotify(i, j, k, Block::fire->blockID);
				return;
			}
		}
		else if (Block::blocksList[blockId]->blockMaterial->blocksMovement())
		{
			return;
		}

		++attempt;
	}
}

bool BlockStationary::getIsStationary(World *world, int_t i, int_t j, int_t k)
{
	// 1.16.5 LavaFluid.isFlammable: "!level.hasChunkAt(pos) -> false".
	if (!world->blockExists(i, j, k))
		return false;
	// 1.16.5 LavaBlock.isFlammable -> material.isFlammable(): the Nether woods
	// and plants are fireproof there. Without this, lava next to a crimson
	// forest lit a fire every few ticks, and each fire is a full light flood
	// (40-75 ms per tick on the Xbox, measured 07-12).
	if (!world->getBlockMaterial(i, j, k)->getBurning())
		return false;
	return !NewFeatures::isFireproof1165(world->getBlockId(i, j, k));
}

bool BlockStationary::getBlocksMovement(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	(void)iblockaccess;
	(void)i;
	(void)j;
	(void)k;
	return blockMaterial != Material::lava;
}
