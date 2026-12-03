#include "NewFeatureStairs.h"

#include "Block.h"
#include "Entity.h"
#include "ItemStack.h"
#include "java/Random.h"
#include "StepSound.h"

// From erluza 997144c6: NewFeatureStairs (adapted to 1.5.2 BlockStairs::getBlockTexture).
NewFeatureStairs::NewFeatureStairs(int_t id, int_t sideTileIn, int_t topTileIn,
                                   int_t bottomTileIn, Block *modelBlock,
                                   StepSound *sound, const char *name,
                                   float hardness, float resistance,
                                   int_t dropBlockIdIn, int_t dropDamageIn)
    : BlockStairs(id, modelBlock)
    , sideTile(sideTileIn)
    , topTile(topTileIn)
    , bottomTile(bottomTileIn)
    , dropBlockId(dropBlockIdIn)
    , dropDamage(dropDamageIn)
{
    blockIndexInTexture = sideTile;
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(sound);
    setBlockName(name);
    disableStats();
    setRequiresSelfNotify();
}

int_t NewFeatureStairs::getBlockTexture(IBlockAccess *, int_t, int_t, int_t, int_t l)
{
    return getBlockTextureFromSideAndMetadata(l, 0);
}

int_t NewFeatureStairs::getBlockTextureFromSideAndMetadata(int_t side, int_t)
{
    if (side == 1 && topTile >= 0)
        return topTile;
    if (side == 0 && bottomTile >= 0)
        return bottomTile;
    return sideTile;
}

int_t NewFeatureStairs::getBlockTextureFromSide(int_t side)
{
    return getBlockTextureFromSideAndMetadata(side, 0);
}

int_t NewFeatureStairs::idDropped(int_t, Random &)
{
    return dropBlockId;
}

int_t NewFeatureStairs::damageDropped(int_t)
{
    return dropDamage;
}

int_t NewFeatureStairs::quantityDropped(Random &)
{
    return 1;
}

void NewFeatureStairs::dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k,
                                                 int_t metadata, float chance)
{
    Block::dropBlockAsItemWithChance(world, i, j, k, metadata, chance);
}

void NewFeatureStairs::dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k,
                                                 int_t metadata, float chance, int_t fortune)
{
    Block::dropBlockAsItemWithChance(world, i, j, k, metadata, chance, fortune);
}

ItemStack *NewFeatureStairs::createStackedBlock(int_t)
{
    return new ItemStack(dropBlockId, 1, dropDamage);
}

float NewFeatureStairs::getExplosionResistance(Entity *)
{
    return blockResistance / 5.0f;
}
