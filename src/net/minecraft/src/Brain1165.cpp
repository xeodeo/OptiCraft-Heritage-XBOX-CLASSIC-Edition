#include "Brain1165.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "EntityItem.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "EntitySenses.h"
#include "ItemStack.h"
#include "Material.h"
#include "MathHelper.h"
#include "PathNavigate.h"
#include "World.h"
#include "Chunk.h"
#include "WorldHeight.h"
#include "java/Random.h"

namespace B1165
{

// ---------------------------------------------------------------- Refs

namespace Refs
{
// One table per World: the client world and the integrated server's worlds
// reuse the same entity ids for different objects.
static std::unordered_map<World *, std::unordered_map<int, Entity *>> &tables()
{
    static std::unordered_map<World *, std::unordered_map<int, Entity *>> t;
    return t;
}

Entity *resolve(World *world, int id)
{
    if (id < 0 || world == nullptr)
        return nullptr;
    auto &t = tables()[world];
    auto it = t.find(id);
    if (it != t.end())
        return it->second;
    Entity *e = world->getEntityByID(id);
    if (e != nullptr)
        t[id] = e;
    return e;
}

void forget(Entity *entity)
{
    if (entity == nullptr)
        return;
    auto &all = tables();
    auto w = all.find(entity->worldObj);
    if (w == all.end())
        return;
    auto it = w->second.find(entity->entityId);
    if (it != w->second.end() && it->second == entity)
        w->second.erase(it);
}

void clear(World *world) { tables().erase(world); }
}

std::int64_t gameTime(World *world) { return world != nullptr ? world->getTotalWorldTime() : 0; }

int intRange(Random &random, int minInclusive, int maxInclusive)
{
    // from Mojang 1.16.5 IntRange.randomValue.
    return minInclusive == maxInclusive ? minInclusive : random.nextInt(maxInclusive - minInclusive + 1) + minInclusive;
}

BrainMob *asBrainMob(Entity *e) { return dynamic_cast<BrainMob *>(e); }

Brain *brainOf(EntityLivingBase *e)
{
    BrainMob *m = asBrainMob(e);
    return m != nullptr ? &m->getBrain() : nullptr;
}

float BrainMob::getPathfindingMalus(int pathType) const
{
    // from Mojang 1.16.5 BlockPathTypes default malus (see RandomPos below).
    switch (pathType)
    {
    case 0: return -1.0f;  // BLOCKED
    case 1: return 0.0f;   // OPEN
    case 2: return 0.0f;   // WALKABLE
    case 3: return 8.0f;   // WATER
    case 4: return -1.0f;  // LAVA
    case 5: return 8.0f;   // DANGER_FIRE
    case 6: return 16.0f;  // DAMAGE_FIRE
    case 7: return -1.0f;  // FENCE
    default: return 0.0f;
    }
}

bool BrainMob::isHoldingItem(Item *item)
{
    ItemStack *s = mainHandItem();
    return item != nullptr && s != nullptr && s->getItem() == item;
}

bool BrainMob::startRidingEntity(Entity *vehicle)
{
    Entity *self = dynamic_cast<Entity *>(this);
    if (self == nullptr || vehicle == nullptr)
        return false;
    self->mountEntity(vehicle);
    return self->ridingEntity == vehicle;
}

// ---------------------------------------------------------------- basics

bool isAlive(Entity *e)
{
    if (e == nullptr || e->isDead)
        return false;
    EntityLivingBase *l = EntityLivingBase::asLivingBase(e);
    return l == nullptr || l->getHealth() > 0.0f;
}

bool isDeadOrDying(EntityLivingBase *e) { return e == nullptr || e->getHealth() <= 0.0f; }

bool attackAllowed(Entity *e)
{
    // from Mojang 1.16.5 EntitySelector.ATTACK_ALLOWED (1.5.2 has no spectators).
    EntityPlayer *p = dynamic_cast<EntityPlayer *>(e);
    if (p == nullptr)
        return true;
    return !p->capabilities.isCreativeMode && p->worldObj != nullptr && p->worldObj->difficultySetting != 0;
}

Vec3 position(Entity *e)
{
    Vec3 v;
    v.x = e->posX;
    v.y = e->boundingBox->minY; // 1.16.5 position() is the feet; 1.5.2 posY of a player is the eyes.
    v.z = e->posZ;
    return v;
}

double eyeY(Entity *e)
{
    // 1.16.5 getEyeY() = feet + eye height; a 1.5.2 player's eye height is
    // measured from posY (the eyes), so it uses the 1.16.5 standing 1.62.
    if (dynamic_cast<EntityPlayer *>(e) != nullptr)
        return e->boundingBox->minY + 1.62;
    return e->boundingBox->minY + e->getEyeHeight();
}

BlockPos blockPosition(Entity *e)
{
    Vec3 p = position(e);
    BlockPos b;
    b.x = MathHelper::floor_double(p.x);
    b.y = MathHelper::floor_double(p.y);
    b.z = MathHelper::floor_double(p.z);
    return b;
}

double distanceToSqr(Entity *a, const Vec3 &p)
{
    Vec3 q = position(a);
    double dx = q.x - p.x, dy = q.y - p.y, dz = q.z - p.z;
    return dx * dx + dy * dy + dz * dz;
}

double distanceToSqr(Entity *a, Entity *b) { return distanceToSqr(a, position(b)); }

bool closerThan(Entity *a, Entity *b, double dist) { return distanceToSqr(a, b) < dist * dist; }

bool isEntityTargetable(EntityLiving *mob, EntityLivingBase *target)
{
    // from Mojang 1.16.5 Sensor.isEntityTargetable: TargetingConditions range
    // 16, allowSameTeam, allowNonAttackable; invisibility ignored while it is
    // the attack target.
    if (mob == target || !isAlive(target))
        return false;
    Brain *brain = brainOf(mob);
    bool isTarget = brain != nullptr && brain->getEntityId(Mem::ATTACK_TARGET) == target->entityId &&
                    brain->hasMemoryValue(Mem::ATTACK_TARGET);
    double visibility = 1.0;
    if (!isTarget)
    {
        // LivingEntity.getVisibilityPercent: sneaking 0.8, invisible 0.7*armour cover (min 0.1).
        if (target->isSneaking())
            visibility *= 0.8;
        if (target->isInvisible())
        {
            float cover = 0.1f;
            EntityPlayer *p = dynamic_cast<EntityPlayer *>(target);
            if (p != nullptr)
            {
                int worn = 0;
                for (int i = 0; i < 4; ++i)
                    if (p->inventory->armorInventory[i] != nullptr)
                        ++worn;
                cover = std::max(0.1f, worn / 4.0f);
            }
            visibility *= 0.7 * cover;
        }
    }
    double range = std::max(16.0 * visibility, 2.0);
    if (distanceToSqr(target, position(mob)) > range * range)
        return false;
    EntitySenses *senses = mob->getEntitySenses();
    return senses == nullptr || senses->canSee(target);
}

// ---------------------------------------------------------------- Tracker

Tracker Tracker::block(const BlockPos &p)
{
    Tracker t;
    t.kind = BLOCK;
    t.pos = p;
    return t;
}

Tracker Tracker::entity(Entity *e, bool eye)
{
    Tracker t;
    t.kind = ENTITY;
    t.trackEyeHeight = eye;
    t.entityId = e != nullptr ? e->entityId : -1;
    return t;
}

bool Tracker::currentPosition(World *world, Vec3 &out) const
{
    if (kind == BLOCK)
    {
        out.x = pos.x + 0.5;
        out.y = pos.y + 0.5;
        out.z = pos.z + 0.5;
        return true;
    }
    Entity *e = kind == ENTITY ? Refs::resolve(world, entityId) : nullptr;
    if (e == nullptr)
        return false;
    out = position(e);
    if (trackEyeHeight)
        out.y = eyeY(e);
    return true;
}

bool Tracker::currentBlockPosition(World *world, BlockPos &out) const
{
    if (kind == BLOCK)
    {
        out = pos;
        return true;
    }
    Entity *e = kind == ENTITY ? Refs::resolve(world, entityId) : nullptr;
    if (e == nullptr)
        return false;
    out = blockPosition(e);
    return true;
}

bool Tracker::isVisibleBy(EntityLiving *mob) const
{
    if (kind != ENTITY)
        return true;
    Entity *e = Refs::resolve(mob->worldObj, entityId);
    if (e == nullptr)
        return false;
    if (EntityLivingBase::asLivingBase(e) == nullptr)
        return true;
    Brain *b = brainOf(mob);
    return isAlive(e) && b != nullptr && b->hasMemoryValue(Mem::VISIBLE_LIVING_ENTITIES) &&
           b->listContains(Mem::VISIBLE_LIVING_ENTITIES, e);
}

// ---------------------------------------------------------------- Behavior

Behavior::Behavior(std::initializer_list<Cond> conditions, int minD, int maxD)
    : entryCondition(conditions), minDuration(minD), maxDuration(maxD < 0 ? minD : maxD)
{
}

bool Behavior::hasRequiredMemories(EntityLiving *mob) const
{
    Brain *b = brainOf(mob);
    for (const Cond &c : entryCondition)
        if (!b->checkMemory(c.mem, c.status))
            return false;
    return true;
}

bool Behavior::tryStart(EntityLiving *mob, std::int64_t time)
{
    if (hasRequiredMemories(mob) && checkExtraStartConditions(mob))
    {
        status = Status::RUNNING;
        int d = minDuration + mob->getRNG().nextInt(maxDuration + 1 - minDuration);
        endTimestamp = time + d;
        start(mob, time);
        return true;
    }
    return false;
}

void Behavior::tickOrStop(EntityLiving *mob, std::int64_t time)
{
    if (!timedOut(time) && canStillUse(mob, time))
        tick(mob, time);
    else
        doStop(mob, time);
}

void Behavior::doStop(EntityLiving *mob, std::int64_t time)
{
    status = Status::STOPPED;
    stop(mob, time);
}

// ---------------------------------------------------------------- RunOne

void WeightedBehaviorList::add(Behavior *behavior, int weight)
{
    Entry e;
    e.data.reset(behavior);
    e.weight = weight;
    e.randWeight = 0.0;
    entries.push_back(std::move(e));
}

void WeightedBehaviorList::shuffle()
{
    // WeightedList has its own unseeded java.util.Random.
    static Random random;
    for (Entry &e : entries)
        e.randWeight = -std::pow((double)random.nextFloat(), (double)(1.0f / (float)e.weight));
    std::stable_sort(entries.begin(), entries.end(),
                     [](const Entry &a, const Entry &b) { return a.randWeight < b.randWeight; });
}

RunOne::RunOne(std::initializer_list<std::pair<Behavior *, int>> list) : Behavior({})
{
    for (const auto &p : list)
        behaviors.add(p.first, p.second);
}

bool RunOne::canStillUse(EntityLiving *mob, std::int64_t time)
{
    for (auto &e : behaviors.entries)
        if (e.data->getStatus() == Status::RUNNING && e.data->canStillUse(mob, time))
            return true;
    return false;
}

void RunOne::start(EntityLiving *mob, std::int64_t time)
{
    behaviors.shuffle();
    for (auto &e : behaviors.entries)
        if (e.data->getStatus() == Status::STOPPED && e.data->tryStart(mob, time))
            break;
}

void RunOne::tick(EntityLiving *mob, std::int64_t time)
{
    for (auto &e : behaviors.entries)
        if (e.data->getStatus() == Status::RUNNING)
            e.data->tickOrStop(mob, time);
}

void RunOne::stop(EntityLiving *mob, std::int64_t time)
{
    for (auto &e : behaviors.entries)
        if (e.data->getStatus() == Status::RUNNING)
            e.data->doStop(mob, time);
}

// ---------------------------------------------------------------- Sensor

static Random &sensorRandom()
{
    // Sensor.RANDOM: one unseeded Random for every sensor's first delay.
    static Random r;
    return r;
}

Sensor::Sensor(int rate) : scanRate(rate), timeToTick(sensorRandom().nextInt(rate)) {}

void Sensor::tick(EntityLiving *mob)
{
    if (--timeToTick <= 0)
    {
        timeToTick = scanRate;
        doTick(mob);
    }
}

// ---------------------------------------------------------------- Brain

Brain::Brain(EntityLiving *o) : owner(o)
{
    for (int i = 0; i < ACTIVITY_COUNT; ++i)
    {
        requirement[i] = -1;
        eraseWhenStopped[i] = -1;
        hasActivity[i] = false;
    }
}

Brain::~Brain() = default;

void Brain::registerMemories(std::initializer_list<Mem> memories)
{
    for (Mem m : memories)
        slots[(int)m].registered = true;
}

void Brain::addSensor(Sensor *sensor)
{
    sensors.emplace_back(sensor);
    std::vector<Mem> req;
    sensor->requires(req);
    for (Mem m : req)
        slots[(int)m].registered = true;
}

bool Brain::checkMemory(Mem m, MemStatus status) const
{
    const Slot &s = slots[(int)m];
    if (!s.registered)
        return false;
    return status == MemStatus::REGISTERED || (status == MemStatus::VALUE_PRESENT && s.present) ||
           (status == MemStatus::VALUE_ABSENT && !s.present);
}

void Brain::eraseMemory(Mem m)
{
    Slot &s = slots[(int)m];
    if (!s.registered)
        return;
    s.present = false;
    s.ttl = NO_EXPIRY;
    s.entityId = -1;
    s.tracker = Tracker();
    if (m == Mem::PATH)
        pathMem = nullptr;
    if (m == Mem::WALK_TARGET)
        walk = WalkTarget();
    switch (m)
    {
    case Mem::LIVING_ENTITIES: case Mem::VISIBLE_LIVING_ENTITIES: case Mem::NEAREST_PLAYERS:
    case Mem::NEAREST_VISIBLE_ADULT_PIGLINS: case Mem::NEARBY_ADULT_PIGLINS:
    case Mem::NEAREST_VISIBLE_ADULT_HOGLINS: case Mem::DOORS_TO_CLOSE:
        listFor(m).clear();
        break;
    default:
        break;
    }
}

void Brain::present(Mem m, std::int64_t ttl)
{
    Slot &s = slots[(int)m];
    s.present = true;
    s.ttl = ttl;
}

void Brain::setFlag(Mem m, std::int64_t ttl)
{
    if (slots[(int)m].registered)
        present(m, ttl);
}

void Brain::setLong(Mem m, std::int64_t v, std::int64_t ttl)
{
    if (!slots[(int)m].registered)
        return;
    slots[(int)m].num = v;
    present(m, ttl);
}

std::int64_t Brain::getLong(Mem m, std::int64_t fallback) const
{
    const Slot &s = slots[(int)m];
    return s.present ? s.num : fallback;
}

void Brain::setEntity(Mem m, Entity *e, std::int64_t ttl)
{
    if (e == nullptr)
        eraseMemory(m);
    else
        setEntityId(m, e->entityId, ttl);
}

void Brain::setEntityId(Mem m, int id, std::int64_t ttl)
{
    if (!slots[(int)m].registered)
        return;
    if (id < 0)
    {
        eraseMemory(m);
        return;
    }
    slots[(int)m].entityId = id;
    present(m, ttl);
}

int Brain::getEntityId(Mem m) const
{
    const Slot &s = slots[(int)m];
    return s.present ? s.entityId : -1;
}

Entity *Brain::getEntity(Mem m) const
{
    const Slot &s = slots[(int)m];
    return s.present ? Refs::resolve(owner->worldObj, s.entityId) : nullptr;
}

EntityLivingBase *Brain::getLiving(Mem m) const { return EntityLivingBase::asLivingBase(getEntity(m)); }

void Brain::setPos(Mem m, const BlockPos &p, std::int64_t ttl)
{
    if (!slots[(int)m].registered)
        return;
    slots[(int)m].pos = p;
    present(m, ttl);
}

BlockPos Brain::getPos(Mem m) const { return slots[(int)m].pos; }

void Brain::setTracker(Mem m, const Tracker &t)
{
    if (!slots[(int)m].registered)
        return;
    slots[(int)m].tracker = t;
    present(m, NO_EXPIRY);
}

void Brain::setWalkTarget(const WalkTarget &w)
{
    if (!slots[(int)Mem::WALK_TARGET].registered)
        return;
    walk = w;
    slots[(int)Mem::WALK_TARGET].tracker = w.target;
    present(Mem::WALK_TARGET, NO_EXPIRY);
}

std::vector<int> &Brain::listFor(Mem m)
{
    switch (m)
    {
    case Mem::LIVING_ENTITIES: return lists[0];
    case Mem::VISIBLE_LIVING_ENTITIES: return lists[1];
    case Mem::NEAREST_PLAYERS: return lists[2];
    case Mem::NEAREST_VISIBLE_ADULT_PIGLINS: return lists[3];
    case Mem::NEARBY_ADULT_PIGLINS: return lists[4];
    case Mem::NEAREST_VISIBLE_ADULT_HOGLINS: return lists[5];
    default: return lists[6];
    }
}

void Brain::setList(Mem m, const std::vector<int> &ids)
{
    if (!slots[(int)m].registered)
        return;
    if (ids.empty())
    {
        eraseMemory(m);
        return;
    }
    listFor(m) = ids;
    present(m, NO_EXPIRY);
}

const std::vector<int> &Brain::getList(Mem m) const
{
    static const std::vector<int> empty;
    if (!slots[(int)m].present)
        return empty;
    return const_cast<Brain *>(this)->listFor(m);
}

bool Brain::listContains(Mem m, Entity *e) const
{
    if (e == nullptr)
        return false;
    const std::vector<int> &l = getList(m);
    return std::find(l.begin(), l.end(), e->entityId) != l.end();
}

void Brain::setPath(PathEntity *path)
{
    if (path == nullptr)
    {
        eraseMemory(Mem::PATH);
        return;
    }
    if (!slots[(int)Mem::PATH].registered)
        return;
    pathMem = path;
    present(Mem::PATH, NO_EXPIRY);
}

void Brain::addActivity(Activity a, int priority, std::initializer_list<Behavior *> list)
{
    hasActivity[(int)a] = true;
    int p = priority;
    for (Behavior *b : list)
    {
        owned.emplace_back(b);
        Registered r{p++, nextOrder++, a, b};
        available.push_back(r);
    }
    // Brain.availableBehaviorsByPriority: TreeMap by priority, then insertion order.
    std::stable_sort(available.begin(), available.end(),
                     [](const Registered &x, const Registered &y) { return x.priority < y.priority; });
}

void Brain::addActivityAndRemoveMemoryWhenStopped(Activity a, int priority, std::initializer_list<Behavior *> list, Mem m)
{
    addActivity(a, priority, list);
    requirement[(int)a] = (int)m;
    eraseWhenStopped[(int)a] = (int)m;
}

int Brain::getActiveNonCoreActivity() const
{
    for (int i = 0; i < ACTIVITY_COUNT; ++i)
        if ((activeMask & (1u << i)) != 0 && i != (int)coreActivity)
            return i;
    return -1;
}

bool Brain::activityRequirementsAreMet(Activity a) const
{
    if (!hasActivity[(int)a])
        return false;
    int r = requirement[(int)a];
    return r < 0 || checkMemory((Mem)r, MemStatus::VALUE_PRESENT);
}

void Brain::setActiveActivity(Activity a)
{
    if (isActive(a))
        return;
    // eraseMemoriesForOtherActivitesThan
    for (int i = 0; i < ACTIVITY_COUNT; ++i)
        if ((activeMask & (1u << i)) != 0 && i != (int)a && eraseWhenStopped[i] >= 0)
            eraseMemory((Mem)eraseWhenStopped[i]);
    activeMask = (1u << (int)coreActivity) | (1u << (int)a);
}

void Brain::setActiveActivityToFirstValid(std::initializer_list<Activity> activities)
{
    for (Activity a : activities)
        if (activityRequirementsAreMet(a))
        {
            setActiveActivity(a);
            break;
        }
}

void Brain::tick(std::int64_t time)
{
    // forgetOutdatedMemories
    for (int i = 0; i < MEM_COUNT; ++i)
    {
        Slot &s = slots[i];
        if (s.present && s.ttl != NO_EXPIRY)
        {
            --s.ttl;
            if (s.ttl <= 0)
                eraseMemory((Mem)i);
        }
    }
    for (auto &s : sensors)
        s->tick(owner);
    // startEachNonRunningBehavior
    for (const Registered &r : available)
        if (isActive(r.activity) && r.behavior->getStatus() == Behavior::Status::STOPPED)
            r.behavior->tryStart(owner, time);
    // tickEachRunningBehavior (getRunningBehaviors is taken once, as in Java)
    Behavior *running[96];
    int n = 0;
    for (const Registered &r : available)
        if (r.behavior->getStatus() == Behavior::Status::RUNNING && n < 96)
            running[n++] = r.behavior;
    for (int i = 0; i < n; ++i)
        running[i]->tickOrStop(owner, time);
}

void Brain::stopAll(std::int64_t time)
{
    for (const Registered &r : available)
        if (r.behavior->getStatus() == Behavior::Status::RUNNING)
            r.behavior->doStop(owner, time);
}

// ---------------------------------------------------------------- BehaviorUtils

bool canSee(EntityLiving *mob, EntityLivingBase *target)
{
    Brain *b = brainOf(mob);
    return b != nullptr && b->hasMemoryValue(Mem::VISIBLE_LIVING_ENTITIES) && b->listContains(Mem::VISIBLE_LIVING_ENTITIES, target);
}

bool entityIsVisible(Brain &brain, EntityLivingBase *target) { return brain.listContains(Mem::VISIBLE_LIVING_ENTITIES, target); }

bool isWithinMeleeAttackRange(EntityLiving *mob, EntityLivingBase *target)
{
    // from Mojang 1.16.5 BehaviorUtils: distanceToSqr(target feet) <= (2w)^2 + w(target).
    double d = distanceToSqr(mob, position(target));
    double w = mob->width;
    double reach = w * 2.0 * w * 2.0 + (double)target->width;
    return d <= reach;
}

bool isWithinAttackRange(EntityLiving *mob, EntityLivingBase *target, int margin)
{
    BrainMob *m = asBrainMob(mob);
    ItemStack *held = m != nullptr ? m->mainHandItem() : nullptr;
    if (held != nullptr && m->canFireProjectileWeapon(held->getItem()))
    {
        // ProjectileWeaponItem.getDefaultProjectileRange: crossbow 8.
        int range = 8 - margin;
        return closerThan(target, mob, (double)range);
    }
    return isWithinMeleeAttackRange(mob, target);
}

bool isOtherTargetMuchFurtherAwayThanCurrentAttackTarget(EntityLiving *mob, EntityLivingBase *other, double margin)
{
    Brain *b = brainOf(mob);
    if (b == nullptr || !b->hasMemoryValue(Mem::ATTACK_TARGET))
        return false;
    EntityLivingBase *cur = b->getLiving(Mem::ATTACK_TARGET);
    if (cur == nullptr)
        return false;
    double dCur = distanceToSqr(mob, position(cur));
    double dOther = distanceToSqr(mob, position(other));
    return dOther > dCur + margin * margin;
}

EntityLivingBase *getNearestTarget(EntityLiving *mob, EntityLivingBase *current, EntityLivingBase *other)
{
    if (current == nullptr)
        return other;
    return distanceToSqr(mob, position(current)) < distanceToSqr(mob, position(other)) ? current : other;
}

void lookAtEntity(EntityLiving *mob, Entity *target)
{
    brainOf(mob)->setTracker(Mem::LOOK_TARGET, Tracker::entity(target, true));
}

void setWalkAndLookTargetMemories(EntityLiving *mob, Entity *target, float speed, int closeEnough)
{
    WalkTarget w;
    w.target = Tracker::entity(target, false);
    w.speedModifier = speed;
    w.closeEnoughDist = closeEnough;
    Brain *b = brainOf(mob);
    b->setTracker(Mem::LOOK_TARGET, Tracker::entity(target, true));
    b->setWalkTarget(w);
}

void setWalkAndLookTargetMemories(EntityLiving *mob, const BlockPos &pos, float speed, int closeEnough)
{
    WalkTarget w;
    w.target = Tracker::block(pos);
    w.speedModifier = speed;
    w.closeEnoughDist = closeEnough;
    Brain *b = brainOf(mob);
    b->setTracker(Mem::LOOK_TARGET, Tracker::block(pos));
    b->setWalkTarget(w);
}

void lockGazeAndWalkToEachOther(EntityLivingBase *a, EntityLivingBase *b, float speed)
{
    // Breeding partners are always mobs (EntityLiving since the Java 1.6.4 split).
    EntityLiving *mobA = EntityLiving::asLiving(a);
    EntityLiving *mobB = EntityLiving::asLiving(b);
    if (mobA == nullptr || mobB == nullptr)
        return;
    lookAtEntity(mobA, mobB);
    lookAtEntity(mobB, mobA);
    setWalkAndLookTargetMemories(mobA, mobB, speed, 2);
    setWalkAndLookTargetMemories(mobB, mobA, speed, 2);
}

void throwItem(EntityLiving *mob, ItemStack *stack, const Vec3 &towards)
{
    // from Mojang 1.16.5 BehaviorUtils.throwItem.
    Vec3 self = position(mob);
    double eyeYPos = eyeY(mob) - 0.3f;
    EntityItem *item = new EntityItem(mob->worldObj, self.x, eyeYPos, self.z, stack);
    double dx = towards.x - self.x, dy = towards.y - self.y, dz = towards.z - self.z;
    double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1.0E-4)
        dx = dy = dz = 0.0;
    else
    {
        dx = dx / len * 0.3f;
        dy = dy / len * 0.3f;
        dz = dz / len * 0.3f;
    }
    item->motionX = dx;
    item->motionY = dy;
    item->motionZ = dz;
    item->delayBeforeCanPickup = 10; // setDefaultPickUpDelay
    if (!mob->worldObj->spawnEntityInWorld(item))
        delete item;
}

bool findClosestMatch(const BlockPos &c, int h, int v, const std::function<bool(const BlockPos &)> &pred, BlockPos &out)
{
    // from Mojang 1.16.5 BlockPos.withinManhattan(center, h, v, h).
    const int maxDepth = h + v + h;
    for (int depth = 0; depth <= maxDepth; ++depth)
    {
        int maxX = std::min(h, depth);
        for (int x = -maxX; x <= maxX; ++x)
        {
            int maxY = std::min(v, depth - std::abs(x));
            for (int y = -maxY; y <= maxY; ++y)
            {
                int z = depth - std::abs(x) - std::abs(y);
                if (z > h)
                    continue;
                BlockPos p{c.x + x, c.y + y, c.z + z};
                if (pred(p))
                {
                    out = p;
                    return true;
                }
                if (z != 0)
                {
                    p.z = c.z - z;
                    if (pred(p))
                    {
                        out = p;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

bool findClosestBlockId(World *world, const BlockPos &c, int h, int v, const int *ids, int idCount, BlockPos &out)
{
    if (world == nullptr)
        return false;
    // Chunks the box can touch, resolved once (a missing one keeps the World
    // path, which is what every read did before).
    const int minCX = (c.x - h) >> 4;
    const int minCZ = (c.z - h) >> 4;
    const int spanX = ((c.x + h) >> 4) - minCX + 1;
    const int spanZ = ((c.z + h) >> 4) - minCZ + 1;
    Chunk *chunks[3][3] = {};
    const bool small = spanX <= 3 && spanZ <= 3;
    if (small)
        for (int dz = 0; dz < spanZ; ++dz)
            for (int dx = 0; dx < spanX; ++dx)
                chunks[dz][dx] = world->chunkExists(minCX + dx, minCZ + dz)
                    ? world->getChunkFromChunkCoords(minCX + dx, minCZ + dz) : nullptr;
    auto idAt = [&](int x, int y, int z) -> int
    {
        if (small && y >= 0 && y < WorldHeight::HEIGHT)
        {
            Chunk *ch = chunks[(z >> 4) - minCZ][(x >> 4) - minCX];
            if (ch != nullptr)
                return ch->getBlockID(x & 15, y, z & 15);
        }
        return world->getBlockId(x, y, z);
    };
    auto matches = [&](const BlockPos &p) -> bool
    {
        const int id = idAt(p.x, p.y, p.z);
        if (id == 0)
            return false;
        for (int i = 0; i < idCount; ++i)
            if (ids[i] > 0 && id == ids[i])
                return true;
        return false;
    };
    // from Mojang 1.16.5 BlockPos.withinManhattan(center, h, v, h), as above.
    const int maxDepth = h + v + h;
    for (int depth = 0; depth <= maxDepth; ++depth)
    {
        int maxX = std::min(h, depth);
        for (int x = -maxX; x <= maxX; ++x)
        {
            int maxY = std::min(v, depth - std::abs(x));
            for (int y = -maxY; y <= maxY; ++y)
            {
                int z = depth - std::abs(x) - std::abs(y);
                if (z > h)
                    continue;
                BlockPos p{c.x + x, c.y + y, c.z + z};
                if (matches(p))
                {
                    out = p;
                    return true;
                }
                if (z != 0)
                {
                    p.z = c.z - z;
                    if (matches(p))
                    {
                        out = p;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------- RandomPos

// WalkNodeEvaluator.getBlockPathTypeStatic on the 1.5.2 blocks: 0 BLOCKED,
// 1 OPEN, 2 WALKABLE, 3 WATER, 4 LAVA, 5 DANGER_FIRE, 6 DAMAGE_FIRE, 7 FENCE.
static int rawPathType(World *w, int x, int y, int z)
{
    int id = w->getBlockId(x, y, z);
    if (id == 0)
        return 1;
    Block *b = Block::blocksList[id];
    if (b == nullptr)
        return 1;
    Material *m = b->blockMaterial;
    if (m == Material::fire)
        return 6;
    if (m == Material::lava)
        return 4;
    if (m == Material::water)
        return 3;
    if (id == Block::cactus->blockID)
        return 6;
    if (b->getRenderType() == 11 || b->getRenderType() == 21 || b->getRenderType() == 32)
        return 7; // fences, fence gates, walls
    if (!m->blocksMovement())
        return 1;
    return 0;
}

static int pathTypeStatic(World *w, int x, int y, int z)
{
    int t = rawPathType(w, x, y, z);
    if (t == 1 && y >= 1)
    {
        int below = rawPathType(w, x, y - 1, z);
        t = below != 2 && below != 1 && below != 3 && below != 4 ? 2 : 1;
        if (below == 6)
            t = 6;
    }
    if (t == 2)
    {
        // checkNeighbourBlocks: fire / lava next to a walkable node is DANGER_FIRE.
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dz = -1; dz <= 1; ++dz)
                {
                    if (dx == 0 && dz == 0)
                        continue;
                    int n = rawPathType(w, x + dx, y + dy, z + dz);
                    if (n == 6 || n == 4)
                        return 5;
                }
    }
    return t;
}

static bool solidAt(World *w, const BlockPos &p)
{
    Material *m = w->getBlockMaterial(p.x, p.y, p.z);
    return m != nullptr && m->isSolid();
}

static BlockPos moveUpToAboveSolid(World *w, BlockPos p, int aboveSolidAmount, int maxY)
{
    if (!solidAt(w, p))
        return p;
    BlockPos q = p;
    q.y++;
    while (q.y < maxY && solidAt(w, q))
        q.y++;
    BlockPos r = q;
    while (r.y < maxY && r.y - q.y < aboveSolidAmount)
    {
        BlockPos s = r;
        s.y++;
        if (solidAt(w, s))
            break;
        r = s;
    }
    return r;
}

static bool generateRandomPos(EntityLiving *mob, int h, int v, const Vec3 *dir, bool anyDest, double angle, bool aboveSolid, Vec3 &out)
{
    BrainMob *bm = asBrainMob(mob);
    World *w = mob->worldObj;
    Random &rnd = mob->getRNG();
    Vec3 self = position(mob);
    bool restricted = false;
    if (mob->hasHome())
    {
        ChunkCoordinates home = mob->getHomePosition();
        double dx = home.x - self.x, dy = home.y - self.y, dz = home.z - self.z;
        double r = mob->getMaximumHomeDistance() + (float)h + 1.0;
        restricted = dx * dx + dy * dy + dz * dz < r * r;
    }
    bool found = false;
    double best = -INFINITY;
    BlockPos bestPos = blockPosition(mob);
    for (int i = 0; i < 10; ++i)
    {
        int rx, ry, rz;
        if (dir != nullptr && !(angle >= 3.141592653589793))
        {
            double base = std::atan2(dir->z, dir->x) - (double)(float)(3.141592653589793 / 2);
            double a = base + (double)(2.0f * rnd.nextFloat() - 1.0f) * angle;
            double dist = std::sqrt(rnd.nextDouble()) * (double)1.4142135f * (double)h;
            double ox = -dist * std::sin(a);
            double oz = dist * std::cos(a);
            if (std::fabs(ox) > (double)h || std::fabs(oz) > (double)h)
                continue;
            ry = rnd.nextInt(2 * v + 1) - v;
            rx = MathHelper::floor_double(ox);
            rz = MathHelper::floor_double(oz);
        }
        else
        {
            rx = rnd.nextInt(2 * h + 1) - h;
            ry = rnd.nextInt(2 * v + 1) - v;
            rz = rnd.nextInt(2 * h + 1) - h;
        }
        if (mob->hasHome() && h > 1)
        {
            ChunkCoordinates home = mob->getHomePosition();
            rx += self.x > (double)home.x ? -rnd.nextInt(h / 2) : rnd.nextInt(h / 2);
            rz += self.z > (double)home.z ? -rnd.nextInt(h / 2) : rnd.nextInt(h / 2);
        }
        BlockPos p{MathHelper::floor_double(rx + self.x), MathHelper::floor_double(ry + self.y),
                   MathHelper::floor_double(rz + self.z)};
        if (p.y < 0 || p.y > 128)
            continue;
        if (restricted && !mob->isWithinHomeDistance(p.x, p.y, p.z))
            continue;
        // GroundPathNavigation.isStableDestination: solid render block below.
        if (!anyDest && !w->isBlockNormalCube(p.x, p.y - 1, p.z))
            continue;
        if (aboveSolid)
            p = moveUpToAboveSolid(w, p, rnd.nextInt(1), 128);
        if (!anyDest && w->getBlockMaterial(p.x, p.y, p.z) == Material::water)
            continue;
        int type = pathTypeStatic(w, p.x, p.y, p.z);
        if (bm->getPathfindingMalus(type) == 0.0f)
        {
            double value = bm->getWalkTargetValue(p.x, p.y, p.z);
            if (value > best)
            {
                best = value;
                bestPos = p;
                found = true;
            }
        }
    }
    if (found)
    {
        out.x = bestPos.x + 0.5;
        out.y = bestPos.y;
        out.z = bestPos.z + 0.5;
    }
    return found;
}

bool getLandPos(EntityLiving *mob, int h, int v, Vec3 &out) { return generateRandomPos(mob, h, v, nullptr, false, 0.0, true, out); }

bool getLandPosAvoid(EntityLiving *mob, int h, int v, const Vec3 &avoid, Vec3 &out)
{
    Vec3 self = position(mob);
    Vec3 dir{self.x - avoid.x, self.y - avoid.y, self.z - avoid.z};
    return generateRandomPos(mob, h, v, &dir, false, (double)(float)(3.141592653589793 / 2), true, out);
}

bool getPosTowards(EntityLiving *mob, int h, int v, const Vec3 &towards, Vec3 &out)
{
    Vec3 self = position(mob);
    Vec3 dir{towards.x - self.x, towards.y - self.y, towards.z - self.z};
    return generateRandomPos(mob, h, v, &dir, true, (double)(float)(3.141592653589793 / 2), false, out);
}
}
