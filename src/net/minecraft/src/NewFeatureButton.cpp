#include "NewFeatureButton.h"

// From erluza 8087fd86 (NewFeatureButton). Our 1.5.2 BlockButton takes the
// "sensible" flag instead of a tile: wooden buttons are arrow-sensitive.
NewFeatureButton::NewFeatureButton(int_t id, int_t textureIndex, const char *name,
                                   float hardness, float resistance, const char *textureFile_)
    : BlockButton(id, true)
    , textureFile(textureFile_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
    setRequiresSelfNotify();
}
