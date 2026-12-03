#include "NewFeatureSign.h"

#include "StepSound.h"
#include "TileEntitySign.h"

namespace
{
TileEntity *createNewFeatureSign()
{
    return new TileEntitySign();
}
}

// From erluza 997144c6: per-wood sign block.
NewFeatureSign::NewFeatureSign(int_t id, bool freestanding, int_t woodIndex, int_t signItemId,
                               int_t plankTile, const char *name)
    : BlockSign(id, createNewFeatureSign, freestanding)
    , wood(woodIndex)
    , itemId(signItemId)
{
    blockIndexInTexture = plankTile;
    setHardness(1.0f);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
    disableStats();
    setRequiresSelfNotify();
}

int_t NewFeatureSign::idDropped(int_t metadata, Random &random)
{
    (void)metadata;
    (void)random;
    return itemId;
}
