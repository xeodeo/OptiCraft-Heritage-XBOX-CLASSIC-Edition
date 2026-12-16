#pragma once

#include "Brain1165.h"

// from Mojang 1.16.5 net.minecraft.world.entity.ai.behavior: the behaviours
// PiglinAi, PiglinBruteAi, HoglinAi and Zoglin use, one class each with the
// same entry conditions, durations and random draws.
namespace B1165
{
using Pred = std::function<bool(EntityLivingBase *)>;
using Finder = std::function<EntityLivingBase *(EntityLiving *)>;

class LookAtTargetSink : public Behavior
{
public:
    LookAtTargetSink(int minD, int maxD);
    bool canStillUse(EntityLiving *mob, std::int64_t) override;
    void stop(EntityLiving *mob, std::int64_t) override;
    void tick(EntityLiving *mob, std::int64_t) override;
};

class MoveToTargetSink : public Behavior
{
public:
    MoveToTargetSink(int minD = 150, int maxD = 250);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    bool canStillUse(EntityLiving *mob, std::int64_t) override;
    void stop(EntityLiving *mob, std::int64_t) override;
    void start(EntityLiving *mob, std::int64_t) override;
    void tick(EntityLiving *mob, std::int64_t) override;

private:
    bool tryComputePath(EntityLiving *mob, const WalkTarget &target, std::int64_t time);
    bool reachedTarget(EntityLiving *mob, const WalkTarget &target);
    int remainingCooldown = 0;
    PathEntity *path = nullptr; // owned until handed to the navigator in start()
    bool hasLastTargetPos = false;
    BlockPos lastTargetPos;
    float speedModifier = 0.0f;
};

class InteractWithDoor : public Behavior
{
public:
    InteractWithDoor();
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    bool hasLastChecked = false;
    BlockPos lastCheckedNode;
    int remainingCooldown = 0;
};

class CopyMemoryWithExpiry : public Behavior
{
public:
    CopyMemoryWithExpiry(Pred predicate, Mem source, Mem target, int minTicks, int maxTicks);
    bool checkExtraStartConditions(EntityLiving *mob) override { return predicate(mob); }
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred predicate;
    Mem source, target;
    int minTicks, maxTicks;
};

class StartAttacking : public Behavior
{
public:
    StartAttacking(Pred canAttack, Finder finder);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred canAttack;
    Finder finder;
};

class StopAttackingIfTargetInvalid : public Behavior
{
public:
    explicit StopAttackingIfTargetInvalid(std::function<bool(EntityLiving *mob, EntityLivingBase *target)> when = nullptr);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    std::function<bool(EntityLiving *, EntityLivingBase *)> stopWhen;
};

class MeleeAttack : public Behavior
{
public:
    explicit MeleeAttack(int cooldown);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int cooldown;
};

class BackUpIfTooClose : public Behavior
{
public:
    BackUpIfTooClose(int tooClose, float strafeSpeed);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int tooCloseDistance;
    float strafeSpeed;
};

class SetWalkTargetFromAttackTargetIfTargetOutOfReach : public Behavior
{
public:
    explicit SetWalkTargetFromAttackTargetIfTargetOutOfReach(float speed);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    float speedModifier;
};

// SetWalkTargetAwayFrom.pos / .entity.
class SetWalkTargetAwayFrom : public Behavior
{
public:
    SetWalkTargetAwayFrom(Mem memory, bool isEntity, float speed, int desiredDistance, bool walkTargetRegisteredOnly);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    bool posToAvoid(EntityLiving *mob, Vec3 &out);
    Mem memory;
    bool isEntity;
    float speedModifier;
    int desiredDistance;
};

class SetEntityLookTarget : public Behavior
{
public:
    SetEntityLookTarget(Pred predicate, float maxDist);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred predicate;
    float maxDistSqr;
};

class SetLookAndInteract : public Behavior
{
public:
    SetLookAndInteract(Pred isType, int range);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred isType;
    int rangeSqr;
};

class SetWalkTargetFromLookTarget : public Behavior
{
public:
    SetWalkTargetFromLookTarget(float speed, int closeEnough);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    float speedModifier;
    int closeEnough;
};

class InteractWith : public Behavior
{
public:
    InteractWith(Pred isType, int maxDist, Mem memory, float speed, int interactionRange);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred isType;
    int maxDist;
    Mem memory;
    float speedModifier;
    int rangeSqr;
};

class RandomStroll : public Behavior
{
public:
    RandomStroll(float speed, int h = 10, int v = 7);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    float speedModifier;
    int h, v;
};

class DoNothing : public Behavior
{
public:
    DoNothing(int minD, int maxD) : Behavior({}, minD, maxD) {}
    bool canStillUse(EntityLiving *, std::int64_t) override { return true; }
};

class RunIf : public Behavior
{
public:
    RunIf(Pred predicate, Behavior *wrapped);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    bool canStillUse(EntityLiving *, std::int64_t) override { return false; }
    bool timedOut(std::int64_t) override { return false; }
    void start(EntityLiving *mob, std::int64_t t) override { wrapped->start(mob, t); }
    void tick(EntityLiving *mob, std::int64_t t) override { wrapped->tick(mob, t); }
    void stop(EntityLiving *mob, std::int64_t t) override { wrapped->stop(mob, t); }

private:
    Pred predicate;
    std::unique_ptr<Behavior> wrapped;
};

class RunSometimes : public Behavior
{
public:
    RunSometimes(Behavior *wrapped, int minInterval, int maxInterval);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t t) override { wrapped->start(mob, t); }
    bool canStillUse(EntityLiving *mob, std::int64_t t) override { return wrapped->canStillUse(mob, t); }
    void tick(EntityLiving *mob, std::int64_t t) override;
    void stop(EntityLiving *mob, std::int64_t t) override;
    bool timedOut(std::int64_t) override { return false; }

private:
    std::unique_ptr<Behavior> wrapped;
    bool resetTicks = true;
    bool wasRunning = false;
    int minInterval, maxInterval;
    int ticksUntilNextStart = 0;
};

class EraseMemoryIf : public Behavior
{
public:
    EraseMemoryIf(Pred predicate, Mem memory);
    bool checkExtraStartConditions(EntityLiving *mob) override { return predicate(mob); }
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred predicate;
    Mem memory;
};

class GoToWantedItem : public Behavior
{
public:
    GoToWantedItem(Pred predicate, float speed, bool walkTargetRegisteredOnly, int maxDist);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Pred predicate;
    float speedModifier;
    int maxDistToWalk;
};

class GoToCelebrateLocation : public Behavior
{
public:
    GoToCelebrateLocation(int closeEnough, float speed);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int closeEnoughDist;
    float speedModifier;
};

class StartCelebratingIfTargetDead : public Behavior
{
public:
    StartCelebratingIfTargetDead(int duration, std::function<bool(EntityLiving *, EntityLivingBase *)> dance);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int celebrateDuration;
    std::function<bool(EntityLiving *, EntityLivingBase *)> dancePredicate;
};

class StopBeingAngryIfTargetDead : public Behavior
{
public:
    StopBeingAngryIfTargetDead();
    void start(EntityLiving *mob, std::int64_t) override;
};

class Mount : public Behavior
{
public:
    explicit Mount(float speed);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    float speedModifier;
};

class DismountOrSkipMounting : public Behavior
{
public:
    DismountOrSkipMounting(int maxWalkDist, std::function<bool(EntityLiving *, Entity *)> dontRideIf);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int maxWalkDist;
    std::function<bool(EntityLiving *, Entity *)> dontRideIf;
};

class CrossbowAttack : public Behavior
{
public:
    CrossbowAttack();
    bool checkExtraStartConditions(EntityLiving *mob) override;
    bool canStillUse(EntityLiving *mob, std::int64_t) override;
    void tick(EntityLiving *mob, std::int64_t) override;
    void stop(EntityLiving *mob, std::int64_t) override;

private:
    enum State { UNCHARGED, CHARGING, CHARGED, READY_TO_ATTACK };
    int attackDelay = 0;
    State state = UNCHARGED;
};

class AnimalMakeLove : public Behavior
{
public:
    AnimalMakeLove(Pred isPartnerType, float speed);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;
    bool canStillUse(EntityLiving *mob, std::int64_t) override;
    void tick(EntityLiving *mob, std::int64_t) override;
    void stop(EntityLiving *mob, std::int64_t) override;

private:
    EntityLivingBase *findValidBreedPartner(EntityLiving *mob);
    Pred isPartnerType;
    float speedModifier;
    std::int64_t spawnChildAtTime = 0;
};

class BabyFollowAdult : public Behavior
{
public:
    BabyFollowAdult(int minRange, int maxRange, float speed);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int minRange, maxRange;
    float speedModifier;
};

class BecomePassiveIfMemoryPresent : public Behavior
{
public:
    BecomePassiveIfMemoryPresent(Mem memory, int duration);
    void start(EntityLiving *mob, std::int64_t) override;

private:
    int pacifyDuration;
};

class StrollToPoi : public Behavior
{
public:
    StrollToPoi(Mem memory, float speed, int closeEnough, int maxDistanceFromPoi);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Mem memory;
    float speedModifier;
    int closeEnough;
    int maxDistanceFromPoi;
    std::int64_t nextOkStartTime = 0;
};

class StrollAroundPoi : public Behavior
{
public:
    StrollAroundPoi(Mem memory, float speed, int maxDistanceFromPoi);
    bool checkExtraStartConditions(EntityLiving *mob) override;
    void start(EntityLiving *mob, std::int64_t) override;

private:
    Mem memory;
    float speedModifier;
    int maxDistanceFromPoi;
    std::int64_t nextOkStartTime = 0;
};

// The sensors (NearestLivingEntitySensor, PlayerSensor, NearestItemSensor,
// HurtBySensor, AdultSensor). The mob-specific ones live with their mob.
class NearestLivingEntitySensor : public Sensor
{
public:
    void doTick(EntityLiving *mob) override;
    void requires(std::vector<Mem> &out) const override;
};

class PlayerSensor : public Sensor
{
public:
    void doTick(EntityLiving *mob) override;
    void requires(std::vector<Mem> &out) const override;
};

class NearestItemSensor : public Sensor
{
public:
    void doTick(EntityLiving *mob) override;
    void requires(std::vector<Mem> &out) const override;
};

class HurtBySensor : public Sensor
{
public:
    void doTick(EntityLiving *mob) override;
    void requires(std::vector<Mem> &out) const override;
};

// AdultSensor: same type as the mob (isSameType), not a baby.
class AdultSensor : public Sensor
{
public:
    explicit AdultSensor(Pred isSameType) : isSameType(std::move(isSameType)) {}
    void doTick(EntityLiving *mob) override;
    void requires(std::vector<Mem> &out) const override;

private:
    Pred isSameType;
};

// Pred helpers for EntityType checks.
template <class T> Pred isType()
{
    return [](EntityLivingBase *e) { return dynamic_cast<T *>(e) != nullptr; };
}
}
