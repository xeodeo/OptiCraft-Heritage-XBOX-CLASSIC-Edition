#include "EntityPiglin.h"
#include "AttributeInstance.h"
#include "SharedMonsterAttributes.h"

#include <algorithm>
#include <cmath>

#include "AxisAlignedBB.h"
#include "Behaviors1165.h"
#include "Block.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EffectRenderer.h"
#include "Enchantment.h"
#include "EnchantmentData.h"
#include "EnchantmentHelper.h"
#include "EntityHoglin.h"
#include "EntityItem.h"
#include "EntityPickupFX.h"
#include "EntityPigZombie.h"
#include "EntityPlayer.h"
#include "EntitySkeleton.h"
#include "EntityWither.h"
#include "EntityZoglin.h"
#include "GameRules.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemAxe.h"
#include "ItemPickaxe.h"
#include "ItemSpade.h"
#include "EnchantmentThorns.h"
#include "ItemBow.h"
#include "ItemCrossbow.h"
#include "ItemShield.h"
#include "ItemEnchantedBook.h"
#include "ItemHoe.h"
#include "ItemStack.h"
#include "ItemSword.h"
#include "ItemTool.h"
#include "MathHelper.h"
#include "Minecraft.h"
#include "Mob1165.h"
#include "NBTTagCompound.h"
#include "NBTTagFloat.h"
#include "NBTTagList.h"
#include "NewFeature1165Items.h"
#include "NewFeatures.h"
#include "PathNavigate.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"
#include "java/Random.h"

using namespace B1165;
using MS = MemStatus;

// ======================================================================
// Shared helpers (Mob, ItemTags, PiglinAi pieces used by both piglins)
// ======================================================================
namespace
{
EntityAbstractPiglin *asAbstractPiglin(Entity *e) { return dynamic_cast<EntityAbstractPiglin *>(e); }
EntityPiglin *asPiglin(Entity *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN ? static_cast<EntityPiglin *>(e) : nullptr; }
EntityHoglin *asHoglin(Entity *e) { return dynamic_cast<EntityHoglin *>(e); }

bool isEmpty(const ItemStack *s) { return s == nullptr || s->stackSize <= 0; }
int idOf(Item *item) { return item != nullptr ? item->shiftedIndex : -1; }
int idOf(Block *block) { return block != nullptr ? block->blockID : -1; }
bool stackIs(const ItemStack *s, Item *item) { return !isEmpty(s) && item != nullptr && s->itemID == item->shiftedIndex; }

// from Mojang 1.16.5 Tiers.getAttackDamageBonus (COPPER is the port's
// erluza tier; 26.x copper tools have bonus 1).
float tierBonus(EnumToolMaterial m)
{
    switch (m)
    {
    case EnumToolMaterial::STONE: return 1.0f;
    case EnumToolMaterial::IRON: return 2.0f;
    case EnumToolMaterial::EMERALD: return 3.0f;
    case EnumToolMaterial::COPPER: return 1.0f;
    case EnumToolMaterial::NETHERITE: return 4.0f;
    default: return 0.0f; // WOOD, GOLD
    }
}

// The ATTACK_DAMAGE modifier of a held item in 1.16.5 (SwordItem 3 + tier,
// DiggerItem baseline + tier). The 1.5.2 weapon damage values differ (an axe
// is 3 + material there), so the 1.16.5 numbers are used for these mobs.
float itemAttackDamage(ItemStack *s)
{
    if (isEmpty(s))
        return 0.0f;
    Item *item = s->getItem();
    if (ItemSword *sword = dynamic_cast<ItemSword *>(item))
        return 3.0f + tierBonus(sword->getToolMaterial());
    if (dynamic_cast<ItemHoe *>(item) != nullptr)
        return 0.0f;
    if (ItemTool *tool = dynamic_cast<ItemTool *>(item))
    {
        const EnumToolMaterial m = tool->getToolMaterial();
        const float bonus = tierBonus(m);
        if (dynamic_cast<ItemAxe *>(item) != nullptr)
        {
            // Items.*_AXE: AxeItem(tier, 6/7/6/5/6/5, ...).
            switch (m)
            {
            case EnumToolMaterial::STONE: return 7.0f + bonus;
            case EnumToolMaterial::EMERALD: return 5.0f + bonus;
            case EnumToolMaterial::NETHERITE: return 5.0f + bonus;
            default: return 6.0f + bonus;
            }
        }
        if (dynamic_cast<ItemPickaxe *>(item) != nullptr)
            return 1.0f + bonus;
        if (dynamic_cast<ItemSpade *>(item) != nullptr)
            return 1.5f + bonus;
    }
    return 0.0f;
}

bool isDigger(Item *item) { return dynamic_cast<ItemTool *>(item) != nullptr || dynamic_cast<ItemHoe *>(item) != nullptr; }

// ArmorMaterial.getToughness: diamond 2, netherite 3.
float armorToughness(ItemArmor *a)
{
    if (a->material == EnumArmorMaterial::DIAMOND)
        return 2.0f;
    if (a->material == EnumArmorMaterial::NETHERITE)
        return 3.0f;
    return 0.0f;
}

// Mob.getEquipmentSlotForItem: carved pumpkin and skulls go on the head,
// armour in its slot, the rest in the main hand (no shield or elytra here).
int equipmentSlotForItem(ItemStack *s)
{
    Item *item = s->getItem();
    if ((Block::pumpkin != nullptr && s->itemID == Block::pumpkin->blockID) || stackIs(s, Item::skull))
        return EntityAbstractPiglin::HEAD;
    if (ItemArmor *a = dynamic_cast<ItemArmor *>(item))
    {
        switch (a->armorType)
        {
        case 0: return EntityAbstractPiglin::HEAD;
        case 1: return EntityAbstractPiglin::CHEST;
        case 2: return EntityAbstractPiglin::LEGS;
        default: return EntityAbstractPiglin::FEET;
        }
    }
    return EntityAbstractPiglin::MAINHAND;
}

bool tagHasNonDamageKey(ItemStack *s)
{
    // 1.5.2 keeps damage outside the tag, so any key is a "not Damage" key.
    NBTTagCompound *t = s->getTagCompound();
    return t != nullptr && !t->getTags().empty();
}

// from Mojang 1.16.5 DifficultyInstance (getSpecialMultiplier) for
// level.getCurrentDifficultyAt. The port keeps no chunk inhabited time, so
// it is 0 (a fresh chunk in 1.16.5).
float specialMultiplier(World *world)
{
    const int difficulty = world->difficultySetting;
    if (difficulty == 0)
        return 0.0f;
    const long_t dayTime = world->getWorldTime();
    static const float kMoon[8] = {1.0f, 0.75f, 0.5f, 0.25f, 0.0f, 0.25f, 0.5f, 0.75f};
    const int phase = (int)((dayTime / 24000L % 8L + 8L) % 8L);
    const float moon = kMoon[phase];
    float f = 0.75f;
    const float g = std::min(std::max(((float)dayTime + -72000.0f) / 1440000.0f, 0.0f), 1.0f) * 0.25f;
    f += g;
    float h = 0.0f;
    h += std::min(std::max(moon * 0.25f, 0.0f), g);
    if (difficulty == 1)
        h *= 0.5f;
    f += h;
    const float effective = (float)difficulty * f;
    if (effective < 2.0f)
        return 0.0f;
    return effective > 4.0f ? 1.0f : (effective - 2.0f) / 2.0f;
}

bool mobGriefing(World *w) { return w->getGameRules().getGameRuleBooleanValue("mobGriefing"); }
}

// ======================================================================
// PiglinAi
// ======================================================================
namespace PiglinAi
{
// TimeUtil.rangeOfSeconds.
constexpr int HUNTS_MIN = 600, HUNTS_MAX = 2400;
constexpr int RIDE_START_MIN = 200, RIDE_START_MAX = 800;
constexpr int RIDE_DURATION_MIN = 200, RIDE_DURATION_MAX = 600;
constexpr int RETREAT_MIN = 100, RETREAT_MAX = 400;
constexpr int AVOID_ZOMBIFIED_MIN = 100, AVOID_ZOMBIFIED_MAX = 140;
constexpr int BABY_AVOID_NEMESIS_MIN = 100, BABY_AVOID_NEMESIS_MAX = 140;

bool isLovedItem(int id)
{
    // from Mojang 1.16.5 data/minecraft/tags/items/piglin_loved.json (+ #gold_ores).
    // Bell and golden horse armour do not exist in this port.
    if (id < 0)
        return false;
    static const int ids[] = {
        idOf(Block::oreGold), Mob1165::blockId("nether_gold_ore"), idOf(Block::blockGold),
        Mob1165::blockId("gilded_blackstone"), idOf(Block::pressurePlateGold), idOf(Item::ingotGold),
        idOf(Item::pocketSundial), idOf(Item::goldenCarrot), idOf(Item::speckledMelon), idOf(Item::appleGold),
        idOf(Item::helmetGold), idOf(Item::plateGold), idOf(Item::legsGold), idOf(Item::bootsGold),
        idOf(Item::swordGold), idOf(Item::pickaxeGold), idOf(Item::shovelGold), idOf(Item::axeGold),
        idOf(Item::hoeGold)};
    for (int v : ids)
        if (v >= 0 && v == id)
            return true;
    return false;
}

static bool isLoved(ItemStack *s) { return !isEmpty(s) && isLovedItem(s->itemID); }

// ItemTags.PIGLIN_REPELLENTS: soul torch, soul lantern (no soul campfire here).
static bool isRepellentItem(ItemStack *s)
{
    if (isEmpty(s))
        return false;
    return s->itemID == Mob1165::blockId("soul_torch") || s->itemID == Mob1165::blockId("soul_lantern");
}

static bool isBarterCurrency(ItemStack *s) { return stackIs(s, Item::ingotGold); }
static bool isFood(ItemStack *s) { return stackIs(s, Item::porkRaw) || stackIs(s, Item::porkCooked); }

bool isWearingGold(EntityLivingBase *e)
{
    // ArmorItem with ArmorMaterials.GOLD in an armour slot.
    if (EntityPlayer *p = dynamic_cast<EntityPlayer *>(e))
    {
        if (p->inventory == nullptr)
            return false;
        for (int i = 0; i < 4; ++i)
        {
            ItemStack *s = p->inventory->armorInventory[i];
            ItemArmor *a = !isEmpty(s) ? dynamic_cast<ItemArmor *>(s->getItem()) : nullptr;
            if (a != nullptr && a->material == EnumArmorMaterial::GOLD)
                return true;
        }
        return false;
    }
    if (EntityAbstractPiglin *pg = asAbstractPiglin(e))
    {
        for (int slot = EntityAbstractPiglin::FEET; slot <= EntityAbstractPiglin::HEAD; ++slot)
        {
            ItemStack *s = pg->getItemBySlot(slot);
            ItemArmor *a = !isEmpty(s) ? dynamic_cast<ItemArmor *>(s->getItem()) : nullptr;
            if (a != nullptr && a->material == EnumArmorMaterial::GOLD)
                return true;
        }
    }
    return false;
}

static bool isZombified(Entity *e)
{
    // EntityType ZOMBIFIED_PIGLIN (the 1.5.2 zombie pigman) or ZOGLIN.
    return dynamic_cast<EntityPigZombie *>(e) != nullptr || dynamic_cast<EntityZoglin *>(e) != nullptr;
}

static bool isPlayerHoldingLovedItem(EntityLivingBase *e)
{
    // The port's player has only the main hand.
    EntityPlayer *p = dynamic_cast<EntityPlayer *>(e);
    return p != nullptr && p->inventory != nullptr && isLoved(p->inventory->getCurrentItem());
}

static std::vector<EntityAbstractPiglin *> piglinList(EntityAbstractPiglin *p, Mem m)
{
    std::vector<EntityAbstractPiglin *> out;
    for (int id : p->getBrain().getList(m))
        if (EntityAbstractPiglin *o = asAbstractPiglin(Refs::resolve(p->worldObj, id)))
            out.push_back(o);
    return out;
}
static std::vector<EntityAbstractPiglin *> getVisibleAdultPiglins(EntityAbstractPiglin *p)
{
    return piglinList(p, Mem::NEAREST_VISIBLE_ADULT_PIGLINS);
}
static std::vector<EntityAbstractPiglin *> getAdultPiglins(EntityAbstractPiglin *p)
{
    return piglinList(p, Mem::NEARBY_ADULT_PIGLINS);
}

static bool isIdle(EntityAbstractPiglin *p) { return p->getBrain().isActive(Activity::IDLE); }
static bool hasCrossbow(EntityLivingBase *e)
{
    BrainMob *m = asBrainMob(e);
    return m != nullptr && m->isHoldingItem(Mojang1165Items::crossbow);
}
static void admireGoldItem(EntityLivingBase *e) { brainOf(e)->setFlag(Mem::ADMIRING_ITEM, 120); }
static bool isAdmiringItem(EntityPiglin *p) { return p->getBrain().hasMemoryValue(Mem::ADMIRING_ITEM); }
static bool isAdmiringDisabled(EntityPiglin *p) { return p->getBrain().hasMemoryValue(Mem::ADMIRING_DISABLED); }
static bool hasEatenRecently(EntityPiglin *p) { return p->getBrain().hasMemoryValue(Mem::ATE_RECENTLY); }
static void eat(EntityPiglin *p) { p->getBrain().setFlag(Mem::ATE_RECENTLY, 200); }
static bool isNearRepellent(EntityPiglin *p) { return p->getBrain().hasMemoryValue(Mem::NEAREST_REPELLENT); }
static bool seesPlayerHoldingLovedItem(EntityLivingBase *e)
{
    return brainOf(e)->hasMemoryValue(Mem::NEAREST_PLAYER_HOLDING_WANTED_ITEM);
}
static bool wasHurtRecently(EntityLivingBase *e)
{
    Brain *b = brainOf(e);
    return b != nullptr && b->hasMemoryValue(Mem::HURT_BY);
}
static bool isHoldingItemInOffHand(EntityPiglin *p) { return !isEmpty(p->offhandItem()); }
static bool isNotHoldingLovedItemInOffHand(EntityPiglin *p)
{
    return isEmpty(p->offhandItem()) || !isLoved(p->offhandItem());
}
static bool isAttackAllowed(EntityLivingBase *e) { return attackAllowed(e); }

static void stopWalking(EntityPiglin *p)
{
    p->getBrain().eraseMemory(Mem::WALK_TARGET);
    if (PathNavigate *n = p->getNavigator())
        n->clearPathEntity();
}

static void dontKillAnyMoreHoglinsForAWhile(EntityAbstractPiglin *p)
{
    p->getBrain().setFlag(Mem::HUNTED_RECENTLY, intRange(p->worldObj->rand, HUNTS_MIN, HUNTS_MAX));
}

static void setAngerTarget(EntityAbstractPiglin *p, EntityLivingBase *target)
{
    if (!isAttackAllowed(target))
        return;
    Brain &b = p->getBrain();
    b.eraseMemory(Mem::CANT_REACH_WALK_TARGET_SINCE);
    b.setEntity(Mem::ANGRY_AT, target, 600);
    if (asHoglin(target) != nullptr && p->canHunt())
        dontKillAnyMoreHoglinsForAWhile(p);
    // gamerule universalAnger: 1.5.2 has none; 1.16.5 default false.
}

static EntityLivingBase *getAngerTarget(EntityAbstractPiglin *p) { return p->getBrain().getLiving(Mem::ANGRY_AT); }

static void setAngerTargetIfCloserThanCurrent(EntityAbstractPiglin *p, EntityLivingBase *target)
{
    EntityLivingBase *current = getAngerTarget(p);
    EntityLivingBase *t = getNearestTarget(p, current, target);
    if (current == nullptr || current != t)
        setAngerTarget(p, t);
}

static void broadcastAngerTarget(EntityAbstractPiglin *p, EntityLivingBase *target)
{
    EntityHoglin *h = asHoglin(target);
    for (EntityAbstractPiglin *o : getAdultPiglins(p))
        if (h == nullptr || (o->canHunt() && h->canBeHunted()))
            setAngerTargetIfCloserThanCurrent(o, target);
}

static void broadcastDontKillAnyMoreHoglinsForAWhile(EntityPiglin *p)
{
    for (EntityAbstractPiglin *o : getVisibleAdultPiglins(p))
        dontKillAnyMoreHoglinsForAWhile(o);
}

static bool hasAnyoneNearbyHuntedRecently(EntityPiglin *p)
{
    if (p->getBrain().hasMemoryValue(Mem::HUNTED_RECENTLY))
        return true;
    for (EntityAbstractPiglin *o : getVisibleAdultPiglins(p))
        if (o->getBrain().hasMemoryValue(Mem::HUNTED_RECENTLY))
            return true;
    return false;
}

static bool isNearZombified(EntityLivingBase *e)
{
    Brain &b = *brainOf(e);
    if (!b.hasMemoryValue(Mem::NEAREST_VISIBLE_ZOMBIFIED))
        return false;
    Entity *z = b.getEntity(Mem::NEAREST_VISIBLE_ZOMBIFIED);
    return z != nullptr && closerThan(e, z, 6.0);
}

static EntityLivingBase *findNearestValidAttackTarget(EntityLivingBase *e)
{
    EntityPiglin *p = static_cast<EntityPiglin *>(e);
    Brain &b = p->getBrain();
    if (isNearZombified(p))
        return nullptr;
    EntityLivingBase *angry = b.getLiving(Mem::ANGRY_AT);
    if (angry != nullptr && isAttackAllowed(angry))
        return angry;
    // UNIVERSAL_ANGER is never set (universalAnger false).
    if (EntityLivingBase *nemesis = b.getLiving(Mem::NEAREST_VISIBLE_NEMESIS))
        return nemesis;
    EntityLivingBase *player = b.getLiving(Mem::NEAREST_TARGETABLE_PLAYER_NOT_WEARING_GOLD);
    return player != nullptr && isAttackAllowed(player) ? player : nullptr;
}

static bool isNearestValidAttackTarget(EntityPiglin *p, EntityLivingBase *target)
{
    EntityLivingBase *t = findNearestValidAttackTarget(p);
    return t != nullptr && t == target;
}

static int hoglinCount(EntityPiglin *p) { return (int)p->getBrain().getLong(Mem::VISIBLE_ADULT_HOGLIN_COUNT, 0); }
static bool hoglinsOutnumberPiglins(EntityPiglin *p)
{
    const int piglins = (int)p->getBrain().getLong(Mem::VISIBLE_ADULT_PIGLIN_COUNT, 0) + 1;
    return hoglinCount(p) > piglins;
}

static void setAvoidTargetAndDontHuntForAWhile(EntityPiglin *p, EntityLivingBase *target)
{
    Brain &b = p->getBrain();
    b.eraseMemory(Mem::ANGRY_AT);
    b.eraseMemory(Mem::ATTACK_TARGET);
    b.eraseMemory(Mem::WALK_TARGET);
    b.setEntity(Mem::AVOID_TARGET, target, intRange(p->worldObj->rand, RETREAT_MIN, RETREAT_MAX));
    dontKillAnyMoreHoglinsForAWhile(p);
}

static void retreatFromNearestTarget(EntityPiglin *p, EntityLivingBase *target)
{
    Brain &b = p->getBrain();
    EntityLivingBase *t = getNearestTarget(p, b.getLiving(Mem::AVOID_TARGET), target);
    t = getNearestTarget(p, b.getLiving(Mem::ATTACK_TARGET), t);
    setAvoidTargetAndDontHuntForAWhile(p, t);
}

static void broadcastRetreat(EntityPiglin *p, EntityLivingBase *target)
{
    for (EntityAbstractPiglin *o : getVisibleAdultPiglins(p))
        if (EntityPiglin *op = asPiglin(o))
            retreatFromNearestTarget(op, target);
}

static bool wantsToStopFleeing(EntityLivingBase *e)
{
    EntityPiglin *p = static_cast<EntityPiglin *>(e);
    Brain &b = p->getBrain();
    if (!b.hasMemoryValue(Mem::AVOID_TARGET))
        return true;
    Entity *t = b.getEntity(Mem::AVOID_TARGET);
    if (asHoglin(t) != nullptr)
        return !hoglinsOutnumberPiglins(p);
    if (isZombified(t))
        return !(b.hasMemoryValue(Mem::NEAREST_VISIBLE_ZOMBIFIED) && b.getEntity(Mem::NEAREST_VISIBLE_ZOMBIFIED) == t);
    // A removed target: Java keeps the reference (not a hoglin or zombified type
    // is only known for live ones); the memory expires on its own.
    return false;
}

static bool wantsToDance(EntityLiving *mob, EntityLivingBase *target)
{
    // new Random(level.getGameTime()).nextFloat() < 0.1 when a hoglin was killed.
    if (asHoglin(target) == nullptr)
        return false;
    Random r((long_t)gameTime(mob->worldObj));
    return r.nextFloat() < 0.1f;
}

static bool wantsToStopRiding(EntityLiving *mob, Entity *vehicle)
{
    EntityLivingBase *v = EntityLivingBase::asLivingBase(vehicle);
    if (v == nullptr)
        return false;
    // `!isBaby()`: Mob.isBaby of the vehicle.
    return !v->isChild() || !isAlive(v) || wasHurtRecently(mob) || wasHurtRecently(v) ||
           (asPiglin(v) != nullptr && v->ridingEntity == nullptr);
}

static bool isBabyRidingBaby(EntityPiglin *p)
{
    if (!p->isChild())
        return false;
    Entity *v = p->ridingEntity;
    EntityLivingBase *lv = EntityLivingBase::asLivingBase(v);
    return lv != nullptr && (asPiglin(v) != nullptr || asHoglin(v) != nullptr) && lv->isChild();
}

static void throwItemsTowardPos(EntityPiglin *p, std::vector<ItemStack *> &items, const Vec3 &pos)
{
    if (items.empty())
        return;
    p->swingOffHand();
    for (ItemStack *s : items)
    {
        if (isEmpty(s))
        {
            delete s; // an empty remainder: 1.16.5 spawns an empty ItemEntity that dies at once
            continue;
        }
        throwItem(p, s, Vec3{pos.x, pos.y + 1.0, pos.z});
    }
    items.clear();
}

static Vec3 getRandomNearbyPos(EntityPiglin *p)
{
    Vec3 v;
    if (getLandPos(p, 4, 2, v))
        return v;
    return position(p);
}

static void throwItemsTowardRandomPos(EntityPiglin *p, std::vector<ItemStack *> &items)
{
    throwItemsTowardPos(p, items, getRandomNearbyPos(p));
}

static void throwItems(EntityPiglin *p, std::vector<ItemStack *> &items)
{
    Entity *player = p->getBrain().getEntity(Mem::NEAREST_VISIBLE_PLAYER);
    if (player != nullptr)
        throwItemsTowardPos(p, items, position(player));
    else
        throwItemsTowardRandomPos(p, items);
}

static void putInInventory(EntityPiglin *p, ItemStack *stack)
{
    std::vector<ItemStack *> rest{p->addToInventory(stack)};
    throwItemsTowardRandomPos(p, rest);
}

// from Mojang 1.16.5 loot_tables/gameplay/piglin_bartering.json: one roll,
// LootPool weighted pick with level.random, then the entry's functions.
static std::vector<ItemStack *> getBarterResponseItems(EntityPiglin *p)
{
    Random &r = p->worldObj->rand;
    struct Entry
    {
        int weight;
        int kind;
    };
    static const Entry entries[] = {{5, 0},   {8, 1},   {8, 2},   {8, 3},   {10, 4},  {10, 5},  {10, 6},
                                    {20, 7},  {20, 8},  {40, 9},  {40, 10}, {40, 11}, {40, 12}, {40, 13},
                                    {40, 14}, {40, 15}, {40, 16}, {40, 17}};
    int total = 0;
    for (const Entry &e : entries)
        total += e.weight;
    int pick = r.nextInt(total);
    int kind = 0;
    for (const Entry &e : entries)
    {
        pick -= e.weight;
        if (pick < 0)
        {
            kind = e.kind;
            break;
        }
    }
    std::vector<ItemStack *> out;
    auto addItem = [&out](int id, int count, int damage) {
        if (id >= 0 && count > 0)
            out.push_back(new ItemStack(id, count, damage));
    };
    auto soulSpeed = [&r](ItemStack *s, bool book) {
        // enchant_randomly [soul_speed]: level Mth.nextInt(min, max).
        Enchantment *e = Mojang1165Enchantments::soulSpeed;
        if (e == nullptr)
            return;
        const int level = Mob1165::lootUniformCount(r, e->getMinLevel(), e->getMaxLevel());
        if (book)
        {
            if (ItemEnchantedBook *eb = dynamic_cast<ItemEnchantedBook *>(Item::enchantedBook))
                eb->func_92115_a(s, EnchantmentData(e, level));
        }
        else
        {
            s->addEnchantment(e, level);
        }
    };
    switch (kind)
    {
    case 0: // book -> enchanted_book with soul speed
        if (Item::enchantedBook != nullptr)
        {
            ItemStack *s = new ItemStack(Item::enchantedBook, 1, 0);
            soulSpeed(s, true);
            out.push_back(s);
        }
        break;
    case 1:
        if (Item::bootsSteel != nullptr)
        {
            ItemStack *s = new ItemStack(Item::bootsSteel, 1, 0);
            soulSpeed(s, false);
            out.push_back(s);
        }
        break;
    case 2: addItem(idOf(Item::potion), 1, 8195); break;   // fire_resistance (3:00)
    case 3: addItem(idOf(Item::potion), 1, 16387); break;  // splash fire_resistance
    case 4: addItem(idOf(Item::potion), 1, 0); break;      // water bottle
    case 5: addItem(NewFeatures::craftItemId("iron_nugget"), Mob1165::lootUniformCount(r, 10, 36), 0); break;
    case 6: addItem(idOf(Item::enderPearl), Mob1165::lootUniformCount(r, 2, 4), 0); break;
    case 7: addItem(idOf(Item::silk), Mob1165::lootUniformCount(r, 3, 9), 0); break;
    case 8: addItem(idOf(Item::netherQuartz), Mob1165::lootUniformCount(r, 5, 12), 0); break;
    case 9: addItem(idOf(Block::obsidian), 1, 0); break;
    case 10: addItem(Mob1165::blockId("crying_obsidian"), Mob1165::lootUniformCount(r, 1, 3), 0); break;
    case 11: addItem(idOf(Item::fireballCharge), 1, 0); break;
    case 12: addItem(idOf(Item::leather), Mob1165::lootUniformCount(r, 2, 4), 0); break;
    case 13: addItem(idOf(Block::slowSand), Mob1165::lootUniformCount(r, 2, 8), 0); break;
    case 14: addItem(idOf(Item::netherrackBrick), Mob1165::lootUniformCount(r, 2, 8), 0); break;
    case 15: addItem(idOf(Mojang1165Items::spectralArrow), Mob1165::lootUniformCount(r, 6, 12), 0); break;
    case 16: addItem(idOf(Block::gravel), Mob1165::lootUniformCount(r, 8, 16), 0); break;
    case 17: addItem(Mob1165::blockId("blackstone"), Mob1165::lootUniformCount(r, 8, 16), 0); break;
    }
    // LootTable.getRandomItems splits stacks over the max stack size.
    std::vector<ItemStack *> split;
    for (ItemStack *s : out)
    {
        const int max = s->getMaxStackSize();
        while (s->stackSize > max)
            split.push_back(s->splitStack(max));
        split.push_back(s);
    }
    return split;
}

static void holdInOffhand(EntityPiglin *p, ItemStack *stack)
{
    if (isHoldingItemInOffHand(p))
    {
        ItemStack *old = p->offhandItem()->copy();
        p->spawnAtLocation(old);
    }
    p->holdInOffHand(stack);
}

void stopHoldingOffHandItem(EntityPiglin *p, bool barter)
{
    ItemStack *held = p->offhandItem() != nullptr ? p->offhandItem()->copy() : nullptr;
    p->setItemSlot(EntityAbstractPiglin::OFFHAND, nullptr);
    if (p->isAdult())
    {
        const bool currency = isBarterCurrency(held);
        if (barter && currency)
        {
            delete held;
            std::vector<ItemStack *> items = getBarterResponseItems(p);
            throwItems(p, items);
        }
        else if (!currency)
        {
            if (!p->equipIfPossible(held))
                putInInventory(p, held);
        }
        else
        {
            delete held; // a gold ingot taken away without bartering is gone, as in 1.16.5
        }
    }
    else
    {
        if (!p->equipIfPossible(held))
        {
            ItemStack *main = p->getItemBySlot(EntityAbstractPiglin::MAINHAND);
            ItemStack *mainCopy = main != nullptr ? main->copy() : nullptr;
            if (isLoved(mainCopy))
            {
                putInInventory(p, mainCopy);
            }
            else
            {
                std::vector<ItemStack *> one{mainCopy};
                throwItems(p, one);
            }
            p->holdInMainHand(held);
        }
    }
}

void cancelAdmiring(EntityPiglin *p)
{
    if (isAdmiringItem(p) && !isEmpty(p->offhandItem()))
    {
        p->spawnAtLocation(p->offhandItem()->copy());
        p->setItemSlot(EntityAbstractPiglin::OFFHAND, nullptr);
    }
}

bool wantsToPickup(EntityPiglin *p, ItemStack *stack)
{
    if (isRepellentItem(stack))
        return false;
    if (isAdmiringDisabled(p) && p->getBrain().hasMemoryValue(Mem::ATTACK_TARGET))
        return false;
    if (isBarterCurrency(stack))
        return isNotHoldingLovedItemInOffHand(p);
    const bool room = p->canAddToInventory(stack);
    if (stackIs(stack, Item::goldNugget))
        return room;
    if (isFood(stack))
        return !hasEatenRecently(p) && room;
    return !isLoved(stack) ? p->canReplaceCurrentItem(stack) : isNotHoldingLovedItemInOffHand(p) && room;
}

void pickUpItem(EntityPiglin *p, EntityItem *item)
{
    stopWalking(p);
    ItemStack *src = item->getEntityItem();
    ItemStack *stack;
    if (stackIs(src, Item::goldNugget))
    {
        stack = src->copy();
        item->setDead();
    }
    else
    {
        // removeOneItemFromItemEntity.
        stack = src->splitStack(1);
        if (src->stackSize <= 0)
            item->setDead();
    }
    if (isLoved(stack))
    {
        p->getBrain().eraseMemory(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM);
        holdInOffhand(p, stack);
        admireGoldItem(p);
    }
    else if (isFood(stack) && !hasEatenRecently(p))
    {
        delete stack;
        eat(p);
    }
    else if (!p->equipIfPossible(stack))
    {
        putInInventory(p, stack);
    }
}

static bool canAdmire(EntityPiglin *p, ItemStack *stack)
{
    return !isAdmiringDisabled(p) && !isAdmiringItem(p) && p->isAdult() && isBarterCurrency(stack);
}

bool mobInteract(EntityPiglin *p, EntityPlayer *player)
{
    ItemStack *held = player->inventory != nullptr ? player->inventory->getCurrentItem() : nullptr;
    if (!canAdmire(p, held))
        return false;
    // itemStack.split(1): also in creative, as in 1.16.5.
    ItemStack *one = held->splitStack(1);
    if (held->stackSize <= 0)
        player->inventory->setInventorySlotContents(player->inventory->currentItem, nullptr);
    holdInOffhand(p, one);
    admireGoldItem(p);
    stopWalking(p);
    return true;
}

void maybeRetaliate(EntityAbstractPiglin *p, EntityLivingBase *attacker)
{
    if (p->getBrain().isActive(Activity::AVOID))
        return;
    if (!isAttackAllowed(attacker))
        return;
    if (isOtherTargetMuchFurtherAwayThanCurrentAttackTarget(p, attacker, 4.0))
        return;
    // universalAnger false: always the plain anger path.
    setAngerTarget(p, attacker);
    broadcastAngerTarget(p, attacker);
}

void wasHurtBy(EntityPiglin *p, EntityLivingBase *attacker)
{
    if (asPiglin(attacker) != nullptr)
        return;
    if (isHoldingItemInOffHand(p))
        stopHoldingOffHandItem(p, false);
    Brain &b = p->getBrain();
    b.eraseMemory(Mem::CELEBRATE_LOCATION);
    b.eraseMemory(Mem::DANCING);
    b.eraseMemory(Mem::ADMIRING_ITEM);
    if (dynamic_cast<EntityPlayer *>(attacker) != nullptr)
        b.setFlag(Mem::ADMIRING_DISABLED, 400);
    // getAvoidTarget: dropped when it is of another type than the attacker.
    if (Entity *avoid = b.getEntity(Mem::AVOID_TARGET))
        if (typeid(*avoid) != typeid(*attacker))
            b.eraseMemory(Mem::AVOID_TARGET);
    if (p->isChild())
    {
        b.setEntity(Mem::AVOID_TARGET, attacker, 100);
        if (isAttackAllowed(attacker))
            broadcastAngerTarget(p, attacker);
    }
    else if (asHoglin(attacker) != nullptr && hoglinsOutnumberPiglins(p))
    {
        setAvoidTargetAndDontHuntForAWhile(p, attacker);
        broadcastRetreat(p, attacker);
    }
    else
    {
        maybeRetaliate(p, attacker);
    }
}

static bool isNearAvoidTarget(EntityPiglin *p)
{
    Entity *t = p->getBrain().getEntity(Mem::AVOID_TARGET);
    return t != nullptr && closerThan(t, p, 12.0);
}

const char *getSoundForCurrentActivity(EntityPiglin *p)
{
    const int a = p->getBrain().getActiveNonCoreActivity();
    if (a < 0)
        return nullptr;
    if (a == (int)Activity::FIGHT)
        return "entity.piglin.angry";
    if (p->isConverting())
        return "entity.piglin.retreat";
    if (a == (int)Activity::AVOID && isNearAvoidTarget(p))
        return "entity.piglin.retreat";
    if (a == (int)Activity::ADMIRE_ITEM)
        return "entity.piglin.admiring_item";
    if (a == (int)Activity::CELEBRATE)
        return "entity.piglin.celebrate";
    if (seesPlayerHoldingLovedItem(p))
        return "entity.piglin.jealous";
    return isNearRepellent(p) ? "entity.piglin.retreat" : "entity.piglin.ambient";
}

void angerNearbyPiglins(EntityPlayer *player, bool requireLineOfSight)
{
    World *w = player != nullptr ? player->worldObj : nullptr;
    if (w == nullptr || w->multiplayerWorld || !NewFeatures::enabledForWorld(w))
        return;
    AxisAlignedBB *box = player->boundingBox->expand(16.0, 16.0, 16.0);
    std::vector<Entity *> list = w->getEntitiesWithinAABB(typeid(EntityPiglin), box);
    for (Entity *e : list)
    {
        EntityPiglin *p = asPiglin(e);
        if (p == nullptr || !isIdle(p))
            continue;
        if (requireLineOfSight && !canSee(p, player))
            continue;
        setAngerTarget(p, player);
    }
}

void onPlayerWillDestroy(World *world, EntityPlayer *player, int id)
{
    // from Mojang 1.16.5 Block.playerWillDestroy + tags/blocks/guarded_by_piglins.json
    // (gold_block, barrel, chest, ender_chest, gilded_blackstone, trapped_chest,
    // shulker boxes, gold ores; no barrel or shulker box in this port).
    if (world == nullptr || world->multiplayerWorld || id <= 0)
        return;
    const bool guarded = id == idOf(Block::blockGold) || id == idOf(Block::chest) || id == idOf(Block::enderChest) ||
                         id == idOf(Block::chestTrapped) || id == idOf(Block::oreGold) ||
                         id == Mob1165::blockId("gilded_blackstone") || id == Mob1165::blockId("nether_gold_ore");
    if (guarded)
        angerNearbyPiglins(player, false);
}

void updateActivity(EntityPiglin *p)
{
    Brain &b = p->getBrain();
    const int before = b.getActiveNonCoreActivity();
    b.setActiveActivityToFirstValid({Activity::ADMIRE_ITEM, Activity::FIGHT, Activity::AVOID, Activity::CELEBRATE,
                                     Activity::RIDE, Activity::IDLE});
    const int after = b.getActiveNonCoreActivity();
    if (before != after)
        if (const char *s = getSoundForCurrentActivity(p))
            Mob1165::playSound(p, s, p->voiceVolume(), p->voicePitch());
    p->setAggressive(b.hasMemoryValue(Mem::ATTACK_TARGET));
    if (!b.hasMemoryValue(Mem::RIDE_TARGET) && isBabyRidingBaby(p))
        p->mountEntity(nullptr);
    if (!b.hasMemoryValue(Mem::CELEBRATE_LOCATION))
        b.eraseMemory(Mem::DANCING);
    p->setDancing(b.hasMemoryValue(Mem::DANCING));
}

void initMemories(EntityPiglin *p)
{
    p->getBrain().setFlag(Mem::HUNTED_RECENTLY, intRange(p->worldObj->rand, HUNTS_MIN, HUNTS_MAX));
}

// ---------------------------------------------------------------- behaviours

// from Mojang 1.16.5 StopHoldingItemIfNoLongerAdmiring.
class StopHoldingItemIfNoLongerAdmiring : public Behavior
{
public:
    StopHoldingItemIfNoLongerAdmiring() : Behavior({{Mem::ADMIRING_ITEM, MS::VALUE_ABSENT}}) {}
    bool checkExtraStartConditions(EntityLiving *mob) override
    {
        return !isEmpty(static_cast<EntityPiglin *>(mob)->offhandItem()); // no shield in this port
    }
    void start(EntityLiving *mob, std::int64_t) override { stopHoldingOffHandItem(static_cast<EntityPiglin *>(mob), true); }
};

// from Mojang 1.16.5 StartAdmiringItemIfSeen.
class StartAdmiringItemIfSeen : public Behavior
{
public:
    explicit StartAdmiringItemIfSeen(int d)
        : Behavior({{Mem::NEAREST_VISIBLE_WANTED_ITEM, MS::VALUE_PRESENT}, {Mem::ADMIRING_ITEM, MS::VALUE_ABSENT},
                    {Mem::ADMIRING_DISABLED, MS::VALUE_ABSENT}, {Mem::DISABLE_WALK_TO_ADMIRE_ITEM, MS::VALUE_ABSENT}}),
          admireDuration(d)
    {
    }
    bool checkExtraStartConditions(EntityLiving *mob) override
    {
        EntityItem *item = dynamic_cast<EntityItem *>(brainOf(mob)->getEntity(Mem::NEAREST_VISIBLE_WANTED_ITEM));
        return item != nullptr && isLoved(item->getEntityItem());
    }
    void start(EntityLiving *mob, std::int64_t) override { brainOf(mob)->setFlag(Mem::ADMIRING_ITEM, admireDuration); }

private:
    int admireDuration;
};

// from Mojang 1.16.5 StopAdmiringIfItemTooFarAway.
class StopAdmiringIfItemTooFarAway : public Behavior
{
public:
    explicit StopAdmiringIfItemTooFarAway(int d)
        : Behavior({{Mem::ADMIRING_ITEM, MS::VALUE_PRESENT}, {Mem::NEAREST_VISIBLE_WANTED_ITEM, MS::REGISTERED}}),
          maxDistanceToItem(d)
    {
    }
    bool checkExtraStartConditions(EntityLiving *mob) override
    {
        if (!isEmpty(static_cast<EntityPiglin *>(mob)->offhandItem()))
            return false;
        Entity *item = brainOf(mob)->getEntity(Mem::NEAREST_VISIBLE_WANTED_ITEM);
        return item == nullptr || !closerThan(item, mob, (double)maxDistanceToItem);
    }
    void start(EntityLiving *mob, std::int64_t) override { brainOf(mob)->eraseMemory(Mem::ADMIRING_ITEM); }

private:
    int maxDistanceToItem;
};

// from Mojang 1.16.5 StopAdmiringIfTiredOfTryingToReachItem.
class StopAdmiringIfTiredOfTryingToReachItem : public Behavior
{
public:
    StopAdmiringIfTiredOfTryingToReachItem(int maxTime, int disable)
        : Behavior({{Mem::ADMIRING_ITEM, MS::VALUE_PRESENT}, {Mem::NEAREST_VISIBLE_WANTED_ITEM, MS::VALUE_PRESENT},
                    {Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM, MS::REGISTERED},
                    {Mem::DISABLE_WALK_TO_ADMIRE_ITEM, MS::REGISTERED}}),
          maxTimeToReachItem(maxTime), disableTime(disable)
    {
    }
    bool checkExtraStartConditions(EntityLiving *mob) override
    {
        return isEmpty(static_cast<EntityPiglin *>(mob)->offhandItem());
    }
    void start(EntityLiving *mob, std::int64_t) override
    {
        Brain &b = *brainOf(mob);
        if (!b.hasMemoryValue(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM))
        {
            b.setLong(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM, 0);
            return;
        }
        const std::int64_t t = b.getLong(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM);
        if (t > maxTimeToReachItem)
        {
            b.eraseMemory(Mem::ADMIRING_ITEM);
            b.eraseMemory(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM);
            b.setFlag(Mem::DISABLE_WALK_TO_ADMIRE_ITEM, disableTime);
        }
        else
        {
            b.setLong(Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM, t + 1);
        }
    }

private:
    int maxTimeToReachItem;
    int disableTime;
};

// from Mojang 1.16.5 StartHuntingHoglin.
class StartHuntingHoglin : public Behavior
{
public:
    StartHuntingHoglin()
        : Behavior({{Mem::NEAREST_VISIBLE_HUNTABLE_HOGLIN, MS::VALUE_PRESENT}, {Mem::ANGRY_AT, MS::VALUE_ABSENT},
                    {Mem::HUNTED_RECENTLY, MS::VALUE_ABSENT}, {Mem::NEAREST_VISIBLE_ADULT_PIGLINS, MS::REGISTERED}})
    {
    }
    bool checkExtraStartConditions(EntityLiving *mob) override
    {
        EntityPiglin *p = static_cast<EntityPiglin *>(mob);
        return !p->isChild() && !hasAnyoneNearbyHuntedRecently(p);
    }
    void start(EntityLiving *mob, std::int64_t) override
    {
        EntityPiglin *p = static_cast<EntityPiglin *>(mob);
        EntityLivingBase *h = p->getBrain().getLiving(Mem::NEAREST_VISIBLE_HUNTABLE_HOGLIN);
        if (h == nullptr)
            return;
        setAngerTarget(p, h);
        dontKillAnyMoreHoglinsForAWhile(p);
        broadcastAngerTarget(p, h);
        broadcastDontKillAnyMoreHoglinsForAWhile(p);
    }
};

// from Mojang 1.16.5 RememberIfHoglinWasKilled.
class RememberIfHoglinWasKilled : public Behavior
{
public:
    RememberIfHoglinWasKilled()
        : Behavior({{Mem::ATTACK_TARGET, MS::VALUE_PRESENT}, {Mem::HUNTED_RECENTLY, MS::REGISTERED}})
    {
    }
    void start(EntityLiving *mob, std::int64_t) override
    {
        EntityLivingBase *t = brainOf(mob)->getLiving(Mem::ATTACK_TARGET);
        if (asHoglin(t) != nullptr && isDeadOrDying(t))
            dontKillAnyMoreHoglinsForAWhile(static_cast<EntityPiglin *>(mob));
    }
};

// from Mojang 1.16.5 PiglinSpecificSensor.
class PiglinSpecificSensor : public Sensor
{
public:
    void requires(std::vector<Mem> &out) const override
    {
        out.insert(out.end(), {Mem::VISIBLE_LIVING_ENTITIES, Mem::LIVING_ENTITIES, Mem::NEAREST_VISIBLE_NEMESIS,
                               Mem::NEAREST_TARGETABLE_PLAYER_NOT_WEARING_GOLD, Mem::NEAREST_PLAYER_HOLDING_WANTED_ITEM,
                               Mem::NEAREST_VISIBLE_HUNTABLE_HOGLIN, Mem::NEAREST_VISIBLE_BABY_HOGLIN,
                               Mem::NEAREST_VISIBLE_ADULT_PIGLINS, Mem::NEARBY_ADULT_PIGLINS,
                               Mem::VISIBLE_ADULT_PIGLIN_COUNT, Mem::VISIBLE_ADULT_HOGLIN_COUNT,
                               Mem::NEAREST_REPELLENT});
    }

    static bool isValidRepellent(World *w, const BlockPos &p)
    {
        // BlockTags.PIGLIN_REPELLENTS: soul_fire, soul_torch, soul_lantern
        // (soul_wall_torch is soul_torch here; no soul campfire in this port).
        const int id = w->getBlockId(p.x, p.y, p.z);
        if (id == 0)
            return false;
        return id == Mob1165::blockId("soul_fire") || id == Mob1165::blockId("soul_torch") ||
               id == Mob1165::blockId("soul_lantern");
    }

    void doTick(EntityLiving *mob) override
    {
        Brain &b = *brainOf(mob);
        World *w = mob->worldObj;
        BlockPos rep;
        // isValidRepellent's ids, looked up once.
        static const int repellentIds[3] = {Mob1165::blockId("soul_fire"), Mob1165::blockId("soul_torch"),
                                            Mob1165::blockId("soul_lantern")};
        if (findClosestBlockId(w, blockPosition(mob), 8, 4, repellentIds, 3, rep))
            b.setPos(Mem::NEAREST_REPELLENT, rep);
        else
            b.eraseMemory(Mem::NEAREST_REPELLENT);

        int nemesis = -1, huntable = -1, babyHoglin = -1, zombified = -1, notGold = -1, holdingLoved = -1;
        bool babyPiglinSeen = false;
        int adultHoglins = 0;
        std::vector<int> visibleAdultPiglins, nearbyAdultPiglins;
        for (int id : b.getList(Mem::VISIBLE_LIVING_ENTITIES))
        {
            EntityLivingBase *e = EntityLivingBase::asLivingBase(Refs::resolve(w, id));
            if (e == nullptr)
                continue;
            if (EntityHoglin *h = asHoglin(e))
            {
                if (h->isChild() && babyHoglin < 0)
                    babyHoglin = id;
                else if (h->isAdult())
                {
                    ++adultHoglins;
                    if (huntable < 0 && h->canBeHunted())
                        huntable = id;
                }
            }
            else if (Mob1165::kindOf(e) == Mob1165::PIGLIN_BRUTE)
            {
                visibleAdultPiglins.push_back(id);
            }
            else if (Mob1165::kindOf(e) == Mob1165::PIGLIN)
            {
                if (e->isChild() && !babyPiglinSeen)
                    babyPiglinSeen = true;
                else if (!e->isChild())
                    visibleAdultPiglins.push_back(id);
            }
            else if (EntityPlayer *pl = dynamic_cast<EntityPlayer *>(e))
            {
                if (notGold < 0 && attackAllowed(pl) && !isWearingGold(pl))
                    notGold = id;
                if (holdingLoved < 0 && isPlayerHoldingLovedItem(pl))
                    holdingLoved = id;
            }
            else
            {
                EntitySkeleton *sk = dynamic_cast<EntitySkeleton *>(e);
                const bool witherKind = (sk != nullptr && sk->getSkeletonType() == 1) || dynamic_cast<EntityWither *>(e) != nullptr;
                if (nemesis >= 0 || !witherKind)
                {
                    if (zombified < 0 && isZombified(e))
                        zombified = id;
                }
                else
                {
                    nemesis = id;
                }
            }
        }
        for (int id : b.getList(Mem::LIVING_ENTITIES))
        {
            EntityAbstractPiglin *p = asAbstractPiglin(Refs::resolve(w, id));
            if (p != nullptr && p->isAdult())
                nearbyAdultPiglins.push_back(id);
        }
        auto setOrErase = [&b](Mem m, int id) {
            if (id >= 0)
                b.setEntityId(m, id);
            else
                b.eraseMemory(m);
        };
        setOrErase(Mem::NEAREST_VISIBLE_NEMESIS, nemesis);
        setOrErase(Mem::NEAREST_VISIBLE_HUNTABLE_HOGLIN, huntable);
        setOrErase(Mem::NEAREST_VISIBLE_BABY_HOGLIN, babyHoglin);
        setOrErase(Mem::NEAREST_VISIBLE_ZOMBIFIED, zombified);
        setOrErase(Mem::NEAREST_TARGETABLE_PLAYER_NOT_WEARING_GOLD, notGold);
        setOrErase(Mem::NEAREST_PLAYER_HOLDING_WANTED_ITEM, holdingLoved);
        b.setList(Mem::NEARBY_ADULT_PIGLINS, nearbyAdultPiglins);
        b.setList(Mem::NEAREST_VISIBLE_ADULT_PIGLINS, visibleAdultPiglins);
        b.setLong(Mem::VISIBLE_ADULT_PIGLIN_COUNT, (std::int64_t)visibleAdultPiglins.size());
        b.setLong(Mem::VISIBLE_ADULT_HOGLIN_COUNT, adultHoglins);
    }
};

static RunOne *createIdleLookBehaviors()
{
    return new RunOne({{new SetEntityLookTarget([](EntityLivingBase *e) { return dynamic_cast<EntityPlayer *>(e) != nullptr; }, 8.0f), 1},
                       {new SetEntityLookTarget([](EntityLivingBase *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN; }, 8.0f), 1},
                       {new SetEntityLookTarget(nullptr, 8.0f), 1},
                       {new DoNothing(30, 60), 1}});
}

static RunOne *createIdleMovementBehaviors()
{
    return new RunOne({{new RandomStroll(0.6f), 2},
                       {new InteractWith([](EntityLivingBase *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN; }, 8,
                                         Mem::INTERACTION_TARGET, 0.6f, 2),
                        2},
                       {new RunIf([](EntityLivingBase *e) { return !seesPlayerHoldingLovedItem(e); },
                                  new SetWalkTargetFromLookTarget(0.6f, 3)),
                        2},
                       {new DoNothing(30, 60), 1}});
}

static Behavior *avoidRepellent() { return new SetWalkTargetAwayFrom(Mem::NEAREST_REPELLENT, false, 1.0f, 8, false); }

void makeBrain(EntityPiglin *p, Brain &b)
{
    Pred isBaby = [](EntityLivingBase *e) { return e->isChild(); };
    Pred isAdult = [](EntityLivingBase *e) { return !e->isChild(); };
    Pred playerHoldingLoved = [](EntityLivingBase *e) { return isPlayerHoldingLovedItem(e); };

    // initCoreActivity.
    b.addActivity(Activity::CORE, 0,
                  {new LookAtTargetSink(45, 90), new MoveToTargetSink(), new InteractWithDoor(),
                   new CopyMemoryWithExpiry(isBaby, Mem::NEAREST_VISIBLE_NEMESIS, Mem::AVOID_TARGET,
                                            BABY_AVOID_NEMESIS_MIN, BABY_AVOID_NEMESIS_MAX),
                   new CopyMemoryWithExpiry(isNearZombified, Mem::NEAREST_VISIBLE_ZOMBIFIED, Mem::AVOID_TARGET,
                                            AVOID_ZOMBIFIED_MIN, AVOID_ZOMBIFIED_MAX),
                   new StopHoldingItemIfNoLongerAdmiring(), new StartAdmiringItemIfSeen(120),
                   new StartCelebratingIfTargetDead(300, wantsToDance), new StopBeingAngryIfTargetDead()});
    // initIdleActivity.
    b.addActivity(Activity::IDLE, 10,
                  {new SetEntityLookTarget(playerHoldingLoved, 14.0f), new StartAttacking(isAdult, findNearestValidAttackTarget),
                   new RunIf([](EntityLivingBase *e) { return static_cast<EntityPiglin *>(e)->canHunt(); }, new StartHuntingHoglin()),
                   avoidRepellent(),
                   new RunSometimes(new CopyMemoryWithExpiry(isBaby, Mem::NEAREST_VISIBLE_BABY_HOGLIN, Mem::RIDE_TARGET,
                                                             RIDE_DURATION_MIN, RIDE_DURATION_MAX),
                                    RIDE_START_MIN, RIDE_START_MAX),
                   createIdleLookBehaviors(), createIdleMovementBehaviors(),
                   new SetLookAndInteract([](EntityLivingBase *e) { return dynamic_cast<EntityPlayer *>(e) != nullptr; }, 4)});
    // initAdmireItemActivity.
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::ADMIRE_ITEM, 10,
        {new GoToWantedItem([](EntityLivingBase *e) { return isNotHoldingLovedItemInOffHand(static_cast<EntityPiglin *>(e)); },
                            1.0f, true, 9),
         new StopAdmiringIfItemTooFarAway(9), new StopAdmiringIfTiredOfTryingToReachItem(200, 200)},
        Mem::ADMIRING_ITEM);
    // initFightActivity.
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::FIGHT, 10,
        {new StopAttackingIfTargetInvalid([p](EntityLivingBase *, EntityLivingBase *t) { return !isNearestValidAttackTarget(p, t); }),
         new RunIf(hasCrossbow, new BackUpIfTooClose(5, 0.75f)), new SetWalkTargetFromAttackTargetIfTargetOutOfReach(1.0f),
         new MeleeAttack(20), new CrossbowAttack(), new RememberIfHoglinWasKilled(),
         new EraseMemoryIf(isNearZombified, Mem::ATTACK_TARGET)},
        Mem::ATTACK_TARGET);
    // initCelebrateActivity.
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::CELEBRATE, 10,
        {avoidRepellent(), new SetEntityLookTarget(playerHoldingLoved, 14.0f),
         new StartAttacking(isAdult, findNearestValidAttackTarget),
         new RunIf([](EntityLivingBase *e) { return !static_cast<EntityPiglin *>(e)->isDancing(); }, new GoToCelebrateLocation(2, 1.0f)),
         new RunIf([](EntityLivingBase *e) { return static_cast<EntityPiglin *>(e)->isDancing(); }, new GoToCelebrateLocation(4, 0.6f)),
         new RunOne({{new SetEntityLookTarget([](EntityLivingBase *e) { return Mob1165::kindOf(e) == Mob1165::PIGLIN; }, 8.0f), 1},
                     {new RandomStroll(0.6f, 2, 1), 1},
                     {new DoNothing(10, 20), 1}})},
        Mem::CELEBRATE_LOCATION);
    // initRetreatActivity.
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::AVOID, 10,
        {new SetWalkTargetAwayFrom(Mem::AVOID_TARGET, true, 1.0f, 12, true), createIdleLookBehaviors(),
         createIdleMovementBehaviors(), new EraseMemoryIf(wantsToStopFleeing, Mem::AVOID_TARGET)},
        Mem::AVOID_TARGET);
    // initRideHoglinActivity.
    b.addActivityAndRemoveMemoryWhenStopped(
        Activity::RIDE, 10,
        {new Mount(0.8f), new SetEntityLookTarget(playerHoldingLoved, 8.0f),
         new RunIf([](EntityLivingBase *e) { return e->ridingEntity != nullptr; }, createIdleLookBehaviors()),
         new DismountOrSkipMounting(8, wantsToStopRiding)},
        Mem::RIDE_TARGET);
    b.setCoreActivity(Activity::CORE);
    b.setDefaultActivity(Activity::IDLE);
    b.useDefaultActivity();
}
}

// ======================================================================
// AbstractPiglin (+ the Mob equipment the 1.5.2 entity lacks)
// ======================================================================

EntityAbstractPiglin::EntityAbstractPiglin(World *world)
    : EntityMob(world)
{
    // from Mojang 1.16.5 EntityType.PIGLIN / PIGLIN_BRUTE: sized(0.6F, 1.95F).
    setSize(0.6f, 1.95f);
    for (float &c : dropChances)
        c = 0.085f; // Mob.handDropChances / armorDropChances
    // AbstractPiglin: setCanPickUpLoot(true), the door-opening navigation and
    // DANGER_FIRE 16 / DAMAGE_FIRE -1 (getPathfindingMalus below).
    if (PathNavigate *n = getNavigator())
    {
        n->setBreakDoors(true);
        n->setEnterDoors(true);
    }
    brain.reset(new Brain(this));
}

EntityAbstractPiglin::~EntityAbstractPiglin()
{
    for (ItemStack *&s : equipment)
    {
        delete s;
        s = nullptr;
    }
}

void EntityAbstractPiglin::entityInit()
{
    EntityMob::entityInit();
    // DATA_IMMUNE_TO_ZOMBIFICATION.
    dataWatcher->addObject(16, static_cast<byte_t>(0));
}

bool EntityAbstractPiglin::isConverting()
{
    // !dimensionType().piglinSafe() && !isImmuneToZombification() (no NoAI in this port).
    return !Mob1165::piglinSafe(worldObj) && dataWatcher->getWatchableObjectByte(16) == 0;
}

void EntityAbstractPiglin::setImmuneToZombification(bool immune)
{
    dataWatcher->updateObject(16, static_cast<byte_t>(immune ? 1 : 0));
}

void EntityAbstractPiglin::setItemSlot(int slot, ItemStack *stack)
{
    if (equipment[slot] == stack)
        return;
    delete equipment[slot];
    equipment[slot] = isEmpty(stack) ? nullptr : stack;
    if (isEmpty(stack))
        delete stack;
}

bool EntityAbstractPiglin::isHoldingItem(Item *item)
{
    // LivingEntity.isHolding: main or off hand.
    return item != nullptr && (stackIs(equipment[MAINHAND], item) || stackIs(equipment[OFFHAND], item));
}

bool EntityAbstractPiglin::isHoldingMeleeWeapon()
{
    // getMainHandItem().getItem() instanceof TieredItem.
    ItemStack *s = equipment[MAINHAND];
    return !isEmpty(s) && (dynamic_cast<ItemSword *>(s->getItem()) != nullptr || isDigger(s->getItem()));
}

float EntityAbstractPiglin::getWalkTargetValue(int x, int y, int z)
{
    // Monster.getWalkTargetValue: 0.5 - level.getBrightness(pos).
    return getBlockPathWeight(x, y, z);
}

int_t EntityAbstractPiglin::getTotalArmorValue() const
{
    // The ARMOR attribute from the armour slots (ArmorItem defense; the gold
    // values are the same in 1.5.2 and 1.16.5).
    int_t total = 0;
    for (int slot = FEET; slot <= HEAD; ++slot)
    {
        ItemStack *s = equipment[slot];
        ItemArmor *a = !isEmpty(s) ? dynamic_cast<ItemArmor *>(s->getItem()) : nullptr;
        if (a != nullptr)
            total += a->damageReduceAmount;
    }
    return total;
}

float EntityAbstractPiglin::getEyeHeight()
{
    // Piglin.getStandingEyeHeight: 0.93 baby, 1.74 adult (PiglinBrute inherits it
    // through LivingEntity: 1.95 * 0.85, the 1.5.2 default).
    if (Mob1165::kindOf(this) == Mob1165::PIGLIN)
        return isChild() ? 0.93f : 1.74f;
    return height * 0.85f;
}

double EntityAbstractPiglin::getYOffset()
{
    // AbstractPiglin.getMyRidingOffset.
    return isChild() ? -0.05 : -0.45;
}

double EntityAbstractPiglin::getMountedYOffset()
{
    // Piglin.getPassengersRidingOffset: bbHeight * 0.92 (the brute keeps the
    // Entity default 0.75).
    return (double)height * (Mob1165::kindOf(this) == Mob1165::PIGLIN ? 0.92 : 0.75);
}

bool EntityAbstractPiglin::getCanSpawnHere()
{
    // from Mojang 1.16.5 Piglin.checkPiglinSpawnRules (not on a nether wart
    // block), PathfinderMob.checkSpawnRules (walk target value >= 0) and
    // Mob.checkSpawnObstruction. No Monster light rule for piglins.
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

void EntityAbstractPiglin::knockBack(Entity *, float, double dx, double dz)
{
    Mob1165::knockback(this, 0.4f, dx, dz);
}

void EntityAbstractPiglin::strafe(float forwards, float right)
{
    // MoveControl.strafe: the 1.5.2 move helper has no strafing; the mob's
    // own movement inputs do the same in moveEntityWithHeading.
    setMoveForward(forwards);
    moveStrafing = right;
}

void EntityAbstractPiglin::swingMainHand()
{
    // LivingEntity.swing: restart when not swinging or past half the swing.
    if (!swinging || swingTime >= 3 || swingTime < 0)
    {
        swingTime = -1;
        swinging = true;
    }
}

bool EntityAbstractPiglin::lastDamage(Entity *&attacker)
{
    attacker = nullptr;
    // LivingEntity.getLastDamageSource: kept for 40 ticks.
    if (lastHurtStamp < 0 || ticksExisted - lastHurtStamp > 40)
        return false;
    attacker = lastHurtById >= 0 ? Refs::resolve(worldObj, lastHurtById) : nullptr;
    return true;
}

bool EntityAbstractPiglin::doHurtTarget(Entity *target)
{
    // from Mojang 1.16.5 Mob.doHurtTarget: ATTACK_DAMAGE (base + the weapon's
    // modifier) + DamageEnchantment bonus, ATTACK_KNOCKBACK 0 + Knockback,
    // Fire Aspect * 4 s.
    EntityLivingBase *t = EntityLivingBase::asLivingBase(target);
    ItemStack *weapon = equipment[MAINHAND];
    float damage = attackDamage + itemAttackDamage(weapon);
    float knock = 0.0f;
    if (t != nullptr && !isEmpty(weapon))
    {
        const int sharp = EnchantmentHelper::getEnchantmentLevel(Enchantment::sharpness->effectId, weapon);
        const int smite = EnchantmentHelper::getEnchantmentLevel(Enchantment::smite->effectId, weapon);
        const int bane = EnchantmentHelper::getEnchantmentLevel(Enchantment::baneOfArthropods->effectId, weapon);
        if (sharp > 0)
            damage += 1.0f + (float)std::max(0, sharp - 1) * 0.5f;
        if (smite > 0 && t->getCreatureAttribute() == EnumCreatureAttribute::UNDEAD)
            damage += (float)smite * 2.5f;
        if (bane > 0 && t->getCreatureAttribute() == EnumCreatureAttribute::ARTHROPOD)
            damage += (float)bane * 2.5f;
        knock += (float)EnchantmentHelper::getEnchantmentLevel(Enchantment::knockback->effectId, weapon);
    }
    const int_t savedFire = target->fire;
    const int fire = !isEmpty(weapon) ? EnchantmentHelper::getEnchantmentLevel(Enchantment::fireAspect->effectId, weapon) : 0;
    if (fire > 0)
        target->setFire(fire * 4);
    const bool hurt = target->attackEntityFrom(DamageSource::causeMobDamage(this), damage);
    if (hurt)
    {
        if (knock > 0.0f && t != nullptr)
        {
            const float yaw = rotationYaw * 0.017453292f;
            Mob1165::knockback(t, knock * 0.5f, (double)MathHelper::sin(yaw), (double)-MathHelper::cos(yaw));
            motionX *= 0.6;
            motionZ *= 0.6;
        }
        // from Mojang 1.16.5 Mob.maybeDisableShield: axe hit on a player using
        // a shield (e.g. during warmup or from the side) has a 25% disable chance.
        if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(target))
        {
            if (!isEmpty(weapon) && dynamic_cast<ItemAxe *>(weapon->getItem()) != nullptr &&
                player->isUsingItem() && ItemShield::isShield(player->getItemInUse()))
                player->disableShield(false);
        }
        if (t != nullptr)
            EnchantmentThorns::func_92096_a(this, t, getRNG());
        if (!isEmpty(weapon))
        {
            // ItemStack.hurtEnemy: a sword wears 1, a digger 2.
            const int wear = dynamic_cast<ItemSword *>(weapon->getItem()) != nullptr ? 1 : isDigger(weapon->getItem()) ? 2 : 0;
            if (wear > 0)
            {
                weapon->damageItem(wear, this);
                if (weapon->stackSize <= 0)
                    setItemSlot(MAINHAND, nullptr);
            }
        }
    }
    else if (fire > 0)
    {
        target->fire = savedFire;
    }
    return hurt;
}

void EntityAbstractPiglin::updateAITasks()
{
    ++entityAge;
    despawnEntity();
    Mob1165::serverAiStep(this, [this] { customServerAiStep(); });
}

void EntityAbstractPiglin::customServerAiStep()
{
    // from Mojang 1.16.5 AbstractPiglin.customServerAiStep.
    if (isConverting())
        ++timeInOverworld;
    else
        timeInOverworld = 0;
    if (timeInOverworld > 300)
    {
        Mob1165::playSound(this, convertedSound(), getSoundVolume(), getSoundPitch());
        finishConversion();
    }
}

void EntityAbstractPiglin::finishConversion()
{
    // AbstractPiglin.finishConversion: convertTo(ZOMBIFIED_PIGLIN, true) and
    // Nausea 10 s. The zombified piglin is the 1.5.2 zombie pigman: it keeps
    // its own golden sword and has no armour slots, so the equipment the
    // 1.16.5 conversion copies is dropped here instead of lost.
    EntityPigZombie *z = new EntityPigZombie(worldObj);
    for (int slot = 0; slot < SLOT_COUNT; ++slot)
        if (!isEmpty(equipment[slot]) && dropChances[slot] > 1.0f)
        {
            spawnStack(equipment[slot]);
            equipment[slot] = nullptr;
        }
    if (Mob1165::finishConversion(this, z))
        z->addPotionEffect(new PotionEffect(Potion::confusion->id, 200, 0));
}

void EntityAbstractPiglin::onUpdate()
{
    EntityMob::onUpdate();
}

void EntityAbstractPiglin::updateSwingTime()
{
    // LivingEntity.updateSwingTime (getCurrentSwingDuration 6). Run from
    // onLivingUpdate, after onEntityUpdate copied prevSwingProgress, like the
    // 1.5.2 player's updateEntityActionState.
    if (swinging)
    {
        ++swingTime;
        if (swingTime >= 6)
        {
            swingTime = 0;
            swinging = false;
        }
    }
    else
    {
        swingTime = 0;
    }
    swingProgress = (float)swingTime / 6.0f;
}

void EntityAbstractPiglin::onLivingUpdate()
{
    updateSwingTime();
    EntityMob::onLivingUpdate();
    // from Mojang 1.16.5 Mob.aiStep looting.
    if (worldObj->multiplayerWorld || isDead || getHealth() <= 0.0f || !mobGriefing(worldObj))
        return;
    AxisAlignedBB *box = boundingBox->expand(1.0, 0.0, 1.0);
    std::vector<Entity *> items = worldObj->getEntitiesWithinAABB(typeid(EntityItem), box);
    for (Entity *e : items)
    {
        EntityItem *item = static_cast<EntityItem *>(e);
        if (item->isDead || isEmpty(item->getEntityItem()) || item->delayBeforeCanPickup > 0)
            continue;
        if (wantsToPickUp(item->getEntityItem()))
            pickUpItem(item);
    }
}

void EntityAbstractPiglin::onItemPickupFx(EntityItem *item)
{
    // Mob.onItemPickup + take(): the client's ItemPickupParticle.
    Minecraft *mc = Minecraft::getMinecraft();
    if (mc != nullptr && mc->effectRenderer != nullptr && mc->theWorld == worldObj)
        mc->effectRenderer->addEffect(new EntityPickupFX(worldObj, item, this, -0.5f));
}

bool EntityAbstractPiglin::canReplaceEqualItem(ItemStack *candidate, ItemStack *current)
{
    if (candidate->getItemDamage() >= current->getItemDamage() && (!candidate->hasTagCompound() || current->hasTagCompound()))
    {
        if (candidate->hasTagCompound() && current->hasTagCompound())
            return tagHasNonDamageKey(candidate) && !tagHasNonDamageKey(current);
        return false;
    }
    return true;
}

bool EntityAbstractPiglin::canReplaceCurrentItem(ItemStack *candidate, ItemStack *current)
{
    // from Mojang 1.16.5 Mob.canReplaceCurrentItem (no curse of binding here).
    if (isEmpty(current))
        return true;
    Item *ci = candidate->getItem();
    Item *cu = current->getItem();
    if (ItemSword *cs = dynamic_cast<ItemSword *>(ci))
    {
        ItemSword *us = dynamic_cast<ItemSword *>(cu);
        if (us == nullptr)
            return true;
        const float a = 3.0f + tierBonus(cs->getToolMaterial()), b = 3.0f + tierBonus(us->getToolMaterial());
        return a != b ? a > b : canReplaceEqualItem(candidate, current);
    }
    if (dynamic_cast<ItemBow *>(ci) != nullptr && dynamic_cast<ItemBow *>(cu) != nullptr)
        return canReplaceEqualItem(candidate, current);
    if (dynamic_cast<ItemCrossbow *>(ci) != nullptr && dynamic_cast<ItemCrossbow *>(cu) != nullptr)
        return canReplaceEqualItem(candidate, current);
    if (ItemArmor *ca = dynamic_cast<ItemArmor *>(ci))
    {
        ItemArmor *ua = dynamic_cast<ItemArmor *>(cu);
        if (ua == nullptr)
            return true;
        if (ca->damageReduceAmount != ua->damageReduceAmount)
            return ca->damageReduceAmount > ua->damageReduceAmount;
        const float ta = armorToughness(ca), tb = armorToughness(ua);
        return ta != tb ? ta > tb : canReplaceEqualItem(candidate, current);
    }
    if (isDigger(ci))
    {
        if (current->itemID < 256) // BlockItem
            return true;
        if (isDigger(cu))
        {
            const float a = itemAttackDamage(candidate), b = itemAttackDamage(current);
            return a != b ? a > b : canReplaceEqualItem(candidate, current);
        }
    }
    return false;
}

void EntityAbstractPiglin::setItemSlotAndDropWhenKilled(int slot, ItemStack *stack)
{
    setItemSlot(slot, stack);
    setGuaranteedDrop(slot);
    persistenceRequired = true;
}

bool EntityAbstractPiglin::equipItemIfPossible(ItemStack *stack)
{
    // from Mojang 1.16.5 Mob.equipItemIfPossible (canHoldItem is always true).
    // Takes ownership of `stack` when it returns true.
    if (isEmpty(stack))
        return false;
    const int slot = equipmentSlotForItem(stack);
    ItemStack *current = equipment[slot];
    if (!canReplaceCurrentItem(stack, current))
        return false;
    const double chance = (double)dropChances[slot];
    if (!isEmpty(current) && (double)std::max(getRNG().nextFloat() - 0.1f, 0.0f) < chance)
    {
        spawnStack(current);
        equipment[slot] = nullptr;
    }
    setItemSlotAndDropWhenKilled(slot, stack);
    // playEquipSound: the 1.16.5 armour equip sounds are not in this port's sound set.
    return true;
}

void EntityAbstractPiglin::spawnStack(ItemStack *stack)
{
    if (isEmpty(stack))
    {
        delete stack;
        return;
    }
    entityDropItem(stack, 0.0f);
}

void EntityAbstractPiglin::populateDefaultEquipmentEnchantments()
{
    // from Mojang 1.16.5 Mob.populateDefaultEquipmentEnchantments
    // (EnchantmentHelper.enchantItem is the 1.5.2 addRandomEnchantment).
    const float m = specialMultiplier(worldObj);
    Random &r = getRNG();
    if (!isEmpty(equipment[MAINHAND]) && r.nextFloat() < 0.25f * m)
        EnchantmentHelper::addRandomEnchantment(r, equipment[MAINHAND], (int)(5.0f + m * (float)r.nextInt(18)));
    for (int slot = FEET; slot <= HEAD; ++slot)
        if (!isEmpty(equipment[slot]) && r.nextFloat() < 0.5f * m)
            EnchantmentHelper::addRandomEnchantment(r, equipment[slot], (int)(5.0f + m * (float)r.nextInt(18)));
}

void EntityAbstractPiglin::dropFewItems(bool recentlyHit, int_t looting)
{
    // Empty loot tables (entities/piglin.json, piglin_brute.json); then
    // Mob.dropCustomDeathLoot for the equipment (no curse of vanishing here).
    Random &r = getRNG();
    for (int slot = 0; slot < SLOT_COUNT; ++slot)
    {
        ItemStack *s = equipment[slot];
        const float chance = dropChances[slot];
        const bool guaranteed = chance > 1.0f;
        if (isEmpty(s) || !(recentlyHit || guaranteed))
            continue;
        if (std::max(r.nextFloat() - (float)looting * 0.01f, 0.0f) < chance)
        {
            if (!guaranteed && s->isItemStackDamageable())
            {
                const int max = s->getMaxDamage();
                s->setItemDamage(max - r.nextInt(1 + r.nextInt(std::max(max - 3, 1))));
            }
            equipment[slot] = nullptr;
            spawnStack(s);
        }
    }
}

void EntityAbstractPiglin::playLivingSound()
{
    // AbstractPiglin.playAmbientSound: only while IDLE.
    if (brain->isActive(Activity::IDLE))
        EntityMob::playLivingSound();
}

void EntityAbstractPiglin::playStepSound(int_t, int_t, int_t, int_t)
{
    Mob1165::playSound(this, Mob1165::kindOf(this) == Mob1165::PIGLIN ? "entity.piglin.step" : "entity.piglin_brute.step",
                       0.15f, 1.0f);
}

namespace
{
NBTTagCompound *stackTag(ItemStack *s)
{
    NBTTagCompound *t = new NBTTagCompound();
    if (!isEmpty(s))
        s->writeToNBT(t);
    return t;
}

ItemStack *stackFromTag(NBTTagCompound *t)
{
    if (t == nullptr || !t->hasKey("id"))
        return nullptr;
    ItemStack *s = ItemStack::loadItemStackFromNBT(t);
    if (isEmpty(s))
    {
        delete s;
        return nullptr;
    }
    return s;
}
}

void EntityAbstractPiglin::writeEntityToNBT(NBTTagCompound *tag)
{
    EntityMob::writeEntityToNBT(tag);
    // Mob.addAdditionalSaveData equipment layout.
    NBTTagList *hands = new NBTTagList();
    hands->appendTag(stackTag(equipment[MAINHAND]));
    hands->appendTag(stackTag(equipment[OFFHAND]));
    tag->setTag("HandItems", hands);
    NBTTagList *armor = new NBTTagList();
    for (int slot = FEET; slot <= HEAD; ++slot)
        armor->appendTag(stackTag(equipment[slot]));
    tag->setTag("ArmorItems", armor);
    NBTTagList *handChances = new NBTTagList();
    handChances->appendTag(new NBTTagFloat(dropChances[MAINHAND]));
    handChances->appendTag(new NBTTagFloat(dropChances[OFFHAND]));
    tag->setTag("HandDropChances", handChances);
    NBTTagList *armorChances = new NBTTagList();
    for (int slot = FEET; slot <= HEAD; ++slot)
        armorChances->appendTag(new NBTTagFloat(dropChances[slot]));
    tag->setTag("ArmorDropChances", armorChances);
    tag->setBoolean("PersistenceRequired", persistenceRequired);
    // AbstractPiglin.
    if (dataWatcher->getWatchableObjectByte(16) != 0)
        tag->setBoolean("IsImmuneToZombification", true);
    tag->setInteger("TimeInOverworld", timeInOverworld);
    // Brain memories with a codec in 1.16.5 that matter across a reload:
    // ANGRY_AT (a UUID there; a player name here, the port has no UUIDs) and
    // HUNTED_RECENTLY, with their remaining time.
    if (EntityPlayer *angry = dynamic_cast<EntityPlayer *>(brain->getEntity(Mem::ANGRY_AT)))
    {
        tag->setString("AngryAt", angry->username);
        tag->setLong("AngryAtTtl", (long_t)brain->ttlOf(Mem::ANGRY_AT));
    }
    if (brain->hasMemoryValue(Mem::HUNTED_RECENTLY))
        tag->setLong("HuntedRecentlyTtl", (long_t)brain->ttlOf(Mem::HUNTED_RECENTLY));
}

void EntityAbstractPiglin::readEntityFromNBT(NBTTagCompound *tag)
{
    EntityMob::readEntityFromNBT(tag);
    NBTTagList *hands = tag->getTagList("HandItems");
    for (int i = 0; hands != nullptr && i < 2 && i < hands->tagCount(); ++i)
        setItemSlot(i == 0 ? MAINHAND : OFFHAND, stackFromTag(dynamic_cast<NBTTagCompound *>(hands->tagAt(i))));
    NBTTagList *armor = tag->getTagList("ArmorItems");
    for (int i = 0; armor != nullptr && i < 4 && i < armor->tagCount(); ++i)
        setItemSlot(FEET + i, stackFromTag(dynamic_cast<NBTTagCompound *>(armor->tagAt(i))));
    NBTTagList *handChances = tag->getTagList("HandDropChances");
    for (int i = 0; handChances != nullptr && i < 2 && i < handChances->tagCount(); ++i)
        if (NBTTagFloat *f = dynamic_cast<NBTTagFloat *>(handChances->tagAt(i)))
            dropChances[i] = f->floatValue;
    NBTTagList *armorChances = tag->getTagList("ArmorDropChances");
    for (int i = 0; armorChances != nullptr && i < 4 && i < armorChances->tagCount(); ++i)
        if (NBTTagFloat *f = dynamic_cast<NBTTagFloat *>(armorChances->tagAt(i)))
            dropChances[FEET + i] = f->floatValue;
    persistenceRequired = tag->getBoolean("PersistenceRequired");
    setImmuneToZombification(tag->getBoolean("IsImmuneToZombification"));
    timeInOverworld = tag->getInteger("TimeInOverworld");
    if (tag->hasKey("AngryAt"))
    {
        pendingAngryAt = tag->getString("AngryAt");
        pendingAngryTtl = tag->getLong("AngryAtTtl");
    }
    if (tag->hasKey("HuntedRecentlyTtl"))
        brain->setFlag(Mem::HUNTED_RECENTLY, tag->getLong("HuntedRecentlyTtl"));
}

void EntityAbstractPiglin::resolvePendingAnger()
{
    // The player of a saved ANGRY_AT joins the world after the piglin loads.
    if (pendingAngryAt.empty())
        return;
    if (EntityPlayer *p = worldObj->getPlayerEntityByName(pendingAngryAt))
    {
        if (pendingAngryTtl > 0)
            brain->setEntity(Mem::ANGRY_AT, p, pendingAngryTtl);
        pendingAngryAt.clear();
    }
}

// ======================================================================
// Piglin
// ======================================================================

EntityPiglin::EntityPiglin(World *world)
    : EntityAbstractPiglin(world)
{
    // Entity.h: every concrete entity must run entityInit() first (C++ cannot
    // dispatch it from the base constructor). Without it the DataWatcher had no
    // ids and saving the chunk threw "invalid map<K, T> key" (red screen, 07-12).
    ensureEntityInit();
    texture = "/mob/piglin.png";
    // Piglin.createAttributes: MAX_HEALTH 16, MOVEMENT_SPEED 0.35, ATTACK_DAMAGE 5; xpReward 5.
    // health = max health (16) is set by ensureEntityInit() via applyEntityAttributes().
    experienceValue = 5;
    baseSpeed = 0.35f;
    attackDamage = 5.0f;

    // Piglin.MEMORY_TYPES / SENSOR_TYPES and PiglinAi.makeBrain.
    brain->registerMemories(
        {Mem::LOOK_TARGET, Mem::DOORS_TO_CLOSE, Mem::LIVING_ENTITIES, Mem::VISIBLE_LIVING_ENTITIES,
         Mem::NEAREST_VISIBLE_PLAYER, Mem::NEAREST_VISIBLE_TARGETABLE_PLAYER, Mem::NEAREST_VISIBLE_ADULT_PIGLINS,
         Mem::NEARBY_ADULT_PIGLINS, Mem::NEAREST_VISIBLE_WANTED_ITEM, Mem::HURT_BY, Mem::HURT_BY_ENTITY, Mem::WALK_TARGET,
         Mem::CANT_REACH_WALK_TARGET_SINCE, Mem::ATTACK_TARGET, Mem::ATTACK_COOLING_DOWN, Mem::INTERACTION_TARGET,
         Mem::PATH, Mem::ANGRY_AT, Mem::UNIVERSAL_ANGER, Mem::AVOID_TARGET, Mem::ADMIRING_ITEM,
         Mem::TIME_TRYING_TO_REACH_ADMIRE_ITEM, Mem::ADMIRING_DISABLED, Mem::DISABLE_WALK_TO_ADMIRE_ITEM,
         Mem::CELEBRATE_LOCATION, Mem::DANCING, Mem::HUNTED_RECENTLY, Mem::NEAREST_VISIBLE_BABY_HOGLIN,
         Mem::NEAREST_VISIBLE_NEMESIS, Mem::NEAREST_VISIBLE_ZOMBIFIED, Mem::RIDE_TARGET, Mem::VISIBLE_ADULT_PIGLIN_COUNT,
         Mem::VISIBLE_ADULT_HOGLIN_COUNT, Mem::NEAREST_VISIBLE_HUNTABLE_HOGLIN,
         Mem::NEAREST_TARGETABLE_PLAYER_NOT_WEARING_GOLD, Mem::NEAREST_PLAYER_HOLDING_WANTED_ITEM, Mem::ATE_RECENTLY,
         Mem::NEAREST_REPELLENT});
    brain->addSensor(new NearestLivingEntitySensor());
    brain->addSensor(new PlayerSensor());
    brain->addSensor(new NearestItemSensor());
    brain->addSensor(new HurtBySensor());
    brain->addSensor(new PiglinAi::PiglinSpecificSensor());
    PiglinAi::makeBrain(this, *brain);
}

void EntityPiglin::applyEntityAttributes()
{
    EntityAbstractPiglin::applyEntityAttributes();
    // Mojang 1.16.5 Piglin attributes: same max health the 1.5.2 port used.
    getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(16.0);
}

EntityPiglin::~EntityPiglin()
{
    for (ItemStack *&s : inventory)
    {
        delete s;
        s = nullptr;
    }
}

void EntityPiglin::entityInit()
{
    EntityAbstractPiglin::entityInit();
    dataWatcher->addObject(17, static_cast<byte_t>(0)); // DATA_BABY_ID
    dataWatcher->addObject(18, static_cast<byte_t>(0)); // DATA_IS_CHARGING_CROSSBOW
    dataWatcher->addObject(19, static_cast<byte_t>(0)); // DATA_IS_DANCING
}

int EntityPiglin::mobKind() const { return Mob1165::PIGLIN; }

bool EntityPiglin::baby() const { return dataWatcher->getWatchableObjectByte(17) != 0; }

void EntityPiglin::setBaby(bool b)
{
    // The baby speed modifier (+0.2 MULTIPLY_BASE) is read in movementSpeed.
    dataWatcher->updateObject(17, static_cast<byte_t>(b ? 1 : 0));
}

float EntityPiglin::movementSpeed() const
{
    const float base = baby() ? baseSpeed * 1.2f : baseSpeed;
    return base * const_cast<EntityPiglin *>(this)->getSpeedModifier();
}

bool EntityPiglin::isDancing() { return dataWatcher->getWatchableObjectByte(19) != 0; }
void EntityPiglin::setDancing(bool d) { dataWatcher->updateObject(19, static_cast<byte_t>(d ? 1 : 0)); }
bool EntityPiglin::isChargingCrossbow() { return dataWatcher->getWatchableObjectByte(18) != 0; }
void EntityPiglin::setChargingCrossbow(bool c) { dataWatcher->updateObject(18, static_cast<byte_t>(c ? 1 : 0)); }

bool EntityPiglin::canFireProjectileWeapon(Item *item) const
{
    return item != nullptr && item == Mojang1165Items::crossbow;
}

EntityAbstractPiglin::ArmPose EntityPiglin::getArmPose()
{
    if (isDancing())
        return DANCING;
    if (PiglinAi::isLoved(offhandItem()))
        return ADMIRING_ITEM;
    if (isAggressive() && isHoldingMeleeWeapon())
        return ATTACKING_WITH_MELEE_WEAPON;
    if (isChargingCrossbow())
        return CROSSBOW_CHARGE;
    return isAggressive() && isHoldingItem(Mojang1165Items::crossbow) ? CROSSBOW_HOLD : DEFAULT;
}

void EntityPiglin::initCreature()
{
    // from Mojang 1.16.5 Piglin.finalizeSpawn (natural or egg spawn, never a
    // structure here): 20 % baby (level random), else an adult gets a
    // crossbow or a golden sword (this.random); then PiglinAi.initMemories,
    // 10 % per golden armour piece and the spawn enchantments. Mob.finalizeSpawn's
    // follow-range bonus and left-handedness are not modelled (fixed 16-block
    // navigator, right-handed renderer).
    if (worldObj->rand.nextFloat() < 0.2f)
        setBaby(true);
    else if (!isChild())
        setItemSlot(MAINHAND, (double)getRNG().nextFloat() < 0.5 && Mojang1165Items::crossbow != nullptr
                                  ? new ItemStack(Mojang1165Items::crossbow)
                                  : new ItemStack(Item::swordGold));
    PiglinAi::initMemories(this);
    if (!isChild())
    {
        Item *armor[4] = {Item::helmetGold, Item::plateGold, Item::legsGold, Item::bootsGold};
        const int slots[4] = {HEAD, CHEST, LEGS, FEET};
        for (int i = 0; i < 4; ++i)
            if (worldObj->rand.nextFloat() < 0.1f)
                setItemSlot(slots[i], new ItemStack(armor[i]));
    }
    populateDefaultEquipmentEnchantments();
}

bool EntityPiglin::interact(EntityPlayer *player)
{
    // Piglin.mobInteract on the server: PiglinAi.mobInteract.
    if (worldObj->multiplayerWorld || player == nullptr)
        return false;
    return PiglinAi::mobInteract(this, player);
}

bool EntityPiglin::attackEntityFrom(Entity *entity, float damage)
{
    if (entity == nullptr)
        return EntityAbstractPiglin::attackEntityFrom(entity, damage);
    DamageSource source = entity->isPlayer() ? DamageSource::causePlayerDamage(static_cast<EntityPlayer *>(entity))
                                             : DamageSource::causeMobDamage(EntityLivingBase::asLivingBase(entity));
    return attackEntityFrom(source, damage);
}

bool EntityPiglin::attackEntityFrom(const DamageSource &source, float damage)
{
    // from Mojang 1.16.5 Piglin.hurt.
    const bool hurt = EntityAbstractPiglin::attackEntityFrom(source, damage);
    if (worldObj->multiplayerWorld)
        return false;
    if (hurt)
    {
        lastHurtStamp = ticksExisted;
        lastHurtById = source.getEntity() != nullptr ? source.getEntity()->entityId : -1;
    }
    EntityLivingBase *attacker = EntityLivingBase::asLivingBase(source.getEntity());
    if (hurt && attacker != nullptr)
        PiglinAi::wasHurtBy(this, attacker);
    return hurt;
}

bool EntityPiglin::wantsToPickUp(ItemStack *stack)
{
    // Piglin.wantsToPickUp: mobGriefing && canPickUpLoot && PiglinAi.wantsToPickup.
    return mobGriefing(worldObj) && PiglinAi::wantsToPickup(this, stack);
}

bool EntityPiglin::canReplaceCurrentItem(ItemStack *candidate)
{
    return canReplaceCurrentItem(candidate, equipment[equipmentSlotForItem(candidate)]);
}

bool EntityPiglin::canReplaceCurrentItem(ItemStack *candidate, ItemStack *current)
{
    // from Mojang 1.16.5 Piglin.canReplaceCurrentItem.
    const bool candidateLoved = PiglinAi::isLoved(candidate) || stackIs(candidate, Mojang1165Items::crossbow);
    const bool currentLoved = PiglinAi::isLoved(current) || stackIs(current, Mojang1165Items::crossbow);
    if (candidateLoved && !currentLoved)
        return true;
    if (!candidateLoved && currentLoved)
        return false;
    if (isAdult() && !stackIs(candidate, Mojang1165Items::crossbow) && stackIs(current, Mojang1165Items::crossbow))
        return false;
    return EntityAbstractPiglin::canReplaceCurrentItem(candidate, current);
}

void EntityPiglin::holdInMainHand(ItemStack *stack) { setItemSlotAndDropWhenKilled(MAINHAND, stack); }

void EntityPiglin::holdInOffHand(ItemStack *stack)
{
    // Gold ingots in the off hand drop for sure but do not make the piglin persistent.
    if (PiglinAi::isBarterCurrency(stack))
    {
        setItemSlot(OFFHAND, stack);
        setGuaranteedDrop(OFFHAND);
    }
    else
    {
        setItemSlotAndDropWhenKilled(OFFHAND, stack);
    }
}

bool EntityPiglin::canAddToInventory(ItemStack *stack)
{
    // SimpleContainer.canAddItem.
    for (ItemStack *s : inventory)
        if (isEmpty(s) || (s->itemID == stack->itemID && s->getItemDamage() == stack->getItemDamage() &&
                           ItemStack::areItemStackTagsEqual(s, stack) && s->stackSize < s->getMaxStackSize()))
            return true;
    return false;
}

ItemStack *EntityPiglin::addToInventory(ItemStack *stack)
{
    // SimpleContainer.addItem: fill same stacks, then the first empty slot;
    // returns the remainder (owned by the caller), nullptr when all fit.
    if (isEmpty(stack))
    {
        delete stack;
        return nullptr;
    }
    for (ItemStack *&s : inventory)
    {
        if (!isEmpty(s) && s->itemID == stack->itemID && s->getItemDamage() == stack->getItemDamage() &&
            ItemStack::areItemStackTagsEqual(s, stack))
        {
            const int max = std::min(64, s->getMaxStackSize());
            const int n = std::min(stack->stackSize, max - s->stackSize);
            if (n > 0)
            {
                s->stackSize += n;
                stack->stackSize -= n;
                if (stack->stackSize <= 0)
                {
                    delete stack;
                    return nullptr;
                }
            }
        }
    }
    for (ItemStack *&s : inventory)
        if (isEmpty(s))
        {
            delete s;
            s = stack;
            return nullptr;
        }
    return stack;
}

void EntityPiglin::pickUpItem(EntityItem *item)
{
    // Piglin.pickUpItem: onItemPickup + PiglinAi.pickUpItem.
    onItemPickupFx(item);
    PiglinAi::pickUpItem(this, item);
}

void EntityPiglin::startUsingCrossbow()
{
    // LivingEntity.startUsingItem(crossbow hand): CrossbowItem.use for an
    // uncharged crossbow (Monster.getProjectile always has an arrow).
    ItemStack *s = equipment[MAINHAND];
    if (!ItemCrossbow::isCrossbow(s) || ItemCrossbow::isCharged(s))
        return;
    usingItem = true;
    useItemRemaining = ItemCrossbow::getChargeDuration(s) + 3;
}

int EntityPiglin::ticksUsingItem() const
{
    ItemStack *s = equipment[MAINHAND];
    return usingItem && s != nullptr ? ItemCrossbow::getChargeDuration(s) + 3 - useItemRemaining : 0;
}

void EntityPiglin::releaseUsingItem()
{
    ItemStack *s = equipment[MAINHAND];
    if (usingItem && ItemCrossbow::isCrossbow(s))
        ItemCrossbow::mobReleaseUsing(this, s, ticksUsingItem());
    stopUsingItem();
}

void EntityPiglin::stopUsingItem()
{
    usingItem = false;
    useItemRemaining = 0;
}

void EntityPiglin::updateUsingItem()
{
    // LivingEntity.updatingUsingItem: onUseTick, then completeUsingItem at 0
    // (CrossbowItem.finishUsingItem keeps the stack; releaseUsing is not called).
    if (!usingItem)
        return;
    ItemStack *s = equipment[MAINHAND];
    if (!ItemCrossbow::isCrossbow(s))
    {
        stopUsingItem();
        return;
    }
    ItemCrossbow::mobOnUseTick(this, s, ticksUsingItem());
    if (--useItemRemaining <= 0)
        stopUsingItem();
}

void EntityPiglin::performRangedAttack(EntityLivingBase *target)
{
    // Piglin.performRangedAttack -> CrossbowAttackMob.performCrossbowAttack(this, 1.6F),
    // inaccuracy 14 - difficulty * 4; onCrossbowAttackPerformed resets noActionTime.
    ItemStack *s = equipment[MAINHAND];
    if (isHoldingItem(Mojang1165Items::crossbow) && ItemCrossbow::isCrossbow(s))
    {
        ItemCrossbow::mobPerformShooting(this, target, s, 1.6f, (float)(14 - worldObj->difficultySetting * 4));
        if (s->stackSize <= 0)
            setItemSlot(MAINHAND, nullptr);
    }
    entityAge = 0;
}

void EntityPiglin::setCrossbowCharged(bool charged)
{
    ItemStack *s = equipment[MAINHAND];
    if (ItemCrossbow::isCrossbow(s))
        ItemCrossbow::setCharged(s, charged);
}

void EntityPiglin::onUpdate()
{
    // onSyncedDataUpdated(DATA_BABY_ID) -> refreshDimensions (scale 0.5).
    const bool b = baby();
    if (b != lastSizeBaby)
    {
        lastSizeBaby = b;
        const float s = b ? 0.5f : 1.0f;
        setSize(0.6f * s, 1.95f * s);
        setPosition(posX, posY, posZ);
    }
    if (!worldObj->multiplayerWorld)
        updateUsingItem();
    // Piglin.shouldDespawnInPeaceful() is false: skip EntityMob::onUpdate's
    // peaceful removal.
    EntityCreature::onUpdate();
}

bool EntityPiglin::startRidingEntity(Entity *vehicle)
{
    // Piglin.startRiding: a baby going for a hoglin climbs onto the top of a
    // stack of at most 3 (getTopPassenger).
    if (isChild() && asHoglin(vehicle) != nullptr)
    {
        Entity *top = vehicle;
        for (int n = 3; n != 1 && top->riddenByEntity != nullptr; --n)
            top = top->riddenByEntity;
        vehicle = top;
    }
    return BrainMob::startRidingEntity(vehicle);
}

void EntityPiglin::onLivingUpdate() { EntityAbstractPiglin::onLivingUpdate(); }

void EntityPiglin::customServerAiStep()
{
    // from Mojang 1.16.5 Piglin.customServerAiStep.
    resolvePendingAnger();
    brain->tick(gameTime(worldObj));
    PiglinAi::updateActivity(this);
    EntityAbstractPiglin::customServerAiStep();
}

void EntityPiglin::finishConversion()
{
    // Piglin.finishConversion: cancelAdmiring, drop the inventory, then convert.
    PiglinAi::cancelAdmiring(this);
    for (ItemStack *&s : inventory)
    {
        spawnStack(s);
        s = nullptr;
    }
    EntityAbstractPiglin::finishConversion();
}

void EntityPiglin::dropFewItems(bool recentlyHit, int_t looting)
{
    // Piglin.dropCustomDeathLoot: equipment, then the whole inventory.
    EntityAbstractPiglin::dropFewItems(recentlyHit, looting);
    for (ItemStack *&s : inventory)
    {
        spawnStack(s);
        s = nullptr;
    }
}

jstring EntityPiglin::getLivingSound()
{
    if (worldObj->multiplayerWorld)
        return "";
    const char *s = PiglinAi::getSoundForCurrentActivity(this);
    return s != nullptr ? s : "";
}

void EntityPiglin::writeEntityToNBT(NBTTagCompound *tag)
{
    EntityAbstractPiglin::writeEntityToNBT(tag);
    if (baby())
        tag->setBoolean("IsBaby", true);
    if (cannotHunt)
        tag->setBoolean("CannotHunt", true);
    // SimpleContainer.createTag: the non-empty stacks in order.
    NBTTagList *list = new NBTTagList();
    for (ItemStack *s : inventory)
        if (!isEmpty(s))
            list->appendTag(stackTag(s));
    tag->setTag("Inventory", list);
}

void EntityPiglin::readEntityFromNBT(NBTTagCompound *tag)
{
    EntityAbstractPiglin::readEntityFromNBT(tag);
    setBaby(tag->getBoolean("IsBaby"));
    setCannotHunt(tag->getBoolean("CannotHunt"));
    for (ItemStack *&s : inventory)
    {
        delete s;
        s = nullptr;
    }
    NBTTagList *list = tag->getTagList("Inventory");
    for (int i = 0; list != nullptr && i < list->tagCount(); ++i)
        if (ItemStack *s = stackFromTag(dynamic_cast<NBTTagCompound *>(list->tagAt(i))))
        {
            if (ItemStack *rest = addToInventory(s))
                delete rest;
        }
}
