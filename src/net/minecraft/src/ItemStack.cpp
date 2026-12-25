#include "ItemStack.h"
#include "Item.h"
#include "Block.h"
#include "EntityPlayer.h"
#include "EntityLivingBase.h"
#include "EntityLiving.h"
#include "SharedMonsterAttributes.h"
#include "World.h"
#include "StatList.h"
#include "StatCollector.h"
#include <cstdio>
#include <sstream>
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "NewFeatures.h"
#include "Enchantment.h"
#include "EnchantmentHelper.h"
#include "EnchantmentDurability.h"
#include "java/Random.h"
#include "java/Arithmetic.h"

namespace
{
bool areTagCompoundsEqual(const NBTTagCompound* left, const NBTTagCompound* right)
{
    if (left == right) return true;
    if (left == nullptr || right == nullptr) return false;
    std::ostringstream leftStream(std::ios::binary);
    std::ostringstream rightStream(std::ios::binary);
    NBTBase::writeTag(const_cast<NBTTagCompound*>(left), leftStream);
    NBTBase::writeTag(const_cast<NBTTagCompound*>(right), rightStream);
    return leftStream.str() == rightStream.str();
}
}

ItemStack::ItemStack(Block* block) : ItemStack(block, 1) {}
ItemStack::ItemStack(Block* block, int i) : ItemStack(block->blockID, i, 0) {}
ItemStack::ItemStack(Block* block, int i, int j) : ItemStack(block->blockID, i, j) {}
ItemStack::ItemStack(Item* item) : ItemStack(item, 1) {}
ItemStack::ItemStack(Item* item, int i) : ItemStack(item->shiftedIndex, i, 0) {}
ItemStack::ItemStack(Item* item, int i, int j) : ItemStack(item->shiftedIndex, i, j) {}

ItemStack::ItemStack(int i, int j, int k) {
    stackSize = 0;
    itemID = i;
    stackSize = j;
    itemDamage = k;
    animationsToGo = 0;
}

ItemStack::ItemStack(NBTTagCompound* nbttagcompound) {
    stackSize = 0;
    itemID = 0;
    itemDamage = 0;
    animationsToGo = 0;
    readFromNBT(nbttagcompound);
}

ItemStack::~ItemStack() {
    delete stackTagCompound;
    stackTagCompound = nullptr;
}

ItemStack* ItemStack::loadItemStackFromNBT(NBTTagCompound* nbt) {
    if (nbt == nullptr) {
        return nullptr;
    }

    ItemStack* stack = new ItemStack(nbt);
    if (stack->getItem() == nullptr) {
        delete stack;
        return nullptr;
    }
    return stack;
}


bool ItemStack::isValidItemID(int id) {
    return id >= 0 && id < Item::ITEM_LIST_SIZE && Item::itemsList[id] != nullptr;
}

bool ItemStack::isValid() const {
    return stackSize > 0 && isValidItemID(itemID);
}

ItemStack* ItemStack::splitStack(int i) {
    ItemStack* result = new ItemStack(itemID, i, itemDamage);
    if (stackTagCompound != nullptr)
        result->stackTagCompound = static_cast<NBTTagCompound*>(stackTagCompound->copy());
    result->animationsToGo = animationsToGo;
    stackSize -= i;
    return result;
}

Item* ItemStack::getItem() {
    return isValidItemID(itemID) ? Item::itemsList[itemID] : nullptr;
}

int ItemStack::getIconIndex() {
    Item* item = getItem();
    return item ? item->getIconIndex(this) : 0;
}

bool ItemStack::useItem(EntityPlayer* entityplayer, World* world, int i, int j, int k, int l) {
    Item* item = getItem();
    if (!item) return false;
    bool flag = item->onItemUse(this, entityplayer, world, i, j, k, l);
    if (flag && itemID >= 0) {
        entityplayer->addStat(StatList::useItemStatArray[itemID], 1);
    }
    return flag;
}

float ItemStack::getStrVsBlock(Block* block) {
    Item* item = getItem();
    return item ? item->getStrVsBlock(this, block) : 1.0f;
}

ItemStack* ItemStack::useItemRightClick(World* world, EntityPlayer* entityplayer) {
    Item* item = getItem();
    return item ? item->onItemRightClick(this, world, entityplayer) : this;
}

ItemStack* ItemStack::onFoodEaten(World* world, EntityPlayer* entityplayer) {
    Item* item = getItem();
    return item ? item->onFoodEaten(this, world, entityplayer) : this;
}

int ItemStack::getMaxItemUseDuration() {
    Item* item = getItem();
    return item ? item->getMaxItemUseDuration(this) : 0;
}

EnumAction ItemStack::getItemUseAction() {
    Item* item = getItem();
    return item ? item->getItemUseAction(this) : EnumAction::none;
}

void ItemStack::onPlayerStoppedUsing(World* world, EntityPlayer* entityplayer, int timeLeft) {
    Item* item = getItem();
    if (item != nullptr)
        item->onPlayerStoppedUsing(this, world, entityplayer, timeLeft);
}

NBTTagCompound* ItemStack::writeToNBT(NBTTagCompound* nbttagcompound) {
    nbttagcompound->setShort("id", (short)itemID);
    nbttagcompound->setByte("Count", (char)stackSize);
    nbttagcompound->setShort("Damage", (short)itemDamage);
    if (stackTagCompound != nullptr)
        nbttagcompound->setTag("tag", stackTagCompound->copy());
    return nbttagcompound;
}

void ItemStack::readFromNBT(NBTTagCompound* nbttagcompound) {
    itemID = nbttagcompound->getShort("id");
    stackSize = nbttagcompound->getByte("Count");
    itemDamage = nbttagcompound->getShort("Damage");
    // 1.6.4: chests and inventories saved by the 1.5.2 build may hold the
    // NewFeatures terracotta / hay / coal block items; give the Java ones.
    const int java164 = NewFeatures::java164Replacement(itemID);
    if (java164 >= 0) {
        itemID = java164 >> 4;
        itemDamage = java164 & 0xf;
    } else if (itemID >= NewFeatures::STAIR_DISPLAY_FIRST_ID &&
               itemID < NewFeatures::STAIR_DISPLAY_FIRST_ID + NewFeatures::STAIR_DISPLAY_COUNT) {
        // 1.7.10: NewFeatures acacia/dark oak stairs items -> Java 163/164.
        const int stairJava = NewFeatures::java164ForStairItem(itemID, itemDamage);
        if (stairJava >= 0) {
            itemID = stairJava >> 4;
            itemDamage = 0;
        }
    }
    delete stackTagCompound;
    stackTagCompound = nullptr;
    if (nbttagcompound->hasKey("tag")) {
        NBTTagCompound* tag = nbttagcompound->getCompoundTag("tag");
        stackTagCompound = static_cast<NBTTagCompound*>(tag->copy());
    }
}

int ItemStack::getMaxStackSize() {
    Item* item = getItem();
    return item ? item->getItemStackLimit() : 64;
}

bool ItemStack::isStackable() {
    return getMaxStackSize() > 1 && (!isItemStackDamageable() || !isItemDamaged());
}

bool ItemStack::isItemStackDamageable() {
    Item* item = getItem();
    return item && item->getMaxDamage() > 0;
}

bool ItemStack::getHasSubtypes() {
    Item* item = getItem();
    return item && item->getHasSubtypes();
}

bool ItemStack::isItemDamaged() {
    return isItemStackDamageable() && itemDamage > 0;
}

int ItemStack::getItemDamageForDisplay() {
    return itemDamage;
}

int ItemStack::getItemDamage() {
    return itemDamage;
}

void ItemStack::setItemDamage(int i) {
    itemDamage = i;
}

int ItemStack::getMaxDamage() {
    Item* item = getItem();
    return item ? item->getMaxDamage() : 0;
}

bool ItemStack::attemptDamageItem(int i, Random& random) {
    // Java 1.5.2: each point of damage is rolled against this stack's own Unbreaking.
    if (!isItemStackDamageable()) {
        return false;
    }
    if (i > 0) {
        const int unbreaking = Enchantment::unbreaking != nullptr ? EnchantmentHelper::getEnchantmentLevel(Enchantment::unbreaking->effectId, this) : 0;
        int negated = 0;
        for (int j = 0; unbreaking > 0 && j < i; j++) {
            if (EnchantmentDurability::negateDamage(this, unbreaking, random))
                negated++;
        }
        i -= negated;
        if (i <= 0)
            return false;
    }
    itemDamage += i;
    return itemDamage > getMaxDamage();
}

void ItemStack::damageItem(int i, Entity* entity) {
    EntityPlayer* player = dynamic_cast<EntityPlayer*>(entity);
    if (player != nullptr && player->capabilities.isCreativeMode) {
        return;
    }
    if (!isItemStackDamageable() || entity == nullptr) {
        return;
    }
    EntityLivingBase* living = EntityLivingBase::asLivingBase(entity);
    if (living == nullptr && entity->worldObj == nullptr) {
        return;
    }
    if (attemptDamageItem(i, living != nullptr ? living->getRNG() : entity->worldObj->rand)) {
        if (living != nullptr)
            living->renderBrokenItemStack(this);
        if (player != nullptr)
            player->addStat(StatList::breakItemStatArray[itemID], 1);
        stackSize--;
        if (stackSize < 0) stackSize = 0;
        itemDamage = 0;
    }
}

void ItemStack::hitEntity(EntityLivingBase* entityliving, EntityPlayer* entityplayer) {
    Item* item = getItem();
    if (!item) return;
    bool flag = item->hitEntity(this, entityliving, entityplayer);
    if (flag) {
        entityplayer->addStat(StatList::useItemStatArray[itemID], 1);
    }
}

void ItemStack::onDestroyBlock(int i, int j, int k, int l, EntityPlayer* entityplayer) {
    Item* item = getItem();
    if (!item) return;
    bool flag = item->onBlockDestroyed(this, i, j, k, l, entityplayer);
    if (flag) {
        entityplayer->addStat(StatList::useItemStatArray[itemID], 1);
    }
}

int ItemStack::getDamageVsEntity(Entity* entity) {
    Item* item = getItem();
    return item ? item->getDamageVsEntity(entity) : 1;
}

AttributeModifierList ItemStack::getAttributeModifiers() {
    if (hasTagCompound() && stackTagCompound->hasKey("AttributeModifiers")) {
        AttributeModifierList result;
        NBTTagList* list = stackTagCompound->getTagList("AttributeModifiers");
        if (list != nullptr) {
            const int_t count = list->tagCount();
            for (int_t i = 0; i < count; ++i) {
                NBTTagCompound* compound = dynamic_cast<NBTTagCompound*>(list->tagAt(i));
                if (compound == nullptr)
                    continue;
                AttributeModifier mod = SharedMonsterAttributes::readAttributeModifierFromNBT(compound);
                if (mod.getID().least != 0 && mod.getID().most != 0)
                    result.push_back(std::make_pair(compound->getString("AttributeName"), mod));
            }
        }
        return result;
    }
    Item* item = getItem();
    return item ? item->getItemAttributeModifiers() : AttributeModifierList();
}

bool ItemStack::canHarvestBlock(Block* block) {
    Item* item = getItem();
    return item && item->canHarvestBlock(block);
}

void ItemStack::onItemDestroyedByUse(EntityPlayer*) {
}

void ItemStack::onItemUse(EntityPlayer* entityplayer) {
}

void ItemStack::useItemOnEntity(EntityLivingBase* entityliving) {
    Item* item = getItem();
    if (item) item->useItemOnEntity(this, entityliving);
}

ItemStack* ItemStack::copy() {
    ItemStack* result = new ItemStack(itemID, stackSize, itemDamage);
    if (stackTagCompound != nullptr)
        result->stackTagCompound = static_cast<NBTTagCompound*>(stackTagCompound->copy());
    result->animationsToGo = animationsToGo;
    return result;
}

bool ItemStack::areItemStackTagsEqual(ItemStack* itemstack, ItemStack* itemstack1) {
    if (itemstack == nullptr && itemstack1 == nullptr) return true;
    if (itemstack == nullptr || itemstack1 == nullptr) return false;
    return areTagCompoundsEqual(itemstack->stackTagCompound, itemstack1->stackTagCompound);
}

bool ItemStack::func_46154_a(ItemStack* itemstack, ItemStack* itemstack1) {
    return areItemStackTagsEqual(itemstack, itemstack1);
}

bool ItemStack::areItemStacksEqual(ItemStack* itemstack, ItemStack* itemstack1) {
    if (itemstack == nullptr && itemstack1 == nullptr) {
        return true;
    }
    if (itemstack == nullptr || itemstack1 == nullptr) {
        return false;
    }
    return itemstack->isItemStackEqual(itemstack1);
}

bool ItemStack::isItemStackEqual(ItemStack* itemstack) {
    if (stackSize != itemstack->stackSize) return false;
    if (itemID != itemstack->itemID) return false;
    if (itemDamage != itemstack->itemDamage) return false;
    return areTagCompoundsEqual(stackTagCompound, itemstack->stackTagCompound);
}

bool ItemStack::isItemEqual(ItemStack* itemstack) {
    return itemID == itemstack->itemID && itemDamage == itemstack->itemDamage;
}

std::string ItemStack::getItemName() {
    Item* item = getItem();
    return item ? item->getItemNameIS(this) : "item.invalid";
}

std::vector<std::string> ItemStack::getItemNameandInformation()
{
    std::vector<std::string> information;
    Item *item = getItem();
    if (item == nullptr)
    {
        information.push_back("item.invalid");
        return information;
    }

    // 1.5.2 getTooltip: the anvil name (display.Name) in italics.
    if (hasDisplayName())
        information.push_back(std::string("\xc2\xa7o") + getDisplayName() + "\xc2\xa7r");
    else
        information.push_back(item->getItemDisplayName(this));
    item->addInformation(this, information);

    NBTTagList *enchantments = getEnchantmentTagList();
    if (enchantments != nullptr)
    {
        Enchantment::initEnchantments();
        for (int_t i = 0; i < enchantments->tagCount(); ++i)
        {
            NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(enchantments->tagAt(i));
            if (tag == nullptr)
                continue;

            int_t enchantmentId = tag->getShort("id");
            int_t level = tag->getShort("lvl");
            if (enchantmentId >= 0 && enchantmentId < 256 && Enchantment::enchantmentsList[enchantmentId] != nullptr)
                information.push_back(Enchantment::enchantmentsList[enchantmentId]->getTranslatedName(level));
        }
    }

    // Java 1.6.4 ItemStack.getTooltip (ItemStack.java:446-480): a blank line, then one line per
    // attribute modifier -- "+7 Attack Damage" on a diamond sword, plus any NBT AttributeModifiers.
    // Shared by the Java and Legacy screens (both read this list).
    const AttributeModifierList modifiers = getAttributeModifiers();
    if (!modifiers.empty())
    {
        information.push_back("");
        for (const auto &entry : modifiers)
        {
            const AttributeModifier &mod = entry.second;
            const double amount = mod.getAmount();
            // Operations 1 and 2 are multipliers, shown as percentages.
            double shown = (mod.getOperation() != 1 && mod.getOperation() != 2) ? amount : amount * 100.0;
            if (amount == 0.0)
                continue;
            const bool plus = amount > 0.0;
            if (!plus)
                shown = -shown;
            // Java field_111284_a = new DecimalFormat("#.###"): up to 3 decimals, no trailing zeros.
            char buffer[48];
            std::snprintf(buffer, sizeof(buffer), "%.3f", shown);
            std::string number(buffer);
            while (!number.empty() && number.back() == '0')
                number.pop_back();
            if (!number.empty() && number.back() == '.')
                number.pop_back();
            const std::string attrName = StatCollector::translateToLocal("attribute.name." + entry.first);
            information.push_back(std::string(plus ? "\xc2\xa7" "9" : "\xc2\xa7" "c") + StatCollector::translateToLocalFormatted(
                std::string(plus ? "attribute.modifier.plus." : "attribute.modifier.take.") + std::to_string(mod.getOperation()),
                number, attrName));
        }
    }

    return information;
}

ItemStack* ItemStack::copyItemStack(ItemStack* itemstack) {
    return itemstack != nullptr ? itemstack->copy() : nullptr;
}

std::string ItemStack::toString() {
    std::ostringstream oss;
    Item* item = getItem();
    oss << stackSize << "x" << (item ? item->getItemName() : "item.invalid") << "@" << itemDamage;
    return oss.str();
}

void ItemStack::updateAnimation(World* world, Entity* entity, int i, bool flag) {
    if (animationsToGo > 0) {
        animationsToGo--;
    }
    Item* item = getItem();
    if (item) item->onUpdate(this, world, entity, i, flag);
}

void ItemStack::onCrafting(World* world, EntityPlayer* entityplayer) {
    onCrafting(world, entityplayer, stackSize);
}

void ItemStack::onCrafting(World* world, EntityPlayer* entityplayer, int_t amount) {
    Item* item = getItem();
    if (!item || entityplayer == nullptr) return;
    entityplayer->addStat(StatList::craftItemStatArray[itemID], amount);
    item->onCreated(this, world, entityplayer);
}

bool ItemStack::isStackEqual(ItemStack* itemstack) {
    return itemID == itemstack->itemID && stackSize == itemstack->stackSize && itemDamage == itemstack->itemDamage;
}

bool ItemStack::hasEffect()
{
    Item *item = getItem();
    return item != nullptr && item->hasEffect(this);
}

const EnumRarity& ItemStack::getRarity()
{
    Item *item = getItem();
    return item != nullptr ? item->getRarity(this) : EnumRarity::common;
}


bool ItemStack::hasTagCompound() const {
    return stackTagCompound != nullptr;
}

NBTTagCompound* ItemStack::getTagCompound() const {
    return stackTagCompound;
}

NBTTagList* ItemStack::getEnchantmentTagList() const {
    if (stackTagCompound == nullptr || !stackTagCompound->hasKey("ench"))
        return nullptr;
    return stackTagCompound->getTagList("ench");
}

void ItemStack::setTagCompound(NBTTagCompound* nbt) {
    if (stackTagCompound == nbt) return;
    delete stackTagCompound;
    stackTagCompound = nbt;
}

bool ItemStack::isItemEnchantable() {
    Item* item = getItem();
    return item != nullptr && item->isItemTool(this) && !isItemEnchanted();
}

void ItemStack::addEnchantment(Enchantment* enchantment, int level) {
    if (enchantment == nullptr) return;
    if (stackTagCompound == nullptr)
        stackTagCompound = new NBTTagCompound();
    if (!stackTagCompound->hasKey("ench"))
        stackTagCompound->setTag("ench", new NBTTagList());
    NBTTagList* enchantments = stackTagCompound->getTagList("ench");
    NBTTagCompound* entry = new NBTTagCompound();
    entry->setShort("id", static_cast<short_t>(enchantment->effectId));
    entry->setShort("lvl", static_cast<short_t>(JavaArithmetic::byteFromBits(static_cast<ubyte_t>(level))));
    enchantments->appendTag(entry);
}

bool ItemStack::isItemEnchanted() const {
    return stackTagCompound != nullptr && stackTagCompound->hasKey("ench");
}

std::string ItemStack::getDisplayName() {
    std::string name = (getItem() != nullptr) ? getItem()->getItemDisplayName(this) : "";
    if (stackTagCompound != nullptr && stackTagCompound->hasKey("display")) {
        NBTTagCompound* display = stackTagCompound->getCompoundTag("display");
        if (display != nullptr && display->hasKey("Name")) {
            name = display->getString("Name");
        }
    }
    return name;
}

void ItemStack::setItemName(const std::string& name) {
    if (stackTagCompound == nullptr) {
        stackTagCompound = new NBTTagCompound("tag");
    }
    if (!stackTagCompound->hasKey("display")) {
        stackTagCompound->setCompoundTag("display", new NBTTagCompound());
    }
    stackTagCompound->getCompoundTag("display")->setString("Name", name);
}

void ItemStack::func_135074_t() {
    if (stackTagCompound == nullptr || !stackTagCompound->hasKey("display"))
        return;
    NBTTagCompound* display = stackTagCompound->getCompoundTag("display");
    display->removeTag("Name");
    if (display->hasNoTags()) {
        stackTagCompound->removeTag("display");
        if (stackTagCompound->hasNoTags())
            setTagCompound(nullptr);
    }
}

bool ItemStack::hasDisplayName() const {
    if (stackTagCompound == nullptr)
        return false;
    if (!stackTagCompound->hasKey("display"))
        return false;
    return stackTagCompound->getCompoundTag("display")->hasKey("Name");
}

void ItemStack::setTagInfo(const std::string& key, NBTBase* tag) {
    if (stackTagCompound == nullptr) {
        stackTagCompound = new NBTTagCompound("tag");
    }
    stackTagCompound->setTag(key, tag);
}

int ItemStack::getRepairCost() const {
    return (hasTagCompound() && stackTagCompound->hasKey("RepairCost")) ? stackTagCompound->getInteger("RepairCost") : 0;
}

void ItemStack::setRepairCost(int cost) {
    if (!hasTagCompound()) {
        stackTagCompound = new NBTTagCompound("tag");
    }
    stackTagCompound->setInteger("RepairCost", cost);
}

bool ItemStack::isOnItemFrame() const {
    return itemFrame != nullptr;
}

void ItemStack::setItemFrame(EntityItemFrame* frame) {
    itemFrame = frame;
}

EntityItemFrame* ItemStack::getItemFrame() const {
    return itemFrame;
}
