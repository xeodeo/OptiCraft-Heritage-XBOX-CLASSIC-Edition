#pragma once

#include "BlockSign.h"

// From erluza 997144c6: sign block with a per-wood board texture and item.
class NewFeatureSign : public BlockSign
{
public:
    NewFeatureSign(int_t id, bool freestanding, int_t woodIndex, int_t signItemId,
                   int_t plankTile, const char *name);

    int_t idDropped(int_t metadata, Random &random) override;
    int_t getSignWoodIndex() const { return wood; }

private:
    int_t wood;
    int_t itemId;
};
