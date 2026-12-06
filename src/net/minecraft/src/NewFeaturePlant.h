#pragma once

#include "Block.h"

class World;

// From erluza 8087fd86: crossed-sprite Nether plant (kind 8 in NewFeaturesData.h).
// variant 0 = floor plant (fungus, roots, sprouts), 1 = vine (weeping hangs from
// a ceiling, twisting grows up from the floor), 2 = soul fire / torch / lantern.
class NewFeaturePlant : public Block
{
public:
    NewFeaturePlant(int_t id, int_t textureIndex, Material *material, const char *name,
                    float hardness, float resistance, float light,
                    const char *textureFile, int_t variant);

    bool canPlaceBlockAt(World *world, int_t x, int_t y, int_t z) override;
    bool canBlockStay(World *world, int_t x, int_t y, int_t z) override;
    void onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t neighborId) override;
    AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z) override;
    bool isOpaqueCube() override;
    bool renderAsNormalBlock() override;
    int_t getRenderType() override;
    const char *getTextureFile() const override { return textureFile; }
    int_t idDropped(int_t metadata, Random &random) override;
    int_t quantityDropped(Random &random) override;

private:
    static bool isVineBlock(int_t blockId);
    bool isNetherGround(int_t blockId) const;
    bool hasSupport(World *world, int_t x, int_t y, int_t z) const;
    const char *textureFile;
    int_t variant;
};
