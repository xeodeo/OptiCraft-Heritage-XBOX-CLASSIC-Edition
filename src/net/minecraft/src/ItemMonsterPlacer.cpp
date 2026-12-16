#include "ItemMonsterPlacer.h"

#include "Block.h"
#include "Entity.h"
#include "EntityEggInfo.h"
#include "EntityList.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "PlayerCapabilities.h"
#include "StatCollector.h"
#include "World.h"
#include "NewFeatures.h"

// The Mojang 1.16.5 Nether mobs (EntityList ids 107..111: Hoglin, Zoglin,
// Piglin, PiglinBrute, Strider) exist only in NewFeatures worlds.
static bool isNewFeaturesMob(int entityId)
{
    return entityId >= 107 && entityId <= 111;
}

ItemMonsterPlacer::ItemMonsterPlacer(int id)
    : Item(id)
{
    setHasSubtypes(true);
}

std::string ItemMonsterPlacer::getItemDisplayName(ItemStack *stack)
{
    std::string name = StatCollector::translateToLocal(getItemName() + ".name");
    const std::string entityName = EntityList::getStringFromID(stack->getItemDamage());
    if (!entityName.empty())
        name += " " + StatCollector::translateToLocal("entity." + entityName + ".name");
    return name;
}

int ItemMonsterPlacer::getColorFromDamage(int damage, int renderPass)
{
    const EntityEggInfo *info = EntityList::getEggInfo(damage);
    return info != nullptr ? (renderPass == 0 ? info->primaryColor : info->secondaryColor) : 0xffffff;
}

bool ItemMonsterPlacer::func_46058_c()
{
    return true;
}

int ItemMonsterPlacer::func_46057_a(int damage, int renderPass)
{
    return renderPass > 0 ? Item::func_46057_a(damage, renderPass) + 16 : Item::func_46057_a(damage, renderPass);
}

bool ItemMonsterPlacer::onItemUse(ItemStack *stack, EntityPlayer *player, World *world, int x, int y, int z, int side)
{
    if (world->multiplayerWorld)
        return true;

    const int_t clickedBlock = world->getBlockId(x, y, z);
    static const int_t offsetX[6] = {0, 0, 0, 0, -1, 1};
    static const int_t offsetY[6] = {-1, 1, 0, 0, 0, 0};
    static const int_t offsetZ[6] = {0, 0, -1, 1, 0, 0};
    if (side < 0 || side >= 6)
        return false;
    x += offsetX[side];
    y += offsetY[side];
    z += offsetZ[side];

    double yOffset = 0.0;
    if ((side == 1 && clickedBlock == Block::fence->blockID) || clickedBlock == Block::netherFence->blockID)
        yOffset = 0.5;

    Entity *spawned = spawnCreatureEntity(world, stack->getItemDamage(), static_cast<double>(x) + 0.5,
                                          static_cast<double>(y) + yOffset, static_cast<double>(z) + 0.5);
    if (spawned != nullptr)
    {
        // Java 1.5.2 ItemMonsterPlacer.java:61-63 - copy Anvil display name from spawn egg to mob.
        // Name tags live on EntityLiving in Java 1.6.4 (not on EntityLivingBase).
        EntityLiving *namedMob = EntityLiving::asLiving(spawned);
        if (namedMob != nullptr && stack->hasDisplayName())
        {
            namedMob->setCustomNameTag(stack->getDisplayName());
        }
        if (!player->capabilities.isCreativeMode)
        {
            --stack->stackSize;
        }
    }
    return true;
}

Entity *ItemMonsterPlacer::spawnCreatureEntity(World *world, int_t entityId, double x, double y, double z)
{
    if (EntityList::getEggInfo(entityId) == nullptr)
        return nullptr;
    if (isNewFeaturesMob(entityId) && !NewFeatures::enabledForWorld(world))
        return nullptr;

    Entity *entity = EntityList::createEntity(entityId, world);
    // Java 1.6.4 ItemMonsterPlacer only spawns EntityLiving mobs (never a player-like EntityLivingBase).
    if (entity == nullptr || !entity->isLivingMob())
    {
        delete entity;
        return nullptr;
    }

    EntityLiving *living = static_cast<EntityLiving *>(entity);
    living->setLocationAndAngles(x, y, z, world->rand.nextFloat() * 360.0f, 0.0f);
    living->initCreature();
    bool spawned = world->spawnEntityInWorld(living);
    living->playLivingSound();
    if (!spawned)
    {
        delete living;
        return nullptr;
    }
    return living;
}

bool ItemMonsterPlacer::spawnCreature(World *world, int_t entityId, double x, double y, double z)
{
    return spawnCreatureEntity(world, entityId, x, y, z) != nullptr;
}

void ItemMonsterPlacer::getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
    (void)tab;
    for (const auto &pair : EntityList::entityEggs)
    {
        if (isNewFeaturesMob(pair.second.spawnedID) && !NewFeatures::enabledForCurrentWorld())
            continue;
        list.push_back(new ItemStack(id, 1, pair.second.spawnedID));
    }
}
