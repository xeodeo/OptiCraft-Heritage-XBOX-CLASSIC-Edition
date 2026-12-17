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
#include "EntityHorse.h"
#include "EnumMovingObjectType.h"
#include "Material.h"
#include "MovingObjectPosition.h"
#include <memory>

// LCE TU19 SpawnEggItem: the low 12 bits of the damage are the entity id and
// the high bits carry extra data (horse type + 1 for the donkey and mule eggs).
static int eggEntityId(int damage) { return damage & 0xFFF; }
static int eggExtra(int damage) { return (damage >> 12) & 0xF; }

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
    const int damage = stack->getItemDamage();
    const std::string entityName = EntityList::getStringFromID(eggEntityId(damage));
    // Horse-type eggs (extra = type + 1): 2 donkey, 3 mule, 4 zombie horse, 5 skeleton horse.
    static const char *const kHorseEggNames[] = {"entity.donkey.name", "entity.mule.name",
                                                 "entity.zombiehorse.name", "entity.skeletonhorse.name"};
    if (eggEntityId(damage) == 100 && eggExtra(damage) >= 2 && eggExtra(damage) <= 5)
        name += " " + StatCollector::translateToLocal(kHorseEggNames[eggExtra(damage) - 2]);
    else if (!entityName.empty())
        name += " " + StatCollector::translateToLocal("entity." + entityName + ".name");
    return name;
}

int ItemMonsterPlacer::getColorFromDamage(int damage, int renderPass)
{
    const int extra = eggExtra(damage);
    // LCE colours for the donkey (type 1) and mule (type 2) eggs.
    if (eggEntityId(damage) == 100 && extra == 2)
        return renderPass == 0 ? 0x534539 : 0x867566;
    if (eggEntityId(damage) == 100 && extra == 3)
        return renderPass == 0 ? 0x1b0200 : 0x51331d;
    // Zombie and skeleton horse eggs: not in Java 1.6.4 or LCE TU19 (there they only come
    // from /summon); added at the user's request with the Java 1.11 egg colours.
    if (eggEntityId(damage) == 100 && extra == 4)
        return renderPass == 0 ? 0x315234 : 0x97c284;
    if (eggEntityId(damage) == 100 && extra == 5)
        return renderPass == 0 ? 0xc1c1c1 : 0xffffff;
    const EntityEggInfo *info = EntityList::getEggInfo(eggEntityId(damage));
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

    const int damage = stack->getItemDamage();
    EntityHorse::s_eggForcedType = (eggEntityId(damage) == 100 && eggExtra(damage) > 0) ? eggExtra(damage) - 1 : -1;
    Entity *spawned = spawnCreatureEntity(world, eggEntityId(damage), static_cast<double>(x) + 0.5,
                                          static_cast<double>(y) + yOffset, static_cast<double>(z) + 0.5);
    EntityHorse::s_eggForcedType = -1;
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

ItemStack *ItemMonsterPlacer::onItemRightClick(ItemStack *stack, World *world, EntityPlayer *player)
{
    // Java 1.6.4 ItemMonsterPlacer.java:75-110.
    if (stack == nullptr || world == nullptr || player == nullptr || world->multiplayerWorld)
        return stack;
    std::unique_ptr<MovingObjectPosition> hit(getMovingObjectPositionFromPlayer(world, player, true));
    if (hit == nullptr || hit->typeOfHit != EnumMovingObjectType::TILE)
        return stack;
    const int_t x = hit->blockX;
    const int_t y = hit->blockY;
    const int_t z = hit->blockZ;
    if (!world->canMineBlock(player, x, y, z) || !player->canPlayerEdit(x, y, z, hit->sideHit, stack))
        return stack;
    if (world->getBlockMaterial(x, y, z) != Material::water)
        return stack;
    const int damage = stack->getItemDamage();
    EntityHorse::s_eggForcedType = (eggEntityId(damage) == 100 && eggExtra(damage) > 0) ? eggExtra(damage) - 1 : -1;
    Entity *spawned = spawnCreatureEntity(world, eggEntityId(damage), static_cast<double>(x), static_cast<double>(y),
                                          static_cast<double>(z));
    EntityHorse::s_eggForcedType = -1;
    if (spawned != nullptr)
    {
        EntityLiving *namedMob = EntityLiving::asLiving(spawned);
        if (namedMob != nullptr && stack->hasDisplayName())
            namedMob->setCustomNameTag(stack->getDisplayName());
        if (!player->capabilities.isCreativeMode)
            --stack->stackSize;
    }
    return stack;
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
    living->onSpawnWithEgg(); // Java 1.6.4: onSpawnWithEgg(null)
    bool spawned = world->spawnEntityInWorld(living);
    living->playLivingSound();
    if (!spawned)
    {
        // onSpawnWithEgg may have mounted a spider jockey's skeleton (already in the world) on it.
        if (living->riddenByEntity != nullptr)
            living->riddenByEntity->mountEntity(nullptr);
        delete living;
        return nullptr;
    }
    return living;
}

bool ItemMonsterPlacer::spawnCreature(World *world, int_t entityId, double x, double y, double z)
{
    // Callers (dispenser) pass the raw egg damage: honour the LCE donkey/mule bits.
    EntityHorse::s_eggForcedType = (eggEntityId(entityId) == 100 && eggExtra(entityId) > 0) ? eggExtra(entityId) - 1 : -1;
    const bool ok = spawnCreatureEntity(world, eggEntityId(entityId), x, y, z) != nullptr;
    EntityHorse::s_eggForcedType = -1;
    return ok;
}

void ItemMonsterPlacer::getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
    (void)tab;
    for (const auto &pair : EntityList::entityEggs)
    {
        if (isNewFeaturesMob(pair.second.spawnedID) && !NewFeatures::enabledForCurrentWorld())
            continue;
        list.push_back(new ItemStack(id, 1, pair.second.spawnedID));
        if (pair.second.spawnedID == 100)
        {
            // LCE TU19 creative menu: donkey and mule eggs right after the horse.
            list.push_back(new ItemStack(id, 1, 100 | (2 << 12)));
            list.push_back(new ItemStack(id, 1, 100 | (3 << 12)));
            // Zombie and skeleton horse eggs after them (user request, see getColorFromDamage).
            list.push_back(new ItemStack(id, 1, 100 | (4 << 12)));
            list.push_back(new ItemStack(id, 1, 100 | (5 << 12)));
        }
    }
}
