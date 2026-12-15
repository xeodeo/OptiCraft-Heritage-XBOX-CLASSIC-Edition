#pragma once

#include "BlockGlass.h"

// From erluza 997144c6: stained glass (full cube, transparent atlas texels, drops itself).
class NewFeatureGlass : public BlockGlass
{
public:
    NewFeatureGlass(int_t id, int_t textureIndex, const char *name,
                    float hardness, float resistance, float light,
                    const char *textureFile);

    int_t quantityDropped(Random &random) override;
    // Stained glass texels are half transparent (alpha ~0.5). Pass 0 alpha-tests them, so they
    // came out as solid coloured cubes (user 15-12). Pass 1 blends them, like ice and water.
    int_t getRenderBlockPass() override { return 1; }
    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
