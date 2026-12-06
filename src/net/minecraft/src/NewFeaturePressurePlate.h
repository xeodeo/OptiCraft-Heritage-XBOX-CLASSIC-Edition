#pragma once

#include "BlockPressurePlate.h"

// From erluza 8087fd86: wooden pressure plate with an external atlas texture.
class NewFeaturePressurePlate : public BlockPressurePlate
{
public:
    NewFeaturePressurePlate(int_t id, int_t textureIndex, const char *name,
                            float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
