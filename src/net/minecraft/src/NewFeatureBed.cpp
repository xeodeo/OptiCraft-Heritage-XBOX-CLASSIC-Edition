#include "NewFeatureBed.h"

#include "Material.h"
#include "StepSound.h"

// From erluza 997144c6: coloured bed block.
NewFeatureBed::NewFeatureBed(int_t id, int_t bedTileBase, int_t bedItemId, const char *name)
    : BlockBed(id)
    , itemId(bedItemId)
{
    blockIndexInTexture = bedTileBase;
    setHardness(0.2f);
    setResistance(0.0667f);
    setStepSound(Block::soundClothFootstep);
    setBlockName(name);
    disableStats();
    setRequiresSelfNotify();
}

int_t NewFeatureBed::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
    // Tile 128 of the bed atlas is oak planks. BlockBed would point the
    // underside at the terrain atlas, which is a different texture object.
    if (side == 0)
        return 128;
    return BlockBed::getBlockTextureFromSideAndMetadata(side, metadata);
}

int_t NewFeatureBed::idDropped(int_t metadata, Random &random)
{
    (void)metadata;
    (void)random;
    return itemId;
}
