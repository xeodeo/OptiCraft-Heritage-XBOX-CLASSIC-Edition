#include "NewFeatureGlass.h"

#include "Material.h"

// From erluza 997144c6: stained glass block.
NewFeatureGlass::NewFeatureGlass(int_t id, int_t textureIndex, const char *name,
                                 float hardness, float resistance, float light,
                                 const char *textureFile_)
    : BlockGlass(id, textureIndex, Material::glass, false)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundGlassFootstep);
    setBlockName(name);
    if (light > 0.0f)
        setLightValue(light);
}

int_t NewFeatureGlass::quantityDropped(Random &random)
{
    (void)random;
    return 1;
}
