#include "NewFeatureTrapDoor.h"

#include "Material.h"

// From erluza 8087fd86 (NewFeatureTrapDoor). BlockTrapDoor's ctor sets the
// vanilla terrain tile (84), so the atlas tile is written after it.
NewFeatureTrapDoor::NewFeatureTrapDoor(int_t id, int_t textureIndex, Material *material, const char *name,
                                       float hardness, float resistance, const char *textureFile_)
    : BlockTrapDoor(id, material)
    , textureFile(textureFile_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
    setRequiresSelfNotify();
}
