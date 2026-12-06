#pragma once

#include "BlockTrapDoor.h"

// From erluza 8087fd86: trapdoor with an external atlas texture (crimson/warped planks).
class NewFeatureTrapDoor : public BlockTrapDoor
{
public:
    NewFeatureTrapDoor(int_t id, int_t textureIndex, Material *material, const char *name,
                       float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
