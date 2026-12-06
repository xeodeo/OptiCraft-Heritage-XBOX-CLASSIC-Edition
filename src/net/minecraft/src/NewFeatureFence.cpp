#include "NewFeatureFence.h"

#include "Material.h"

// From erluza 8087fd86 (NewFeatureFence).
NewFeatureFence::NewFeatureFence(int_t id, int_t textureIndex, Material *material, const char *name,
                                 float hardness, float resistance, const char *textureFile_)
    : BlockFence(id, textureIndex, material)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
}
