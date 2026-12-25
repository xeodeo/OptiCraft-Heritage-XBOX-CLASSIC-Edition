#include "BlockSapling.h"
#include "WorldGen1710.h"
#include "ItemStack.h"
#include "Blocks164.h"
#include "World.h"
#include "WorldGenTaiga2.h"
#include "WorldGenForest.h"
#include "WorldGenTrees.h"
#include "WorldGenBigTree.h"
#include "WorldGenHugeTrees.h"

BlockSapling::BlockSapling(int_t i, int_t j) : BlockFlower(i, j)
{
	float f = 0.4f;
	setBlockBounds(0.5f - f, 0.0f, 0.5f - f, 0.5f + f, f * 2.0f, 0.5f + f);
}

void BlockSapling::updateTick(World *world, int_t i, int_t j, int_t k, Random &random)
{
	if (world->multiplayerWorld) return;
	BlockFlower::updateTick(world, i, j, k, random);
	if (world->getBlockLightValue(i, j + 1, k) >= 9 && random.nextInt(7) == 0)
	{
		markOrGrowMarked(world, i, j, k, random);
	}
}

void BlockSapling::markOrGrowMarked(World *world, int_t i, int_t j, int_t k, Random &random)
{
	// Java 1.5.2 BlockSapling.java:30-39 - first growth marks bit 8, second actually grows the tree.
	int_t l = world->getBlockMetadata(i, j, k);
	if ((l & 8) == 0)
	{
		world->setBlockMetadataWithNotify(i, j, k, l | 8);
	}
	else
	{
		growTree(world, i, j, k, random);
	}
}

int_t BlockSapling::getBlockTextureFromSideAndMetadata(int_t i, int_t j)
{
	j &= 7;
	if (j == 4) return Blocks164::CELL_SAPLING_ACACIA;
	if (j == 5) return Blocks164::CELL_SAPLING_ROOFED_OAK;
	if (j == 1) return 63;
	if (j == 2) return 79;
	if (j == 3) return 30;
	return BlockFlower::getBlockTextureFromSideAndMetadata(i, j);
}

void BlockSapling::growTree(World *world, int_t i, int_t j, int_t k, Random &random)
{
	// Java 1.7.10 BlockSapling.func_149878_d (:58-157), with the 1.7.10 tree generators so a
	// sapling grows the same tree as on Java: 2x2 spruce -> mega pine, 2x2 jungle -> mega
	// jungle, acacia -> savanna tree, 2x2 dark oak -> canopy tree (a lone one never grows).
	const int_t metadata = world->getBlockMetadata(i, j, k) & 7;
	// The big/small oak roll happens first for every kind of sapling, as on Java.
	WorldGenerator *generator = random.nextInt(10) == 0
		? static_cast<WorldGenerator *>(new WorldGenBigTree(true, true))
		: static_cast<WorldGenerator *>(new WorldGenTrees1710(true));
	int_t offsetX = 0;
	int_t offsetZ = 0;
	bool huge = false;

	// Java's labelled break leaves var8/var9 at the matching corner (the 1.6.4 port's loop
	// stepped offsetX once more after the inner break and planted the tree one block off).
	auto findSquare = [&](int_t kind) -> bool
	{
		for (offsetX = 0; offsetX >= -1; --offsetX)
		{
			for (offsetZ = 0; offsetZ >= -1; --offsetZ)
			{
				if (isSameSapling(world, i + offsetX, j, k + offsetZ, kind) &&
				    isSameSapling(world, i + offsetX + 1, j, k + offsetZ, kind) &&
				    isSameSapling(world, i + offsetX, j, k + offsetZ + 1, kind) &&
				    isSameSapling(world, i + offsetX + 1, j, k + offsetZ + 1, kind))
					return true;
			}
		}
		offsetX = 0;
		offsetZ = 0;
		return false;
	};

	switch (metadata)
	{
	case 1:
		delete generator;
		if (findSquare(1))
		{
			// Java passes notify=false here (WorldGenMegaPineTree(false, ...)).
			generator = new WorldGenMegaPineTree1710(false, random.nextBoolean());
			huge = true;
		}
		else
			generator = new WorldGenTaiga2_1710(true);
		break;
	case 2:
		delete generator;
		generator = new WorldGenForest1710(true, false);
		break;
	case 3:
		delete generator;
		if (findSquare(3))
		{
			generator = new WorldGenMegaJungle1710(true, 10, 20, 3, 3);
			huge = true;
		}
		else
			generator = new WorldGenTrees1710(true, 4 + random.nextInt(7), 3, 3, false);
		break;
	case 4:
		delete generator;
		generator = new WorldGenSavannaTree1710(true);
		break;
	case 5:
		delete generator;
		generator = nullptr;
		if (!findSquare(5))
			return;
		generator = new WorldGenCanopyTree1710(true);
		huge = true;
		break;
	default:
		break;
	}

	// Flag 4 as on Java: the saplings are cleared without block updates around them.
	if (huge)
	{
		world->setBlock(i + offsetX, j, k + offsetZ, 0, 0, 4);
		world->setBlock(i + offsetX + 1, j, k + offsetZ, 0, 0, 4);
		world->setBlock(i + offsetX, j, k + offsetZ + 1, 0, 0, 4);
		world->setBlock(i + offsetX + 1, j, k + offsetZ + 1, 0, 0, 4);
	}
	else
	{
		world->setBlock(i, j, k, 0, 0, 4);
	}

	if (!generator->generate(world, random, i + offsetX, j, k + offsetZ))
	{
		if (huge)
		{
			world->setBlock(i + offsetX, j, k + offsetZ, blockID, metadata, 4);
			world->setBlock(i + offsetX + 1, j, k + offsetZ, blockID, metadata, 4);
			world->setBlock(i + offsetX, j, k + offsetZ + 1, blockID, metadata, 4);
			world->setBlock(i + offsetX + 1, j, k + offsetZ + 1, blockID, metadata, 4);
		}
		else
		{
			world->setBlock(i, j, k, blockID, metadata, 4);
		}
	}

	delete generator;
}

bool BlockSapling::isSameSapling(World *world, int_t i, int_t j, int_t k, int_t metadata)
{
	return world->getBlockId(i, j, k) == blockID && (world->getBlockMetadata(i, j, k) & 7) == metadata;
}

int_t BlockSapling::damageDropped(int_t i) { return i & 7; }

void BlockSapling::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	for (int_t i = 0; i < 6; ++i)
		list.push_back(new ItemStack(id, 1, i));
}
