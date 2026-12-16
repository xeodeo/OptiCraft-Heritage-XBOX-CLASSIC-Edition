#include "Behaviors1165.h"

#include <algorithm>
#include <cmath>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockDoor.h"
#include "EntityItem.h"
#include "EntityLiving.h"
#include "EntityLookHelper.h"
#include "EntityPlayer.h"
#include "ItemCrossbow.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "PathEntity.h"
#include "PathNavigate.h"
#include "PathPoint.h"
#include "World.h"
#include "java/Random.h"

namespace B1165
{
using MS = MemStatus;

static Brain &brain(EntityLiving *mob) { return *brainOf(mob); }
static BrainMob &bm(EntityLiving *mob) { return *asBrainMob(mob); }

static std::vector<EntityLivingBase *> livingList(EntityLiving *mob, Mem m)
{
    std::vector<EntityLivingBase *> out;
    for (int id : brain(mob).getList(m))
    {
        EntityLivingBase *e = EntityLivingBase::asLivingBase(Refs::resolve(mob->worldObj, id));
        if (e != nullptr)
            out.push_back(e);
    }
    return out;
}

static void lookAt(EntityLiving *mob, const Vec3 &p)
{
    // LookControl.setLookAt(Vec3): head rot speed 10, max head x rot 40.
    // The 1.5.2 look helper aims from posY, so the target is given in that frame.
    mob->getLookHelper()->setLookPosition(p.x, p.y + (mob->posY - mob->boundingBox->minY), p.z, 10.0f, 40.0f);
}

// ---------------------------------------------------------------- LookAtTargetSink

LookAtTargetSink::LookAtTargetSink(int minD, int maxD) : Behavior({{Mem::LOOK_TARGET, MS::VALUE_PRESENT}}, minD, maxD) {}

bool LookAtTargetSink::canStillUse(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    return b.hasMemoryValue(Mem::LOOK_TARGET) && b.getTracker(Mem::LOOK_TARGET).isVisibleBy(mob);
}

void LookAtTargetSink::stop(EntityLiving *mob, std::int64_t) { brain(mob).eraseMemory(Mem::LOOK_TARGET); }

void LookAtTargetSink::tick(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    Vec3 p;
    if (b.hasMemoryValue(Mem::LOOK_TARGET) && b.getTracker(Mem::LOOK_TARGET).currentPosition(mob->worldObj, p))
        lookAt(mob, p);
}

// ---------------------------------------------------------------- MoveToTargetSink

MoveToTargetSink::MoveToTargetSink(int minD, int maxD)
    : Behavior({{Mem::CANT_REACH_WALK_TARGET_SINCE, MS::REGISTERED}, {Mem::PATH, MS::VALUE_ABSENT},
                {Mem::WALK_TARGET, MS::VALUE_PRESENT}},
               minD, maxD)
{
}

bool MoveToTargetSink::reachedTarget(EntityLiving *mob, const WalkTarget &t)
{
    BlockPos p, self = blockPosition(mob);
    if (!t.target.currentBlockPosition(mob->worldObj, p))
        return false;
    int manhattan = std::abs(p.x - self.x) + std::abs(p.y - self.y) + std::abs(p.z - self.z);
    return manhattan <= t.closeEnoughDist;
}

bool MoveToTargetSink::checkExtraStartConditions(EntityLiving *mob)
{
    if (remainingCooldown > 0)
    {
        --remainingCooldown;
        return false;
    }
    Brain &b = brain(mob);
    WalkTarget t = b.getWalkTarget();
    bool reached = reachedTarget(mob, t);
    if (!reached && tryComputePath(mob, t, gameTime(mob->worldObj)))
    {
        hasLastTargetPos = t.target.currentBlockPosition(mob->worldObj, lastTargetPos);
        return true;
    }
    b.eraseMemory(Mem::WALK_TARGET);
    if (reached)
        b.eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
    return false;
}

bool MoveToTargetSink::canStillUse(EntityLiving *mob, std::int64_t)
{
    if (path == nullptr || !hasLastTargetPos)
        return false;
    Brain &b = brain(mob);
    return !mob->getNavigator()->noPath() && b.hasMemoryValue(Mem::WALK_TARGET) && !reachedTarget(mob, b.getWalkTarget());
}

void MoveToTargetSink::stop(EntityLiving *mob, std::int64_t)
{
    // navigation.isStuck(): the 1.5.2 navigator drops a stuck path itself and
    // does not report it, so the 0..39 tick retry cooldown is never drawn.
    mob->getNavigator()->clearPathEntity();
    brain(mob).eraseMemory(Mem::WALK_TARGET);
    brain(mob).eraseMemory(Mem::PATH);
    path = nullptr;
}

void MoveToTargetSink::start(EntityLiving *mob, std::int64_t)
{
    PathNavigate *nav = mob->getNavigator();
    // PathNavigation.moveTo(path, speed): speed = modifier * MOVEMENT_SPEED (MoveControl).
    nav->setPath(path, speedModifier * bm(mob).movementSpeed());
    path = nav->getPath(); // setPath may keep the old equal path and free this one
    brain(mob).setPath(path);
}

void MoveToTargetSink::tick(EntityLiving *mob, std::int64_t time)
{
    PathEntity *navPath = mob->getNavigator()->getPath();
    Brain &b = brain(mob);
    if (path != navPath)
    {
        path = navPath;
        b.setPath(navPath);
    }
    if (navPath != nullptr && hasLastTargetPos && b.hasMemoryValue(Mem::WALK_TARGET))
    {
        WalkTarget t = b.getWalkTarget();
        BlockPos cur;
        if (t.target.currentBlockPosition(mob->worldObj, cur))
        {
            double dx = cur.x - lastTargetPos.x, dy = cur.y - lastTargetPos.y, dz = cur.z - lastTargetPos.z;
            if (dx * dx + dy * dy + dz * dz > 4.0 && tryComputePath(mob, t, gameTime(mob->worldObj)))
            {
                lastTargetPos = cur;
                start(mob, time);
            }
        }
    }
}

static bool pathCanReach(PathEntity *p, const BlockPos &target)
{
    // Path.canReach(): the path ends on the target block (accuracy 0).
    PathPoint *end = p != nullptr ? p->getFinalPathPoint() : nullptr;
    return end != nullptr && end->xCoord == target.x && end->yCoord == target.y && end->zCoord == target.z;
}

bool MoveToTargetSink::tryComputePath(EntityLiving *mob, const WalkTarget &t, std::int64_t time)
{
    BlockPos target;
    if (!t.target.currentBlockPosition(mob->worldObj, target))
        return false;
    PathNavigate *nav = mob->getNavigator();
    path = nav->getPathToXYZ(target.x, target.y, target.z);
    speedModifier = t.speedModifier;
    Brain &b = brain(mob);
    if (reachedTarget(mob, t))
    {
        b.eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
    }
    else
    {
        if (path != nullptr && pathCanReach(path, target))
            b.eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
        else if (!b.hasMemoryValue(Mem::CANT_REACH_WALK_TARGET_SINCE))
            b.setLong(Mem::CANT_REACH_WALK_TARGET_SINCE, time);
        if (path != nullptr)
            return true;
        Vec3 towards{target.x + 0.5, (double)target.y, target.z + 0.5};
        Vec3 pos;
        if (getPosTowards(mob, 10, 7, towards, pos))
        {
            path = nav->getPathToXYZ(pos.x, pos.y, pos.z);
            return path != nullptr;
        }
    }
    if (path != nullptr && path != nav->getPath())
        delete path;
    path = nullptr;
    return false;
}

// ---------------------------------------------------------------- InteractWithDoor

static bool nodeAt(PathEntity *p, int index, BlockPos &out)
{
    if (p == nullptr || index < 0 || index >= p->getCurrentPathLength())
        return false;
    PathPoint *n = p->getPathPointFromIndex(index);
    out = BlockPos{n->xCoord, n->yCoord, n->zCoord};
    return true;
}

static bool isWoodenDoor(World *w, const BlockPos &p)
{
    return Block::doorWood != nullptr && w->getBlockId(p.x, p.y, p.z) == Block::doorWood->blockID;
}

static bool doorOpen(World *w, const BlockPos &p)
{
    return (static_cast<BlockDoor *>(Block::doorWood)->getFullMetadata(w, p.x, p.y, p.z) & 4) != 0;
}

static void setDoorOpen(World *w, const BlockPos &p, bool open)
{
    static_cast<BlockDoor *>(Block::doorWood)->onPoweredBlockChange(w, p.x, p.y, p.z, open);
}

InteractWithDoor::InteractWithDoor()
    : Behavior({{Mem::PATH, MS::VALUE_PRESENT}, {Mem::DOORS_TO_CLOSE, MS::REGISTERED}})
{
}

bool InteractWithDoor::checkExtraStartConditions(EntityLiving *mob)
{
    PathEntity *p = brain(mob).getPathMemory();
    if (p == nullptr || mob->getNavigator()->getPath() != p)
        return false;
    int idx = p->getCurrentPathIndex();
    if (idx <= 0 || idx >= p->getCurrentPathLength())
        return false; // notStarted() || isDone()
    BlockPos next;
    nodeAt(p, idx, next);
    if (!hasLastChecked || next.x != lastCheckedNode.x || next.y != lastCheckedNode.y || next.z != lastCheckedNode.z)
    {
        remainingCooldown = 20;
        return true;
    }
    if (remainingCooldown > 0)
        --remainingCooldown;
    return remainingCooldown == 0;
}

static bool mobComingThroughDoor(EntityLivingBase *other, const BlockPos &door)
{
    Brain *b = brainOf(other);
    if (b == nullptr || !b->hasMemoryValue(Mem::PATH))
        return false;
    PathEntity *p = b->getPathMemory();
    EntityLiving *otherMob = EntityLiving::asLiving(other);
    if (p == nullptr || otherMob == nullptr || otherMob->getNavigator()->getPath() != p)
        return false;
    int idx = p->getCurrentPathIndex();
    if (idx >= p->getCurrentPathLength())
        return false;
    BlockPos prev, next;
    if (!nodeAt(p, idx - 1, prev))
        return false;
    nodeAt(p, idx, next);
    auto eq = [&](const BlockPos &a) { return a.x == door.x && a.y == door.y && a.z == door.z; };
    return eq(prev) || eq(next);
}

static void closeDoorsThatIHaveOpenedOrPassedThrough(EntityLiving *mob, const BlockPos *prev, const BlockPos *next)
{
    Brain &b = brain(mob);
    World *w = mob->worldObj;
    auto &doors = b.doorsToClose;
    for (size_t i = 0; i < doors.size();)
    {
        BlockPos d = doors[i];
        auto eq = [&](const BlockPos *a) { return a != nullptr && a->x == d.x && a->y == d.y && a->z == d.z; };
        if (eq(prev) || eq(next))
        {
            ++i;
            continue;
        }
        bool remove = true;
        Vec3 c{d.x + 0.5, d.y + 0.5, d.z + 0.5};
        Vec3 self = position(mob);
        double dx = c.x - self.x, dy = c.y - self.y, dz = c.z - self.z;
        if (dx * dx + dy * dy + dz * dz < 4.0 && isWoodenDoor(w, d) && doorOpen(w, d))
        {
            bool others = false;
            for (EntityLivingBase *o : livingList(mob, Mem::LIVING_ENTITIES))
            {
                if (typeid(*o) != typeid(*mob))
                    continue;
                if (distanceToSqr(o, c) >= 4.0)
                    continue;
                if (mobComingThroughDoor(o, d))
                {
                    others = true;
                    break;
                }
            }
            if (!others)
                setDoorOpen(w, d, false);
        }
        if (remove)
            doors.erase(doors.begin() + i);
    }
}

void InteractWithDoor::start(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    PathEntity *p = b.getPathMemory();
    int idx = p->getCurrentPathIndex();
    BlockPos prev, next;
    bool hasPrev = nodeAt(p, idx - 1, prev);
    nodeAt(p, idx, next);
    lastCheckedNode = next;
    hasLastChecked = true;
    World *w = mob->worldObj;
    auto remember = [&](const BlockPos &d) {
        for (const BlockPos &e : b.doorsToClose)
            if (e.x == d.x && e.y == d.y && e.z == d.z)
                return;
        b.doorsToClose.push_back(d);
        b.setFlag(Mem::DOORS_TO_CLOSE);
    };
    if (hasPrev && isWoodenDoor(w, prev))
    {
        if (!doorOpen(w, prev))
            setDoorOpen(w, prev, true);
        remember(prev);
    }
    if (isWoodenDoor(w, next) && !doorOpen(w, next))
    {
        setDoorOpen(w, next, true);
        remember(next);
    }
    closeDoorsThatIHaveOpenedOrPassedThrough(mob, hasPrev ? &prev : nullptr, &next);
    if (b.doorsToClose.empty())
        b.eraseMemory(Mem::DOORS_TO_CLOSE);
}

// ---------------------------------------------------------------- simple ones

CopyMemoryWithExpiry::CopyMemoryWithExpiry(Pred p, Mem s, Mem t, int minT, int maxT)
    : Behavior({{s, MS::VALUE_PRESENT}, {t, MS::VALUE_ABSENT}}), predicate(std::move(p)), source(s), target(t),
      minTicks(minT), maxTicks(maxT)
{
}

void CopyMemoryWithExpiry::start(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    b.setEntityId(target, b.getEntityId(source), intRange(mob->getRNG(), minTicks, maxTicks));
}

StartAttacking::StartAttacking(Pred c, Finder f)
    : Behavior({{Mem::ATTACK_TARGET, MS::VALUE_ABSENT}, {Mem::CANT_REACH_WALK_TARGET_SINCE, MS::REGISTERED}}),
      canAttack(c ? std::move(c) : Pred([](EntityLivingBase *) { return true; })), finder(std::move(f))
{
}

bool StartAttacking::checkExtraStartConditions(EntityLiving *mob)
{
    if (!canAttack(mob))
        return false;
    EntityLivingBase *t = finder(mob);
    return t != nullptr && isAlive(t);
}

void StartAttacking::start(EntityLiving *mob, std::int64_t)
{
    EntityLivingBase *t = finder(mob);
    if (t != nullptr)
    {
        brain(mob).setEntity(Mem::ATTACK_TARGET, t);
        brain(mob).eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
    }
}

StopAttackingIfTargetInvalid::StopAttackingIfTargetInvalid(std::function<bool(EntityLiving *, EntityLivingBase *)> when)
    : Behavior({{Mem::ATTACK_TARGET, MS::VALUE_PRESENT}, {Mem::CANT_REACH_WALK_TARGET_SINCE, MS::REGISTERED}}),
      stopWhen(std::move(when))
{
}

void StopAttackingIfTargetInvalid::start(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    EntityLivingBase *t = b.getLiving(Mem::ATTACK_TARGET);
    bool tired = b.hasMemoryValue(Mem::CANT_REACH_WALK_TARGET_SINCE) &&
                 gameTime(mob->worldObj) - b.getLong(Mem::CANT_REACH_WALK_TARGET_SINCE) > 200;
    if (tired || t == nullptr || !isAlive(t) || t->worldObj != mob->worldObj || !attackAllowed(t) ||
        (stopWhen && stopWhen(mob, t)))
        b.eraseMemory(Mem::ATTACK_TARGET);
}

MeleeAttack::MeleeAttack(int c)
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::ATTACK_TARGET, MS::VALUE_PRESENT},
                {Mem::ATTACK_COOLING_DOWN, MS::VALUE_ABSENT}}),
      cooldown(c)
{
}

bool MeleeAttack::checkExtraStartConditions(EntityLiving *mob)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    if (t == nullptr)
        return false;
    ItemStack *held = bm(mob).mainHandItem();
    bool projectile = held != nullptr && bm(mob).canFireProjectileWeapon(held->getItem());
    return !projectile && canSee(mob, t) && isWithinMeleeAttackRange(mob, t);
}

void MeleeAttack::start(EntityLiving *mob, std::int64_t)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    lookAtEntity(mob, t);
    bm(mob).swingMainHand();
    bm(mob).doHurtTarget(t);
    brain(mob).setFlag(Mem::ATTACK_COOLING_DOWN, cooldown);
}

BackUpIfTooClose::BackUpIfTooClose(int d, float s)
    : Behavior({{Mem::WALK_TARGET, MS::VALUE_ABSENT}, {Mem::LOOK_TARGET, MS::REGISTERED},
                {Mem::ATTACK_TARGET, MS::VALUE_PRESENT}, {Mem::VISIBLE_LIVING_ENTITIES, MS::VALUE_PRESENT}}),
      tooCloseDistance(d), strafeSpeed(s)
{
}

bool BackUpIfTooClose::checkExtraStartConditions(EntityLiving *mob)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    return t != nullptr && brain(mob).listContains(Mem::VISIBLE_LIVING_ENTITIES, t) &&
           closerThan(t, mob, (double)tooCloseDistance);
}

void BackUpIfTooClose::start(EntityLiving *mob, std::int64_t)
{
    brain(mob).setTracker(Mem::LOOK_TARGET, Tracker::entity(brain(mob).getEntity(Mem::ATTACK_TARGET), true));
    bm(mob).strafe(-strafeSpeed, 0.0f);
    // Mth.rotateIfNecessary(yRot, yHeadRot, 0): body turns to the head.
    mob->rotationYaw = mob->rotationYawHead;
}

SetWalkTargetFromAttackTargetIfTargetOutOfReach::SetWalkTargetFromAttackTargetIfTargetOutOfReach(float s)
    : Behavior({{Mem::WALK_TARGET, MS::REGISTERED}, {Mem::LOOK_TARGET, MS::REGISTERED},
                {Mem::ATTACK_TARGET, MS::VALUE_PRESENT}, {Mem::VISIBLE_LIVING_ENTITIES, MS::REGISTERED}}),
      speedModifier(s)
{
}

void SetWalkTargetFromAttackTargetIfTargetOutOfReach::start(EntityLiving *mob, std::int64_t)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    if (t == nullptr)
        return;
    if (canSee(mob, t) && isWithinAttackRange(mob, t, 1))
        brain(mob).eraseMemory(Mem::WALK_TARGET);
    else
    {
        brain(mob).setTracker(Mem::LOOK_TARGET, Tracker::entity(t, true));
        WalkTarget w;
        w.target = Tracker::entity(t, false);
        w.speedModifier = speedModifier;
        w.closeEnoughDist = 0;
        brain(mob).setWalkTarget(w);
    }
}

SetWalkTargetAwayFrom::SetWalkTargetAwayFrom(Mem m, bool ent, float s, int d, bool registeredOnly)
    : Behavior({{Mem::WALK_TARGET, registeredOnly ? MS::REGISTERED : MS::VALUE_ABSENT}, {m, MS::VALUE_PRESENT}}),
      memory(m), isEntity(ent), speedModifier(s), desiredDistance(d)
{
}

bool SetWalkTargetAwayFrom::posToAvoid(EntityLiving *mob, Vec3 &out)
{
    Brain &b = brain(mob);
    if (isEntity)
    {
        Entity *e = b.getEntity(memory);
        if (e == nullptr)
            return false;
        out = position(e);
        return true;
    }
    BlockPos p = b.getPos(memory);
    out = Vec3{p.x + 0.5, (double)p.y, p.z + 0.5}; // Vec3.atBottomCenterOf
    return true;
}

bool SetWalkTargetAwayFrom::checkExtraStartConditions(EntityLiving *mob)
{
    Vec3 avoid;
    if (!posToAvoid(mob, avoid))
        return false;
    Brain &b = brain(mob);
    Vec3 self = position(mob);
    if (b.hasMemoryValue(Mem::WALK_TARGET))
    {
        const WalkTarget &w = b.getWalkTarget();
        Vec3 wp;
        if (w.speedModifier == speedModifier && w.target.currentPosition(mob->worldObj, wp))
        {
            double ax = wp.x - self.x, ay = wp.y - self.y, az = wp.z - self.z;
            double bx = avoid.x - self.x, by = avoid.y - self.y, bz = avoid.z - self.z;
            if (ax * bx + ay * by + az * bz < 0.0)
                return false; // alreadyWalkingAwayFromPosWithSameSpeed
        }
    }
    double dx = self.x - avoid.x, dy = self.y - avoid.y, dz = self.z - avoid.z;
    return dx * dx + dy * dy + dz * dz < (double)desiredDistance * desiredDistance;
}

void SetWalkTargetAwayFrom::start(EntityLiving *mob, std::int64_t)
{
    Vec3 avoid;
    if (!posToAvoid(mob, avoid))
        return;
    for (int i = 0; i < 10; ++i)
    {
        Vec3 p;
        if (getLandPosAvoid(mob, 16, 7, avoid, p))
        {
            WalkTarget w;
            w.target = Tracker::block(BlockPos{MathHelper::floor_double(p.x), MathHelper::floor_double(p.y),
                                               MathHelper::floor_double(p.z)});
            w.speedModifier = speedModifier;
            brain(mob).setWalkTarget(w);
            return;
        }
    }
}

SetEntityLookTarget::SetEntityLookTarget(Pred p, float d)
    : Behavior({{Mem::LOOK_TARGET, MS::VALUE_ABSENT}, {Mem::VISIBLE_LIVING_ENTITIES, MS::VALUE_PRESENT}}),
      predicate(p ? std::move(p) : Pred([](EntityLivingBase *) { return true; })), maxDistSqr(d * d)
{
}

bool SetEntityLookTarget::checkExtraStartConditions(EntityLiving *mob)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (predicate(e))
            return true;
    return false;
}

void SetEntityLookTarget::start(EntityLiving *mob, std::int64_t)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (predicate(e) && distanceToSqr(e, mob) <= (double)maxDistSqr)
        {
            brain(mob).setTracker(Mem::LOOK_TARGET, Tracker::entity(e, true));
            return;
        }
}

SetLookAndInteract::SetLookAndInteract(Pred t, int range)
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::INTERACTION_TARGET, MS::VALUE_ABSENT},
                {Mem::VISIBLE_LIVING_ENTITIES, MS::VALUE_PRESENT}}),
      isType(std::move(t)), rangeSqr(range * range)
{
}

bool SetLookAndInteract::checkExtraStartConditions(EntityLiving *mob)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (isType(e))
            return true;
    return false;
}

void SetLookAndInteract::start(EntityLiving *mob, std::int64_t)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (distanceToSqr(e, mob) <= (double)rangeSqr && isType(e))
        {
            brain(mob).setEntity(Mem::INTERACTION_TARGET, e);
            brain(mob).setTracker(Mem::LOOK_TARGET, Tracker::entity(e, true));
            return;
        }
}

SetWalkTargetFromLookTarget::SetWalkTargetFromLookTarget(float s, int c)
    : Behavior({{Mem::WALK_TARGET, MS::VALUE_ABSENT}, {Mem::LOOK_TARGET, MS::VALUE_PRESENT}}), speedModifier(s),
      closeEnough(c)
{
}

void SetWalkTargetFromLookTarget::start(EntityLiving *mob, std::int64_t)
{
    WalkTarget w;
    w.target = brain(mob).getTracker(Mem::LOOK_TARGET);
    w.speedModifier = speedModifier;
    w.closeEnoughDist = closeEnough;
    brain(mob).setWalkTarget(w);
}

InteractWith::InteractWith(Pred t, int md, Mem m, float s, int range)
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::WALK_TARGET, MS::VALUE_ABSENT},
                {Mem::VISIBLE_LIVING_ENTITIES, MS::VALUE_PRESENT}}),
      isType(std::move(t)), maxDist(md), memory(m), speedModifier(s), rangeSqr(range * range)
{
}

bool InteractWith::checkExtraStartConditions(EntityLiving *mob)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (isType(e))
            return true;
    return false;
}

void InteractWith::start(EntityLiving *mob, std::int64_t)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (isType(e) && distanceToSqr(e, mob) <= (double)rangeSqr)
        {
            Brain &b = brain(mob);
            b.setEntity(memory, e);
            b.setTracker(Mem::LOOK_TARGET, Tracker::entity(e, true));
            WalkTarget w;
            w.target = Tracker::entity(e, false);
            w.speedModifier = speedModifier;
            w.closeEnoughDist = maxDist;
            b.setWalkTarget(w);
            return;
        }
}

RandomStroll::RandomStroll(float s, int hh, int vv)
    : Behavior({{Mem::WALK_TARGET, MS::VALUE_ABSENT}}), speedModifier(s), h(hh), v(vv)
{
}

void RandomStroll::start(EntityLiving *mob, std::int64_t)
{
    Vec3 p;
    if (getLandPos(mob, h, v, p))
    {
        WalkTarget w;
        w.target = Tracker::block(BlockPos{MathHelper::floor_double(p.x), MathHelper::floor_double(p.y),
                                           MathHelper::floor_double(p.z)});
        w.speedModifier = speedModifier;
        brain(mob).setWalkTarget(w);
    }
    else
        brain(mob).eraseMemory(Mem::WALK_TARGET);
}

RunIf::RunIf(Pred p, Behavior *w) : Behavior({}), predicate(std::move(p)), wrapped(w)
{
    // mergeMaps(ImmutableMap.of(), wrapped.entryCondition)
    entryCondition = wrapped->entryCondition;
}

bool RunIf::checkExtraStartConditions(EntityLiving *mob)
{
    return predicate(mob) && wrapped->checkExtraStartConditions(mob);
}

RunSometimes::RunSometimes(Behavior *w, int minI, int maxI)
    : Behavior({}), wrapped(w), minInterval(minI), maxInterval(maxI)
{
    entryCondition = wrapped->entryCondition;
}

bool RunSometimes::checkExtraStartConditions(EntityLiving *mob)
{
    if (!wrapped->checkExtraStartConditions(mob))
        return false;
    if (resetTicks)
    {
        ticksUntilNextStart = intRange(mob->worldObj->rand, minInterval, maxInterval);
        resetTicks = false;
    }
    if (ticksUntilNextStart > 0)
        --ticksUntilNextStart;
    return !wasRunning && ticksUntilNextStart == 0;
}

void RunSometimes::tick(EntityLiving *mob, std::int64_t t)
{
    wrapped->tick(mob, t);
    wasRunning = wrapped->getStatus() == Status::RUNNING;
}

void RunSometimes::stop(EntityLiving *mob, std::int64_t t)
{
    ticksUntilNextStart = intRange(mob->worldObj->rand, minInterval, maxInterval);
    wrapped->stop(mob, t);
}

EraseMemoryIf::EraseMemoryIf(Pred p, Mem m) : Behavior({{m, MS::VALUE_PRESENT}}), predicate(std::move(p)), memory(m) {}

void EraseMemoryIf::start(EntityLiving *mob, std::int64_t) { brain(mob).eraseMemory(memory); }

GoToWantedItem::GoToWantedItem(Pred p, float s, bool registeredOnly, int md)
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::WALK_TARGET, registeredOnly ? MS::REGISTERED : MS::VALUE_ABSENT},
                {Mem::NEAREST_VISIBLE_WANTED_ITEM, MS::VALUE_PRESENT}}),
      predicate(std::move(p)), speedModifier(s), maxDistToWalk(md)
{
}

bool GoToWantedItem::checkExtraStartConditions(EntityLiving *mob)
{
    Entity *item = brain(mob).getEntity(Mem::NEAREST_VISIBLE_WANTED_ITEM);
    return predicate(mob) && item != nullptr && closerThan(item, mob, (double)maxDistToWalk);
}

void GoToWantedItem::start(EntityLiving *mob, std::int64_t)
{
    Entity *item = brain(mob).getEntity(Mem::NEAREST_VISIBLE_WANTED_ITEM);
    if (item != nullptr)
        setWalkAndLookTargetMemories(mob, item, speedModifier, 0);
}

GoToCelebrateLocation::GoToCelebrateLocation(int c, float s)
    : Behavior({{Mem::CELEBRATE_LOCATION, MS::VALUE_PRESENT}, {Mem::ATTACK_TARGET, MS::VALUE_ABSENT},
                {Mem::WALK_TARGET, MS::VALUE_ABSENT}, {Mem::LOOK_TARGET, MS::REGISTERED}}),
      closeEnoughDist(c), speedModifier(s)
{
}

void GoToCelebrateLocation::start(EntityLiving *mob, std::int64_t)
{
    BlockPos loc = brain(mob).getPos(Mem::CELEBRATE_LOCATION);
    BlockPos self = blockPosition(mob);
    // BlockPos.closerThan(Vec3i, d): centre-less squared distance.
    double dx = loc.x - self.x, dy = loc.y - self.y, dz = loc.z - self.z;
    if (!(dx * dx + dy * dy + dz * dz < (double)closeEnoughDist * closeEnoughDist))
    {
        Random &r = mob->worldObj->rand;
        int ox = r.nextInt(3) - 1;
        int oz = r.nextInt(3) - 1;
        setWalkAndLookTargetMemories(mob, BlockPos{loc.x + ox, loc.y, loc.z + oz}, speedModifier, closeEnoughDist);
    }
}

StartCelebratingIfTargetDead::StartCelebratingIfTargetDead(int d, std::function<bool(EntityLiving *, EntityLivingBase *)> p)
    : Behavior({{Mem::ATTACK_TARGET, MS::VALUE_PRESENT}, {Mem::ANGRY_AT, MS::REGISTERED},
                {Mem::CELEBRATE_LOCATION, MS::VALUE_ABSENT}, {Mem::DANCING, MS::REGISTERED}}),
      celebrateDuration(d), dancePredicate(std::move(p))
{
}

bool StartCelebratingIfTargetDead::checkExtraStartConditions(EntityLiving *mob)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    return t != nullptr && isDeadOrDying(t);
}

void StartCelebratingIfTargetDead::start(EntityLiving *mob, std::int64_t)
{
    Brain &b = brain(mob);
    EntityLivingBase *t = b.getLiving(Mem::ATTACK_TARGET);
    if (dancePredicate(mob, t))
        b.setFlag(Mem::DANCING, celebrateDuration);
    b.setPos(Mem::CELEBRATE_LOCATION, blockPosition(t), celebrateDuration);
    // gamerule forgiveDeadPlayers: 1.5.2 has none, 1.16.5 default true.
    b.eraseMemory(Mem::ATTACK_TARGET);
    b.eraseMemory(Mem::ANGRY_AT);
}

StopBeingAngryIfTargetDead::StopBeingAngryIfTargetDead() : Behavior({{Mem::ANGRY_AT, MS::VALUE_PRESENT}}) {}

void StopBeingAngryIfTargetDead::start(EntityLiving *mob, std::int64_t)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ANGRY_AT);
    // forgiveDeadPlayers defaults to true in 1.16.5.
    if (t != nullptr && isDeadOrDying(t))
        brain(mob).eraseMemory(Mem::ANGRY_AT);
}

Mount::Mount(float s)
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::WALK_TARGET, MS::VALUE_ABSENT}, {Mem::RIDE_TARGET, MS::VALUE_PRESENT}}),
      speedModifier(s)
{
}

bool Mount::checkExtraStartConditions(EntityLiving *mob) { return mob->ridingEntity == nullptr; }

void Mount::start(EntityLiving *mob, std::int64_t)
{
    Entity *v = brain(mob).getEntity(Mem::RIDE_TARGET);
    if (v == nullptr)
        return;
    if (closerThan(v, mob, 1.0))
        bm(mob).startRidingEntity(v);
    else
        setWalkAndLookTargetMemories(mob, v, speedModifier, 1);
}

DismountOrSkipMounting::DismountOrSkipMounting(int d, std::function<bool(EntityLiving *, Entity *)> p)
    : Behavior({{Mem::RIDE_TARGET, MS::REGISTERED}}), maxWalkDist(d), dontRideIf(std::move(p))
{
}

bool DismountOrSkipMounting::checkExtraStartConditions(EntityLiving *mob)
{
    Entity *vehicle = mob->ridingEntity;
    Entity *target = brain(mob).getEntity(Mem::RIDE_TARGET);
    if (vehicle == nullptr && target == nullptr)
        return brain(mob).hasMemoryValue(Mem::RIDE_TARGET); // the target is gone: not valid
    Entity *e = vehicle == nullptr ? target : vehicle;
    bool valid = isAlive(e) && closerThan(e, mob, (double)maxWalkDist) && e->worldObj == mob->worldObj;
    return !valid || dontRideIf(mob, e);
}

void DismountOrSkipMounting::start(EntityLiving *mob, std::int64_t)
{
    if (mob->ridingEntity != nullptr)
        mob->mountEntity(nullptr);
    brain(mob).eraseMemory(Mem::RIDE_TARGET);
}

CrossbowAttack::CrossbowAttack()
    : Behavior({{Mem::LOOK_TARGET, MS::REGISTERED}, {Mem::ATTACK_TARGET, MS::VALUE_PRESENT}}, 1200)
{
}

bool CrossbowAttack::checkExtraStartConditions(EntityLiving *mob)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    ItemStack *held = bm(mob).mainHandItem();
    return t != nullptr && held != nullptr && bm(mob).canFireProjectileWeapon(held->getItem()) && canSee(mob, t) &&
           isWithinAttackRange(mob, t, 0);
}

bool CrossbowAttack::canStillUse(EntityLiving *mob, std::int64_t)
{
    return brain(mob).hasMemoryValue(Mem::ATTACK_TARGET) && checkExtraStartConditions(mob);
}

void CrossbowAttack::tick(EntityLiving *mob, std::int64_t)
{
    EntityLivingBase *t = brain(mob).getLiving(Mem::ATTACK_TARGET);
    if (t == nullptr)
        return;
    brain(mob).setTracker(Mem::LOOK_TARGET, Tracker::entity(t, true));
    BrainMob &m = bm(mob);
    switch (state)
    {
    case UNCHARGED:
        m.startUsingCrossbow();
        state = CHARGING;
        m.setChargingCrossbow(true);
        break;
    case CHARGING:
        if (!m.isUsingItemNow())
            state = UNCHARGED;
        // CrossbowItem.getChargeDuration of the crossbow in use (Quick Charge
        // counts: a spawn crossbow can be enchanted).
        if (m.ticksUsingItem() >= ItemCrossbow::getChargeDuration(m.mainHandItem()))
        {
            m.releaseUsingItem();
            state = CHARGED;
            attackDelay = 20 + mob->getRNG().nextInt(20);
            m.setChargingCrossbow(false);
        }
        break;
    case CHARGED:
        if (--attackDelay == 0)
            state = READY_TO_ATTACK;
        break;
    case READY_TO_ATTACK:
        m.performRangedAttack(t);
        m.setCrossbowCharged(false);
        state = UNCHARGED;
        break;
    }
}

void CrossbowAttack::stop(EntityLiving *mob, std::int64_t)
{
    BrainMob &m = bm(mob);
    if (m.isUsingItemNow())
        m.stopUsingItem();
    m.setChargingCrossbow(false);
    m.setCrossbowCharged(false);
}

AnimalMakeLove::AnimalMakeLove(Pred p, float s)
    : Behavior({{Mem::VISIBLE_LIVING_ENTITIES, MS::VALUE_PRESENT}, {Mem::BREED_TARGET, MS::VALUE_ABSENT},
                {Mem::WALK_TARGET, MS::REGISTERED}, {Mem::LOOK_TARGET, MS::REGISTERED}},
               325),
      isPartnerType(std::move(p)), speedModifier(s)
{
}

EntityLivingBase *AnimalMakeLove::findValidBreedPartner(EntityLiving *mob)
{
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
        if (isPartnerType(e) && bm(mob).canMateWith(e))
            return e;
    return nullptr;
}

bool AnimalMakeLove::checkExtraStartConditions(EntityLiving *mob)
{
    return bm(mob).isInLoveMob() && findValidBreedPartner(mob) != nullptr;
}

void AnimalMakeLove::start(EntityLiving *mob, std::int64_t time)
{
    EntityLivingBase *p = findValidBreedPartner(mob);
    brain(mob).setEntity(Mem::BREED_TARGET, p);
    brainOf(p)->setEntity(Mem::BREED_TARGET, mob);
    lockGazeAndWalkToEachOther(mob, p, speedModifier);
    spawnChildAtTime = time + 275 + mob->getRNG().nextInt(50);
}

bool AnimalMakeLove::canStillUse(EntityLiving *mob, std::int64_t time)
{
    EntityLivingBase *p = brain(mob).getLiving(Mem::BREED_TARGET);
    if (p == nullptr || !isPartnerType(p))
        return false;
    return isAlive(p) && bm(mob).canMateWith(p) && entityIsVisible(brain(mob), p) && time <= spawnChildAtTime;
}

void AnimalMakeLove::tick(EntityLiving *mob, std::int64_t time)
{
    EntityLivingBase *p = brain(mob).getLiving(Mem::BREED_TARGET);
    if (p == nullptr)
        return;
    lockGazeAndWalkToEachOther(mob, p, speedModifier);
    if (closerThan(mob, p, 3.0) && time >= spawnChildAtTime)
    {
        bm(mob).spawnChildFromBreeding(p);
        brain(mob).eraseMemory(Mem::BREED_TARGET);
        brainOf(p)->eraseMemory(Mem::BREED_TARGET);
    }
}

void AnimalMakeLove::stop(EntityLiving *mob, std::int64_t)
{
    brain(mob).eraseMemory(Mem::BREED_TARGET);
    brain(mob).eraseMemory(Mem::WALK_TARGET);
    brain(mob).eraseMemory(Mem::LOOK_TARGET);
    spawnChildAtTime = 0;
}

BabyFollowAdult::BabyFollowAdult(int mn, int mx, float s)
    : Behavior({{Mem::NEAREST_VISIBLE_ADULT, MS::VALUE_PRESENT}, {Mem::WALK_TARGET, MS::VALUE_ABSENT}}), minRange(mn),
      maxRange(mx), speedModifier(s)
{
}

bool BabyFollowAdult::checkExtraStartConditions(EntityLiving *mob)
{
    if (!bm(mob).isBabyMob())
        return false;
    Entity *a = brain(mob).getEntity(Mem::NEAREST_VISIBLE_ADULT);
    return a != nullptr && closerThan(mob, a, (double)(maxRange + 1)) && !closerThan(mob, a, (double)minRange);
}

void BabyFollowAdult::start(EntityLiving *mob, std::int64_t)
{
    Entity *a = brain(mob).getEntity(Mem::NEAREST_VISIBLE_ADULT);
    if (a != nullptr)
        setWalkAndLookTargetMemories(mob, a, speedModifier, minRange - 1);
}

BecomePassiveIfMemoryPresent::BecomePassiveIfMemoryPresent(Mem m, int d)
    : Behavior({{Mem::ATTACK_TARGET, MS::REGISTERED}, {Mem::PACIFIED, MS::VALUE_ABSENT}, {m, MS::VALUE_PRESENT}}),
      pacifyDuration(d)
{
}

void BecomePassiveIfMemoryPresent::start(EntityLiving *mob, std::int64_t)
{
    brain(mob).setFlag(Mem::PACIFIED, pacifyDuration);
    brain(mob).eraseMemory(Mem::ATTACK_TARGET);
}

static bool poiCloserThan(EntityLiving *mob, const BlockPos &p, int maxDist)
{
    // Vec3i.closerThan(Position, d): distSqr(x, y, z, true) uses the block centre.
    Vec3 self = position(mob);
    double dx = p.x + 0.5 - self.x, dy = p.y + 0.5 - self.y, dz = p.z + 0.5 - self.z;
    return dx * dx + dy * dy + dz * dz < (double)maxDist * maxDist;
}

StrollToPoi::StrollToPoi(Mem m, float s, int c, int md)
    : Behavior({{Mem::WALK_TARGET, MS::REGISTERED}, {m, MS::VALUE_PRESENT}}), memory(m), speedModifier(s),
      closeEnough(c), maxDistanceFromPoi(md)
{
}

bool StrollToPoi::checkExtraStartConditions(EntityLiving *mob)
{
    // GlobalPos dimension: HOME is only ever set in the mob's own world.
    return brain(mob).hasMemoryValue(memory) && poiCloserThan(mob, brain(mob).getPos(memory), maxDistanceFromPoi);
}

void StrollToPoi::start(EntityLiving *mob, std::int64_t time)
{
    if (time > nextOkStartTime)
    {
        WalkTarget w;
        w.target = Tracker::block(brain(mob).getPos(memory));
        w.speedModifier = speedModifier;
        w.closeEnoughDist = closeEnough;
        brain(mob).setWalkTarget(w);
        nextOkStartTime = time + 80;
    }
}

StrollAroundPoi::StrollAroundPoi(Mem m, float s, int md)
    : Behavior({{Mem::WALK_TARGET, MS::REGISTERED}, {m, MS::VALUE_PRESENT}}), memory(m), speedModifier(s),
      maxDistanceFromPoi(md)
{
}

bool StrollAroundPoi::checkExtraStartConditions(EntityLiving *mob)
{
    return brain(mob).hasMemoryValue(memory) && poiCloserThan(mob, brain(mob).getPos(memory), maxDistanceFromPoi);
}

void StrollAroundPoi::start(EntityLiving *mob, std::int64_t time)
{
    if (time > nextOkStartTime)
    {
        Vec3 p;
        if (getLandPos(mob, 8, 6, p))
        {
            WalkTarget w;
            w.target = Tracker::block(BlockPos{MathHelper::floor_double(p.x), MathHelper::floor_double(p.y),
                                               MathHelper::floor_double(p.z)});
            w.speedModifier = speedModifier;
            w.closeEnoughDist = 1;
            brain(mob).setWalkTarget(w);
        }
        else
            brain(mob).eraseMemory(Mem::WALK_TARGET);
        nextOkStartTime = time + 180;
    }
}

// ---------------------------------------------------------------- sensors

static std::vector<Entity *> entitiesAround(EntityLiving *mob, double h, double v)
{
    AxisAlignedBB *box = mob->boundingBox->expand(h, v, h);
    return mob->worldObj->getEntitiesWithinAABBExcludingEntity(mob, box); // copy: the World reuses its vector
}

void NearestLivingEntitySensor::requires(std::vector<Mem> &out) const
{
    out.push_back(Mem::LIVING_ENTITIES);
    out.push_back(Mem::VISIBLE_LIVING_ENTITIES);
}

void NearestLivingEntitySensor::doTick(EntityLiving *mob)
{
    std::vector<EntityLivingBase *> found;
    for (Entity *e : entitiesAround(mob, 16.0, 16.0))
    {
        EntityLivingBase *l = EntityLivingBase::asLivingBase(e);
        if (l != nullptr && isAlive(l))
            found.push_back(l);
    }
    std::stable_sort(found.begin(), found.end(), [mob](EntityLivingBase *a, EntityLivingBase *b) {
        return distanceToSqr(mob, a) < distanceToSqr(mob, b);
    });
    std::vector<int> all, visible;
    for (EntityLivingBase *l : found)
    {
        all.push_back(l->entityId);
        if (isEntityTargetable(mob, l))
            visible.push_back(l->entityId);
    }
    brain(mob).setList(Mem::LIVING_ENTITIES, all);
    brain(mob).setList(Mem::VISIBLE_LIVING_ENTITIES, visible);
}

void PlayerSensor::requires(std::vector<Mem> &out) const
{
    out.push_back(Mem::NEAREST_PLAYERS);
    out.push_back(Mem::NEAREST_VISIBLE_PLAYER);
    out.push_back(Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER);
}

void PlayerSensor::doTick(EntityLiving *mob)
{
    std::vector<EntityPlayer *> players;
    for (EntityPlayer *p : mob->worldObj->playerEntities)
        if (p != nullptr && closerThan(mob, p, 16.0))
            players.push_back(p);
    std::stable_sort(players.begin(), players.end(), [mob](EntityPlayer *a, EntityPlayer *b) {
        return distanceToSqr(mob, a) < distanceToSqr(mob, b);
    });
    std::vector<int> ids;
    EntityPlayer *visible = nullptr, *targetable = nullptr;
    for (EntityPlayer *p : players)
    {
        ids.push_back(p->entityId);
        if (isEntityTargetable(mob, p))
        {
            if (visible == nullptr)
                visible = p;
            if (targetable == nullptr && attackAllowed(p))
                targetable = p;
        }
    }
    Brain &b = brain(mob);
    b.setList(Mem::NEAREST_PLAYERS, ids);
    b.setEntity(Mem::NEAREST_VISIBLE_PLAYER, visible);
    b.setEntity(Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER, targetable);
}

void NearestItemSensor::requires(std::vector<Mem> &out) const { out.push_back(Mem::NEAREST_VISIBLE_WANTED_ITEM); }

void NearestItemSensor::doTick(EntityLiving *mob)
{
    std::vector<EntityItem *> items;
    for (Entity *e : entitiesAround(mob, 8.0, 4.0))
    {
        EntityItem *i = dynamic_cast<EntityItem *>(e);
        if (i != nullptr)
            items.push_back(i);
    }
    std::stable_sort(items.begin(), items.end(), [mob](EntityItem *a, EntityItem *b) {
        return distanceToSqr(mob, a) < distanceToSqr(mob, b);
    });
    EntityItem *found = nullptr;
    for (EntityItem *i : items)
    {
        if (!bm(mob).wantsToPickUp(i->getEntityItem()))
            continue;
        if (!closerThan(i, mob, 9.0))
            continue;
        if (!mob->canEntityBeSeen(i))
            continue;
        found = i;
        break;
    }
    brain(mob).setEntity(Mem::NEAREST_VISIBLE_WANTED_ITEM, found);
}

void HurtBySensor::requires(std::vector<Mem> &out) const
{
    out.push_back(Mem::HURT_BY);
    out.push_back(Mem::HURT_BY_ENTITY);
}

void HurtBySensor::doTick(EntityLiving *mob)
{
    Brain &b = brain(mob);
    Entity *attacker = nullptr;
    if (bm(mob).lastDamage(attacker))
    {
        b.setFlag(Mem::HURT_BY);
        if (EntityLivingBase::asLivingBase(attacker) != nullptr)
            b.setEntity(Mem::HURT_BY_ENTITY, attacker);
    }
    else
        b.eraseMemory(Mem::HURT_BY);
    if (b.hasMemoryValue(Mem::HURT_BY_ENTITY))
    {
        Entity *e = b.getEntity(Mem::HURT_BY_ENTITY);
        if (e == nullptr || !isAlive(e) || e->worldObj != mob->worldObj)
            b.eraseMemory(Mem::HURT_BY_ENTITY);
    }
}

void AdultSensor::requires(std::vector<Mem> &out) const
{
    out.push_back(Mem::NEAREST_VISIBLE_ADULT);
    out.push_back(Mem::VISIBLE_LIVING_ENTITIES);
}

void AdultSensor::doTick(EntityLiving *mob)
{
    Brain &b = brain(mob);
    if (!b.hasMemoryValue(Mem::VISIBLE_LIVING_ENTITIES))
        return;
    EntityLivingBase *found = nullptr;
    for (EntityLivingBase *e : livingList(mob, Mem::VISIBLE_LIVING_ENTITIES))
    {
        BrainMob *o = asBrainMob(e);
        if (isSameType(e) && o != nullptr && !o->isBabyMob())
        {
            found = e;
            break;
        }
    }
    b.setEntity(Mem::NEAREST_VISIBLE_ADULT, found);
}
}
