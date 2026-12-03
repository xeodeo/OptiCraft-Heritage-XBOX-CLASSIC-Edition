#pragma once

#include "ItemSign.h"

// From erluza 997144c6: per-wood sign item.
class NewFeatureSignItem : public ItemSign
{
public:
    NewFeatureSignItem(int_t id, int_t postBlockId, int_t wallBlockId, int_t icon, const char *name);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                   int_t i, int_t j, int_t k, int_t l) override;
    const char *getTextureFile() const override { return "/newfeatures_items.png"; }

private:
    int_t postId;
    int_t wallId;
};
