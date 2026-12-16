#pragma once

#include <string>

#include "InventoryBasic.h"

// net.minecraft.src.AnimalChest (Java 1.6.4): the horse inventory.
// Slot 0 = saddle, 1 = armour, 2..16 = the donkey/mule chest (3 rows of 5).
// Java sizes it 2 for plain horses and 17 when chested (EntityHorse.func_110226_cD).
//
// What Java 1.6.4 adds over InventoryBasic is the title: the horse's name (a
// literal, or the "entity.horse.name"-style key) and whether it is already
// localized (func_110133_a sets a custom name, as with a name tag).
class AnimalChest : public InventoryBasic
{
public:
    AnimalChest(const std::string &name, int slotsCount);
    AnimalChest(const std::string &name, bool localized, int slotsCount);

    std::string getInvName() override;
    bool isInvNameLocalized() const override;
    // Java func_110133_a: show this literal name instead of the key.
    void func_110133_a(const std::string &customName);

private:
    std::string customName;
    bool localized;
};
