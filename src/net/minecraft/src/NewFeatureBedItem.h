#pragma once

#include "ItemBed.h"

// From erluza 997144c6: coloured bed item.
class NewFeatureBedItem : public ItemBed
{
public:
    NewFeatureBedItem(int_t id, int_t bedBlockId, int_t icon, const char *name);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                   int_t i, int_t j, int_t k, int_t l) override;
    const char *getTextureFile() const override { return "/newfeatures_items.png"; }

private:
    int_t blockId;
};
