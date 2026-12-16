#include "ItemNameTag.h"

#include "EntityLiving.h"
#include "ItemStack.h"

ItemNameTag::ItemNameTag(int id)
    : Item(id)
{
}

void ItemNameTag::useItemOnEntity(ItemStack *itemstack, EntityLivingBase *entityliving)
{
    // Java 1.6.4 itemInteractionForEntity: an unnamed tag does nothing; players are not
    // EntityLiving, so they cannot be renamed.
    if (itemstack == nullptr || !itemstack->hasDisplayName())
        return;
    EntityLiving *mob = EntityLiving::asLiving(entityliving);
    if (mob == nullptr)
        return;
    mob->setCustomNameTag(itemstack->getDisplayName());
    mob->func_110163_bv(); // persistenceRequired: a named mob never despawns
    itemstack->stackSize--;
}
