#pragma once

#include "Item.h"
#include <string>

class ItemRecord : public Item {
public:
    ItemRecord(int id, const std::string& recordName);
    // Mojang 1.16.5 RecordItem (music_disc_pigstep): its own "<author> - <title>"
    // and comparator output instead of the 1.5.2 "C418 - " and id-based value.
    ItemRecord(int id, const std::string& recordName, const std::string& description, int_t analogOutput);

    bool onItemUse(ItemStack* itemstack, EntityPlayer* entityplayer, World* world, int i, int j, int k, int l) override;
    void addInformation(ItemStack *itemstack, std::vector<std::string>& information) override;
    const EnumRarity& getRarity(ItemStack *itemstack) override;

    // The record's "now playing" / tooltip line ("C418 - <name>" in 1.5.2).
    static std::string titleForRecord(const std::string& recordName);

    const std::string recordName;
    const std::string description;
    // 0: the 1.5.2 jukebox formula (id + 1 - record13).
    const int_t analogOutput;
};
