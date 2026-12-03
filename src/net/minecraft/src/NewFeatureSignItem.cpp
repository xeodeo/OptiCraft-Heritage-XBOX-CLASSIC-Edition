#include "NewFeatureSignItem.h"

#include "Block.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NewFeatures.h"
#include "TileEntitySign.h"
#include "World.h"

// From erluza 997144c6: per-wood sign item placement.
NewFeatureSignItem::NewFeatureSignItem(int_t id, int_t postBlockId, int_t wallBlockId,
                                       int_t icon, const char *name)
    : ItemSign(id)
    , postId(postBlockId)
    , wallId(wallBlockId)
{
    maxStackSize = 1;
    setIconIndex(icon);
    setItemName(name);
}

bool NewFeatureSignItem::onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                                   int_t i, int_t j, int_t k, int_t l)
{
    if (!NewFeatures::enabledForWorld(world))
        return false;
    if (l == 0)
        return false;
    if (!world->getBlockMaterial(i, j, k)->isSolid())
        return false;
    if (l == 1) j++;
    if (l == 2) k--;
    if (l == 3) k++;
    if (l == 4) i--;
    if (l == 5) i++;
    if (!entityplayer->canPlayerEdit(i, j, k))
        return false;

    Block *post = postId >= 0 && postId < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[postId] : nullptr;
    Block *wall = wallId >= 0 && wallId < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[wallId] : nullptr;
    if (post == nullptr || wall == nullptr || !post->canPlaceBlockAt(world, i, j, k))
        return false;

    if (l == 1)
    {
        world->setBlockAndMetadataWithNotify(i, j, k, post->blockID,
            MathHelper::floor_double((double)(((entityplayer->rotationYaw + 180.0f) * 16.0f) / 360.0f) + 0.5) & 0xf);
    }
    else
    {
        world->setBlockAndMetadataWithNotify(i, j, k, wall->blockID, l);
    }

    itemstack->stackSize--;
    TileEntitySign *tileentitysign = dynamic_cast<TileEntitySign *>(world->getBlockTileEntity(i, j, k));
    if (tileentitysign != nullptr)
        entityplayer->displayGUIEditSign(tileentitysign);
    return true;
}
