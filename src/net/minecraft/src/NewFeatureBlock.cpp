#include "NewFeatureBlock.h"

#include "Material.h"
#include "NewFeatures.h"
#include "StepSound.h"
#include "java/Random.h"

// From erluza 997144c6: NewFeatureBlock and NewFeatureCopperOre.
NewFeatureBlock::NewFeatureBlock(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                                 Material *material, const char *name,
                                 float hardness, float resistance, StepSound *stepSound, float light,
                                 const char *textureFile_)
    : Block(id, textureIndex, material)
    , topTexture(topTextureIndex)
    , bottomTexture(bottomTextureIndex)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(stepSound);
    setBlockName(name);
    if (light > 0.0f)
        setLightValue(light);
}

int_t NewFeatureBlock::getBlockTextureFromSide(int_t side)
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

int_t NewFeatureCopperOre::idDropped(int_t, Random &)
{
    const int_t rawCopper = NewFeatures::rawCopperItemId();
    return rawCopper > 0 ? rawCopper : blockID;
}

int_t NewFeatureCopperOre::quantityDropped(Random &random)
{
    // 26.3's copper ore loot table: uniform 2..5 before fortune.
    return 2 + random.nextInt(4);
}
