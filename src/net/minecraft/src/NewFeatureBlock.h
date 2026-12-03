#pragma once

#include "Block.h"

// From erluza 997144c6: full cube whose textures live in /newfeatures.png or
// /newfeatures2.png instead of /terrain.png. topTexture/bottomTexture are -1
// for cube_all; logs and bottom/top blocks pass end texture indices.
class NewFeatureBlock : public Block
{
public:
    NewFeatureBlock(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                    Material *material, const char *name,
                    float hardness, float resistance, StepSound *stepSound, float light,
                    const char *textureFile);

    int_t getBlockTextureFromSide(int_t side) override;
    const char *getTextureFile() const override { return textureFile; }

private:
    int_t topTexture;
    int_t bottomTexture;
    const char *textureFile;
};

// From erluza 997144c6: copper ore drops raw_copper (2-5 count like 26.3).
class NewFeatureCopperOre : public NewFeatureBlock
{
public:
    using NewFeatureBlock::NewFeatureBlock;

    int_t idDropped(int_t metadata, Random &random) override;
    int_t quantityDropped(Random &random) override;
};
