#include "ItemLeash.h"

#include <vector>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "EntityLeashKnot.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "World.h"

namespace
{
// Java: getEntitiesWithinAABB(EntityLiving.class, 7 blocks around the fence).
std::vector<EntityLiving *> mobsLeashedTo(EntityPlayer *player, World *world, int x, int y, int z)
{
    std::vector<EntityLiving *> mobs;
    const double range = 7.0;
    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
        static_cast<double>(x) - range, static_cast<double>(y) - range, static_cast<double>(z) - range,
        static_cast<double>(x) + range, static_cast<double>(y) + range, static_cast<double>(z) + range);
    const std::vector<Entity *> found = world->getEntitiesWithinAABBExcludingEntity(nullptr, box);
    for (Entity *entity : found)
    {
        EntityLiving *mob = EntityLiving::asLiving(entity);
        if (mob != nullptr && mob->getLeashed() && mob->getLeashedToEntity() == player)
            mobs.push_back(mob);
    }
    return mobs;
}
}

ItemLeash::ItemLeash(int id)
    : Item(id)
{
}

bool ItemLeash::onItemUse(ItemStack *itemstack, EntityPlayer *player, World *world, int x, int y, int z, int side)
{
    (void)itemstack;
    (void)side;
    Block *block = Block::blocksList[world->getBlockId(x, y, z)];
    // Java: only on render type 11 (BlockFence), which includes the nether and NewFeatures fences.
    if (block == nullptr || block->getRenderType() != 11)
        return false;
    if (world->multiplayerWorld)
        return true;
    tieLeashedMobsToFence(player, world, x, y, z);
    return true;
}

bool ItemLeash::tieLeashedMobsToFence(EntityPlayer *player, World *world, int x, int y, int z)
{
    if (player == nullptr || world == nullptr)
        return false;
    EntityLeashKnot *knot = EntityLeashKnot::getKnotForBlock(world, x, y, z);
    bool tied = false;
    for (EntityLiving *mob : mobsLeashedTo(player, world, x, y, z))
    {
        if (knot == nullptr)
            knot = EntityLeashKnot::createKnot(world, x, y, z);
        if (knot == nullptr)
            break;
        mob->setLeashedToEntity(knot, true);
        tied = true;
    }
    return tied;
}

bool ItemLeash::hasLeashedMobsNear(EntityPlayer *player, World *world, int x, int y, int z)
{
    if (player == nullptr || world == nullptr)
        return false;
    return !mobsLeashedTo(player, world, x, y, z).empty();
}
