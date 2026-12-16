#pragma once

#include "Item.h"

class ItemCoal : public Item {
public:
    ItemCoal(int id);

    std::string getItemNameIS(ItemStack* itemstack) override;
    void getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
    int getIconFromDamage(int damage) override;

    // Java 1.6.4 ItemCoal registers its own "charcoal" icon (1.2.5 and 1.5.2
    // draw charcoal with the coal icon). It lives in a cell of /gui/items.png
    // that 1.5.2 left empty, filled by scripts/port164/add_charcoal_icon.py and,
    // for texture packs, by texdl (TexDlTables kItemCells "charcoal.png").
    static constexpr int CHARCOAL_ICON = 189;
};
