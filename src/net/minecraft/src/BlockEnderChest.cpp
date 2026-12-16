#include "BlockEnderChest.h"
#include "EntityPiglin.h"

#include "Block.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "InventoryEnderChest.h"
#include "Material.h"
#include "MathHelper.h"
#include "TileEntityEnderChest.h"
#include "World.h"

BlockEnderChest::BlockEnderChest(int_t id)
	: BlockContainer(id, Material::rock)
{
	blockIndexInTexture = 37; // obsidian, matching Java 1.5.2 break particles
	setBlockBounds(0.0625f, 0.0f, 0.0625f, 0.9375f, 0.875f, 0.9375f);
}

int_t BlockEnderChest::idDropped(int_t metadata, Random &random)
{
	(void)metadata;
	(void)random;
	return Block::obsidian != nullptr ? Block::obsidian->blockID : 49;
}

void BlockEnderChest::onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving)
{
	byte_t side = 0;
	const int_t rot = MathHelper::floor_double((double)(entityliving->rotationYaw * 4.0f / 360.0f) + 0.5) & 3;
	if (rot == 0) side = 2;
	if (rot == 1) side = 5;
	if (rot == 2) side = 3;
	if (rot == 3) side = 4;
	world->setBlockMetadataWithNotify(i, j, k, side);
}

bool BlockEnderChest::blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer)
{
	if (entityplayer == nullptr)
	{
		return true;
	}
	InventoryEnderChest *enderInv = entityplayer->getInventoryEnderChest();
	TileEntity *te = world->getBlockTileEntity(i, j, k);
	TileEntityEnderChest *chest = dynamic_cast<TileEntityEnderChest *>(te);
	if (enderInv != nullptr && chest != nullptr)
	{
		if (world->isBlockNormalCube(i, j + 1, k))
		{
			return true;
		}
		if (world->multiplayerWorld)
		{
			return true;
		}
		enderInv->setAssociatedChest(chest);
		entityplayer->displayGUIChest(enderInv);
		// from Mojang 1.16.5 EnderChestBlock.use (NewFeatures worlds only).
		PiglinAi::angerNearbyPiglins(entityplayer, true);
		return true;
	}
	return true;
}

TileEntity *BlockEnderChest::createNewTileEntity(World *world)
{
	(void)world;
	return new TileEntityEnderChest();
}
