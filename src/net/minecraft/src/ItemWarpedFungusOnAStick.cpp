#include "ItemWarpedFungusOnAStick.h"

#include "EntityPlayer.h"
#include "EntityStrider.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "World.h"

ItemWarpedFungusOnAStick::ItemWarpedFungusOnAStick(int id)
    : Item(id)
{
    setMaxStackSize(1);
    // Mojang 1.16.5 Items.WARPED_FUNGUS_ON_A_STICK: durability 100, consumes 1 per boost.
    setMaxDamage(100);
}

bool ItemWarpedFungusOnAStick::isFull3D()
{
    return true;
}

bool ItemWarpedFungusOnAStick::shouldRotateAroundWhenRendering()
{
    return true;
}

ItemStack *ItemWarpedFungusOnAStick::onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer)
{
    if (itemstack == nullptr || entityplayer == nullptr || world == nullptr)
        return itemstack;
    if (world->multiplayerWorld)
        return itemstack;

    if (entityplayer->isRiding())
    {
        EntityStrider *strider = dynamic_cast<EntityStrider *>(entityplayer->ridingEntity);
        if (strider != nullptr && strider->boost())
        {
            itemstack->damageItem(1, entityplayer);
            if (itemstack->stackSize <= 0 && Item::fishingRod != nullptr)
            {
                ItemStack *rod = new ItemStack(Item::fishingRod);
                if (itemstack->getTagCompound() != nullptr)
                    rod->setTagCompound(static_cast<NBTTagCompound *>(itemstack->getTagCompound()->copy()));
                return rod;
            }
        }
    }
    return itemstack;
}
