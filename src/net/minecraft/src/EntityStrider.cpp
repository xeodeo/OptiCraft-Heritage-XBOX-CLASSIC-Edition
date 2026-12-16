#include "AttributeInstance.h"
#include "EntityStrider.h"
#include "SharedMonsterAttributes.h"

#include <algorithm>
#include <cmath>
#include <typeinfo>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EntityAIBase.h"
#include "EntityAIFollowParent.h"
#include "EntityAILookIdle.h"
#include "EntityAIMate.h"
#include "EntityAIPanic.h"
#include "EntityAITempt.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityMoveHelper.h"
#include "EntityPigZombie.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "NewFeature1165Items.h"
#include "NewFeatures.h"
#include "PathNavigate.h"
#include "PlayerCapabilities.h"
#include "SpawnerAnimals.h"
#include "World.h"

namespace
{

// Mojang 1.16.5 Attributes.MOVEMENT_SPEED for Strider.
constexpr float kStriderBaseSpeed = 0.175f;

// Lightweight panic wrapper so EntityStrider knows when it is retreating
// (plays entity.strider.retreat and suppresses idle ambient sound, Strider.java:299).
class EntityAIStriderPanic : public EntityAIPanic
{
public:
    EntityAIStriderPanic(EntityStrider *s, float speed, int_t *panicTimer)
        : EntityAIPanic(s, speed), timer(panicTimer)
    {
    }

    void startExecuting() override
    {
        EntityAIPanic::startExecuting();
        if (timer != nullptr)
            *timer = 20;
    }

    void updateTask() override
    {
        EntityAIPanic::updateTask();
        if (timer != nullptr)
            *timer = 20;
    }

private:
    int_t *timer;
};

// From Mojang 1.16.5 Strider.StriderGoToLavaGoal (search radius 8, vertical +-2).
// Uses EntityMoveHelper directly instead of 1.5.2 PathFinder (which rejects lava
// as impassable) and checks world->blockExists before every lookup so it never
// forces neighbour chunks to load on console.
class EntityAIStriderGoToLava : public EntityAIBase
{
public:
    EntityAIStriderGoToLava(EntityStrider *s, float spd)
        : strider(s), speed(spd)
    {
        setMutexBits(1);
    }

    bool shouldExecute() override
    {
        if (strider == nullptr || strider->worldObj == nullptr)
            return false;
        if (strider->riddenByEntity != nullptr || strider->isStandingOnLava() || strider->handleLavaMovement())
            return false;
        if (searchCooldown > 0)
        {
            --searchCooldown;
            return false;
        }
        searchCooldown = 40 + strider->getRNG().nextInt(40);
        return findNearestLava();
    }

    bool continueExecuting() override
    {
        if (strider == nullptr || strider->riddenByEntity != nullptr)
            return false;
        if (strider->isStandingOnLava() || strider->handleLavaMovement())
            return false;
        if (tryTicks > 120)
            return false;
        return isLavaWithAirAbove(targetX, targetY, targetZ);
    }

    void startExecuting() override
    {
        tryTicks = 0;
        moveTowardTarget();
    }

    void updateTask() override
    {
        ++tryTicks;
        if (tryTicks % 10 == 0)
            moveTowardTarget();
    }

private:
    bool isLavaWithAirAbove(int_t x, int_t y, int_t z) const
    {
        if (!strider->isLavaBlockSafe(x, y, z))
            return false;
        if (!strider->worldObj->blockExists(x, y + 1, z))
            return false;
        return strider->worldObj->getBlockId(x, y + 1, z) == 0;
    }

    bool findNearestLava()
    {
        const int_t ox = MathHelper::floor_double(strider->posX);
        const int_t oy = MathHelper::floor_double(strider->boundingBox->minY);
        const int_t oz = MathHelper::floor_double(strider->posZ);

        int_t bestDistSq = 0x7FFFFFFF;
        bool found = false;

        // Spiral-like ring scan up to radius 8, dy in [-2..2].
        for (int_t dy = -2; dy <= 2; ++dy)
        {
            const int_t y = oy + dy;
            if (y <= 1 || y >= 125)
                continue;
            for (int_t dx = -8; dx <= 8; dx += 2)
            {
                for (int_t dz = -8; dz <= 8; dz += 2)
                {
                    const int_t distSq = dx * dx + dz * dz + dy * dy * 4;
                    if (distSq >= bestDistSq)
                        continue;
                    if (isLavaWithAirAbove(ox + dx, y, oz + dz))
                    {
                        bestDistSq = distSq;
                        targetX = ox + dx;
                        targetY = y;
                        targetZ = oz + dz;
                        found = true;
                    }
                }
            }
        }
        return found;
    }

    void moveTowardTarget()
    {
        if (strider->getMoveHelper() != nullptr)
            strider->getMoveHelper()->setMoveTo(
                static_cast<double>(targetX) + 0.5,
                static_cast<double>(targetY) + 0.5,
                static_cast<double>(targetZ) + 0.5,
                speed);
    }

    EntityStrider *strider;
    float speed;
    int_t targetX = 0;
    int_t targetY = 0;
    int_t targetZ = 0;
    int_t tryTicks = 0;
    int_t searchCooldown = 0;
};

// Lightweight lava-surface stroll goal (1.5.2 EntityAIWander relies on PathFinder
// which treats lava as impassable). Costs O(1) per tick with zero A* nodes.
class EntityAIStriderLavaStroll : public EntityAIBase
{
public:
    EntityAIStriderLavaStroll(EntityStrider *s, float spd)
        : strider(s), speed(spd)
    {
        setMutexBits(1);
    }

    bool shouldExecute() override
    {
        if (strider == nullptr || strider->riddenByEntity != nullptr || !strider->isStandingOnLava())
            return false;
        if (strider->getRNG().nextInt(60) != 0)
            return false;

        const int_t ox = MathHelper::floor_double(strider->posX);
        const int_t oy = MathHelper::floor_double(strider->boundingBox->minY);
        const int_t oz = MathHelper::floor_double(strider->posZ);

        for (int attempt = 0; attempt < 6; ++attempt)
        {
            const int_t tx = ox + strider->getRNG().nextInt(13) - 6;
            const int_t tz = oz + strider->getRNG().nextInt(13) - 6;
            if (strider->isLavaBlockSafe(tx, oy, tz)
                && strider->worldObj->blockExists(tx, oy + 1, tz)
                && strider->worldObj->getBlockId(tx, oy + 1, tz) == 0)
            {
                targetX = static_cast<double>(tx) + 0.5;
                targetY = static_cast<double>(oy) + 0.5;
                targetZ = static_cast<double>(tz) + 0.5;
                return true;
            }
        }
        return false;
    }

    bool continueExecuting() override
    {
        if (strider == nullptr || strider->riddenByEntity != nullptr || !strider->isStandingOnLava())
            return false;
        if (ticks >= 80)
            return false;
        const double dx = targetX - strider->posX;
        const double dz = targetZ - strider->posZ;
        return (dx * dx + dz * dz) > 1.0;
    }

    void startExecuting() override
    {
        ticks = 0;
        if (strider->getMoveHelper() != nullptr)
            strider->getMoveHelper()->setMoveTo(targetX, targetY, targetZ, speed);
    }

    void updateTask() override
    {
        ++ticks;
        if (ticks % 10 == 0 && strider->getMoveHelper() != nullptr)
            strider->getMoveHelper()->setMoveTo(targetX, targetY, targetZ, speed);
    }

private:
    EntityStrider *strider;
    float speed;
    double targetX = 0.0;
    double targetY = 0.0;
    double targetZ = 0.0;
    int_t ticks = 0;
};

} // namespace

EntityStrider::EntityStrider(World *world)
    : EntityAnimal(world)
{
    ensureEntityInit();
    // Mojang 1.16.5 EntityType.STRIDER: fireImmune(), sized(0.9F, 1.7F).
    immuneToFire = true;
    setSize(0.9f, 1.7f);
    if (getNavigator() != nullptr)
        getNavigator()->setAvoidsWater(true);

    // Classic lightweight goals matching Strider.registerGoals() (no Brain).
    tasks.addTask(1, new EntityAIStriderPanic(this, kStriderBaseSpeed * 1.65f, &panicTicks));
    tasks.addTask(2, new EntityAIMate(this, kStriderBaseSpeed));
    if (Block::warpedFungus != nullptr)
    {
        temptFungus = new EntityAITempt(this, kStriderBaseSpeed * 1.4f, Block::warpedFungus->blockID, false);
        tasks.addTask(3, temptFungus);
    }
    if (Mojang1165Items::warpedFungusOnAStick != nullptr)
    {
        temptStick = new EntityAITempt(this, kStriderBaseSpeed * 1.4f, Mojang1165Items::warpedFungusOnAStick->shiftedIndex, false);
        tasks.addTask(3, temptStick);
    }
    tasks.addTask(4, new EntityAIStriderGoToLava(this, kStriderBaseSpeed * 1.5f));
    tasks.addTask(5, new EntityAIFollowParent(this, kStriderBaseSpeed * 1.1f));
    tasks.addTask(6, new EntityAIStriderLavaStroll(this, kStriderBaseSpeed));
    tasks.addTask(7, new EntityAIWander(this, kStriderBaseSpeed));
    tasks.addTask(8, new EntityAIWatchClosest(this, typeid(EntityPlayer), 8.0f));
    tasks.addTask(8, new EntityAILookIdle(this));
    tasks.addTask(9, new EntityAIWatchClosest(this, typeid(EntityStrider), 8.0f));

    setHealth(getMaxHealth());
}

void EntityStrider::entityInit()
{
    EntityAnimal::entityInit();
    // Byte 16: bit 0 = saddled, bit 1 = cold/shivering. Int 17 = boostTimeTotal.
    dataWatcher->addObject(16, static_cast<byte_t>(0));
    dataWatcher->addObject(17, static_cast<int_t>(0));
}

bool EntityStrider::isLavaBlockSafe(int_t x, int_t y, int_t z) const
{
    if (worldObj == nullptr || y < 0 || y >= 128)
        return false;
    if (!worldObj->blockExists(x, y, z))
        return false;
    return worldObj->getBlockMaterial(x, y, z) == Material::lava;
}

bool EntityStrider::getSaddled() const
{
    return (dataWatcher->getWatchableObjectByte(16) & 1) != 0;
}

void EntityStrider::setSaddled(bool saddled)
{
    byte_t flags = dataWatcher->getWatchableObjectByte(16);
    if (saddled)
        flags = static_cast<byte_t>(flags | 1);
    else
        flags = static_cast<byte_t>(flags & ~1);
    dataWatcher->updateObject(16, flags);
}

void EntityStrider::applyEntityAttributes()
{
    EntityAnimal::applyEntityAttributes();
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(20.0);
}

bool EntityStrider::isSaddleable() const
{
    return !isDead && getHealth() > 0.0f && !const_cast<EntityStrider *>(this)->isChild();
}

void EntityStrider::equipSaddle(bool playSound)
{
    setSaddled(true);
    if (playSound && worldObj != nullptr)
        worldObj->playSoundAtEntity(this, "entity.strider.saddle", 0.5f, 1.0f);
}

bool EntityStrider::isCold() const
{
    // Mojang 1.16.5 Strider.isSuffocating(): a baby strider riding an adult
    // inherits its parent's warmth so it does not shiver on its back.
    if (ridingEntity != nullptr)
    {
        if (const EntityStrider *parent = dynamic_cast<const EntityStrider *>(ridingEntity))
            return parent->isCold();
    }
    return (dataWatcher->getWatchableObjectByte(16) & 2) != 0;
}

void EntityStrider::setCold(bool cold)
{
    byte_t flags = dataWatcher->getWatchableObjectByte(16);
    if (cold)
        flags = static_cast<byte_t>(flags | 2);
    else
        flags = static_cast<byte_t>(flags & ~2);
    dataWatcher->updateObject(16, flags);
}

bool EntityStrider::isBeingTempted() const
{
    return (temptFungus != nullptr && temptFungus->isRunning())
        || (temptStick != nullptr && temptStick->isRunning());
}

bool EntityStrider::boost()
{
    if (boosting)
        return false;
    boosting = true;
    boostTime = 0;
    // Mojang 1.16.5 ItemBasedSteering.boost(): 140..980 ticks.
    boostTimeTotal = rand.nextInt(841) + 140;
    dataWatcher->updateObject(17, boostTimeTotal);
    return true;
}

bool EntityStrider::canBeSteered()
{
    if (riddenByEntity == nullptr || !riddenByEntity->isPlayer() || Mojang1165Items::warpedFungusOnAStick == nullptr)
        return false;
    EntityPlayer *player = static_cast<EntityPlayer *>(riddenByEntity);
    if (player->inventory == nullptr)
        return false;
    const int stickId = Mojang1165Items::warpedFungusOnAStick->shiftedIndex;
    ItemStack *main = player->inventory->getCurrentItem();
    ItemStack *off = player->inventory->getOffhandItem();
    return (main != nullptr && main->itemID == stickId) || (off != nullptr && off->itemID == stickId);
}

float EntityStrider::getMoveSpeed1165() const
{
    return kStriderBaseSpeed * (isCold() ? 0.66f : 1.0f);
}

float EntityStrider::getSteeringSpeed1165() const
{
    return kStriderBaseSpeed * (isCold() ? 0.23f : 0.55f);
}

bool EntityStrider::isStandingOnLava() const
{
    if (worldObj == nullptr || boundingBox == nullptr)
        return false;
    const int_t bx = MathHelper::floor_double(posX);
    const int_t by = MathHelper::floor_double(boundingBox->minY);
    const int_t bz = MathHelper::floor_double(posZ);
    if (isLavaBlockSafe(bx, by, bz) && !isLavaBlockSafe(bx, by + 1, bz))
        return boundingBox->minY >= static_cast<double>(by) + 0.35;
    if (isLavaBlockSafe(bx, by - 1, bz) && !isLavaBlockSafe(bx, by, bz))
        return boundingBox->minY <= static_cast<double>(by) + 0.15;
    return false;
}

void EntityStrider::updateColdState()
{
    if (worldObj == nullptr || boundingBox == nullptr)
        return;
    const int_t bx = MathHelper::floor_double(posX);
    const int_t by = MathHelper::floor_double(boundingBox->minY);
    const int_t bz = MathHelper::floor_double(posZ);
    const bool warm = isLavaBlockSafe(bx, by, bz)
                   || isLavaBlockSafe(bx, by - 1, bz)
                   || handleLavaMovement();
    setCold(!warm);
}

void EntityStrider::floatStrider()
{
    if (worldObj == nullptr || boundingBox == nullptr)
        return;

    const int_t bx = MathHelper::floor_double(posX);
    const int_t by = MathHelper::floor_double(boundingBox->minY);
    const int_t bz = MathHelper::floor_double(posZ);

    if (!isLavaBlockSafe(bx, by, bz))
    {
        // Standing just on top of a lava block below: keep onGround steady.
        if (isLavaBlockSafe(bx, by - 1, bz) && boundingBox->minY <= static_cast<double>(by) + 0.05)
        {
            fallDistance = 0.0f;
            if (motionY < 0.0)
                motionY = 0.0;
            onGround = true;
        }
        return;
    }

    fallDistance = 0.0f;
    // Mojang 1.16.5 Strider.floatStrider(): LiquidBlock.STABLE_SHAPE is 0.5 blocks tall.
    if (!isLavaBlockSafe(bx, by + 1, bz) && boundingBox->minY >= static_cast<double>(by) + 0.38)
    {
        onGround = true;
        if (motionY < 0.0)
            motionY = 0.0;
        const double surfaceY = static_cast<double>(by) + 0.5;
        if (boundingBox->minY < surfaceY)
            setPosition(posX, surfaceY + static_cast<double>(yOffset), posZ);
    }
    else
    {
        // Submerged in lava: rise back to the surface.
        motionX *= 0.5;
        motionZ *= 0.5;
        motionY = motionY * 0.5 + 0.05;
    }
}

void EntityStrider::onUpdate()
{
    const bool childNow = isChild();
    if (childNow != lastSizeChild)
    {
        lastSizeChild = childNow;
        setSize(childNow ? 0.45f : 0.9f, childNow ? 0.85f : 1.7f);
    }

    if (panicTicks > 0)
        --panicTicks;

    if (!worldObj->multiplayerWorld)
    {
        if (isBeingTempted() && rand.nextInt(140) == 0)
            worldObj->playSoundAtEntity(this, "entity.strider.happy", 1.0f, (rand.nextFloat() - rand.nextFloat()) * 0.2f + 1.0f);
        else if (isPanicking() && rand.nextInt(60) == 0)
            worldObj->playSoundAtEntity(this, "entity.strider.retreat", 1.0f, (rand.nextFloat() - rand.nextFloat()) * 0.2f + 1.0f);
    }

    updateColdState();
    EntityAnimal::onUpdate();
    floatStrider();
}

void EntityStrider::onLivingUpdate()
{
    EntityAnimal::onLivingUpdate();

    // Mojang 1.16.5 LivingEntity.aiStep + Strider.isSensitiveToWater():
    // water and rain hurt the strider (1 damage, matching EntityBlaze/Enderman).
    if (!worldObj->multiplayerWorld && isWet())
        attackEntityFrom(DamageSource::drown, 1);

    // Keep passenger yaw/steering smooth when a player rides without moving AI.
    if (!worldObj->multiplayerWorld && riddenByEntity == nullptr && boosting)
    {
        if (++boostTime > boostTimeTotal)
            boosting = false;
    }
}

void EntityStrider::moveOnLavaSurface(float strafe, float forward, float moveFactor)
{
    // Treat the top of lava like solid ground (slipperiness 0.546) so the
    // strider walks at full speed instead of entering EntityLiving's lava drag.
    const float slipperiness = 0.54600006f;
    const float accel = 0.16277136f / (slipperiness * slipperiness * slipperiness);
    moveFlying(strafe, forward, moveFactor * accel);
    moveEntity(motionX, motionY, motionZ);

    // Stepping up from lava surface (y+0.5) onto a solid shoreline block (y+1.0).
    if (isCollidedHorizontally && motionY <= 0.05)
    {
        const int_t bx = MathHelper::floor_double(posX);
        const int_t by = MathHelper::floor_double(boundingBox->minY);
        const int_t bz = MathHelper::floor_double(posZ);
        if (worldObj->blockExists(bx, by + 2, bz) && !worldObj->isBlockNormalCube(bx, by + 2, bz))
            motionY = 0.32;
    }

    motionX *= slipperiness;
    motionZ *= slipperiness;
    if (motionY < 0.0)
        motionY = 0.0;
    onGround = true;

    field_705_Q = field_704_R;
    const double dx = posX - prevPosX;
    const double dz = posZ - prevPosZ;
    float limb = MathHelper::sqrt_double(dx * dx + dz * dz) * 4.0f;
    if (limb > 1.0f)
        limb = 1.0f;
    field_704_R += (limb - field_704_R) * 0.4f;
    field_703_S += field_704_R;
}

void EntityStrider::moveEntityWithHeading(float strafe, float forward)
{
    // Mojang 1.16.5 ItemSteerable.travel(): player holding warped_fungus_on_a_stick
    // steers directly with rider yaw and optional boost curve.
    if (riddenByEntity != nullptr && riddenByEntity->isPlayer() && canBeSteered())
    {
        EntityPlayer *rider = static_cast<EntityPlayer *>(riddenByEntity);
        stepHeight = 1.0f;
        rotationYaw = rider->rotationYaw;
        prevRotationYaw = rotationYaw;
        rotationPitch = rider->rotationPitch * 0.5f;
        // Entity::updateRidden (1.2.5) adds the mount's turn of this tick to the
        // rider, so a pitch copied from the rider came back to the camera half a
        // tick later: looking up/down lagged and drifted (user 09-12). Same as
        // prevRotationYaw above: no delta, the camera stays the player's.
        prevRotationPitch = rotationPitch;
        setRotation(rotationYaw, rotationPitch);
        renderYawOffset = rotationYaw;
        rotationYawHead = rotationYaw;

        if (boosting && ++boostTime > boostTimeTotal)
            boosting = false;

        float speed = getSteeringSpeed1165();
        if (boosting && boostTimeTotal > 0)
        {
            speed += speed * 1.15f * MathHelper::sin(
                static_cast<float>(boostTime) / static_cast<float>(boostTimeTotal) * 3.1415927f);
        }

        if (isStandingOnLava())
        {
            moveOnLavaSurface(0.0f, 1.0f, speed);
            return;
        }

        const float savedAiSpeed = getAIMoveSpeed();
        setAIMoveSpeed(speed);
        EntityAnimal::moveEntityWithHeading(0.0f, 1.0f);
        setAIMoveSpeed(savedAiSpeed);
        return;
    }

    // Free AI movement: stepHeight 1.0 when on lava so striders can climb banks.
    const bool onLava = isStandingOnLava();
    stepHeight = onLava ? 1.0f : 0.5f;
    const float desiredSpeed = getMoveSpeed1165();
    if (onLava)
    {
        // Scale moveForward from AI move helper to desired strider speed.
        const float curSpeed = getAIMoveSpeed();
        const float moveFactor = (curSpeed > 0.0f) ? (curSpeed * (isCold() ? 0.66f : 1.0f)) : desiredSpeed;
        moveOnLavaSurface(strafe, forward, moveFactor);
        return;
    }

    const float savedAiSpeed = getAIMoveSpeed();
    if (isCold())
        setAIMoveSpeed(savedAiSpeed * 0.66f);
    EntityAnimal::moveEntityWithHeading(strafe, forward);
    setAIMoveSpeed(savedAiSpeed);
}

void EntityStrider::fall(float distance)
{
    if (isStandingOnLava() || handleLavaMovement())
    {
        fallDistance = 0.0f;
        return;
    }
    EntityAnimal::fall(distance);
}

double EntityStrider::getMountedYOffset()
{
    // Mojang 1.16.5 Strider.getPassengersRidingOffset().
    const float speed = std::min(0.25f, field_704_R);
    return static_cast<double>(height) - 0.19
         + static_cast<double>(0.12f * MathHelper::cos(field_703_S * 1.5f) * 2.0f * speed);
}

bool EntityStrider::isWheat(ItemStack *stack) const
{
    return stack != nullptr && Block::warpedFungus != nullptr && stack->itemID == Block::warpedFungus->blockID;
}

bool EntityStrider::interact(EntityPlayer *player)
{
    if (player == nullptr || player->inventory == nullptr)
        return false;

    ItemStack *held = player->inventory->getCurrentItem();
    const bool holdingFood = isWheat(held);

    // Mount if saddled, empty, not feeding, and player is not sneaking (Strider.java:404).
    if (!holdingFood && getSaddled() && riddenByEntity == nullptr && !player->isSneaking())
    {
        if (!worldObj->multiplayerWorld)
            player->mountEntity(this);
        return true;
    }

    // Feed warped fungus to baby (speeds up growth) or adult (enters love mode).
    if (holdingFood)
    {
        if (isChild())
        {
            if (!player->capabilities.isCreativeMode)
            {
                --held->stackSize;
                if (held->stackSize <= 0)
                    player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
            }
            const int_t remaining = -getGrowingAge();
            setGrowingAge(getGrowingAge() + std::max<int_t>(1, remaining / 10));
            worldObj->playSoundAtEntity(this, "entity.strider.eat", 1.0f,
                1.0f + (rand.nextFloat() - rand.nextFloat()) * 0.2f);
            return true;
        }
        if (EntityAnimal::interact(player))
        {
            worldObj->playSoundAtEntity(this, "entity.strider.eat", 1.0f,
                1.0f + (rand.nextFloat() - rand.nextFloat()) * 0.2f);
            return true;
        }
    }

    // Saddle interaction fallback (in addition to ItemSaddle::useItemOnEntity).
    if (held != nullptr && Item::saddle != nullptr && held->itemID == Item::saddle->shiftedIndex
        && isSaddleable() && !getSaddled())
    {
        if (!worldObj->multiplayerWorld)
        {
            equipSaddle(true);
            if (!player->capabilities.isCreativeMode)
            {
                --held->stackSize;
                if (held->stackSize <= 0)
                    player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
            }
        }
        return true;
    }

    return EntityAnimal::interact(player);
}

EntityAnimal *EntityStrider::spawnBabyAnimal(EntityAnimal *)
{
    return new EntityStrider(worldObj);
}

void EntityStrider::writeEntityToNBT(NBTTagCompound *tag)
{
    EntityAnimal::writeEntityToNBT(tag);
    tag->setBoolean("Saddle", getSaddled());
}

void EntityStrider::readEntityFromNBT(NBTTagCompound *tag)
{
    EntityAnimal::readEntityFromNBT(tag);
    setSaddled(tag->getBoolean("Saddle"));
}

void EntityStrider::dropFewItems(bool, int_t lootingLevel)
{
    // Mojang 1.16.5 loot_tables/entities/strider.json: 2..5 string + 0..1 per looting.
    if (Item::silk != nullptr)
    {
        const int_t count = 2 + rand.nextInt(4) + (lootingLevel > 0 ? rand.nextInt(lootingLevel + 1) : 0);
        for (int_t i = 0; i < count; ++i)
            dropItem(Item::silk->shiftedIndex, 1);
    }
    if (getSaddled() && Item::saddle != nullptr)
        dropItem(Item::saddle->shiftedIndex, 1);
}

jstring EntityStrider::getLivingSound()
{
    return (!isPanicking() && !isBeingTempted()) ? "entity.strider.ambient" : "";
}

jstring EntityStrider::getHurtSound()
{
    return "entity.strider.hurt";
}

jstring EntityStrider::getDeathSound()
{
    return "entity.strider.death";
}

void EntityStrider::playStepSound(int_t, int_t, int_t, int_t)
{
    if (worldObj != nullptr)
        worldObj->playSoundAtEntity(this,
            (isStandingOnLava() || handleLavaMovement()) ? "entity.strider.step_lava" : "entity.strider.step",
            1.0f, 1.0f);
}

bool EntityStrider::getCanSpawnHere()
{
    if (worldObj == nullptr || !NewFeatures::enabledForWorld(worldObj))
        return false;

    const int_t bx = MathHelper::floor_double(posX);
    int_t by = MathHelper::floor_double(boundingBox->minY);
    const int_t bz = MathHelper::floor_double(posZ);

    // Mojang 1.16.5 Strider.checkStriderSpawnRules(): must be on/above lava
    // with open air above the lava surface, and unobstructed hitbox.
    if (!isLavaBlockSafe(bx, by - 1, bz) && !isLavaBlockSafe(bx, by, bz))
        return false;

    int_t checkY = by;
    int_t climb = 0;
    while (climb < 8 && isLavaBlockSafe(bx, checkY, bz))
    {
        ++checkY;
        ++climb;
    }
    if (!worldObj->blockExists(bx, checkY, bz) || worldObj->getBlockId(bx, checkY, bz) != 0)
        return false;
    if (!worldObj->blockExists(bx, checkY + 1, bz) || worldObj->getBlockId(bx, checkY + 1, bz) != 0)
        return false;

    return worldObj->checkIfAABBIsClear(boundingBox)
        && worldObj->getCollidingBoundingBoxes(this, boundingBox).empty();
}

void EntityStrider::spawnStriderJockey()
{
    if (worldObj == nullptr || worldObj->multiplayerWorld || isChild())
        return;

    // Mojang 1.16.5 Strider.finalizeSpawn():
    // 1/30: Zombified Piglin holding warped_fungus_on_a_stick riding a saddled strider.
    // Else 1/10: baby strider riding the adult strider.
    // Else (if secondary member of a spawn group): 50% baby (AgableMobGroupData(0.5F)).
    if (rand.nextInt(30) == 0)
    {
        EntityPigZombie *rider = new EntityPigZombie(worldObj);
        rider->setLocationAndAngles(posX, posY, posZ, rotationYaw, 0.0f);
        rider->initCreature();
        if (Mojang1165Items::warpedFungusOnAStick != nullptr)
            rider->setHeldItemOverride(new ItemStack(Mojang1165Items::warpedFungusOnAStick));
        equipSaddle(false);
        if (worldObj->spawnEntityInWorld(rider))
            rider->mountEntity(this);
        else
            delete rider;
    }
    else if (rand.nextInt(10) == 0)
    {
        EntityStrider *baby = new EntityStrider(worldObj);
        baby->setGrowingAge(-24000);
        baby->setLocationAndAngles(posX, posY, posZ, rotationYaw, 0.0f);
        if (worldObj->spawnEntityInWorld(baby))
            baby->mountEntity(this);
        else
            delete baby;
    }
    else if (SpawnerAnimals::spawnGroupIndex > 0 && rand.nextFloat() < 0.5f)
    {
        setGrowingAge(-24000);
    }
}

void EntityStrider::initCreature()
{
    EntityAnimal::initCreature();
    spawnStriderJockey();
}
