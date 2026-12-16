#include "EntityLeashKnot.h"

#include <vector>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "World.h"

namespace
{
// Java getEntitiesWithinAABB(EntityLiving.class, ...): the typed chunk query only knows
// registered classes, so take everything in the box and keep the mobs.
std::vector<EntityLiving *> leashableMobsAround(World *world, double x, double y, double z, double range)
{
    std::vector<EntityLiving *> mobs;
    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(x - range, y - range, z - range,
                                                               x + range, y + range, z + range);
    // Copy: the world reuses that vector for the next query.
    const std::vector<Entity *> found = world->getEntitiesWithinAABBExcludingEntity(nullptr, box);
    for (Entity *entity : found)
    {
        if (EntityLiving *mob = EntityLiving::asLiving(entity))
            mobs.push_back(mob);
    }
    return mobs;
}
}

EntityLeashKnot::EntityLeashKnot(World *world)
    : EntityHanging(world)
{
    ensureEntityInit();
}

EntityLeashKnot::EntityLeashKnot(World *world, int x, int y, int z)
    : EntityHanging(world, x, y, z, 0)
{
    ensureEntityInit();
    // Java: no setDirection (the knot sits in the middle of the post), just the block centre.
    setPosition(static_cast<double>(x) + 0.5, static_cast<double>(y) + 0.5, static_cast<double>(z) + 0.5);
    // Rendered on the frame it spawns, before its first onUpdate copies pos into prevPos.
    prevPosX = posX;
    prevPosY = posY;
    prevPosZ = posZ;
}

void EntityLeashKnot::entityInit()
{
    EntityHanging::entityInit();
}

bool EntityLeashKnot::interact(EntityPlayer *player)
{
    if (player == nullptr || worldObj == nullptr)
        return false;
    ItemStack *held = player->getHeldItem();
    bool moved = false;
    // Java 1.6.4 EntityLeashKnot.interactFirst: holding a lead, move the player's leashed mobs
    // to this knot; otherwise the click unties the knot.
    if (held != nullptr && Item::leash != nullptr && held->itemID == Item::leash->shiftedIndex && !worldObj->multiplayerWorld)
    {
        for (EntityLiving *mob : leashableMobsAround(worldObj, posX, posY, posZ, 7.0))
        {
            if (mob->getLeashed() && mob->getLeashedToEntity() == player)
            {
                mob->setLeashedToEntity(this, true);
                moved = true;
            }
        }
    }

    if (!worldObj->multiplayerWorld && !moved)
    {
        setDead();
        if (player->capabilities.isCreativeMode)
        {
            // Creative: the mobs on this knot are freed without dropping their leads.
            for (EntityLiving *mob : leashableMobsAround(worldObj, posX, posY, posZ, 7.0))
            {
                if (mob->getLeashed() && mob->getLeashedToEntity() == this)
                    mob->clearLeashed(true, false);
            }
        }
        // Survival: the mobs see the knot dead on their next tick and drop their leads
        // (EntityLiving::updateLeashedState), as in Java.
    }
    return true;
}

bool EntityLeashKnot::onValidSurface()
{
    // Java: render type 11 = BlockFence (wood, nether brick and the NewFeatures fences).
    if (worldObj == nullptr)
        return false;
    Block *block = Block::blocksList[worldObj->getBlockId(xPosition, yPosition, zPosition)];
    return block != nullptr && block->getRenderType() == 11;
}

EntityLeashKnot *EntityLeashKnot::createKnot(World *world, int x, int y, int z)
{
    EntityLeashKnot *knot = new EntityLeashKnot(world, x, y, z);
    // Java sets forceSpawn; the port's entityJoinedWorld spawns non-players in loaded chunks.
    if (!world->spawnEntityInWorld(knot))
    {
        delete knot;
        return nullptr;
    }
    return knot;
}

EntityLeashKnot *EntityLeashKnot::getKnotForBlock(World *world, int x, int y, int z)
{
    AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
        static_cast<double>(x) - 1.0, static_cast<double>(y) - 1.0, static_cast<double>(z) - 1.0,
        static_cast<double>(x) + 1.0, static_cast<double>(y) + 1.0, static_cast<double>(z) + 1.0);
    const std::vector<Entity *> found = world->getEntitiesWithinAABBExcludingEntity(nullptr, box);
    for (Entity *entity : found)
    {
        EntityLeashKnot *knot = dynamic_cast<EntityLeashKnot *>(entity);
        if (knot != nullptr && !knot->isDead && knot->xPosition == x && knot->yPosition == y && knot->zPosition == z)
            return knot;
    }
    return nullptr;
}
