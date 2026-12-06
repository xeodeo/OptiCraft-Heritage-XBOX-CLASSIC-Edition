#pragma once

#include "BlockButton.h"

// From erluza 8087fd86: wooden button with an external atlas texture.
class NewFeatureButton : public BlockButton
{
public:
    NewFeatureButton(int_t id, int_t textureIndex, const char *name,
                     float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
