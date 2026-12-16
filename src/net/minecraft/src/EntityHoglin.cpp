#include "EntityHoglin.h"
#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"
#include "Block.h"
#include "BlockPortal.h"

#include "AxisAlignedBB.h"
#include "Behaviors1165.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EntityPlayer.h"
#include "EntityXPOrb.h"
#include "EntityZoglin.h"
#include "GameRules.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "Mob1165.h"
#include "NBTTagCompound.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "SpawnerAnimals.h"
#include "World.h"
#include "java/Random.h"

using namespace B1165;
using MS = MemStatus;

namespace
{
// from Mojang 1.16.5 HoglinAi: RETREAT_DURATION = TimeUtil.rangeOfSeconds(5, 20),
// ADULT_FOLLOW_RANGE = IntRange.of(5, 16).
constexpr int RETREAT_MIN = 100;
constexpr int RETREAT_MAX = 400;

EntityHoglin *asHoglin(Entity *e) { return dynamic_cast<EntityHoglin *>(e); }

// from Mojang 1.16.5 HoglinSpecificSensor.
class HoglinSpecificSensor : public Sensor
{
public:
    void requires(std::vector<Mem> &out) const override
    {
        out.insert(out.end(), {Mem::VISIBLE_LIVING_ENTITIES, Mem::NEAREST_REPELLENT, Mem::NEAREST_VISIBLE_ADULT_PIGLIN,
                               Mem::NEAREST_VISIBLE_ADULT_HOGLINS, Mem::VISIBLE_ADULT_PIGLIN_COUNT,
                               Mem::VISIBLE_ADULT_HOGLIN_COUNT});
    }

    void doTick(EntityLiving *mob) override
    {
        Brain &b = *brainOf(mob);
        World *w = mob->worldObj;
        BlockPos rep;
        // tags/blocks/hoglin_repellents: warped_fungus, nether_portal,
        // respawn_anchor (Mob1165::isHoglinRepellent), ids looked up once.
        static const int repellentIds[3] = {Block::portal != nullptr ? Block::portal->blockID : -1,
                                            Mob1165::blockId("warped_fungus"), Mob1165::blockId("respawn_anchor")};
        if (findClosestBlockId(w, blockPosition(mob), 8, 4, repellentIds, 3, rep))
            b.setPos(Mem::NEAREST_REPELLENT, rep);
        else
            b.eraseMemory(Mem::NEAREST_REPELLENT);

        int nearestPiglin = -1;
        int piglins = 0;
        std::vector<int> hoglins;
        if (b.hasMemoryValue(Mem::VISIBLE_LIVING_ENTITIES))
        {
            for (int id : b.getList(Mem::VISIBLE_LIVING_ENTITIES))
            {
                EntityLivingBase *e = EntityLivingBase::asLivingBase(Refs::resolve(w, id));
                if (e == nullptr)
                    continue;
                // `instanceof Piglin`: a piglin brute is not a Piglin.
                if (Mob1165::kindOf(e) == Mob1165::PIGLIN && !e->isChild())
                {
                    ++piglins;
                    if (nearestPiglin < 0)
                        nearestPiglin = id;
                }
                if (asHoglin(e) != nullptr && !e->isChild())
                    hoglins.push_back(id);
            }
        }
        if (nearestPiglin >= 0)
            b.setEntityId(Mem::NEAREST_VISIBLE_ADULT_PIGLIN, nearestPiglin);
        else
            b.eraseMemory(Mem::NEAREST_VISIBLE_ADULT_PIGLIN);
        b.setList(Mem::NEAREST_VISIBLE_ADULT_HOGLINS, hoglins);
        b.setLong(Mem::VISIBLE_ADULT_PIGLIN_COUNT, piglins);
        b.setLong(Mem::VISIBLE_ADULT_HOGLIN_COUNT, (std::int64_t)hoglins.size());
    }
};

bool isBreeding(EntityHoglin *h) { return h->getBrain().hasMemoryValue(Mem::BREED_TARGET); }

bool piglinsOutnumberHoglins(EntityHoglin *h)
{
    if (h->isChild())
        return false;
    Brain &b = h->getBrain();
    const std::int64_t piglins = b.getLong(Mem::VISIBLE_ADULT_PIGLIN_COUNT, 0);
    const std::int64_t hoglins = b.getLong(Mem::VISIBLE_ADULT_HOGLIN_COUNT, 0) + 1;
    return piglins > hoglins;
}

std::vector<EntityHoglin *> visibleAdultHoglins(EntityHoglin *h)
{
    std::vector<EntityHoglin *> out;
    Brain &b = h->getBrain();
    if (!b.hasMemoryValue(Mem::NEAREST_VISIBLE_ADULT_HOGLINS))
        return out;
    for (int id : b.getList(Mem::NEAREST_VISIBLE_ADULT_HOGLINS))
        if (EntityHoglin *o = asHoglin(Refs::resolve(h->worldObj, id)))
            out.push_back(o);
    return out;
}

void setAvoidTarget(EntityHoglin *h, EntityLivingBase *target)
{
    Brain &b = h->getBrain();
    b.eraseMemory(Mem::ATTACK_TARGET);
    b.eraseMemory(Mem::WALK_TARGET);
    b.setEntity(Mem::AVOID_TARGET, target, intRange(h->worldObj->rand, RETREAT_MIN, RETREAT_MAX));
}

void retreatFromNearestTarget(EntityHoglin *h, EntityLivingBase *target)
{
    Brain &b = h->getBrain();
    EntityLivingBase *t = getNearestTarget(h, b.getLiving(Mem::AVOID_TARGET), target);
    t = getNearestTarget(h, b.getLiving(Mem::ATTACK_TARGET), t);
    setAvoidTarget(h, t);
}

void broadcastRetreat(EntityHoglin *h, EntityLivingBase *target)
{
    for (EntityHoglin *o : visibleAdultHoglins(h))
        retreatFromNearestTarget(o, target);
}

void brainSetAttackTarget(EntityHoglin *h, EntityLivingBase *target)
{
    Brain &b = h->getBrain();
    b.eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
    b.eraseMemory(Mem::BREED_TARGET);
    b.setEntity(Mem::ATTACK_TARGET, target, 200);
}

void setAttackTargetIfCloserThanCurrent(EntityHoglin *h, EntityLivingBase *target)
{
    if (h->isPacified())
        return;
    EntityLivingBase *t = getNearestTarget(h, h->getBrain().getLiving(Mem::ATTACK_TARGET), target);
    brainSetAttackTarget(h, t);
}

void broadcastAttackTarget(EntityHoglin *h, EntityLivingBase *target)
{
    for (EntityHoglin *o : visibleAdultHoglins(h))
        setAttackTargetIfCloserThanCurrent(o, target);
}

bool wantsToStopFleeing(EntityLivingBase *mob)
{
    EntityHoglin *h = asHoglin(mob);
    return h->isAdult() && !piglinsOutnumberHoglins(h);
}

EntityLivingBase *findNearestValidAttackTarget(EntityLiving *mob)
{
    EntityHoglin *h = asHoglin(mob);
    if (h->isPacified() || isBreeding(h))
        return nullptr;
    return h->getBrain().getLiving(Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER);
}

RunOne *createIdleMovementBehaviors()
{
    return new RunOne({{new RandomStroll(0.4f), 2}, {new SetWalkTargetFromLookTarget(0.4f, 3), 2}, {new DoNothing(30, 60), 1}});
}

Pred always() { return [](EntityLivingBase *) { return true; }; }
Pred hoglinIsAdult() { return [](EntityLivingBase *e) { return !e->isChild(); }; }
Pred hoglinIsBaby() { return [](EntityLivingBase *e) { return e->isChild(); }; }
}

EntityHoglin::EntityHoglin(World *world)
    : EntityAnimal(world)
{
    // Entity.h: every concrete entity must run entityInit() first (C++ cannot
    // dispatch it from the base constructor). Without it the DataWatcher had no
    // ids and saving the chunk threw "invalid map<K, T> key" (red screen, 07-12).
    ensureEntityInit();
    texture = "/mob/hoglin.png";
    // from Mojang 1.16.5 EntityType.HOGLIN: sized(1.3964844F, 1.4F); MAX_HEALTH 40.
    setSize(1.3964844f, 1.4f);
    // health = max health (40) is set by ensureEntityInit() via applyEntityAttributes().
    experienceValue = 5;

    // from Mojang 1.16.5 Hoglin.MEMORY_TYPES / SENSOR_TYPES and HoglinAi.makeBrain.
    brain.reset(new Brain(this));
    brain->registerMemories({Mem::BREED_TARGET, Mem::LIVING_ENTITIES, Mem::VISIBLE_LIVING_ENTITIES,
                             Mem::NEAREST_VISIBLE_PLAYER, Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER, Mem::LOOK_TARGET,
                             Mem::WALK_TARGET, Mem::CANT_REACH_WALK_TARGET_SINCE, Mem::PATH, Mem::ATTACK_TARGET,
                             Mem::ATTACK_COOLING_DOWN, Mem::NEAREST_VISIBLE_ADULT_PIGLIN, Mem::AVOID_TARGET,
                             Mem::VISIBLE_ADULT_PIGLIN_COUNT, Mem::VISIBLE_ADULT_HOGLIN_COUNT,
                             Mem::NEAREST_VISIBLE_ADULT_HOGLINS, Mem::NEAREST_VISIBLE_ADULT, Mem::NEAREST_REPELLENT,
                             Mem::PACIFIED});
    brain->addSensor(new NearestLivingEntitySensor());
    brain->addSensor(new PlayerSensor());
    brain->addSensor(new AdultSensor(isType<EntityHoglin>()));
    brain->addSensor(new HoglinSpecificSensor());

    brain->addActivity(Activity::CORE, 0, {new LookAtTargetSink(45, 90), new MoveToTargetSink()});
    brain->addActivity(Activity::IDLE, 10,
                       {new BecomePassiveIfMemoryPresent(Mem::NEAREST_REPELLENT, 200),
                        new AnimalMakeLove(isType<EntityHoglin>(), 0.6f),
                        new SetWalkTargetAwayFrom(Mem::NEAREST_REPELLENT, false, 1.0f, 8, true),
                        new StartAttacking(always(), findNearestValidAttackTarget),
                        new RunIf(hoglinIsAdult(),
                                  new SetWalkTargetAwayFrom(Mem::NEAREST_VISIBLE_ADULT_PIGLIN, true, 0.4f, 8, false)),
                        new RunSometimes(new SetEntityLookTarget(always(), 8.0f), 30, 60),
                        new BabyFollowAdult(5, 16, 0.6f), createIdleMovementBehaviors()});
    brain->addActivityAndRemoveMemoryWhenStopped(
        Activity::FIGHT, 10,
        {new BecomePassiveIfMemoryPresent(Mem::NEAREST_REPELLENT, 200), new AnimalMakeLove(isType<EntityHoglin>(), 0.6f),
         new SetWalkTargetFromAttackTargetIfTargetOutOfReach(1.0f), new RunIf(hoglinIsAdult(), new MeleeAttack(40)),
         new RunIf(hoglinIsBaby(), new MeleeAttack(15)), new StopAttackingIfTargetInvalid(),
         new EraseMemoryIf([](EntityLivingBase *e) { return isBreeding(asHoglin(e)); }, Mem::ATTACK_TARGET)},
        Mem::ATTACK_TARGET);
    brain->addActivityAndRemoveMemoryWhenStopped(
        Activity::AVOID, 10,
        {new SetWalkTargetAwayFrom(Mem::AVOID_TARGET, true, 1.3f, 15, false), createIdleMovementBehaviors(),
         new RunSometimes(new SetEntityLookTarget(always(), 8.0f), 30, 60),
         new EraseMemoryIf(wantsToStopFleeing, Mem::AVOID_TARGET)},
        Mem::AVOID_TARGET);
    brain->setCoreActivity(Activity::CORE);
    brain->setDefaultActivity(Activity::IDLE);
    brain->useDefaultActivity();
}

void EntityHoglin::applyEntityAttributes()
{
    EntityAnimal::applyEntityAttributes();
    // Mojang 1.16.5 Hoglin attributes: same max health the 1.5.2 port used.
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(40.0);
}

EntityHoglin::~EntityHoglin() = default;

void EntityHoglin::entityInit()
{
    EntityAnimal::entityInit();
    // DATA_IMMUNE_TO_ZOMBIFICATION.
    dataWatcher->addObject(16, static_cast<byte_t>(0));
}

int EntityHoglin::mobKind() const { return Mob1165::HOGLIN; }

float EntityHoglin::movementSpeed() const
{
    // MOVEMENT_SPEED 0.3 with the speed/slowness potion modifiers.
    return 0.3f * const_cast<EntityHoglin *>(this)->getSpeedModifier();
}

bool EntityHoglin::isBabyMob() const { return const_cast<EntityHoglin *>(this)->isChild(); }

bool EntityHoglin::isPacified() const { return brain->hasMemoryValue(Mem::PACIFIED); }

float EntityHoglin::getWalkTargetValue(int x, int y, int z)
{
    // HoglinAi.isPosNearNearestRepellent: Vec3i.closerThan(pos, 8.0), corners.
    if (brain->hasMemoryValue(Mem::NEAREST_REPELLENT))
    {
        const BlockPos r = brain->getPos(Mem::NEAREST_REPELLENT);
        const double dx = r.x - x, dy = r.y - y, dz = r.z - z;
        if (dx * dx + dy * dy + dz * dz < 64.0)
            return -1.0f;
    }
    return Mob1165::blockIs(worldObj, x, y - 1, z, "crimson_nylium") ? 10.0f : 0.0f;
}

bool EntityHoglin::doHurtTarget(Entity *target)
{
    EntityLivingBase *t = EntityLivingBase::asLivingBase(target);
    if (t == nullptr)
        return false;
    attackAnimationRemainingTicks = 10;
    // broadcastEntityEvent(4): the clients run the same animation and sound;
    // in this single world the server half already did both.
    Mob1165::playSound(this, "entity.hoglin.attack", 1.0f, getSoundPitch());
    onHitTarget(t);
    // ATTACK_DAMAGE 6, 0.5 for a baby (ageBoundaryReached).
    return Mob1165::hurtAndThrowTarget(this, t, isChild() ? 0.5f : 6.0f, isChild());
}

void EntityHoglin::onHitTarget(EntityLivingBase *target)
{
    // from Mojang 1.16.5 HoglinAi.onHitTarget.
    if (isChild())
        return;
    if (Mob1165::kindOf(target) == Mob1165::PIGLIN && piglinsOutnumberHoglins(this))
    {
        setAvoidTarget(this, target);
        broadcastRetreat(this, target);
    }
    else
    {
        broadcastAttackTarget(this, target);
    }
}

void EntityHoglin::wasHurtBy(EntityLivingBase *attacker)
{
    // from Mojang 1.16.5 HoglinAi.wasHurtBy / maybeRetaliate.
    brain->eraseMemory(Mem::PACIFIED);
    brain->eraseMemory(Mem::BREED_TARGET);
    if (isChild())
    {
        retreatFromNearestTarget(this, attacker);
        return;
    }
    if (brain->isActive(Activity::AVOID) && Mob1165::kindOf(attacker) == Mob1165::PIGLIN)
        return;
    if (!attackAllowed(attacker))
        return;
    if (asHoglin(attacker) != nullptr)
        return;
    if (isOtherTargetMuchFurtherAwayThanCurrentAttackTarget(this, attacker, 4.0))
        return;
    brainSetAttackTarget(this, attacker);
    broadcastAttackTarget(this, attacker);
}

bool EntityHoglin::attackEntityFrom(Entity *entity, float damage)
{
    if (entity == nullptr)
        return EntityAnimal::attackEntityFrom(entity, damage);
    DamageSource source = entity->isPlayer() ? DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity))
                                             : DamageSource::causeMobDamage(EntityLivingBase::asLivingBase(entity));
    return attackEntityFrom(source, damage);
}

bool EntityHoglin::attackEntityFrom(const DamageSource &source, float damage)
{
    const bool hurt = EntityAnimal::attackEntityFrom(source, damage);
    if (worldObj->multiplayerWorld)
        return false;
    EntityLivingBase *attacker = EntityLivingBase::asLivingBase(source.getEntity());
    if (hurt && attacker != nullptr)
        wasHurtBy(attacker);
    return hurt;
}

void EntityHoglin::knockBack(Entity *, float, double dx, double dz)
{
    // LivingEntity.hurt -> knockback(0.4F, dx, dz) with KNOCKBACK_RESISTANCE 0.6.
    Mob1165::knockback(this, 0.4f, dx, dz);
}

void EntityHoglin::updateAITasks()
{
    ++entityAge;
    despawnEntity();
    Mob1165::serverAiStep(this, [this] { customServerAiStep(); });
}

void EntityHoglin::customServerAiStep()
{
    // from Mojang 1.16.5 Hoglin.customServerAiStep.
    brain->tick(gameTime(worldObj));
    updateActivity();
    if (isConverting())
    {
        ++timeInOverworld;
        if (timeInOverworld > 300)
        {
            playActivitySound("entity.hoglin.converted_to_zombified");
            finishConversion();
        }
    }
    else
    {
        timeInOverworld = 0;
    }
}

void EntityHoglin::updateActivity()
{
    // from Mojang 1.16.5 HoglinAi.updateActivity.
    const int before = brain->getActiveNonCoreActivity();
    brain->setActiveActivityToFirstValid({Activity::FIGHT, Activity::AVOID, Activity::IDLE});
    const int after = brain->getActiveNonCoreActivity();
    if (before != after)
        playActivitySound(soundForCurrentActivity());
    setAggressive(brain->hasMemoryValue(Mem::ATTACK_TARGET));
}

const char *EntityHoglin::soundForCurrentActivity()
{
    // from Mojang 1.16.5 HoglinAi.getSoundForCurrentActivity / getSoundForActivity.
    const int a = brain->getActiveNonCoreActivity();
    if (a < 0)
        return nullptr;
    if (a == (int)Activity::AVOID || isConverting())
        return "entity.hoglin.retreat";
    if (a == (int)Activity::FIGHT)
        return "entity.hoglin.angry";
    return brain->hasMemoryValue(Mem::NEAREST_REPELLENT) ? "entity.hoglin.retreat" : "entity.hoglin.ambient";
}

void EntityHoglin::playActivitySound(const char *event)
{
    if (event != nullptr)
        Mob1165::playSound(this, event, getSoundVolume(), getSoundPitch());
}

bool EntityHoglin::isImmuneToZombification() { return dataWatcher->getWatchableObjectByte(16) != 0; }

void EntityHoglin::setImmuneToZombification(bool immune)
{
    dataWatcher->updateObject(16, static_cast<byte_t>(immune ? 1 : 0));
}

bool EntityHoglin::isConverting()
{
    // Mob.isNoAi: this port has no NoAI tag.
    return !Mob1165::piglinSafe(worldObj) && !isImmuneToZombification();
}

void EntityHoglin::finishConversion()
{
    // from Mojang 1.16.5 Hoglin.finishConversion: convertTo(ZOGLIN, true) and
    // Nausea for 10 s.
    EntityZoglin *z = new EntityZoglin(worldObj);
    z->setBaby(isChild());
    if (persistenceRequired)
        z->setPersistenceRequired();
    if (Mob1165::finishConversion(this, z))
        z->addPotionEffect(new PotionEffect(Potion::confusion->id, 200, 0));
}

void EntityHoglin::onLivingUpdate()
{
    if (attackAnimationRemainingTicks > 0)
        --attackAnimationRemainingTicks;
    EntityAnimal::onLivingUpdate();
    // AgableMob.aiStep: forcedAgeTimer happy-villager particles every 4 ticks.
    if (forcedAgeTimer > 0)
    {
        if (forcedAgeTimer % 4 == 0)
        {
            Random &r = getRNG();
            worldObj->spawnParticle("happyVillager", posX + (double)width * (2.0 * r.nextDouble() - 1.0),
                                    boundingBox->minY + (double)height * r.nextDouble() + 0.5,
                                    posZ + (double)width * (2.0 * r.nextDouble() - 1.0), 0.0, 0.0, 0.0);
        }
        --forcedAgeTimer;
    }
}

void EntityHoglin::handleHealthUpdate(byte_t id)
{
    if (id == 4)
    {
        attackAnimationRemainingTicks = 10;
        Mob1165::playSound(this, "entity.hoglin.attack", 1.0f, getSoundPitch());
        return;
    }
    if (id == 18)
    {
        Mob1165::loveHearts(this);
        return;
    }
    EntityAnimal::handleHealthUpdate(id);
}

bool EntityHoglin::getCanSpawnHere()
{
    // from Mojang 1.16.5 Hoglin.checkHoglinSpawnRules (not on a nether wart
    // block), Mob.checkSpawnRules (walk target value >= 0) and
    // Mob.checkSpawnObstruction. No light rule.
    const int x = MathHelper::floor_double(posX);
    const int y = MathHelper::floor_double(boundingBox->minY);
    const int z = MathHelper::floor_double(posZ);
    if (Mob1165::blockIs(worldObj, x, y - 1, z, "nether_wart_block"))
        return false;
    if (getWalkTargetValue(x, y, z) < 0.0f)
        return false;
    return worldObj->checkIfAABBIsClear(boundingBox) && worldObj->getCollidingBoundingBoxes(this, boundingBox).empty() &&
           !worldObj->getIsAnyLiquid(boundingBox);
}

void EntityHoglin::initCreature()
{
    // from Mojang 1.16.5 Hoglin.finalizeSpawn: 20% baby (level random), then
    // AgableMob.finalizeSpawn: the second and later members of a natural
    // spawn pack are babies with chance 0.05 (this.random).
    if (worldObj->rand.nextFloat() < 0.2f)
        setGrowingAge(-24000);
    if (SpawnerAnimals::spawnGroupIndex > 0 && getRNG().nextFloat() <= 0.05f)
        setGrowingAge(-24000);
}

bool EntityHoglin::canFallInLove() const
{
    // Hoglin.canFallInLove: !pacified && Animal.canFallInLove (inLove <= 0).
    return !isPacified() && getInLove() <= 0;
}

bool EntityHoglin::canMateWith(EntityLivingBase *other) const
{
    // from Mojang 1.16.5 Animal.canMate.
    EntityHoglin *h = asHoglin(other);
    return h != nullptr && h != this && isInLove() && h->isInLove();
}

void EntityHoglin::spawnChildFromBreeding(EntityLivingBase *partner)
{
    // from Mojang 1.16.5 Animal.spawnChildFromBreeding.
    EntityHoglin *mate = asHoglin(partner);
    EntityAnimal *child = spawnBabyAnimal(mate);
    if (child == nullptr)
        return;
    setGrowingAge(6000);
    if (mate != nullptr)
    {
        mate->setGrowingAge(6000);
        mate->resetInLove();
    }
    resetInLove();
    child->setGrowingAge(-24000);
    child->setLocationAndAngles(posX, posY, posZ, 0.0f, 0.0f);
    if (!worldObj->spawnEntityInWorld(child))
    {
        delete child;
        return;
    }
    Mob1165::loveHearts(this); // broadcastEntityEvent(18)
    if (worldObj->getGameRules().getGameRuleBooleanValue("doMobLoot"))
    {
        EntityXPOrb *orb = new EntityXPOrb(worldObj, posX, posY, posZ, getRNG().nextInt(7) + 1);
        if (!worldObj->spawnEntityInWorld(orb))
            delete orb;
    }
}

EntityAnimal *EntityHoglin::spawnBabyAnimal(EntityAnimal *)
{
    // Hoglin.getBreedOffspring: a persistent hoglin.
    EntityHoglin *h = new EntityHoglin(worldObj);
    h->setPersistenceRequired();
    return h;
}

bool EntityHoglin::isWheat(ItemStack *stack) const
{
    // Hoglin.isFood: crimson fungus.
    const int id = Mob1165::blockId("crimson_fungus");
    return stack != nullptr && id >= 0 && stack->itemID == id;
}

void EntityHoglin::ageUp(int seconds, bool forced)
{
    // from Mojang 1.16.5 AgableMob.ageUp.
    int age = getGrowingAge();
    const int prev = age;
    age += seconds * 20;
    if (age > 0)
        age = 0;
    const int delta = age - prev;
    setGrowingAge(age);
    if (forced)
    {
        forcedAge += delta;
        if (forcedAgeTimer == 0)
            forcedAgeTimer = 40;
    }
    if (getGrowingAge() == 0)
        setGrowingAge(forcedAge);
}

bool EntityHoglin::interact(EntityPlayer *player)
{
    // from Mojang 1.16.5 Animal.mobInteract; Hoglin.mobInteract makes the
    // hoglin persistent when the interaction consumed the action.
    ItemStack *stack = player != nullptr && player->inventory != nullptr ? player->inventory->getCurrentItem() : nullptr;
    if (stack != nullptr && isWheat(stack))
    {
        const int age = getGrowingAge();
        if (worldObj->multiplayerWorld)
            return true;
        if (age == 0 && canFallInLove())
        {
            Mob1165::usePlayerItem(player, stack);
            setInLove(600);
            Mob1165::loveHearts(this);
            setPersistenceRequired();
            return true;
        }
        if (isChild())
        {
            Mob1165::usePlayerItem(player, stack);
            ageUp(Mob1165::speedUpSecondsWhenFeeding(-age), true);
            setPersistenceRequired();
            return true;
        }
    }
    // AgableMob.mobInteract: the spawn egg makes a baby.
    const bool used = EntityAgeable::interact(player);
    if (used)
        setPersistenceRequired();
    return used;
}

int_t EntityHoglin::getExperiencePoints(EntityPlayer *)
{
    // xpReward 5, 3 for a baby (ageBoundaryReached).
    return isChild() ? 3 : 5;
}

jstring EntityHoglin::getLivingSound()
{
    if (worldObj->multiplayerWorld)
        return "";
    const char *s = soundForCurrentActivity();
    return s != nullptr ? s : "";
}

jstring EntityHoglin::getHurtSound() { return "entity.hoglin.hurt"; }
jstring EntityHoglin::getDeathSound() { return "entity.hoglin.death"; }

void EntityHoglin::playStepSound(int_t, int_t, int_t, int_t)
{
    Mob1165::playSound(this, "entity.hoglin.step", 0.15f, 1.0f);
}

void EntityHoglin::dropFewItems(bool, int_t looting)
{
    // from Mojang 1.16.5 loot_tables/entities/hoglin.json (entity random):
    // porkchop uniform 2-4, smelted when on fire, + looting 0-1;
    // leather uniform 0-1 + looting 0-1.
    Random &r = getRNG();
    int pork = Mob1165::lootUniformCount(r, 2, 4);
    const int porkId = isBurning() ? Item::porkCooked->shiftedIndex : Item::porkRaw->shiftedIndex;
    pork = Mob1165::lootLooting(r, pork, looting);
    Mob1165::spawnAtLocation(this, porkId, pork);
    int leather = Mob1165::lootUniformCount(r, 0, 1);
    leather = Mob1165::lootLooting(r, leather, looting);
    Mob1165::spawnAtLocation(this, Item::leather->shiftedIndex, leather);
}

void EntityHoglin::writeEntityToNBT(NBTTagCompound *tag)
{
    EntityAnimal::writeEntityToNBT(tag);
    if (isImmuneToZombification())
        tag->setBoolean("IsImmuneToZombification", true);
    tag->setInteger("TimeInOverworld", timeInOverworld);
    if (cannotBeHunted)
        tag->setBoolean("CannotBeHunted", true);
    tag->setBoolean("PersistenceRequired", persistenceRequired);
    tag->setInteger("ForcedAge", forcedAge);
}

void EntityHoglin::readEntityFromNBT(NBTTagCompound *tag)
{
    EntityAnimal::readEntityFromNBT(tag);
    setImmuneToZombification(tag->getBoolean("IsImmuneToZombification"));
    timeInOverworld = tag->getInteger("TimeInOverworld");
    setCannotBeHunted(tag->getBoolean("CannotBeHunted"));
    persistenceRequired = tag->getBoolean("PersistenceRequired");
    forcedAge = tag->getInteger("ForcedAge");
}
