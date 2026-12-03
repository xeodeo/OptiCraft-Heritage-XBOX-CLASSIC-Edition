#pragma once

#include "NewFeatureGlass.h"

// From erluza 997144c6: tinted glass (same glass rendering, blocks light).
class NewFeatureTintedGlass : public NewFeatureGlass
{
public:
    NewFeatureTintedGlass(int_t id, int_t textureIndex, const char *name,
                          float hardness, float resistance);
};
