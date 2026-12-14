#include "BlockMobSpawner.h"
#include "Material.h"
#include "TileEntityMobSpawner.h"
#include "World.h"

BlockMobSpawner::BlockMobSpawner(int_t i, int_t j) : BlockContainer(i, j, Material::rock)
{
}

TileEntity *BlockMobSpawner::getBlockEntity()
{
    return new TileEntityMobSpawner();
}

int_t BlockMobSpawner::idDropped(int_t i, Random &random) { return 0; }
int_t BlockMobSpawner::quantityDropped(Random &random)    { return 0; }

void BlockMobSpawner::dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k, int_t l, float f, int_t fortune)
{
    BlockContainer::dropBlockAsItemWithChance(world, i, j, k, l, f, fortune);
    // Java 1.5.2 BlockMobSpawner.java:29 - breaking a mob spawner drops 15-43 XP.
    int_t xp = 15 + world->rand.nextInt(15) + world->rand.nextInt(15);
    dropXpOnBlockBreak(world, i, j, k, xp);
}

bool  BlockMobSpawner::isOpaqueCube()                     { return false; }
