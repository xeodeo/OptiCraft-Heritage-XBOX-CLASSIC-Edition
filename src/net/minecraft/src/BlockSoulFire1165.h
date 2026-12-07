#pragma once

#include "Block.h"

class Entity;
class World;

// Mojang 1.16.5 SoulFireBlock (extends BaseFireBlock, fireDamage 2.0). Before
// 07-12-2026 soul fire was a NewFeaturePlant (static crossed sprite, user: "looks
// like a leaf"). Now it is drawn with the fire model and the animated
// soul_fire_0/1 textures, burns what stands in it and only survives on soul
// sand / soul soil (BlockTags.SOUL_FIRE_BASE_BLOCKS). Like 1.16.5 it never
// spreads and has no random tick.
class BlockSoulFire1165 : public Block
{
public:
    BlockSoulFire1165(int_t id, int_t textureIndex, const char *name, float light);

    static bool isSoulFireBase(int_t blockId);

    bool canPlaceBlockAt(World *world, int_t x, int_t y, int_t z) override;
    bool canBlockStay(World *world, int_t x, int_t y, int_t z) override;
    void onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t neighborId) override;
    void onBlockAdded(World *world, int_t x, int_t y, int_t z) override;
    void onEntityCollidedWithBlock(World *world, int_t x, int_t y, int_t z, Entity *entity) override;
    void randomDisplayTick(World *world, int_t x, int_t y, int_t z, Random &random) override;
    AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z) override;
    bool isOpaqueCube() override;
    bool renderAsNormalBlock() override;
    bool isCollidable() override;
    int_t getRenderType() override;
    int_t quantityDropped(Random &random) override;
};
