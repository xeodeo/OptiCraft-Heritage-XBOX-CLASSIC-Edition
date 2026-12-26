#include "EntityFish.h"
#include "java/Arithmetic.h"
#include "DamageSource.h"
#include "java/Math.h"

#include <cmath>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockLilyPad.h"
#include "EntityItem.h"
#include "EntityPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "MovingObjectPosition.h"
#include "NBTTagCompound.h"
#include "StatList.h"
#include "Vec3D.h"
#include "World.h"
#include "Enchantment.h"
#include "EnchantmentHelper.h"
#include "EntityXPOrb.h"
#include <algorithm>
#include "platform/PlatformTuning.h"

EntityFish::EntityFish(World *world)
    : Entity(world)
{
    ensureEntityInit();
    xTile = -1;
    yTile = -1;
    zTile = -1;
    inTile = 0;
    inGround = false;
    shake = 0;
    anglerEntityId = -1;
    bobberEntityId = -1;
    ticksInGround = 0;
    ticksInAir = 0;
    ticksCatchable = 0;
    fishPosRotationIncrements = 0;
    velocityX = velocityY = velocityZ = 0.0;
    setSize(0.25f, 0.25f);
    ignoreFrustumCheck = true;
}

EntityFish::EntityFish(World *world, double d, double d1, double d2)
    : EntityFish(world)
{
    setPosition(d, d1, d2);
    ignoreFrustumCheck = true;
}

EntityFish::EntityFish(World *world, EntityPlayer *entityplayer)
    : Entity(world)
{
    ensureEntityInit();
    xTile = -1;
    yTile = -1;
    zTile = -1;
    inTile = 0;
    inGround = false;
    shake = 0;
    anglerEntityId = entityplayer != nullptr ? entityplayer->entityId : -1;
    bobberEntityId = -1;
    if (entityplayer != nullptr)
        entityplayer->fishEntity = this;
    ticksInGround = 0;
    ticksInAir = 0;
    ticksCatchable = 0;
    fishPosRotationIncrements = 0;
    velocityX = velocityY = velocityZ = 0.0;
    setSize(0.25f, 0.25f);
    ignoreFrustumCheck = true;
    setLocationAndAngles(entityplayer->posX, entityplayer->posY + 1.62 - (double)entityplayer->yOffset,
                         entityplayer->posZ, entityplayer->rotationYaw, entityplayer->rotationPitch);
    posX -= MathHelper::cos((rotationYaw / 180.0f) * 3.1415927f) * 0.16f;
    posY -= 0.10000000149011612;
    posZ -= MathHelper::sin((rotationYaw / 180.0f) * 3.1415927f) * 0.16f;
    setPosition(posX, posY, posZ);
    yOffset = 0.0f;
    float f = 0.4f;
    motionX = -MathHelper::sin((rotationYaw / 180.0f) * 3.1415927f) * MathHelper::cos((rotationPitch / 180.0f) * 3.1415927f) * f;
    motionZ = MathHelper::cos((rotationYaw / 180.0f) * 3.1415927f) * MathHelper::cos((rotationPitch / 180.0f) * 3.1415927f) * f;
    motionY = -MathHelper::sin((rotationPitch / 180.0f) * 3.1415927f) * f;
    setFishHeading(motionX, motionY, motionZ, 1.5f, 1.0f);
}

void EntityFish::entityInit() {}

EntityPlayer *EntityFish::getAngler() const
{
    if (worldObj == nullptr || anglerEntityId < 0)
        return nullptr;
    return dynamic_cast<EntityPlayer *>(worldObj->getEntityByID(anglerEntityId));
}

Entity *EntityFish::getBobber() const
{
    if (worldObj == nullptr || bobberEntityId < 0)
        return nullptr;
    return worldObj->getEntityByID(bobberEntityId);
}

void EntityFish::setBobber(Entity *entity)
{
    bobberEntityId = entity != nullptr ? entity->entityId : -1;
}

void EntityFish::setEntityDead()
{
    EntityPlayer *angler = getAngler();
    if (angler != nullptr && angler->fishEntity == this)
        angler->fishEntity = nullptr;
    anglerEntityId = -1;
    bobberEntityId = -1;
    Entity::setEntityDead();
}

void EntityFish::setFishHeading(double d, double d1, double d2, float f, float f1)
{
    float f2 = MathHelper::sqrt_double(d * d + d1 * d1 + d2 * d2);
    d /= (double)f2;
    d1 /= (double)f2;
    d2 /= (double)f2;
    d += rand.nextGaussian() * 0.0074999998323619366 * (double)f1;
    d1 += rand.nextGaussian() * 0.0074999998323619366 * (double)f1;
    d2 += rand.nextGaussian() * 0.0074999998323619366 * (double)f1;
    d *= (double)f;
    d1 *= (double)f;
    d2 *= (double)f;
    motionX = d;
    motionY = d1;
    motionZ = d2;
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
    const float dx = static_cast<float>(d);
    const float dy = static_cast<float>(d1);
    const float dz = static_cast<float>(d2);
    const float f3 = MathHelper::sqrt_float(dx * dx + dz * dz);
    prevRotationYaw = rotationYaw = std::atan2(dx, dz) * 180.0f / 3.1415927f;
    prevRotationPitch = rotationPitch = std::atan2(dy, f3) * 180.0f / 3.1415927f;
#else
    float f3 = MathHelper::sqrt_double(d * d + d2 * d2);
    prevRotationYaw = rotationYaw = (float)((JavaMath::atan2(d, d2) * 180.0) / 3.1415927410125732);
    prevRotationPitch = rotationPitch = (float)((JavaMath::atan2(d1, (double)f3) * 180.0) / 3.1415927410125732);
#endif
    ticksInGround = 0;
}

void EntityFish::setVelocity(double d, double d1, double d2)
{
    velocityX = motionX = d;
    velocityY = motionY = d1;
    velocityZ = motionZ = d2;
}

void EntityFish::onUpdate()
{
    Entity::onUpdate();

    if (fishPosRotationIncrements > 0)
    {
        double d = posX + (fishX - posX) / (double)fishPosRotationIncrements;
        double d1 = posY + (fishY - posY) / (double)fishPosRotationIncrements;
        double d2 = posZ + (fishZ - posZ) / (double)fishPosRotationIncrements;
        double d4;
        for (d4 = fishYaw - (double)rotationYaw; d4 < -180.0; d4 += 360.0) {}
        for (; d4 >= 180.0; d4 -= 360.0) {}
        rotationYaw += (float)(d4 / (double)fishPosRotationIncrements);
        rotationPitch += (float)((fishPitch - (double)rotationPitch) / (double)fishPosRotationIncrements);
        --fishPosRotationIncrements;
        setPosition(d, d1, d2);
        setRotation(rotationYaw, rotationPitch);
        return;
    }

    if (!worldObj->multiplayerWorld)
    {
        EntityPlayer *angler = getAngler();
        if (angler == nullptr)
        {
            setEntityDead();
            return;
        }
        ItemStack *itemstack = angler->getCurrentEquippedItem();
        if (angler->isDead || !angler->isEntityAlive() || itemstack == nullptr ||
            itemstack->getItem() != Item::fishingRod || getDistanceSqToEntity(angler) > 1024.0)
        {
            setEntityDead();
            return;
        }
        Entity *bobber = getBobber();
        if (bobber != nullptr)
        {
            if (bobber->isDead)
                setBobber(nullptr);
            else
            {
                posX = bobber->posX;
                posY = bobber->boundingBox->minY + (double)bobber->height * 0.8;
                posZ = bobber->posZ;
                return;
            }
        }
    }

    if (shake > 0)
        --shake;

    if (inGround)
    {
        int_t i = worldObj->getBlockId(xTile, yTile, zTile);
        if (i != inTile)
        {
            inGround = false;
            motionX *= rand.nextFloat() * 0.2f;
            motionY *= rand.nextFloat() * 0.2f;
            motionZ *= rand.nextFloat() * 0.2f;
            ticksInGround = 0;
            ticksInAir = 0;
        }
        else
        {
            ++ticksInGround;
            if (ticksInGround == 1200)
                setEntityDead();
            return;
        }
    }
    else
    {
        ++ticksInAir;
    }

    Vec3D *vec3d = Vec3D::createVector(posX, posY, posZ);
    Vec3D *vec3d1 = Vec3D::createVector(posX + motionX, posY + motionY, posZ + motionZ);
    MovingObjectPosition *movingobjectposition = worldObj->rayTraceBlocks(vec3d, vec3d1);
    vec3d = Vec3D::createVector(posX, posY, posZ);
    vec3d1 = Vec3D::createVector(posX + motionX, posY + motionY, posZ + motionZ);
    if (movingobjectposition != nullptr)
        vec3d1 = Vec3D::createVector(movingobjectposition->hitVec->xCoord, movingobjectposition->hitVec->yCoord, movingobjectposition->hitVec->zCoord);

    Entity *entity = nullptr;
    EntityPlayer *angler = getAngler();
    const auto &list = worldObj->getEntitiesWithinAABBExcludingEntity(this,
        boundingBox->addCoord(motionX, motionY, motionZ)->expand(1.0, 1.0, 1.0));
    double nearest = 0.0;
    for (Entity *entity1 : list)
    {
        if (!entity1->canBeCollidedWith() || (entity1 == angler && ticksInAir < 5))
            continue;
        float f2 = 0.3f;
        AxisAlignedBB *axisalignedbb = entity1->boundingBox->expand(f2, f2, f2);
        MovingObjectPosition *mop = axisalignedbb->calculateIntercept(vec3d, vec3d1);
        if (mop == nullptr)
            continue;
        double hitDist = vec3d->distanceTo(mop->hitVec);
        if (hitDist < nearest || nearest == 0.0)
        {
            entity = entity1;
            nearest = hitDist;
        }
        delete mop;
    }

    if (entity != nullptr)
    {
        delete movingobjectposition;
        movingobjectposition = new MovingObjectPosition(entity);
    }

    if (movingobjectposition != nullptr)
    {
        if (movingobjectposition->entityHit != nullptr)
        {
            if (movingobjectposition->entityHit->attackEntityFrom(DamageSource::causeThrownDamage(this, angler), 0))
                setBobber(movingobjectposition->entityHit);
        }
        else
        {
            inGround = true;
        }
    }
    delete movingobjectposition;

    if (inGround)
        return;

    moveEntity(motionX, motionY, motionZ);
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
    const float motionXf = static_cast<float>(motionX);
    const float motionYf = static_cast<float>(motionY);
    const float motionZf = static_cast<float>(motionZ);
    const float f = MathHelper::sqrt_float(motionXf * motionXf + motionZf * motionZf);
    rotationYaw = std::atan2(motionXf, motionZf) * 180.0f / 3.1415927f;
    for (rotationPitch = std::atan2(motionYf, f) * 180.0f / 3.1415927f;
#else
    float f = MathHelper::sqrt_double(motionX * motionX + motionZ * motionZ);
    rotationYaw = (float)((JavaMath::atan2(motionX, motionZ) * 180.0) / 3.1415927410125732);
    for (rotationPitch = (float)((JavaMath::atan2(motionY, (double)f) * 180.0) / 3.1415927410125732);
#endif
         rotationPitch - prevRotationPitch < -180.0f; prevRotationPitch -= 360.0f) {}
    for (; rotationPitch - prevRotationPitch >= 180.0f; prevRotationPitch += 360.0f) {}
    for (; rotationYaw - prevRotationYaw < -180.0f; prevRotationYaw -= 360.0f) {}
    for (; rotationYaw - prevRotationYaw >= 180.0f; prevRotationYaw += 360.0f) {}
    rotationPitch = prevRotationPitch + (rotationPitch - prevRotationPitch) * 0.2f;
    rotationYaw = prevRotationYaw + (rotationYaw - prevRotationYaw) * 0.2f;

    float drag = 0.92f;
    if (onGround || isCollidedHorizontally)
        drag = 0.5f;

    const int_t slices = 5;
    double waterFraction = 0.0;
    for (int_t l = 0; l < slices; ++l)
    {
        double d8 = boundingBox->minY + ((boundingBox->maxY - boundingBox->minY) * (double)l) / (double)slices;
        double d9 = boundingBox->minY + ((boundingBox->maxY - boundingBox->minY) * (double)(l + 1)) / (double)slices;
        AxisAlignedBB *slice = AxisAlignedBB::getBoundingBoxFromPool(boundingBox->minX, d8, boundingBox->minZ,
                                                                     boundingBox->maxX, d9, boundingBox->maxZ);
        if (worldObj->isAABBInMaterial(slice, Material::water))
            waterFraction += 1.0 / (double)slices;
    }

    // Java 1.7.10 EntityFishHook.java:262-372: a fish approaches (wake trail), bites
    // (splash, bubbles, the bobber dips) and stays catchable for 10-30 ticks. Rain speeds it
    // up, no sky slows it down, Lure takes 5 s per level off the wait. Java does this on the
    // server and sends the particles; single player here runs it on the world directly.
    if (!worldObj->multiplayerWorld && waterFraction > 0.0)
    {
        const int_t bx = MathHelper::floor_double(posX);
        const int_t by = MathHelper::floor_double(posY) + 1;
        const int_t bz = MathHelper::floor_double(posZ);
        int_t speed = 1;
        if (rand.nextFloat() < 0.25f && worldObj->canLightningStrikeAt(bx, by, bz))
            speed = 2;
        if (rand.nextFloat() < 0.5f && !worldObj->canBlockSeeTheSky(bx, by, bz))
            --speed;

        if (ticksCatchable > 0)
        {
            --ticksCatchable;
            if (ticksCatchable <= 0)
            {
                ticksCaughtDelay = 0;
                ticksCatchableDelay = 0;
            }
        }
        else if (ticksCatchableDelay > 0)
        {
            ticksCatchableDelay -= speed;
            if (ticksCatchableDelay <= 0)
            {
                motionY -= 0.20000000298023224;
                worldObj->playSoundAtEntity(this, "random.splash", 0.25f, 1.0f + rand.nextFloatDifference() * 0.4f);
                const float surface = (float)MathHelper::floor_double(boundingBox->minY);
                const int_t count = (int_t)(1.0f + width * 20.0f);
                spawnServerParticles("bubble", posX, surface + 1.0f, posZ, count, width, 0.0, width, 0.2f);
                spawnServerParticles("wake", posX, surface + 1.0f, posZ, count, width, 0.0, width, 0.2f);
                ticksCatchable = MathHelper::getRandomIntegerInRange(rand, 10, 30);
            }
            else
            {
                fishApproachAngle = (float)((double)fishApproachAngle + rand.nextGaussian() * 4.0);
                const float angle = fishApproachAngle * 0.017453292f;
                const float sinA = MathHelper::sin(angle);
                const float cosA = MathHelper::cos(angle);
                const double fx = posX + (double)(sinA * (float)ticksCatchableDelay * 0.1f);
                const double fy = (double)((float)MathHelper::floor_double(boundingBox->minY) + 1.0f);
                const double fz = posZ + (double)(cosA * (float)ticksCatchableDelay * 0.1f);
                if (rand.nextFloat() < 0.15f)
                    spawnServerParticles("bubble", fx, fy - 0.10000000149011612, fz, 1, sinA, 0.1, cosA, 0.0f);
                const float wx = sinA * 0.04f;
                const float wz = cosA * 0.04f;
                spawnServerParticles("wake", fx, fy, fz, 0, wz, 0.01, -wx, 1.0f);
                spawnServerParticles("wake", fx, fy, fz, 0, -wz, 0.01, wx, 1.0f);
            }
        }
        else if (ticksCaughtDelay > 0)
        {
            ticksCaughtDelay -= speed;
            float chance = 0.15f;
            if (ticksCaughtDelay < 20)
                chance = (float)((double)chance + (double)(20 - ticksCaughtDelay) * 0.05);
            else if (ticksCaughtDelay < 40)
                chance = (float)((double)chance + (double)(40 - ticksCaughtDelay) * 0.02);
            else if (ticksCaughtDelay < 60)
                chance = (float)((double)chance + (double)(60 - ticksCaughtDelay) * 0.01);
            if (rand.nextFloat() < chance)
            {
                const float angle = randomFloatClamp(0.0f, 360.0f) * 0.017453292f;
                const float dist = randomFloatClamp(25.0f, 60.0f);
                const double sx = posX + (double)(MathHelper::sin(angle) * dist * 0.1f);
                const double sy = (double)((float)MathHelper::floor_double(boundingBox->minY) + 1.0f);
                const double sz = posZ + (double)(MathHelper::cos(angle) * dist * 0.1f);
                spawnServerParticles("splash", sx, sy, sz, 2 + rand.nextInt(2), 0.10000000149011612, 0.0, 0.10000000149011612, 0.0f);
            }
            if (ticksCaughtDelay <= 0)
            {
                fishApproachAngle = randomFloatClamp(0.0f, 360.0f);
                ticksCatchableDelay = MathHelper::getRandomIntegerInRange(rand, 20, 80);
            }
        }
        else
        {
            ticksCaughtDelay = MathHelper::getRandomIntegerInRange(rand, 100, 900);
            EntityPlayer *owner = getAngler();
            if (owner != nullptr && Enchantment::lure != nullptr)
                ticksCaughtDelay -= EnchantmentHelper::getEnchantmentLevel(Enchantment::lure->effectId,
                                                                           owner->getCurrentEquippedItem()) * 20 * 5;
        }

        if (ticksCatchable > 0)
            motionY -= (double)(rand.nextFloatProduct3()) * 0.2;
    }

    double buoyancy = waterFraction * 2.0 - 1.0;
    motionY += 0.039999999105930328 * buoyancy;
    if (waterFraction > 0.0)
    {
        drag = (float)((double)drag * 0.9);
        motionY *= 0.8;
    }
    motionX *= drag;
    motionY *= drag;
    motionZ *= drag;
    setPosition(posX, posY, posZ);
}

namespace
{
// Java 1.7.10 EntityFishHook JUNK / VALUABLES / FISH (EntityFishHook.java:5-30) with
// WeightedRandomFishable: weight, the item, the most damage it may come with and whether it
// gets a level-30 random enchantment.
struct FishLoot
{
    Item **item;          // pointer to the Item::xxx static (filled after Item::initItems)
    Block **block;        // or a block
    int count;
    int damage;
    int weight;
    float maxDamagePercent;
    bool enchantable;
};

Block *s_tripwireHook = nullptr;
Block *s_lilyPad = nullptr;

const FishLoot kJunk[] = {
    {&Item::bootsLeather, nullptr, 1, 0, 10, 0.9f, false},
    {&Item::leather, nullptr, 1, 0, 10, 0.0f, false},
    {&Item::bone, nullptr, 1, 0, 10, 0.0f, false},
    {&Item::potion, nullptr, 1, 0, 10, 0.0f, false},
    {&Item::silk, nullptr, 1, 0, 5, 0.0f, false},
    {&Item::fishingRod, nullptr, 1, 0, 2, 0.9f, false},
    {&Item::bowlEmpty, nullptr, 1, 0, 10, 0.0f, false},
    {&Item::stick, nullptr, 1, 0, 5, 0.0f, false},
    {&Item::dyePowder, nullptr, 10, 0, 1, 0.0f, false},
    {nullptr, &s_tripwireHook, 1, 0, 10, 0.0f, false},
    {&Item::rottenFlesh, nullptr, 1, 0, 10, 0.0f, false},
};
const FishLoot kValuables[] = {
    {nullptr, &s_lilyPad, 1, 0, 1, 0.0f, false},
    {&Item::nameTag, nullptr, 1, 0, 1, 0.0f, false},
    {&Item::saddle, nullptr, 1, 0, 1, 0.0f, false},
    {&Item::bow, nullptr, 1, 0, 1, 0.25f, true},
    {&Item::fishingRod, nullptr, 1, 0, 1, 0.25f, true},
    {&Item::book, nullptr, 1, 0, 1, 0.0f, true},
};
const FishLoot kFishTable[] = {
    {&Item::fishRaw, nullptr, 1, 0, 60, 0.0f, false},
    {&Item::fishRaw, nullptr, 1, 1, 25, 0.0f, false},
    {&Item::fishRaw, nullptr, 1, 2, 2, 0.0f, false},
    {&Item::fishRaw, nullptr, 1, 3, 13, 0.0f, false},
};

template <size_t N>
ItemStack *pickLoot(Random &rand, const FishLoot (&table)[N])
{
    s_tripwireHook = Block::tripWireSource;
    s_lilyPad = Block::waterlily;
    // WeightedRandom.getRandomItem: nextInt(total weight), walk the list.
    int total = 0;
    for (const FishLoot &e : table)
        total += e.weight;
    int roll = rand.nextInt(total);
    const FishLoot *chosen = &table[0];
    for (const FishLoot &e : table)
    {
        roll -= e.weight;
        if (roll < 0)
        {
            chosen = &e;
            break;
        }
    }
    ItemStack *stack = nullptr;
    if (chosen->item != nullptr && *chosen->item != nullptr)
        stack = new ItemStack(*chosen->item, chosen->count, chosen->damage);
    else if (chosen->block != nullptr && *chosen->block != nullptr)
        stack = new ItemStack(*chosen->block, chosen->count, chosen->damage);
    else
        return new ItemStack(Item::fishRaw, 1, 0);
    // WeightedRandomFishable.getItemStack: random wear up to maxDamagePercent, then the
    // enchantment (books become enchanted books inside addRandomEnchantment).
    if (chosen->maxDamagePercent > 0.0f)
    {
        const int maxDamage = stack->getMaxDamage();
        const int limit = (int)(chosen->maxDamagePercent * (float)maxDamage);
        int damage = maxDamage - rand.nextInt(rand.nextInt(std::max(1, limit)) + 1);
        if (damage > limit)
            damage = limit;
        if (damage < 1)
            damage = 1;
        stack->setItemDamage(damage);
    }
    if (chosen->enchantable)
        EnchantmentHelper::addRandomEnchantment(rand, stack, 30);
    return stack;
}
} // namespace

// Java 1.7.10 EntityFishHook.func_146033_f: junk 10 %, treasure 5 %, fish the rest; each
// Luck of the Sea level moves 2.5 % from junk and 1 % to treasure, each Lure level takes
// 1 % from both.
ItemStack *EntityFish::rollFishingLoot(EntityPlayer *angler)
{
    float roll = worldObj->rand.nextFloat();
    ItemStack *rod = angler != nullptr ? angler->getCurrentEquippedItem() : nullptr;
    const int luck = Enchantment::luckOfTheSea != nullptr ? EnchantmentHelper::getEnchantmentLevel(Enchantment::luckOfTheSea->effectId, rod) : 0;
    const int lure = Enchantment::lure != nullptr ? EnchantmentHelper::getEnchantmentLevel(Enchantment::lure->effectId, rod) : 0;
    const float junk = MathHelper::clamp_float(0.1f - (float)luck * 0.025f - (float)lure * 0.01f, 0.0f, 1.0f);
    const float treasure = MathHelper::clamp_float(0.05f + (float)luck * 0.01f - (float)lure * 0.01f, 0.0f, 1.0f);
    if (roll < junk)
    {
        if (angler != nullptr && StatList::junkFishedStat != nullptr)
            angler->addStat(StatList::junkFishedStat, 1);
        return pickLoot(rand, kJunk);
    }
    roll -= junk;
    if (roll < treasure)
    {
        if (angler != nullptr && StatList::treasureFishedStat != nullptr)
            angler->addStat(StatList::treasureFishedStat, 1);
        return pickLoot(rand, kValuables);
    }
    if (angler != nullptr)
        angler->addStat(StatList::fishCaughtStat, 1);
    return pickLoot(rand, kFishTable);
}

// WorldServer.func_147487_a as the 1.7.10 client replays it (NetHandlerPlayClient
// .handleParticles): count 0 = one particle moving at offset*speed, otherwise `count`
// particles scattered by a gaussian of the offsets with gaussian*speed velocities.
void EntityFish::spawnServerParticles(const char *name, double x, double y, double z, int_t count,
                                      double ox, double oy, double oz, float speed)
{
    if (count == 0)
    {
        worldObj->spawnParticle(name, x, y, z, speed * ox, speed * oy, speed * oz);
        return;
    }
    for (int_t i = 0; i < count; ++i)
    {
        const double dx = rand.nextGaussian() * ox;
        const double dy = rand.nextGaussian() * oy;
        const double dz = rand.nextGaussian() * oz;
        const double vx = rand.nextGaussian() * speed;
        const double vy = rand.nextGaussian() * speed;
        const double vz = rand.nextGaussian() * speed;
        worldObj->spawnParticle(name, x + dx, y + dy, z + dz, vx, vy, vz);
    }
}

float EntityFish::randomFloatClamp(float minimum, float maximum)
{
    return minimum >= maximum ? minimum : rand.nextFloat() * (maximum - minimum) + minimum;
}

void EntityFish::handleHealthUpdate(byte_t byte0)
{
    if (byte0 == 31)
        catchFish();
}

int_t EntityFish::catchFish()
{
    EntityPlayer *angler = getAngler();
    if (angler == nullptr || worldObj == nullptr)
    {
        setEntityDead();
        return 0;
    }

    int_t rodDamage = 0;
    Entity *bobber = getBobber();
    if (bobber != nullptr)
    {
        double dx = angler->posX - posX;
        double dy = angler->posY - posY;
        double dz = angler->posZ - posZ;
        double distance = MathHelper::sqrt_double(dx * dx + dy * dy + dz * dz);
        bobber->motionX += dx * 0.1;
        bobber->motionY += dy * 0.1 + (double)MathHelper::sqrt_double(distance) * 0.08;
        bobber->motionZ += dz * 0.1;
        rodDamage = 3;
    }
    else if (ticksCatchable > 0)
    {
        EntityItem *caughtFish = new EntityItem(worldObj, posX, posY, posZ, rollFishingLoot(angler));
        double dx = angler->posX - posX;
        double dy = angler->posY - posY;
        double dz = angler->posZ - posZ;
        double distance = MathHelper::sqrt_double(dx * dx + dy * dy + dz * dz);
        caughtFish->motionX = dx * 0.1;
        caughtFish->motionY = dy * 0.1 + (double)MathHelper::sqrt_double(distance) * 0.08;
        caughtFish->motionZ = dz * 0.1;
        if (!worldObj->entityJoinedWorld(caughtFish))
            delete caughtFish;
        // Java 1.7.10 EntityFishHook.handleHookRetraction: 1-6 experience per catch.
        EntityXPOrb *orb = new EntityXPOrb(angler->worldObj, angler->posX, angler->posY + 0.5, angler->posZ + 0.5,
                                           rand.nextInt(6) + 1);
        if (!angler->worldObj->entityJoinedWorld(orb))
            delete orb;
        rodDamage = 1;
    }
    if (inGround)
        rodDamage = 2;
    setEntityDead();
    return rodDamage;
}

void EntityFish::setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i)
{
    fishX = d;
    fishY = d1;
    fishZ = d2;
    fishYaw = f;
    fishPitch = f1;
    fishPosRotationIncrements = i;
    motionX = velocityX;
    motionY = velocityY;
    motionZ = velocityZ;
}

void EntityFish::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
    nbttagcompound->setShort("xTile", JavaArithmetic::shortFromBits(static_cast<ushort_t>(xTile)));
    nbttagcompound->setShort("yTile", JavaArithmetic::shortFromBits(static_cast<ushort_t>(yTile)));
    nbttagcompound->setShort("zTile", JavaArithmetic::shortFromBits(static_cast<ushort_t>(zTile)));
    nbttagcompound->setByte("inTile", JavaArithmetic::byteFromBits(static_cast<ubyte_t>(inTile)));
    nbttagcompound->setByte("shake", JavaArithmetic::byteFromBits(static_cast<ubyte_t>(shake)));
    nbttagcompound->setByte("inGround", (byte_t)(inGround ? 1 : 0));
}

void EntityFish::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
    xTile = nbttagcompound->getShort("xTile");
    yTile = nbttagcompound->getShort("yTile");
    zTile = nbttagcompound->getShort("zTile");
    inTile = nbttagcompound->getByte("inTile") & 0xff;
    shake = nbttagcompound->getByte("shake") & 0xff;
    inGround = nbttagcompound->getByte("inGround") == 1;
}

bool EntityFish::canBeCollidedWith()
{
    return false;
}

float EntityFish::getShadowSize()
{
    return 0.0f;
}

bool EntityFish::isInRangeToRenderDist(double d)
{
    double range = boundingBox->getAverageEdgeLength() * 4.0;
    range *= 64.0;
    return d < range * range;
}
