#include "Mob1165.h"

#include <cmath>
#include <string>
#include <unordered_map>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockPortal.h"
#include "Brain1165.h"
#include "DamageSource.h"
#include "EnchantmentThorns.h"
#include "EntityLiving.h"
#include "EntityLookHelper.h"
#include "EntityJumpHelper.h"
#include "EntityMoveHelper.h"
#include "EntityPlayer.h"
#include "EntitySenses.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NewFeatures.h"
#include "PathNavigate.h"
#include "PlayerCapabilities.h"
#include "World.h"
#include "WorldProvider.h"
#include "java/Random.h"

namespace Mob1165
{

Kind kindOf(Entity *e)
{
    B1165::BrainMob *m = B1165::asBrainMob(e);
    return m != nullptr ? static_cast<Kind>(m->mobKind()) : NONE;
}

int blockId(const char *key)
{
    static std::unordered_map<std::string, int> cache;
    auto it = cache.find(key);
    if (it != cache.end())
        return it->second;
    Block *b = NewFeatures::findBlockByKey(key);
    const int id = b != nullptr ? b->blockID : -1;
    cache[key] = id;
    return id;
}

bool blockIs(World *world, int x, int y, int z, const char *key)
{
    const int id = blockId(key);
    return id >= 0 && world->getBlockId(x, y, z) == id;
}

bool isHoglinRepellent(World *world, int x, int y, int z)
{
    // from Mojang 1.16.5 data/minecraft/tags/blocks/hoglin_repellents.json.
    const int id = world->getBlockId(x, y, z);
    if (id == 0)
        return false;
    if (Block::portal != nullptr && id == Block::portal->blockID)
        return true;
    return id == blockId("warped_fungus") || id == blockId("respawn_anchor");
}

int_t damageToInt(float damage)
{
    return static_cast<int_t>(std::floor(damage + 0.5f));
}

double knockbackResistance(EntityLivingBase *e)
{
    if (B1165::BrainMob *m = B1165::asBrainMob(e))
        return m->knockbackResistance();
    EntityPlayer *p = dynamic_cast<EntityPlayer *>(e);
    if (p == nullptr || p->inventory == nullptr)
        return 0.0;
    // from Mojang 1.16.5 ArmorItem: netherite armour adds 0.1 each
    // (ArmorMaterials.NETHERITE knockbackResistance).
    static const int ids[4] = {NewFeatures::craftItemId("netherite_helmet"), NewFeatures::craftItemId("netherite_chestplate"),
                               NewFeatures::craftItemId("netherite_leggings"), NewFeatures::craftItemId("netherite_boots")};
    double r = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        ItemStack *s = p->inventory->armorInventory[i];
        if (s == nullptr)
            continue;
        for (int id : ids)
            if (id >= 0 && s->itemID == id)
                r += 0.1;
    }
    return r;
}

void knockback(EntityLivingBase *e, float strength, double x, double z)
{
    // from Mojang 1.16.5 LivingEntity.knockback.
    strength = (float)((double)strength * (1.0 - knockbackResistance(e)));
    if (strength <= 0.0f)
        return;
    e->isAirBorne = true;
    double len = std::sqrt(x * x + z * z);
    double nx = len < 1.0E-4 ? 0.0 : x / len;
    double nz = len < 1.0E-4 ? 0.0 : z / len;
    nx *= (double)strength;
    nz *= (double)strength;
    e->motionX = e->motionX / 2.0 - nx;
    e->motionY = e->onGround ? std::min(0.4, e->motionY / 2.0 + (double)strength) : e->motionY;
    e->motionZ = e->motionZ / 2.0 - nz;
}

bool hurtAndThrowTarget(EntityLiving *attacker, EntityLivingBase *target, float attackDamage, bool attackerIsBaby)
{
    // from Mojang 1.16.5 HoglinBase.hurtAndThrowTarget (level.random).
    Random &r = attacker->worldObj->rand;
    float damage;
    if (!attackerIsBaby && (int)attackDamage > 0)
        damage = attackDamage / 2.0f + (float)r.nextInt((int)attackDamage);
    else
        damage = attackDamage;
    const bool hurt = target->attackEntityFrom(DamageSource::causeMobDamage(attacker), damage);
    if (hurt)
    {
        // doEnchantDamageEffects: the target's Thorns (the attacker holds no
        // enchanted weapon), as EntityMob does in this port.
        EnchantmentThorns::func_92096_a(attacker, target, attacker->getRNG());
        if (!attackerIsBaby)
            throwTarget(attacker, target);
    }
    return hurt;
}

void throwTarget(EntityLiving *attacker, EntityLivingBase *target)
{
    // from Mojang 1.16.5 HoglinBase.throwTarget: ATTACK_KNOCKBACK is 1.0.
    const double kb = 1.0 - knockbackResistance(target);
    if (kb <= 0.0)
        return;
    Random &r = attacker->worldObj->rand;
    double dx = target->posX - attacker->posX;
    double dz = target->posZ - attacker->posZ;
    const float angle = (float)(r.nextInt(21) - 10);
    const double scale = kb * (double)(r.nextFloat() * 0.5f + 0.2f);
    // Vec3(dx, 0, dz).normalize().scale(scale).yRot(angle): yRot takes
    // radians, and Mojang passes -10..10 straight in.
    const double len = std::sqrt(dx * dx + dz * dz);
    dx = len < 1.0E-4 ? 0.0 : dx / len * scale;
    dz = len < 1.0E-4 ? 0.0 : dz / len * scale;
    const float c = MathHelper::cos(angle);
    const float s = MathHelper::sin(angle);
    const double rx = dx * (double)c + dz * (double)s;
    const double rz = dz * (double)c - dx * (double)s;
    const double up = kb * (double)r.nextFloat() * 0.5;
    target->addVelocity(rx, up, rz);
    target->velocityChanged = true;
}

bool piglinSafe(World *world)
{
    return world != nullptr && world->worldProvider != nullptr && world->worldProvider->isHellWorld;
}

void serverAiStep(EntityLiving *mob, const std::function<void()> &customServerAiStep)
{
    if (EntitySenses *s = mob->getEntitySenses())
        s->clearSensingCache();
    if (PathNavigate *n = mob->getNavigator())
        n->onUpdateNavigation();
    customServerAiStep();
    if (EntityMoveHelper *m = mob->getMoveHelper())
        m->onUpdateMoveHelper();
    if (EntityLookHelper *l = mob->getLookHelper())
        l->onUpdateLook();
    if (EntityJumpHelper *j = mob->getJumpHelper())
        j->doJump();
}

void playSound(Entity *e, const char *event, float volume, float pitch)
{
    if (e != nullptr && e->worldObj != nullptr && event != nullptr)
        e->worldObj->playSoundAtEntity(e, event, volume, pitch);
}

void loveHearts(EntityLivingBase *e)
{
    Random &r = e->getRNG();
    for (int i = 0; i < 7; ++i)
    {
        const double vx = r.nextGaussian() * 0.02;
        const double vy = r.nextGaussian() * 0.02;
        const double vz = r.nextGaussian() * 0.02;
        const double x = e->posX + (double)e->width * (2.0 * r.nextDouble() - 1.0);
        const double y = e->boundingBox->minY + (double)e->height * r.nextDouble() + 0.5;
        const double z = e->posZ + (double)e->width * (2.0 * r.nextDouble() - 1.0);
        e->worldObj->spawnParticle("heart", x, y, z, vx, vy, vz);
    }
}

void usePlayerItem(EntityPlayer *player, ItemStack *stack)
{
    if (player == nullptr || stack == nullptr || player->capabilities.isCreativeMode)
        return;
    --stack->stackSize;
    if (stack->stackSize <= 0)
        player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
}

int speedUpSecondsWhenFeeding(int ticksUntilAdult)
{
    return (int)((float)(ticksUntilAdult / 20) * 0.1f);
}

int lootUniformCount(Random &random, int min, int max)
{
    return min >= max ? min : random.nextInt(max - min + 1) + min;
}

int lootLooting(Random &random, int count, int looting)
{
    if (looting == 0)
        return count;
    const float f = (float)looting * random.nextFloat();
    return count + (int)std::floor(f + 0.5f);
}

void spawnAtLocation(EntityLivingBase *e, int itemId, int count, int damage)
{
    Item *item = (itemId >= 0 && itemId < Item::ITEM_LIST_SIZE) ? Item::itemsList[itemId] : nullptr;
    if (item == nullptr || count <= 0)
        return;
    const int max = item->getItemStackLimit();
    while (count > 0)
    {
        const int n = count < max ? count : max;
        count -= n;
        e->entityDropItem(new ItemStack(itemId, n, damage), 0.0f);
    }
}

bool finishConversion(EntityLiving *from, EntityLiving *into)
{
    into->setLocationAndAngles(from->posX, from->posY, from->posZ, from->rotationYaw, from->rotationPitch);
    if (!from->worldObj->spawnEntityInWorld(into))
    {
        delete into;
        return false;
    }
    if (from->ridingEntity != nullptr)
    {
        Entity *vehicle = from->ridingEntity;
        from->mountEntity(nullptr);
        into->mountEntity(vehicle);
    }
    from->setDead();
    return true;
}
}
