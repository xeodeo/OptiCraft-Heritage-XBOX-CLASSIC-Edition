#pragma once

#include "BlockStairs.h"

class StepSound;

// From erluza 997144c6: 26.3-style stair built on BlockStairs. The real block
// lives in NewFeatures' contiguous range; its inventory item is one of the
// four display blocks in NewFeatureStairDisplay.
class NewFeatureStairs : public BlockStairs
{
public:
    NewFeatureStairs(int_t id, int_t sideTile, int_t topTile, int_t bottomTile,
                     Block *modelBlock, StepSound *sound, const char *name,
                     float hardness, float resistance, int_t dropBlockId,
                     int_t dropDamage);

    const char *getTextureFile() const override { return "/newfeatures.png"; }
    int_t getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l) override;
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    int_t getBlockTextureFromSide(int_t side) override;
    int_t idDropped(int_t metadata, Random &random) override;
    int_t damageDropped(int_t metadata) override;
    int_t quantityDropped(Random &random) override;
    void dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k,
                                   int_t metadata, float chance) override;
    void dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k,
                                   int_t metadata, float chance, int_t fortune) override;
    ItemStack *createStackedBlock(int_t metadata) override;
    float getExplosionResistance(Entity *entity) override;

private:
    int_t sideTile;
    int_t topTile;
    int_t bottomTile;
    int_t dropBlockId;
    int_t dropDamage;
};
