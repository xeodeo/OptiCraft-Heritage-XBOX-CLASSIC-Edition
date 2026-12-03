#include "NewFeatureBedItem.h"

#include "Block.h"
#include "BlockBed.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NewFeatures.h"
#include "World.h"

// From erluza 997144c6: coloured bed placement.
NewFeatureBedItem::NewFeatureBedItem(int_t id, int_t bedBlockId, int_t icon, const char *name)
    : ItemBed(id)
    , blockId(bedBlockId)
{
    setMaxStackSize(1);
    setIconIndex(icon);
    setItemName(name);
}

bool NewFeatureBedItem::onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                                  int_t i, int_t j, int_t k, int_t l)
{
    if (!NewFeatures::enabledForWorld(world))
        return false;
    if (l != 1)
        return false;

    j++;
    BlockBed *blockbed = blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE
        ? dynamic_cast<BlockBed *>(Block::blocksList[blockId]) : nullptr;
    if (blockbed == nullptr)
        return false;

    int_t i1 = MathHelper::floor_double((double)((entityplayer->rotationYaw * 4.0f) / 360.0f) + 0.5) & 3;
    int_t byte0 = 0;
    int_t byte1 = 0;
    if (i1 == 0) byte1 = 1;
    if (i1 == 1) byte0 = -1;
    if (i1 == 2) byte1 = -1;
    if (i1 == 3) byte0 = 1;
    if (!entityplayer->canPlayerEdit(i, j, k) ||
        !entityplayer->canPlayerEdit(i + byte0, j, k + byte1))
        return false;

    if (world->isAirBlock(i, j, k) && world->isAirBlock(i + byte0, j, k + byte1) &&
        world->isBlockNormalCube(i, j - 1, k) && world->isBlockNormalCube(i + byte0, j - 1, k + byte1))
    {
        world->setBlockAndMetadataWithNotify(i, j, k, blockbed->blockID, i1);
        if (world->getBlockId(i, j, k) == blockbed->blockID)
            world->setBlockAndMetadataWithNotify(i + byte0, j, k + byte1, blockbed->blockID, i1 + 8);
        itemstack->stackSize--;
        return true;
    }
    return false;
}
