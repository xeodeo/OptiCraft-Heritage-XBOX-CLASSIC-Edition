#pragma once

#include "BlockHalfSlab.h"

// From erluza 8087fd86: 26.3 Nether slab (kind 9 single, kind 10 double).
// OptiCraft 1.5.2: derives from BlockHalfSlab instead of Block so it inherits
// the half-slab collision, face culling, light opacity and neighbour
// brightness that Block::initialize() gives every BlockHalfSlab.
class NewFeatureSlab : public BlockHalfSlab
{
public:
    NewFeatureSlab(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                   Material *material, const char *name, float hardness, float resistance,
                   StepSound *stepSound, const char *textureFile, bool doubleSlab,
                   int_t singleBlockId);

    int_t idDropped(int_t metadata, Random &random) override;
    int_t damageDropped(int_t metadata) override;
    const char *getTextureFile() const override { return textureFile; }
    int_t getBlockTextureFromSide(int_t side) override;
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    std::string getFullSlabName(int_t metadata) override;

private:
    int_t topTexture;
    int_t bottomTexture;
    const char *textureFile;
    int_t singleBlockId;
};
