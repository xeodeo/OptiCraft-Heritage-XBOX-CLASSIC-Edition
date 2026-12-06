#include "NewFeatureSlab.h"

#include "Material.h"
#include "StepSound.h"
#include "java/Random.h"

// From erluza 8087fd86 (NewFeatureSlab), on top of our BlockHalfSlab.
NewFeatureSlab::NewFeatureSlab(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                               Material *material, const char *name, float hardness, float resistance,
                               StepSound *stepSound, const char *textureFile_, bool doubleSlab,
                               int_t singleBlockId_)
    : BlockHalfSlab(id, doubleSlab, material)
    , topTexture(topTextureIndex)
    , bottomTexture(bottomTextureIndex)
    , textureFile(textureFile_)
    , singleBlockId(singleBlockId_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(stepSound);
    setBlockName(name);
}

int_t NewFeatureSlab::getBlockTextureFromSide(int_t side)
{
    if (side == 1 && topTexture >= 0)
        return topTexture;
    if (side == 0)
    {
        if (bottomTexture >= 0)
            return bottomTexture;
        if (topTexture >= 0)
            return topTexture;
    }
    return blockIndexInTexture;
}

int_t NewFeatureSlab::getBlockTextureFromSideAndMetadata(int_t side, int_t)
{
    // Bit 8 is the top/bottom half, not a texture variant.
    return getBlockTextureFromSide(side);
}

int_t NewFeatureSlab::idDropped(int_t, Random &)
{
    return singleBlockId;
}

int_t NewFeatureSlab::damageDropped(int_t)
{
    return 0;
}

std::string NewFeatureSlab::getFullSlabName(int_t)
{
    return getBlockName();
}
