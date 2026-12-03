#pragma once

#include "BlockBreakable.h"

// From erluza 997144c6: full cube with alpha-cutout texels (leaves, grates).
class NewFeatureCutout : public BlockBreakable
{
public:
    NewFeatureCutout(int_t id, int_t textureIndex, Material *material, const char *name,
                     float hardness, float resistance, StepSound *stepSound, float light,
                     const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
    bool renderAsNormalBlock() override { return false; }
};
