#include "NewFeatureStairDisplayItem.h"

#include "Block.h"
#include "BlockDeadBush.h"
#include "BlockTallGrass.h"
#include "BlockVine.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "NewFeatures.h"
#include "StepSound.h"
#include "World.h"

// From erluza 997144c6: stair display item placement.
NewFeatureStairDisplayItem::NewFeatureStairDisplayItem(int_t id, int_t displayBlockId)
    : ItemBlock(id)
{
    (void)displayBlockId;
    hasSubtypes = true;
    setMaxStackSize(64);
    setItemName("stairs");
}

bool NewFeatureStairDisplayItem::onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer,
                                           World *world, int_t i, int_t j, int_t k, int_t l)
{
    if (!NewFeatures::enabledForWorld(world))
        return false;

    const int_t targetId = NewFeatures::stairBlockForDisplay(blockID, itemstack->getItemDamage());
    if (targetId < 0 || targetId >= Block::BLOCK_REGISTRY_SIZE)
        return false;

    Block *placedBlock = Block::blocksList[targetId];
    if (placedBlock == nullptr)
        return false;

    const int_t clickedId = world->getBlockId(i, j, k);
    if (Block::snow != nullptr && clickedId == Block::snow->blockID)
    {
        l = 1;
    }
    else if ((Block::vine == nullptr || clickedId != Block::vine->blockID) &&
             (Block::tallGrass == nullptr || clickedId != Block::tallGrass->blockID) &&
             (Block::deadBush == nullptr || clickedId != Block::deadBush->blockID))
    {
        if (l == 0) j--;
        if (l == 1) j++;
        if (l == 2) k--;
        if (l == 3) k++;
        if (l == 4) i--;
        if (l == 5) i++;
    }

    if (itemstack->stackSize == 0)
        return false;
    if (entityplayer != nullptr && !entityplayer->canPlayerEdit(i, j, k))
        return false;
    if (j == 255 && placedBlock->blockMaterial->isSolid())
        return false;
    if (!world->canBlockBePlacedAt(targetId, i, j, k, false, l))
        return false;

    if (world->setBlockAndMetadataWithNotify(i, j, k, targetId, 0))
    {
        if (world->getBlockId(i, j, k) == targetId)
        {
            placedBlock->onBlockPlaced(world, i, j, k, l);
            placedBlock->onBlockPlacedBy(world, i, j, k, entityplayer);
        }
        world->playSoundEffect((float)i + 0.5f, (float)j + 0.5f, (float)k + 0.5f,
                               placedBlock->stepSound->getStepSound(),
                               (placedBlock->stepSound->getVolume() + 1.0f) / 2.0f,
                               placedBlock->stepSound->getPitch() * 0.8f);
        itemstack->stackSize--;
    }
    return true;
}

std::string NewFeatureStairDisplayItem::getItemNameIS(ItemStack *itemstack)
{
    const char *key = NewFeatures::stairKeyForDisplay(blockID, itemstack->getItemDamage());
    if (key != nullptr)
        return std::string("tile.") + key;
    return ItemBlock::getItemNameIS(itemstack);
}

std::string NewFeatureStairDisplayItem::getItemName()
{
    const char *key = NewFeatures::stairKeyForDisplay(blockID, 0);
    if (key != nullptr)
        return std::string("tile.") + key;
    return ItemBlock::getItemName();
}

int NewFeatureStairDisplayItem::getMetadata(int damage)
{
    return damage;
}
