#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "java/Type.h"
// Mob = EntityLiving and LivingEntity = EntityLivingBase (Java 1.6.4 split); the full type
// lets mob pointers convert to the EntityLivingBase predicates below.
#include "EntityLiving.h"

class Entity;
class EntityLivingBase;
class EntityLiving;
class EntityPlayer;
class Item;
class ItemStack;
class PathEntity;
class Random;
class World;

// from Mojang 1.16.5 net.minecraft.world.entity.ai (Brain, Behavior,
// GateBehavior, Sensor, MemoryModuleType, Activity), ported for the 1.16.5
// Nether mobs (piglin, piglin brute, hoglin, zoglin; buzon 166 step 3).
//
// The 1.5.2 mobs keep EntityAITasks; only these mobs own a Brain and run it
// from updateAITasks, as Mob.serverAiStep runs customServerAiStep in 1.16.5.
//
// Differences forced by the engine (said here once, see 166-INFORME):
// - memories live in a fixed array indexed by Mem instead of a HashMap;
// - an entity in a memory is kept by its entity id and resolved through
//   Brain1165Refs (World has no UUIDs and deletes removed entities, so a raw
//   pointer could dangle). Java keeps the reference of a removed entity and
//   sees isAlive() == false; here it resolves to nullptr, which every caller
//   treats as "not alive".
namespace B1165
{

// Only the memory types the four mobs register (Piglin/PiglinBrute/Hoglin/
// Zoglin.MEMORY_TYPES and their sensors' requires()).
enum class Mem : std::uint8_t
{
    LOOK_TARGET,
    DOORS_TO_CLOSE,
    LIVING_ENTITIES,
    VISIBLE_LIVING_ENTITIES,
    NEAREST_PLAYERS,
    NEAREST_VISIBLE_PLAYER,
    NEAREST_VISIBLE_TARGETABLE_PLAYER,
    NEAREST_VISIBLE_ADULT_PIGLINS,
    NEARBY_ADULT_PIGLINS,
    NEAREST_VISIBLE_WANTED_ITEM,
    HURT_BY,
    HURT_BY_ENTITY,
    WALK_TARGET,
    CANT_REACH_WALK_TARGET_SINCE,
    ATTACK_TARGET,
    ATTACK_COOLING_DOWN,
    INTERACTION_TARGET,
    PATH,
    ANGRY_AT,
    UNIVERSAL_ANGER,
    AVOID_TARGET,
    ADMIRING_ITEM,
    TIME_TRYING_TO_REACH_ADMIRE_ITEM,
    ADMIRING_DISABLED,
    DISABLE_WALK_TO_ADMIRE_ITEM,
    CELEBRATE_LOCATION,
    DANCING,
    HUNTED_RECENTLY,
    NEAREST_VISIBLE_BABY_HOGLIN,
    NEAREST_VISIBLE_NEMESIS,
    NEAREST_VISIBLE_ZOMBIFIED,
    RIDE_TARGET,
    VISIBLE_ADULT_PIGLIN_COUNT,
    VISIBLE_ADULT_HOGLIN_COUNT,
    NEAREST_VISIBLE_HUNTABLE_HOGLIN,
    NEAREST_TARGETABLE_PLAYER_NOT_WEARING_GOLD,
    NEAREST_PLAYER_HOLDING_WANTED_ITEM,
    ATE_RECENTLY,
    NEAREST_REPELLENT,
    HOME,
    BREED_TARGET,
    NEAREST_VISIBLE_ADULT_PIGLIN,
    NEAREST_VISIBLE_ADULT_HOGLINS,
    NEAREST_VISIBLE_ADULT,
    PACIFIED,
    COUNT
};
constexpr int MEM_COUNT = static_cast<int>(Mem::COUNT);

enum class MemStatus : std::uint8_t { VALUE_PRESENT, VALUE_ABSENT, REGISTERED };

enum class Activity : std::uint8_t { CORE, IDLE, FIGHT, AVOID, ADMIRE_ITEM, CELEBRATE, RIDE, COUNT };
constexpr int ACTIVITY_COUNT = static_cast<int>(Activity::COUNT);

struct BlockPos
{
    int x = 0, y = 0, z = 0;
};

struct Vec3
{
    double x = 0.0, y = 0.0, z = 0.0;
};

// from Mojang 1.16.5 PositionTracker: BlockPosTracker / EntityTracker.
struct Tracker
{
    enum Kind : std::uint8_t { NONE, BLOCK, ENTITY };
    Kind kind = NONE;
    bool trackEyeHeight = false;
    BlockPos pos;
    int entityId = -1;

    static Tracker block(const BlockPos &p);
    static Tracker entity(Entity *e, bool eye);
    // currentPosition(): block centre (Vec3.atCenterOf) or entity position (+eye).
    bool currentPosition(World *world, Vec3 &out) const;
    bool currentBlockPosition(World *world, BlockPos &out) const;
    bool isVisibleBy(EntityLiving *mob) const;
};

struct WalkTarget
{
    Tracker target;
    float speedModifier = 0.0f;
    int closeEnoughDist = 0;
};

// Expiry "never" (Java: Long.MAX_VALUE).
constexpr std::int64_t NO_EXPIRY = INT64_MAX;

class Brain;
class BrainMob;

// from Mojang 1.16.5 Behavior.
class Behavior
{
public:
    struct Cond
    {
        Mem mem;
        MemStatus status;
    };
    enum class Status : std::uint8_t { STOPPED, RUNNING };

    Behavior(std::initializer_list<Cond> conditions, int minDuration = 60, int maxDuration = -1);
    virtual ~Behavior() = default;

    Status getStatus() const { return status; }
    bool tryStart(EntityLiving *mob, std::int64_t time);
    void tickOrStop(EntityLiving *mob, std::int64_t time);
    void doStop(EntityLiving *mob, std::int64_t time);

    // Public so RunIf / RunSometimes / GateBehavior can forward to the wrapped
    // behaviour as the Java code does (same package access there).
    virtual void start(EntityLiving *, std::int64_t) {}
    virtual void tick(EntityLiving *, std::int64_t) {}
    virtual void stop(EntityLiving *, std::int64_t) {}
    virtual bool canStillUse(EntityLiving *, std::int64_t) { return false; }
    virtual bool timedOut(std::int64_t time) { return time > endTimestamp; }
    virtual bool checkExtraStartConditions(EntityLiving *) { return true; }

    std::vector<Cond> entryCondition;

protected:
    bool hasRequiredMemories(EntityLiving *mob) const;

private:
    Status status = Status::STOPPED;
    std::int64_t endTimestamp = 0;
    int minDuration;
    int maxDuration;
};

// from Mojang 1.16.5 WeightedList (shuffle: randWeight = -pow(nextFloat, 1/weight),
// stable sort ascending, own java.util.Random).
class WeightedBehaviorList
{
public:
    struct Entry
    {
        std::unique_ptr<Behavior> data;
        int weight;
        double randWeight;
    };
    void add(Behavior *behavior, int weight);
    void shuffle();
    std::vector<Entry> entries;
};

// from Mojang 1.16.5 GateBehavior (only the SHUFFLED + RUN_ONE policy is used:
// RunOne).
class RunOne : public Behavior
{
public:
    RunOne(std::initializer_list<std::pair<Behavior *, int>> behaviors);
    bool canStillUse(EntityLiving *mob, std::int64_t time) override;
    bool timedOut(std::int64_t) override { return false; }
    void start(EntityLiving *mob, std::int64_t time) override;
    void tick(EntityLiving *mob, std::int64_t time) override;
    void stop(EntityLiving *mob, std::int64_t time) override;

private:
    WeightedBehaviorList behaviors;
};

// from Mojang 1.16.5 Sensor.
class Sensor
{
public:
    explicit Sensor(int scanRate = 20);
    virtual ~Sensor() = default;
    void tick(EntityLiving *mob);
    virtual void doTick(EntityLiving *mob) = 0;
    virtual void requires(std::vector<Mem> &out) const = 0;

private:
    int scanRate;
    std::int64_t timeToTick;
};

// from Mojang 1.16.5 Brain.
class Brain
{
public:
    explicit Brain(EntityLiving *owner);
    ~Brain();

    void registerMemories(std::initializer_list<Mem> memories);
    void addSensor(Sensor *sensor);

    bool hasMemoryValue(Mem m) const { return slots[(int)m].present; }
    bool checkMemory(Mem m, MemStatus status) const;
    bool isRegistered(Mem m) const { return slots[(int)m].registered; }
    // Remaining ticks of a present memory (NO_EXPIRY when it does not expire);
    // the piglins save ANGRY_AT / HUNTED_RECENTLY with it.
    std::int64_t ttlOf(Mem m) const { return slots[(int)m].ttl; }
    void eraseMemory(Mem m);

    // Values. A setter on an unregistered memory does nothing (Brain.setMemoryInternal).
    void setFlag(Mem m, std::int64_t ttl = NO_EXPIRY);
    void setLong(Mem m, std::int64_t value, std::int64_t ttl = NO_EXPIRY);
    std::int64_t getLong(Mem m, std::int64_t fallback = 0) const;
    void setEntity(Mem m, Entity *e, std::int64_t ttl = NO_EXPIRY);
    void setEntityId(Mem m, int id, std::int64_t ttl = NO_EXPIRY);
    int getEntityId(Mem m) const;
    // nullptr when absent or no longer in the world.
    Entity *getEntity(Mem m) const;
    EntityLivingBase *getLiving(Mem m) const;
    void setPos(Mem m, const BlockPos &p, std::int64_t ttl = NO_EXPIRY);
    BlockPos getPos(Mem m) const;
    void setTracker(Mem m, const Tracker &t);
    const Tracker &getTracker(Mem m) const { return slots[(int)m].tracker; }
    void setWalkTarget(const WalkTarget &w);
    const WalkTarget &getWalkTarget() const { return walk; }
    // Lists of entities (ids). An empty list erases the memory (isEmptyCollection).
    void setList(Mem m, const std::vector<int> &ids);
    const std::vector<int> &getList(Mem m) const;
    bool listContains(Mem m, Entity *e) const;
    void setPath(PathEntity *path);
    PathEntity *getPathMemory() const { return pathMem; }

    void setCoreActivity(Activity a) { coreActivity = a; }
    void setDefaultActivity(Activity a) { defaultActivity = a; }
    void useDefaultActivity() { setActiveActivity(defaultActivity); }
    // Activity with no requirement (addActivity), priorities from `priority`.
    void addActivity(Activity a, int priority, std::initializer_list<Behavior *> behaviors);
    // addActivityAndRemoveMemoryWhenStopped: requires `m` VALUE_PRESENT, erases it on leaving.
    void addActivityAndRemoveMemoryWhenStopped(Activity a, int priority, std::initializer_list<Behavior *> behaviors, Mem m);
    bool isActive(Activity a) const { return (activeMask & (1u << (int)a)) != 0; }
    // -1: none.
    int getActiveNonCoreActivity() const;
    void setActiveActivityToFirstValid(std::initializer_list<Activity> activities);

    void tick(std::int64_t time);
    void stopAll(std::int64_t time);

    EntityLiving *getOwner() const { return owner; }

private:
    struct Slot
    {
        std::int64_t ttl = NO_EXPIRY;
        std::int64_t num = 0;
        int entityId = -1;
        BlockPos pos;
        Tracker tracker;
        bool registered = false;
        bool present = false;
    };
    struct Registered
    {
        int priority;
        int order;
        Activity activity;
        Behavior *behavior;
    };

    void setActiveActivity(Activity a);
    bool activityRequirementsAreMet(Activity a) const;
    void present(Mem m, std::int64_t ttl);
    std::vector<int> &listFor(Mem m);

    EntityLiving *owner;
    Slot slots[MEM_COUNT];
    WalkTarget walk;
    PathEntity *pathMem = nullptr;
    std::vector<int> lists[7];
public:
    // DOORS_TO_CLOSE (a Set<GlobalPos> in 1.16.5).
    std::vector<BlockPos> doorsToClose;
private:
    std::vector<std::unique_ptr<Sensor>> sensors;
    std::vector<std::unique_ptr<Behavior>> owned;
    std::vector<Registered> available; // sorted by (priority, order)
    int nextOrder = 0;
    int requirement[ACTIVITY_COUNT];      // -1: none, else Mem VALUE_PRESENT
    int eraseWhenStopped[ACTIVITY_COUNT]; // -1: none
    bool hasActivity[ACTIVITY_COUNT];
    unsigned activeMask = 0;
    Activity coreActivity = Activity::CORE;
    Activity defaultActivity = Activity::IDLE;
};

// What a Brain mob exposes to the shared behaviours (the parts of Mob /
// PathfinderMob / LivingEntity 1.16.5 they call).
class BrainMob
{
public:
    virtual ~BrainMob() = default;
    virtual Brain &getBrain() = 0;
    // EntityType (Mob1165::Kind) and KNOCKBACK_RESISTANCE of the mob.
    virtual int mobKind() const = 0;
    virtual double knockbackResistance() const { return 0.0; }
    // MOVEMENT_SPEED attribute value (base and modifiers).
    virtual float movementSpeed() const = 0;
    virtual bool isBabyMob() const = 0;
    // PathfinderMob.getWalkTargetValue.
    virtual float getWalkTargetValue(int x, int y, int z) = 0;
    // Mob.getPathfindingMalus for the BlockPathTypes of RandomPos.
    virtual float getPathfindingMalus(int pathType) const;
    virtual bool doHurtTarget(Entity *target) = 0;
    // Main hand / held items (Mob.getMainHandItem / isHolding).
    virtual ItemStack *mainHandItem() { return nullptr; }
    virtual bool isHoldingItem(Item *item);
    virtual bool canFireProjectileWeapon(Item *) const { return false; }
    // MoveControl.strafe (BackUpIfTooClose).
    virtual void strafe(float forwards, float right) = 0;
    virtual void swingMainHand() = 0;
    // Mob.setAggressive.
    virtual void setAggressive(bool aggressive) = 0;
    // Mob.isPassenger / startRiding (Mount).
    virtual bool startRidingEntity(Entity *vehicle);
    // Animal (AnimalMakeLove); unused by the others.
    virtual bool isInLoveMob() const { return false; }
    virtual bool canMateWith(EntityLivingBase *) const { return false; }
    virtual void spawnChildFromBreeding(EntityLivingBase *) {}
    // Mob.wantsToPickUp (NearestItemSensor).
    virtual bool wantsToPickUp(ItemStack *) { return false; }
    // LivingEntity.getLastDamageSource() (HurtBySensor): present and its entity.
    virtual bool lastDamage(Entity *&attacker) { attacker = nullptr; return false; }
    // CrossbowAttackMob.
    virtual void startUsingCrossbow() {}
    virtual bool isUsingItemNow() const { return false; }
    virtual int ticksUsingItem() const { return 0; }
    virtual void releaseUsingItem() {}
    virtual void stopUsingItem() {}
    virtual void setChargingCrossbow(bool) {}
    virtual void performRangedAttack(EntityLivingBase *) {}
    virtual void setCrossbowCharged(bool) {}
};

BrainMob *asBrainMob(Entity *e);
Brain *brainOf(EntityLivingBase *e);

// Entity id -> pointer for the memories; forgotten when World destroys the
// entity, so a memory never holds a freed pointer.
namespace Refs
{
Entity *resolve(World *world, int id);
void forget(Entity *entity);
void clear(World *world);
}

// ---- shared helpers (BehaviorUtils, EntitySelector, TargetingConditions,
// BlockPos.findClosestMatch, RandomPos, IntRange) ----

// java.util.Random-free IntRange.randomValue.
int intRange(Random &random, int minInclusive, int maxInclusive);
inline int seconds(int s) { return s * 20; }

// LivingEntity.isAlive / isDeadOrDying.
bool isAlive(Entity *e);
bool isDeadOrDying(EntityLivingBase *e);
// EntitySelector.ATTACK_ALLOWED.
bool attackAllowed(Entity *e);
// Sensor.isEntityTargetable (TargetingConditions range 16).
bool isEntityTargetable(EntityLiving *mob, EntityLivingBase *target);
// Entity.position / blockPosition / closerThan / distanceToSqr.
Vec3 position(Entity *e);
double eyeY(Entity *e);
BlockPos blockPosition(Entity *e);
double distanceToSqr(Entity *a, Entity *b);
double distanceToSqr(Entity *a, const Vec3 &p);
bool closerThan(Entity *a, Entity *b, double dist);

// BehaviorUtils.
bool canSee(EntityLiving *mob, EntityLivingBase *target);
bool entityIsVisible(Brain &brain, EntityLivingBase *target);
bool isWithinMeleeAttackRange(EntityLiving *mob, EntityLivingBase *target);
bool isWithinAttackRange(EntityLiving *mob, EntityLivingBase *target, int margin);
bool isOtherTargetMuchFurtherAwayThanCurrentAttackTarget(EntityLiving *mob, EntityLivingBase *other, double margin);
EntityLivingBase *getNearestTarget(EntityLiving *mob, EntityLivingBase *current, EntityLivingBase *other);
void lookAtEntity(EntityLiving *mob, Entity *target);
void setWalkAndLookTargetMemories(EntityLiving *mob, Entity *target, float speed, int closeEnough);
void setWalkAndLookTargetMemories(EntityLiving *mob, const BlockPos &pos, float speed, int closeEnough);
void lockGazeAndWalkToEachOther(EntityLivingBase *a, EntityLivingBase *b, float speed);
void throwItem(EntityLiving *mob, ItemStack *stack, const Vec3 &towards);

// BlockPos.findClosestMatch(center, horizontal, vertical, predicate): the
// withinManhattan iteration order.
bool findClosestMatch(const BlockPos &center, int horizontal, int vertical,
                      const std::function<bool(const BlockPos &)> &predicate, BlockPos &out);
// Same search and order as findClosestMatch, for "the block id is one of ids"
// (ids <= 0 are ignored). The repellent sensors of hoglins and piglins read
// ~2600 blocks each through World::getBlockId plus a by-name id lookup per
// block: one sensor tick cost 40-80 ms on the Xbox (07-12). This resolves the
// at most 2x2 chunks of the box once and compares integers.
bool findClosestBlockId(World *world, const BlockPos &center, int horizontal, int vertical,
                        const int *ids, int idCount, BlockPos &out);

// RandomPos.getLandPos / getLandPosAvoid / getPosTowards.
bool getLandPos(EntityLiving *mob, int horizontal, int vertical, Vec3 &out);
bool getLandPosAvoid(EntityLiving *mob, int horizontal, int vertical, const Vec3 &avoid, Vec3 &out);
bool getPosTowards(EntityLiving *mob, int horizontal, int vertical, const Vec3 &towards, Vec3 &out);

// The 1.16.5 game time (ServerLevel.getGameTime).
std::int64_t gameTime(World *world);
}
