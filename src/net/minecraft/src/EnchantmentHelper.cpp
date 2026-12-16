#include "EnchantmentHelper.h"

#include "java/Arithmetic.h"
#include <algorithm>
#include <cstdint>

#include "DamageSource.h"
#include "Enchantment.h"
#include "EnchantmentModifierDamage.h"
#include "EnchantmentModifierLiving.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "EnumEnchantmentType.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemEnchantedBook.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "WeightedRandom.h"
#include "NewFeature1165Items.h"
#include "ItemCrossbow.h"
#include "java/Random.h"

namespace
{
Random gEnchantmentRand;

void applyEnchantmentModifier(IEnchantmentModifier &modifier, ItemStack *stack)
{
    if (stack == nullptr)
        return;
    NBTTagList *list = stack->getEnchantmentTagList();
    if (list == nullptr)
        return;
    for (int i = 0; i < list->tagCount(); ++i)
    {
        NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(list->tagAt(i));
        if (tag == nullptr)
            continue;
        const int id = tag->getShort("id");
        const int level = tag->getShort("lvl");
        if (id >= 0 && id < 256 && Enchantment::enchantmentsList[id] != nullptr)
            modifier.calculateModifier(Enchantment::enchantmentsList[id], level);
    }
}


std::uint32_t javaHashMapHash(std::uint32_t hash)
{
    hash ^= (hash >> 20) ^ (hash >> 12);
    return hash ^ (hash >> 7) ^ (hash >> 4);
}

void reorderLikeJavaIntegerHashMap(std::vector<EnchantmentData> &data)
{
    if (data.size() <= 1)
        return;

    // Minecraft 1.2.5 used java.util.HashMap with the default capacity/load
    // factor. Iteration walks table buckets from low to high and each bucket's
    // linked list from head to tail. New entries are inserted at the head; the
    // JDK 6 transfer routine also reverses chains while resizing. Enchantment
    // selection consumes Random through WeightedRandom over map.values(), so
    // preserving this order is required for deterministic Java-equivalent
    // enchantment results.
    std::size_t capacity = 16;
    std::size_t threshold = 12;
    std::size_t size = 0;
    std::vector<std::vector<std::size_t>> buckets(capacity);

    auto transfer = [&](std::size_t newCapacity)
    {
        std::vector<std::vector<std::size_t>> next(newCapacity);
        for (const auto &bucket : buckets)
        {
            for (std::size_t dataIndex : bucket)
            {
                const std::uint32_t key = static_cast<std::uint32_t>(data[dataIndex].enchantmentobj->effectId);
                const std::size_t bucketIndex = javaHashMapHash(key) & (newCapacity - 1u);
                next[bucketIndex].insert(next[bucketIndex].begin(), dataIndex);
            }
        }
        buckets.swap(next);
        capacity = newCapacity;
        threshold = capacity * 3u / 4u;
    };

    for (std::size_t dataIndex = 0; dataIndex < data.size(); ++dataIndex)
    {
        const std::uint32_t key = static_cast<std::uint32_t>(data[dataIndex].enchantmentobj->effectId);
        const std::size_t bucketIndex = javaHashMapHash(key) & (capacity - 1u);
        buckets[bucketIndex].insert(buckets[bucketIndex].begin(), dataIndex);
        const std::size_t previousSize = size++;
        if (previousSize >= threshold)
            transfer(capacity * 2u);
    }

    std::vector<EnchantmentData> ordered;
    ordered.reserve(data.size());
    for (const auto &bucket : buckets)
    {
        for (std::size_t dataIndex : bucket)
            ordered.push_back(data[dataIndex]);
    }
    data.swap(ordered);
}

EnchantmentData *chooseWeighted(Random &random, std::vector<EnchantmentData> &data)
{
    std::vector<WeightedRandomChoice *> choices;
    choices.reserve(data.size());
    for (EnchantmentData &entry : data)
        choices.push_back(&entry);
    return static_cast<EnchantmentData *>(WeightedRandom::getRandomItem(random, choices));
}
}

int EnchantmentHelper::getEnchantmentLevel(int effectId, ItemStack *stack)
{
    if (stack == nullptr)
        return 0;
    NBTTagList *list = stack->getEnchantmentTagList();
    if (list == nullptr)
        return 0;
    for (int i = 0; i < list->tagCount(); ++i)
    {
        NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(list->tagAt(i));
        if (tag != nullptr && tag->getShort("id") == effectId)
            return tag->getShort("lvl");
    }
    return 0;
}

int EnchantmentHelper::getMaxEnchantmentLevel(int effectId, ItemStack **stacks, int count)
{
    int maximum = 0;
    for (int i = 0; i < count; ++i)
        maximum = std::max(maximum, getEnchantmentLevel(effectId, stacks[i]));
    return maximum;
}

int EnchantmentHelper::getEnchantmentModifierDamage(InventoryPlayer *inventory, const DamageSource &source)
{
    if (inventory == nullptr)
        return 0;
    return getEnchantmentModifierDamage(inventory->armorInventory, 4, source);
}

int EnchantmentHelper::getEnchantmentModifierDamage(ItemStack *const *stacks, int count, const DamageSource &source)
{
    if (stacks == nullptr || count <= 0)
        return 0;
    EnchantmentModifierDamage modifier;
    modifier.damageSource = &source;
    for (int i = 0; i < count; ++i)
        applyEnchantmentModifier(modifier, stacks[i]);
    modifier.damageModifier = std::min(modifier.damageModifier, 25);
    return ((modifier.damageModifier + 1) >> 1) + gEnchantmentRand.nextInt((modifier.damageModifier >> 1) + 1);
}

int EnchantmentHelper::getEnchantmentModifierLiving(InventoryPlayer *inventory, EntityLivingBase *living)
{
    if (inventory == nullptr)
        return 0;
    EnchantmentModifierLiving modifier;
    modifier.entityLiving = living;
    applyEnchantmentModifier(modifier, inventory->getCurrentItem());
    return modifier.livingModifier > 0 ? 1 + gEnchantmentRand.nextInt(modifier.livingModifier) : 0;
}

int EnchantmentHelper::getEnchantmentModifierLiving(EntityLivingBase *attacker, EntityLivingBase *target)
{
    if (attacker == nullptr)
        return 0;
    EnchantmentModifierLiving modifier;
    modifier.entityLiving = target;
    applyEnchantmentModifier(modifier, attacker->getHeldItem());
    return modifier.livingModifier > 0 ? 1 + gEnchantmentRand.nextInt(modifier.livingModifier) : 0;
}

int EnchantmentHelper::getKnockbackModifier(InventoryPlayer *inventory, EntityLivingBase *) { return inventory != nullptr && Enchantment::knockback != nullptr ? getEnchantmentLevel(Enchantment::knockback->effectId, inventory->getCurrentItem()) : 0; }
int EnchantmentHelper::getKnockbackModifier(EntityLivingBase *attacker, EntityLivingBase *) { return attacker != nullptr && Enchantment::knockback != nullptr ? getEnchantmentLevel(Enchantment::knockback->effectId, attacker->getHeldItem()) : 0; }
int EnchantmentHelper::getFireAspectModifier(InventoryPlayer *inventory, EntityLivingBase *) { return inventory != nullptr && Enchantment::fireAspect != nullptr ? getEnchantmentLevel(Enchantment::fireAspect->effectId, inventory->getCurrentItem()) : 0; }
int EnchantmentHelper::getFireAspectModifier(EntityLivingBase *attacker) { return attacker != nullptr && Enchantment::fireAspect != nullptr ? getEnchantmentLevel(Enchantment::fireAspect->effectId, attacker->getHeldItem()) : 0; }
int EnchantmentHelper::getRespiration(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::respiration != nullptr ? getMaxEnchantmentLevel(Enchantment::respiration->effectId, inventory->armorInventory, 4) : 0; }
int EnchantmentHelper::getEfficiencyModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::efficiency != nullptr ? getEnchantmentLevel(Enchantment::efficiency->effectId, inventory->getCurrentItem()) : 0; }
int EnchantmentHelper::getUnbreakingModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::unbreaking != nullptr ? getEnchantmentLevel(Enchantment::unbreaking->effectId, inventory->getCurrentItem()) : 0; }
bool EnchantmentHelper::getSilkTouchModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::silkTouch != nullptr && getEnchantmentLevel(Enchantment::silkTouch->effectId, inventory->getCurrentItem()) > 0; }
int EnchantmentHelper::getFortuneModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::fortune != nullptr ? getEnchantmentLevel(Enchantment::fortune->effectId, inventory->getCurrentItem()) : 0; }
int EnchantmentHelper::getLootingModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::looting != nullptr ? getEnchantmentLevel(Enchantment::looting->effectId, inventory->getCurrentItem()) : 0; }
bool EnchantmentHelper::getAquaAffinityModifier(InventoryPlayer *inventory) { return inventory != nullptr && Enchantment::aquaAffinity != nullptr && getMaxEnchantmentLevel(Enchantment::aquaAffinity->effectId, inventory->armorInventory, 4) > 0; }

int EnchantmentHelper::getLastActiveItems(Entity *entity, ItemStack **out)
{
    if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(entity))
    {
        if (player->inventory == nullptr)
            return 0;
        for (int i = 0; i < 4; ++i)
            out[i] = player->inventory->armorInventory[i];
        return 4;
    }
    if (EntityLivingBase *living = dynamic_cast<EntityLivingBase *>(entity))
    {
        // Java 1.5.2 EntityLivingBase.getLastActiveItems(): all 5 equipment slots (0=hand, 1..4=armor).
        for (int i = 0; i < 5; ++i)
            out[i] = living->getCurrentItemOrArmor(i);
        return 5;
    }
    return 0;
}

int EnchantmentHelper::getMaxEnchantmentLevel(int effectId, Entity *entity)
{
    ItemStack *items[5] = { nullptr };
    const int count = getLastActiveItems(entity, items);
    return getMaxEnchantmentLevel(effectId, items, count);
}

int EnchantmentHelper::func_92098_i(EntityLivingBase *living)
{
    return Enchantment::thorns != nullptr ? getMaxEnchantmentLevel(Enchantment::thorns->effectId, living) : 0;
}

int EnchantmentHelper::getRespiration(EntityLivingBase *living)
{
    return Enchantment::respiration != nullptr ? getMaxEnchantmentLevel(Enchantment::respiration->effectId, living) : 0;
}

ItemStack *EnchantmentHelper::func_92099_a(Enchantment *enchantment, EntityLivingBase *living)
{
    if (enchantment == nullptr)
        return nullptr;
    ItemStack *items[5] = { nullptr };
    const int count = getLastActiveItems(living, items);
    for (int i = 0; i < count; ++i)
    {
        if (items[i] != nullptr && getEnchantmentLevel(enchantment->effectId, items[i]) > 0)
            return items[i];
    }
    return nullptr;
}

int EnchantmentHelper::calcItemStackEnchantability(Random &random, int slot, int bookshelves, ItemStack *stack)
{
    // Java 1.5.2.
    if (stack == nullptr || stack->getItem() == nullptr)
        return 0;
    const int itemEnchantability = stack->getItem()->getItemEnchantability();
    if (itemEnchantability <= 0)
        return 0;
    if (bookshelves > 15)
        bookshelves = 15;
    const int value = random.nextInt(8) + 1 + (bookshelves >> 1) + random.nextInt(bookshelves + 1);
    if (slot == 0) return std::max(value / 3, 1);
    if (slot == 1) return value * 2 / 3 + 1;
    return std::max(value, bookshelves * 2);
}

void EnchantmentHelper::addRandomEnchantment(Random &random, ItemStack *stack, int level)
{
    if (stack == nullptr)
        return;
    std::vector<EnchantmentData> list = buildEnchantmentList(random, stack, level);
    // Java 1.5.2: a plain book turns into an enchanted book holding the enchantments.
    const bool isBook = Item::book != nullptr && stack->itemID == Item::book->shiftedIndex;
    ItemEnchantedBook *enchantedBook = dynamic_cast<ItemEnchantedBook *>(Item::enchantedBook);
    if (isBook && enchantedBook != nullptr)
        stack->itemID = enchantedBook->shiftedIndex;
    for (const EnchantmentData &entry : list)
    {
        if (isBook && enchantedBook != nullptr)
            enchantedBook->func_92115_a(stack, entry);
        else
            stack->addEnchantment(entry.enchantmentobj, entry.enchantmentLevel);
    }
}

std::vector<EnchantmentData> EnchantmentHelper::buildEnchantmentList(Random &random, ItemStack *stack, int level)
{
    std::vector<EnchantmentData> result;
    if (stack == nullptr || stack->getItem() == nullptr)
        return result;
    int itemEnchantability = stack->getItem()->getItemEnchantability();
    if (itemEnchantability <= 0)
        return result;

    // Java 1.5.2 (1.2.5 used the full enchantability and a 0.25 spread).
    itemEnchantability /= 2;
    itemEnchantability = 1 + random.nextInt((itemEnchantability >> 1) + 1) + random.nextInt((itemEnchantability >> 1) + 1);
    int adjusted = itemEnchantability + level;
    const float variance = (random.nextFloat() + random.nextFloat() - 1.0f) * 0.15f;
    adjusted = JavaArithmetic::floatToInt(static_cast<float>(adjusted) * (1.0f + variance) + 0.5f);
    if (adjusted < 1)
        adjusted = 1;

    std::vector<EnchantmentData> candidates = mapEnchantmentData(adjusted, stack);
    if (candidates.empty())
        return result;

    EnchantmentData *selected = chooseWeighted(random, candidates);
    if (selected == nullptr)
        return result;
    result.push_back(*selected);

    for (int threshold = adjusted; random.nextInt(50) <= threshold; threshold >>= 1)
    {
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&result](const EnchantmentData &candidate) {
            for (const EnchantmentData &existing : result)
            {
                if (!existing.enchantmentobj->canApplyTogether(candidate.enchantmentobj))
                    return true;
            }
            return false;
        }), candidates.end());
        if (!candidates.empty())
        {
            selected = chooseWeighted(random, candidates);
            if (selected != nullptr)
                result.push_back(*selected);
        }
    }
    return result;
}

std::vector<EnchantmentData> EnchantmentHelper::mapEnchantmentData(int enchantability, ItemStack *stack)
{
    std::vector<EnchantmentData> result;
    Item *item = stack != nullptr ? stack->getItem() : nullptr;
    if (item == nullptr)
        return result;
    // Java 1.5.2: a book accepts every enchantment.
    const bool isBook = Item::book != nullptr && stack->itemID == Item::book->shiftedIndex;
    for (Enchantment *enchantment : Enchantment::enchantmentsList)
    {
        // from Mojang 1.16.5 Enchantments.UNBREAKING (EnchantmentCategory.BREAKABLE):
        // the table offers it for the crossbow too (1.5.2 items keep the 1.5.2 rule).
        const bool crossbowUnbreaking = enchantment != nullptr && enchantment == Enchantment::unbreaking &&
            dynamic_cast<ItemCrossbow *>(item) != nullptr;
        if (enchantment == nullptr ||
            (!EnumEnchantmentTypeHelper::canEnchantItem(enchantment->type, item) && !isBook && !crossbowUnbreaking))
            continue;
        // from Mojang 1.16.5 EnchantmentHelper.getAvailableEnchantmentResults:
        // no treasure enchantment (soul speed); and the 1.16.5 ones only in
        // NewFeatures worlds, so 1.5.2 worlds enchant exactly as before.
        if (Mojang1165Enchantments::isTreasureOnly(enchantment) ||
            !Mojang1165Enchantments::allowedInCurrentWorld(enchantment))
            continue;

        int selectedLevel = 0;
        for (int level = enchantment->getMinLevel(); level <= enchantment->getMaxLevel(); ++level)
        {
            if (enchantability >= enchantment->getMinEnchantability(level) && enchantability <= enchantment->getMaxEnchantability(level))
                selectedLevel = level;
        }
        if (selectedLevel > 0)
            result.emplace_back(enchantment, selectedLevel);
    }
    reorderLikeJavaIntegerHashMap(result);
    return result;
}

std::map<int, int> EnchantmentHelper::getEnchantments(ItemStack *stack)
{
    std::map<int, int> result;
    if (stack == nullptr)
        return result;

    NBTTagList *tagList = nullptr;
    if (Item::enchantedBook != nullptr && stack->itemID == Item::enchantedBook->itemID)
    {
        ItemEnchantedBook *enchantedBookItem = dynamic_cast<ItemEnchantedBook *>(Item::enchantedBook);
        if (enchantedBookItem != nullptr)
            tagList = enchantedBookItem->func_92110_g(stack);
    }
    else
    {
        tagList = stack->getEnchantmentTagList();
    }

    if (tagList != nullptr)
    {
        for (int_t i = 0; i < tagList->tagCount(); ++i)
        {
            NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(tagList->tagAt(i));
            if (tag != nullptr)
            {
                short_t id = tag->getShort("id");
                short_t lvl = tag->getShort("lvl");
                result[static_cast<int>(id)] = static_cast<int>(lvl);
            }
        }
    }
    return result;
}

void EnchantmentHelper::setEnchantments(const std::map<int, int> &enchMap, ItemStack *stack)
{
    if (stack == nullptr)
        return;

    NBTTagList *tagList = new NBTTagList();
    ItemEnchantedBook *enchantedBookItem = nullptr;
    if (Item::enchantedBook != nullptr && stack->itemID == Item::enchantedBook->itemID)
    {
        enchantedBookItem = dynamic_cast<ItemEnchantedBook *>(Item::enchantedBook);
    }

    for (const auto &pair : enchMap)
    {
        NBTTagCompound *entry = new NBTTagCompound();
        entry->setShort("id", static_cast<short_t>(pair.first));
        entry->setShort("lvl", static_cast<short_t>(pair.second));
        tagList->appendTag(entry);
        if (enchantedBookItem != nullptr && pair.first >= 0 && pair.first < 256 && Enchantment::enchantmentsList[pair.first] != nullptr)
        {
            enchantedBookItem->func_92115_a(stack, EnchantmentData(Enchantment::enchantmentsList[pair.first], pair.second));
        }
    }

    if (tagList->tagCount() > 0)
    {
        if (enchantedBookItem == nullptr)
        {
            stack->setTagInfo("ench", tagList);
        }
        else
        {
            delete tagList;
        }
    }
    else
    {
        delete tagList;
        if (stack->hasTagCompound())
        {
            stack->getTagCompound()->removeTag("ench");
        }
    }
}
