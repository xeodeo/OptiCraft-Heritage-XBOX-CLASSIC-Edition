#include "AnimalChest.h"

AnimalChest::AnimalChest(const std::string &name, int slotsCount)
    : AnimalChest(name, false, slotsCount)
{
}

AnimalChest::AnimalChest(const std::string &name, bool localizedIn, int slotsCount)
    : InventoryBasic(name, slotsCount),
      customName(localizedIn ? name : std::string()),
      localized(localizedIn)
{
}

std::string AnimalChest::getInvName()
{
    return localized ? customName : InventoryBasic::getInvName();
}

bool AnimalChest::isInvNameLocalized() const
{
    return localized;
}

void AnimalChest::func_110133_a(const std::string &name)
{
    // Java InventoryBasic.func_110133_a: always a literal from then on.
    customName = name;
    localized = true;
}
