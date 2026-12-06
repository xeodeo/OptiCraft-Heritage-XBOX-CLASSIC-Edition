#include "NewFeaturePressurePlate.h"

#include "EnumMobType.h"
#include "Material.h"

// From erluza 8087fd86 (NewFeaturePressurePlate).
NewFeaturePressurePlate::NewFeaturePressurePlate(int_t id, int_t textureIndex, const char *name,
                                                 float hardness, float resistance, const char *textureFile_)
    : BlockPressurePlate(id, textureIndex, EnumMobType::everything, Material::wood)
    , textureFile(textureFile_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
    setRequiresSelfNotify();
}
