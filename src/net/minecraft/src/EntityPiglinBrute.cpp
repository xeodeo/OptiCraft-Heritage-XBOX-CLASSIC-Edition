#include "EntityPiglin.h"
#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"

#include "Behaviors1165.h"
#include "DamageSource.h"
#include "EntityPlayer.h"
#include "EntitySkeleton.h"
#include "EntityWither.h"
#include "Item.h"
#include "ItemStack.h"
#include "Mob1165.h"
#include "EntityItem.h"
#include "World.h"
#include "java/Random.h"

using namespace B1165;

// from Mojang 1.16.5 PiglinBrute, PiglinBruteAi and PiglinBruteSpecificSensor.
namespace PiglinBruteAi
{
namespace
{
// PiglinBruteSpecificSensor: the first visible wither skeleton or wither is the
// nemesis; every adult piglin (piglin or brute) nearby is remembered.
class PiglinBruteSpecificSensor : public Sensor
{
public:
    void requires(std::vector<Mem> &out) const override
    {
        out.insert(out.end(), {Mem::VISIBLE_LIVING_ENTITIES, Mem::NEAREST_VISIBLE_NEMESIS, Mem::NEARBY_ADULT_PIGLINS});
    }
    void doTick(EntityLiving *mob) override
    {
        Brain &b = *brainOf(mob);
        World *w = mob->worldObj;
        int nemesis = -1;
        for (int id : b.getList(Mem::VISIBLE_LIVING_ENTITIES))
        {
            Entity *e = Refs::resolve(w, id);
            EntitySkeleton *sk = dynamic_cast<EntitySkeleton *>(e);
            if ((sk != nullptr && sk->getSkeletonType() == 1) || dynamic_cast<EntityWither *>(e) != nullptr)
            {
                nemesis = id;
                break;
            }
        }
        std::vector<int> adults;
        for (int id : b.getList(Mem::LIVING_ENTITIES))
        {
            EntityAbstractPiglin *p = dynamic_cast<EntityAbstractPiglin *>(Refs::resolve(w, id));
            if (p != nullptr && p->isAdult())
                adults.push_back(id);
        }
        if (nemesis >= 0)
            b.setEntityId(Mem::NEAREST_VISIBLE_NEMESIS, nemesis);
        else
            b.eraseMemory(Mem::NEAREST_VISIBLE_NEMESIS);
        b.setList(Mem::NEARBY_ADULT_PIGLINS, adults);
    }
};

EntityLivingBase *findNearestValidAttackTarget(EntityLiving *mob)
{
    Brain &b = *brainOf(mob);
    EntityLivingBase *angry = b.getLiving(Mem::ANGRY_AT);
    if (angry != nullptr && attackAllowed(angry))
        return angry;
    // getTargetIfWithinRange(NEAREST_VISIBLE_TARGETABLE_PLAYER, 12).
    EntityLivingBase *player = b.getLiving(Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER);
    if (player != nullptr && closerThan(player, mob, 12.0))
        return player;
    return b.getLiving(Mem::NEAREST_VISIBLE_NEMESIS);
}

bool isNearestValidAttackTarget(EntityLiving *mob, EntityLivingBase *target)
{
    EntityLivingBase *t = findNearestValidAttackTarget(mob);
    return t != nullptr && t == target;
}

bool isPlayer(EntityLivingBase *e) { return dynamic_cast<EntityPlayer *>(e) != nullptr; }
bool isPiglin(EntityLivingBase *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN; }
bool isBrute(EntityLivingBase *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN_BRUTE; }

void makeBrain(Brain &b)
{
    b.addActivity(Activity::CORE, 0,
                  {new LookAtTargetSink(45, 90), new MoveToTargetSink(), new InteractWithDoor(), new StopBeingAngryIfTargetDead()});
    b.addActivity(
        Activity::IDLE, 10,
        {new StartAttacking(nullptr, findNearestValidAttackTarget),
         new RunOne({{new SetEntityLookTarget(isPlayer, 8.0f), 1},
                     {new SetEntityLookTarget(isPiglin, 8.0f), 1},
                     {new SetEntityLookTarget(isBrute, 8.0f), 1},
                     {new SetEntityLookTarget(nullptr, 8.0f), 1},
                     {new DoNothing(30, 60), 1}}),
         new RunOne({{new RandomStroll(0.6f), 2},
                     {new InteractWith(isPiglin, 8, Mem::INTERACTION_TARGET, 0.6f, 2), 2},
                     {new InteractWith(isBrute, 8, Mem::INTERACTION_TARGET, 0.6f, 2), 2},
                     {new StrollToPoi(Mem::HOME, 0.6f, 2, 100), 2},
                     {new StrollAroundPoi(Mem::HOME, 0.6f, 5), 2},
                     {new DoNothing(30, 60), 1}}),
         new SetLookAndInteract(isPlayer, 4)});
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::FIGHT, 10,
        {new StopAttackingIfTargetInvalid([](EntityLiving *m, EntityLivingBase *t) { return !isNearestValidAttackTarget(m, t); }),
         new SetWalkTargetFromAttackTargetIfTargetOutOfReach(1.0f), new MeleeAttack(20)},
        Mem::ATTACK_TARGET);
    b.setCoreActivity(Activity::CORE);
    b.setDefaultActivity(Activity::IDLE);
    b.useDefaultActivity();
}

void playActivitySound(EntityPiglinBrute *p)
{
    if (p->getBrain().getActiveNonCoreActivity() == (int)Activity::FIGHT)
        Mob1165::playSound(p, "entity.piglin_brute.angry", 1.0f, p->voicePitch());
}

void updateActivity(EntityPiglinBrute *p)
{
    Brain &b = p->getBrain();
    const int before = b.getActiveNonCoreActivity();
    b.setActiveActivityToFirstValid({Activity::FIGHT, Activity::IDLE});
    if (before != b.getActiveNonCoreActivity())
        playActivitySound(p);
    p->setAggressive(b.hasMemoryValue(Mem::ATTACK_TARGET));
}
}
}

EntityPiglinBrute::EntityPiglinBrute(World *world)
    : EntityAbstractPiglin(world)
{
    // Entity.h: every concrete entity must run entityInit() first (C++ cannot
    // dispatch it from the base constructor). Without it the DataWatcher had no
    // ids and saving the chunk threw "invalid map<K, T> key" (red screen, 07-12).
    ensureEntityInit();
    texture = "/mob/piglin_brute.png";
    // PiglinBrute.createAttributes: MAX_HEALTH 50, MOVEMENT_SPEED 0.35, ATTACK_DAMAGE 7; xpReward 20.
    // health = max health (50) is set by ensureEntityInit() via applyEntityAttributes().
    experienceValue = 20;
    baseSpeed = 0.35f;
    attackDamage = 7.0f;
    brain->registerMemories({Mem::LOOK_TARGET, Mem::DOORS_TO_CLOSE, Mem::LIVING_ENTITIES, Mem::VISIBLE_LIVING_ENTITIES,
                             Mem::NEAREST_VISIBLE_PLAYER, Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER,
                             Mem::NEAREST_VISIBLE_ADULT_PIGLINS, Mem::NEARBY_ADULT_PIGLINS, Mem::HURT_BY,
                             Mem::HURT_BY_ENTITY, Mem::WALK_TARGET, Mem::CANT_REACH_WALK_TARGET_SINCE, Mem::ATTACK_TARGET,
                             Mem::ATTACK_COOLING_DOWN, Mem::INTERACTION_TARGET, Mem::PATH, Mem::ANGRY_AT,
                             Mem::NEAREST_VISIBLE_NEMESIS, Mem::HOME});
    brain->addSensor(new NearestLivingEntitySensor());
    brain->addSensor(new PlayerSensor());
    brain->addSensor(new NearestItemSensor());
    brain->addSensor(new HurtBySensor());
    brain->addSensor(new PiglinBruteAi::PiglinBruteSpecificSensor());
    PiglinBruteAi::makeBrain(*brain);
}

void EntityPiglinBrute::applyEntityAttributes()
{
    EntityAbstractPiglin::applyEntityAttributes();
    // Mojang 1.16.5 PiglinBrute attributes: same max health the 1.5.2 port used.
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(50.0);
}

int EntityPiglinBrute::mobKind() const { return Mob1165::PIGLIN_BRUTE; }

float EntityPiglinBrute::movementSpeed() const
{
    return baseSpeed * const_cast<EntityPiglinBrute *>(this)->getSpeedModifier();
}

bool EntityPiglinBrute::wantsToPickUp(ItemStack *stack)
{
    // PiglinBrute.wantsToPickUp: only a golden axe, then Mob.wantsToPickUp
    // (canReplaceCurrentItem against its slot).
    if (stack == nullptr || Item::axeGold == nullptr || stack->itemID != Item::axeGold->shiftedIndex)
        return false;
    return canReplaceCurrentItem(stack, equipment[MAINHAND]);
}

void EntityPiglinBrute::pickUpItem(EntityItem *item)
{
    // Mob.pickUpItem: equipItemIfPossible, take the whole stack.
    ItemStack *src = item->getEntityItem();
    ItemStack *copy = src->copy();
    if (equipItemIfPossible(copy))
    {
        onItemPickupFx(item);
        item->setDead();
    }
    else
    {
        delete copy;
    }
}

EntityAbstractPiglin::ArmPose EntityPiglinBrute::getArmPose()
{
    return isAggressive() && isHoldingMeleeWeapon() ? ATTACKING_WITH_MELEE_WEAPON : DEFAULT;
}

void EntityPiglinBrute::initCreature()
{
    // PiglinBrute.finalizeSpawn: HOME = spawn position, golden axe; then
    // Mob.finalizeSpawn (no populateDefaultEquipmentEnchantments for it in 1.16.5:
    // Monster.finalizeSpawn is not reached through AbstractPiglin).
    brain->setPos(Mem::HOME, blockPosition(this));
    setItemSlot(MAINHAND, new ItemStack(Item::axeGold));
}

bool EntityPiglinBrute::attackEntityFrom(Entity *entity, float damage)
{
    if (entity == nullptr)
        return EntityAbstractPiglin::attackEntityFrom(entity, damage);
    DamageSource source = entity->isPlayer() ? DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity))
                                             : DamageSource::causeMobDamage(EntityLivingBase::asLivingBase(entity));
    return attackEntityFrom(source, damage);
}

bool EntityPiglinBrute::attackEntityFrom(const DamageSource &source, float damage)
{
    // from Mojang 1.16.5 PiglinBrute.hurt / PiglinBruteAi.wasHurtBy.
    const bool hurt = EntityAbstractPiglin::attackEntityFrom(source, damage);
    if (worldObj->multiplayerWorld)
        return false;
    if (hurt)
    {
        lastHurtStamp = ticksExisted;
        lastHurtById = source.getEntity() != nullptr ? source.getEntity()->entityId : -1;
    }
    EntityLivingBase *attacker = EntityLivingBase::asLivingBase(source.getEntity());
    if (hurt && attacker != nullptr && dynamic_cast<EntityAbstractPiglin *>(attacker) == nullptr)
        PiglinAi::maybeRetaliate(this, attacker);
    return hurt;
}

void EntityPiglinBrute::customServerAiStep()
{
    resolvePendingAnger();
    brain->tick(gameTime(worldObj));
    PiglinBruteAi::updateActivity(this);
    // maybePlayActivitySound: 1.25 % a tick (level.random).
    if ((double)worldObj->rand.nextFloat() < 0.0125)
        PiglinBruteAi::playActivitySound(this);
    EntityAbstractPiglin::customServerAiStep();
}

int_t EntityPiglinBrute::getExperiencePoints(EntityPlayer *)
{
    // Monster/Mob.getExperienceReward: xpReward + 1..3 per equipped item whose
    // drop chance is not guaranteed.
    int_t xp = 20;
    for (int slot = 0; slot < SLOT_COUNT; ++slot)
        if (equipment[slot] != nullptr && dropChances[slot] <= 1.0f)
            xp += 1 + getRNG().nextInt(3);
    return xp;
}
