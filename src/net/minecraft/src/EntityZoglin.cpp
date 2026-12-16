#include "EntityZoglin.h"
#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"

#include "AxisAlignedBB.h"
#include "Behaviors1165.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EntityCreeper.h"
#include "EntityPlayer.h"
#include "EnumCreatureAttribute.h"
#include "Item.h"
#include "Mob1165.h"
#include "NBTTagCompound.h"
#include "World.h"
#include "java/Random.h"

using namespace B1165;

namespace
{
Pred always() { return [](EntityLivingBase *) { return true; }; }

// from Mojang 1.16.5 Zoglin.findNearestValidAttackTarget / isTargetable: the
// first visible living entity that is not a zoglin or a creeper.
EntityLivingBase *findNearestValidAttackTarget(EntityLiving *mob)
{
    Brain &b = *brainOf(mob);
    if (!b.hasMemoryValue(Mem::VISIBLE_LIVING_ENTITIES))
        return nullptr;
    for (int id : b.getList(Mem::VISIBLE_LIVING_ENTITIES))
    {
        EntityLivingBase *e = EntityLivingBase::asLivingBase(Refs::resolve(mob->worldObj, id));
        if (e == nullptr)
            continue;
        if (Mob1165::kindOf(e) != Mob1165::ZOGLIN && dynamic_cast<EntityCreeper *>(e) == nullptr && attackAllowed(e))
            return e;
    }
    return nullptr;
}
}

EntityZoglin::EntityZoglin(World *world)
    : EntityMob(world)
{
    // Entity.h: every concrete entity must run entityInit() first (C++ cannot
    // dispatch it from the base constructor). Without it the DataWatcher had no
    // ids and saving the chunk threw "invalid map<K, T> key" (red screen, 07-12).
    ensureEntityInit();
    texture = "/mob/zoglin.png";
    // from Mojang 1.16.5 EntityType.ZOGLIN: sized(1.3964844F, 1.4F), fireImmune;
    // MAX_HEALTH 40, xpReward 5.
    setSize(1.3964844f, 1.4f);
    immuneToFire = true;
    // health = max health (40) is set by ensureEntityInit() via applyEntityAttributes().
    experienceValue = 5;

    // from Mojang 1.16.5 Zoglin.MEMORY_TYPES / SENSOR_TYPES / makeBrain.
    brain.reset(new Brain(this));
    brain->registerMemories({Mem::LIVING_ENTITIES, Mem::VISIBLE_LIVING_ENTITIES, Mem::NEAREST_VISIBLE_PLAYER,
                             Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER, Mem::LOOK_TARGET, Mem::WALK_TARGET,
                             Mem::CANT_REACH_WALK_TARGET_SINCE, Mem::PATH, Mem::ATTACK_TARGET,
                             Mem::ATTACK_COOLING_DOWN});
    brain->addSensor(new NearestLivingEntitySensor());
    brain->addSensor(new PlayerSensor());
    brain->addActivity(Activity::CORE, 0, {new LookAtTargetSink(45, 90), new MoveToTargetSink()});
    brain->addActivity(Activity::IDLE, 10,
                       {new StartAttacking(always(), findNearestValidAttackTarget),
                        new RunSometimes(new SetEntityLookTarget(always(), 8.0f), 30, 60),
                        new RunOne({{new RandomStroll(0.4f), 2},
                                    {new SetWalkTargetFromLookTarget(0.4f, 3), 2},
                                    {new DoNothing(30, 60), 1}})});
    brain->addActivityAndRemoveMemoryWhenStopped(
        Activity::FIGHT, 10,
        {new SetWalkTargetFromAttackTargetIfTargetOutOfReach(1.0f),
         new RunIf([](EntityLivingBase *e) { return !e->isChild(); }, new MeleeAttack(40)),
         new RunIf([](EntityLivingBase *e) { return e->isChild(); }, new MeleeAttack(15)),
         new StopAttackingIfTargetInvalid()},
        Mem::ATTACK_TARGET);
    brain->setCoreActivity(Activity::CORE);
    brain->setDefaultActivity(Activity::IDLE);
    brain->useDefaultActivity();
}

void EntityZoglin::applyEntityAttributes()
{
    EntityMob::applyEntityAttributes();
    // Mojang 1.16.5 Zoglin attributes: same max health the 1.5.2 port used.
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(40.0);
}

EntityZoglin::~EntityZoglin() = default;

void EntityZoglin::entityInit()
{
    EntityMob::entityInit();
    // DATA_BABY_ID.
    dataWatcher->addObject(16, static_cast<byte_t>(0));
}

int EntityZoglin::mobKind() const { return Mob1165::ZOGLIN; }

bool EntityZoglin::baby() const { return dataWatcher->getWatchableObjectByte(16) != 0; }

void EntityZoglin::setBaby(bool b)
{
    // Zoglin.setBaby: ATTACK_DAMAGE 0.5 for a baby (read in doHurtTarget).
    dataWatcher->updateObject(16, static_cast<byte_t>(b ? 1 : 0));
}

float EntityZoglin::movementSpeed() const
{
    return 0.3f * const_cast<EntityZoglin *>(this)->getSpeedModifier();
}

float EntityZoglin::getWalkTargetValue(int x, int y, int z)
{
    // Monster.getWalkTargetValue.
    return getBlockPathWeight(x, y, z);
}

EnumCreatureAttribute EntityZoglin::getCreatureAttribute() const { return EnumCreatureAttribute::UNDEAD; }

bool EntityZoglin::doHurtTarget(Entity *target)
{
    EntityLivingBase *t = EntityLivingBase::asLivingBase(target);
    if (t == nullptr)
        return false;
    attackAnimationRemainingTicks = 10;
    Mob1165::playSound(this, "entity.zoglin.attack", 1.0f, getSoundPitch());
    return Mob1165::hurtAndThrowTarget(this, t, baby() ? 0.5f : 6.0f, baby());
}

bool EntityZoglin::attackEntityFrom(Entity *entity, float damage)
{
    if (entity == nullptr)
        return EntityMob::attackEntityFrom(entity, damage);
    DamageSource source = entity->isPlayer() ? DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity))
                                             : DamageSource::causeMobDamage(EntityLivingBase::asLivingBase(entity));
    return attackEntityFrom(source, damage);
}

bool EntityZoglin::attackEntityFrom(const DamageSource &source, float damage)
{
    // from Mojang 1.16.5 Zoglin.hurt.
    const bool hurt = EntityMob::attackEntityFrom(source, damage);
    if (worldObj->multiplayerWorld)
        return false;
    EntityLivingBase *attacker = EntityLivingBase::asLivingBase(source.getEntity());
    if (hurt && attacker != nullptr && attackAllowed(attacker) &&
        !isOtherTargetMuchFurtherAwayThanCurrentAttackTarget(this, attacker, 4.0))
    {
        brain->eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
        brain->setEntity(Mem::ATTACK_TARGET, attacker, 200);
    }
    return hurt;
}

void EntityZoglin::knockBack(Entity *, float, double dx, double dz)
{
    Mob1165::knockback(this, 0.4f, dx, dz);
}

void EntityZoglin::updateAITasks()
{
    ++entityAge;
    despawnEntity();
    Mob1165::serverAiStep(this, [this] { customServerAiStep(); });
}

void EntityZoglin::customServerAiStep()
{
    brain->tick(gameTime(worldObj));
    updateActivity();
}

void EntityZoglin::updateActivity()
{
    // from Mojang 1.16.5 Zoglin.updateActivity.
    const int before = brain->getActiveNonCoreActivity();
    brain->setActiveActivityToFirstValid({Activity::FIGHT, Activity::IDLE});
    const int after = brain->getActiveNonCoreActivity();
    if (after == (int)Activity::FIGHT && before != (int)Activity::FIGHT)
        Mob1165::playSound(this, "entity.zoglin.angry", 1.0f, getSoundPitch());
    setAggressive(brain->hasMemoryValue(Mem::ATTACK_TARGET));
}

void EntityZoglin::onUpdate()
{
    // onSyncedDataUpdated(DATA_BABY_ID) -> refreshDimensions (LivingEntity.getScale 0.5).
    const bool b = baby();
    if (b != lastSizeBaby)
    {
        lastSizeBaby = b;
        const float s = b ? 0.5f : 1.0f;
        setSize(1.3964844f * s, 1.4f * s);
        setPosition(posX, posY, posZ);
    }
    EntityMob::onUpdate();
}

void EntityZoglin::onLivingUpdate()
{
    if (attackAnimationRemainingTicks > 0)
        --attackAnimationRemainingTicks;
    EntityMob::onLivingUpdate();
}

void EntityZoglin::handleHealthUpdate(byte_t id)
{
    if (id == 4)
    {
        attackAnimationRemainingTicks = 10;
        Mob1165::playSound(this, "entity.zoglin.attack", 1.0f, getSoundPitch());
        return;
    }
    EntityMob::handleHealthUpdate(id);
}

jstring EntityZoglin::getLivingSound()
{
    if (worldObj->multiplayerWorld)
        return "";
    return brain->hasMemoryValue(Mem::ATTACK_TARGET) ? "entity.zoglin.angry" : "entity.zoglin.ambient";
}

jstring EntityZoglin::getHurtSound() { return "entity.zoglin.hurt"; }
jstring EntityZoglin::getDeathSound() { return "entity.zoglin.death"; }

void EntityZoglin::playStepSound(int_t, int_t, int_t, int_t)
{
    Mob1165::playSound(this, "entity.zoglin.step", 0.15f, 1.0f);
}

void EntityZoglin::dropFewItems(bool, int_t looting)
{
    // from Mojang 1.16.5 loot_tables/entities/zoglin.json: rotten flesh
    // uniform 1-3 + looting 0-1.
    Random &r = getRNG();
    int n = Mob1165::lootUniformCount(r, 1, 3);
    n = Mob1165::lootLooting(r, n, looting);
    Mob1165::spawnAtLocation(this, Item::rottenFlesh->shiftedIndex, n);
}

void EntityZoglin::writeEntityToNBT(NBTTagCompound *tag)
{
    EntityMob::writeEntityToNBT(tag);
    if (baby())
        tag->setBoolean("IsBaby", true);
    tag->setBoolean("PersistenceRequired", persistenceRequired);
}

void EntityZoglin::readEntityFromNBT(NBTTagCompound *tag)
{
    EntityMob::readEntityFromNBT(tag);
    if (tag->getBoolean("IsBaby"))
        setBaby(true);
    persistenceRequired = tag->getBoolean("PersistenceRequired");
}
