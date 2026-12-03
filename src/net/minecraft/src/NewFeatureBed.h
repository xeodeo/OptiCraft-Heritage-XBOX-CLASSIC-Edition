#pragma once

#include "BlockBed.h"

// From erluza 997144c6: bed block with a colour-specific 3x2 tile area in the
// bed atlas (/newfeatures_beds.png).
class NewFeatureBed : public BlockBed
{
public:
    NewFeatureBed(int_t id, int_t bedTileBase, int_t bedItemId, const char *name);

    const char *getTextureFile() const override { return "/newfeatures_beds.png"; }
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    int_t idDropped(int_t metadata, Random &random) override;

private:
    int_t itemId;
};
