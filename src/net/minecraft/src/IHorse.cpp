#include "IHorse.h"

#include "Entity.h"
#include "Item.h"

IHorse *IHorse::from(Entity *entity)
{
    // A cross cast: EntityHorse (part B) will be an Entity and an IHorse.
    return entity != nullptr ? dynamic_cast<IHorse *>(entity) : nullptr;
}

bool IHorse::func_110211_v(int itemId)
{
    return getHorseArmorIndex(itemId) != 0;
}

int IHorse::getHorseArmorIndex(int itemId)
{
    // Java 1.6.4 EntityHorse.getHorseArmorIndex (null stack -> 0 is the caller's).
    if (Item::horseArmorIron != nullptr && itemId == Item::horseArmorIron->shiftedIndex)
        return 1;
    if (Item::horseArmorGold != nullptr && itemId == Item::horseArmorGold->shiftedIndex)
        return 2;
    if (Item::horseArmorDiamond != nullptr && itemId == Item::horseArmorDiamond->shiftedIndex)
        return 3;
    return 0;
}

int IHorse::armorValue(int armorIndex)
{
    // Java 1.6.4 EntityHorse.armorValues = {0, 5, 7, 11}.
    static const int kArmorValues[] = {0, 5, 7, 11};
    return armorIndex >= 0 && armorIndex < 4 ? kArmorValues[armorIndex] : 0;
}
