#include "NewFeatureSlabItem.h"

#include "AxisAlignedBB.h"
#include "Block.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "NewFeatures.h"
#include "StepSound.h"
#include "World.h"

// From erluza 8087fd86 (NewFeatureSlabItem). OptiCraft 1.5.2: same merge rules
// as our ItemSlab (clicked half or the half next to the clicked face), and the
// plain placement falls back to ItemBlock::onItemUse so the per-world
// NewFeatures gate and BlockHalfSlab::onBlockPlaced (top half) still apply.
namespace
{
bool mergeInto(World *world, ItemStack *itemstack, int x, int y, int z, int doubleId)
{
    Block *doubleSlab = doubleId >= 0 && doubleId < Block::BLOCK_REGISTRY_SIZE
        ? Block::blocksList[doubleId] : nullptr;
    if (doubleSlab == nullptr)
        return false;
    AxisAlignedBB *bounds = doubleSlab->getCollisionBoundingBoxFromPool(world, x, y, z);
    const bool clear = bounds != nullptr && world->checkIfAABBIsClear(bounds);
    if (clear && world->setBlockAndMetadataWithNotify(x, y, z, doubleId, 0))
    {
        world->playSoundEffect((double)((float)x + 0.5f), (double)((float)y + 0.5f), (double)((float)z + 0.5f),
                               doubleSlab->stepSound->getStepSound(),
                               (doubleSlab->stepSound->getVolume() + 1.0f) / 2.0f,
                               doubleSlab->stepSound->getPitch() * 0.8f);
        --itemstack->stackSize;
    }
    return true;
}
}

NewFeatureSlabItem::NewFeatureSlabItem(int id, int singleId, int doubleId)
    : ItemBlock(id)
    , singleBlockId(singleId)
    , doubleBlockId(doubleId)
{
    setMaxDamage(0);
}

bool NewFeatureSlabItem::onItemUse(ItemStack *itemstack, EntityPlayer *player, World *world,
                                   int x, int y, int z, int side)
{
    if (itemstack == nullptr || itemstack->stackSize == 0 || world == nullptr)
        return false;
    if (!NewFeatures::isBlockAllowedInCurrentWorld(singleBlockId))
        return false;
    if (player != nullptr && !player->canPlayerEdit(x, y, z))
        return false;

    const int existingId = world->getBlockId(x, y, z);
    const bool topHalf = (world->getBlockMetadata(x, y, z) & 8) != 0;
    if (existingId == singleBlockId && ((side == 1 && !topHalf) || (side == 0 && topHalf)))
        return mergeInto(world, itemstack, x, y, z, doubleBlockId);

    int ax = x, ay = y, az = z;
    if (side == 0) --ay;
    if (side == 1) ++ay;
    if (side == 2) --az;
    if (side == 3) ++az;
    if (side == 4) --ax;
    if (side == 5) ++ax;
    if (world->getBlockId(ax, ay, az) == singleBlockId)
        return mergeInto(world, itemstack, ax, ay, az, doubleBlockId);

    return ItemBlock::onItemUse(itemstack, player, world, x, y, z, side);
}
