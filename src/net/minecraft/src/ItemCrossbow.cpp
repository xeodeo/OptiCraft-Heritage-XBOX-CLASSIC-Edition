#include "ItemCrossbow.h"

#include <cmath>

#include "Enchantment.h"
#include "EnchantmentHelper.h"
#include "EntityArrow.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "EntitySpectralArrow.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "NewFeature1165Items.h"
#include "StatCollector.h"
#include "World.h"
#include "Minecraft.h"
#include "EntityPlayerSP.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace
{
int enchantmentLevel(Enchantment *enchantment, ItemStack *stack)
{
    return enchantment != nullptr ? EnchantmentHelper::getEnchantmentLevel(enchantment->effectId, stack) : 0;
}

// CrossbowItem.getChargedProjectiles (caller deletes them).
std::vector<ItemStack *> chargedProjectiles(ItemStack *crossbow)
{
    std::vector<ItemStack *> result;
    NBTTagCompound *tag = crossbow->getTagCompound();
    if (tag == nullptr || !tag->hasKey("ChargedProjectiles"))
        return result;
    NBTTagList *list = tag->getTagList("ChargedProjectiles");
    for (int_t i = 0; i < list->tagCount(); ++i)
    {
        NBTTagCompound *entry = dynamic_cast<NBTTagCompound *>(list->tagAt(i));
        ItemStack *stack = entry != nullptr ? ItemStack::loadItemStackFromNBT(entry) : nullptr;
        if (stack != nullptr)
            result.push_back(stack);
    }
    return result;
}

void deleteAll(std::vector<ItemStack *> &stacks)
{
    for (ItemStack *stack : stacks)
        delete stack;
    stacks.clear();
}

// CrossbowItem.addChargedProjectile: the stack is saved into the list.
void addChargedProjectile(ItemStack *crossbow, ItemStack *projectile)
{
    if (crossbow->getTagCompound() == nullptr)
        crossbow->setTagCompound(new NBTTagCompound());
    NBTTagCompound *tag = crossbow->getTagCompound();
    if (!tag->hasKey("ChargedProjectiles"))
        tag->setTag("ChargedProjectiles", new NBTTagList());
    NBTTagCompound *entry = new NBTTagCompound();
    projectile->writeToNBT(entry);
    tag->getTagList("ChargedProjectiles")->appendTag(entry);
}

// CrossbowItem.clearChargedProjectiles: an empty list stays in the tag.
void clearChargedProjectiles(ItemStack *crossbow)
{
    NBTTagCompound *tag = crossbow->getTagCompound();
    if (tag != nullptr)
        tag->setTag("ChargedProjectiles", new NBTTagList());
}

bool isArrowItem(ItemStack *stack)
{
    return stack != nullptr && ((Item::arrow != nullptr && stack->itemID == Item::arrow->shiftedIndex) ||
                                (Mojang1165Items::spectralArrow != nullptr &&
                                 stack->itemID == Mojang1165Items::spectralArrow->shiftedIndex));
}

// CrossbowItem.loadProjectile: one is taken from the stack unless it is an
// extra (Multishot) copy or the shooter is in creative.
bool loadProjectile(EntityPlayer *player, int slot, ItemStack *crossbow, ItemStack *ammo, bool extra, bool creative)
{
    if (ammo == nullptr || ammo->stackSize <= 0)
        return false;
    const bool creativeArrow = creative && isArrowItem(ammo);
    ItemStack *loaded;
    if (!creativeArrow && !creative && !extra)
    {
        loaded = ammo->splitStack(1);
        if (ammo->stackSize <= 0 && slot >= 0 && player->inventory->mainInventory[slot] == ammo)
        {
            delete ammo;
            player->inventory->mainInventory[slot] = nullptr;
        }
    }
    else
    {
        loaded = ammo->copy();
    }
    addChargedProjectile(crossbow, loaded);
    delete loaded;
    return true;
}

// CrossbowItem.tryLoadProjectiles: 1 projectile, 3 with Multishot.
bool tryLoadProjectiles(EntityPlayer *player, ItemStack *crossbow)
{
    const int multishot = enchantmentLevel(Mojang1165Enchantments::multishot, crossbow);
    const int count = multishot == 0 ? 1 : 3;
    const bool creative = player->capabilities.isCreativeMode;
    // Player.getProjectile: the first arrow in the inventory, an arrow in creative.
    const int slot = Mojang1165Items::findBowAmmoSlot(player);
    ItemStack *ammo = slot >= 0 ? player->inventory->mainInventory[slot] : nullptr;
    ItemStack *ownedAmmo = nullptr;
    if (ammo == nullptr && creative && Item::arrow != nullptr)
        ammo = ownedAmmo = new ItemStack(Item::arrow);
    ItemStack *original = ammo != nullptr ? ammo->copy() : nullptr;
    ItemStack *ownedCopy = nullptr;
    bool ok = true;
    for (int i = 0; i < count && ok; ++i)
    {
        if (i > 0)
        {
            delete ownedCopy;
            ammo = ownedCopy = original != nullptr ? original->copy() : nullptr;
        }
        ok = loadProjectile(player, i == 0 ? slot : -1, crossbow, ammo, i > 0, creative);
    }
    delete ownedCopy;
    delete original;
    delete ownedAmmo;
    return ok;
}

// Entity.calculateViewVector(xRot, yRot), with real trig (Mth's 65536 table).
void viewVector(float xRot, float yRot, double &x, double &y, double &z)
{
    const double f = (double)xRot * (M_PI / 180.0);
    const double g = (double)-yRot * (M_PI / 180.0);
    x = std::sin(g) * std::cos(f);
    y = -std::sin(f);
    z = std::cos(g) * std::cos(f);
}

// CrossbowItem.shootProjectile for a player (not a CrossbowAttackMob).
void shootProjectile(World *world, EntityPlayer *player, ItemStack *crossbow, ItemStack *projectile,
                     float soundPitch, bool creative, float power, float inaccuracy, float angle)
{
    if (world->multiplayerWorld)
        return;

    // AbstractArrow(type, shooter, level): at the eye minus 0.1, pickup ALLOWED for players.
    const double eyeY = player->posY + (player->yOffset > 0.0f ? 0.0 : (double)player->getEyeHeight());
    const bool spectral = Mojang1165Items::spectralArrow != nullptr &&
        projectile->itemID == Mojang1165Items::spectralArrow->shiftedIndex;
    EntityArrow *arrow = spectral ? new EntitySpectralArrow(world, player->posX, eyeY - 0.1f, player->posZ)
                                  : new EntityArrow(world, player->posX, eyeY - 0.1f, player->posZ);
    arrow->setShootingEntity(player);
    arrow->doesArrowBelongToPlayer = true;
    // getArrow: crit for players, crossbow hit sound, ShotFromCrossbow, Piercing.
    arrow->arrowCritical = true;
    arrow->setCrossbowHitSound(true);
    arrow->setShotFromCrossbow(true);
    const int piercing = enchantmentLevel(Mojang1165Enchantments::piercing, crossbow);
    if (piercing > 0)
        arrow->setPierceLevel(piercing);
    if (creative || angle != 0.0f)
    {
        arrow->doesArrowBelongToPlayer = false;
        arrow->creativeOnlyPickup = true;
    }

    // The view vector turned by `angle` degrees about the up vector.
    double vx, vy, vz, ux, uy, uz;
    viewVector(player->rotationPitch, player->rotationYaw, vx, vy, vz);
    viewVector(player->rotationPitch - 90.0f, player->rotationYaw, ux, uy, uz);
    const double a = (double)angle * (M_PI / 180.0);
    const double c = std::cos(a);
    const double s = std::sin(a);
    // Rodrigues: v cos + (u x v) sin (u and v are perpendicular).
    const double cx = uy * vz - uz * vy;
    const double cy = uz * vx - ux * vz;
    const double cz = ux * vy - uy * vx;
    arrow->shoot1165(vx * c + cx * s, vy * c + cy * s, vz * c + cz * s, power, inaccuracy);

    crossbow->damageItem(1, player);
    if (!world->entityJoinedWorld(arrow))
        delete arrow;
    world->playSoundAtEntity(player, "item.crossbow.shoot", 1.0f, soundPitch);
}

float randomShotPitch(bool high)
{
    const float base = high ? 0.63f : 0.43f;
    return 1.0f / (Item::itemRand.nextFloat() * 0.5f + 1.8f) + base;
}

// CrossbowItem.performShooting.
void performShooting(World *world, EntityPlayer *player, ItemStack *crossbow, float power, float inaccuracy)
{
    std::vector<ItemStack *> projectiles = chargedProjectiles(crossbow);
    const bool high = player->getRNG().nextBoolean();
    const float pitches[3] = {1.0f, randomShotPitch(high), randomShotPitch(!high)};
    const bool creative = player->capabilities.isCreativeMode;
    static const float kAngles[3] = {0.0f, -10.0f, 10.0f};
    for (size_t i = 0; i < projectiles.size() && i < 3; ++i)
        shootProjectile(world, player, crossbow, projectiles[i], pitches[i], creative, power, inaccuracy, kAngles[i]);
    deleteAll(projectiles);
    // onCrossbowShot.
    clearChargedProjectiles(crossbow);
}
}

ItemCrossbow::ItemCrossbow(int id) : Item(id)
{
    // Items.CROSSBOW: stacksTo(1), durability(326).
    maxStackSize = 1;
    setMaxDamage(326);
}

bool ItemCrossbow::isCrossbow(const ItemStack *itemstack)
{
    return itemstack != nullptr && Mojang1165Items::crossbow != nullptr &&
           itemstack->itemID == Mojang1165Items::crossbow->shiftedIndex;
}

bool ItemCrossbow::isCharged(ItemStack *itemstack)
{
    NBTTagCompound *tag = itemstack != nullptr ? itemstack->getTagCompound() : nullptr;
    return tag != nullptr && tag->getBoolean("Charged");
}

void ItemCrossbow::setCharged(ItemStack *itemstack, bool charged)
{
    if (itemstack->getTagCompound() == nullptr)
        itemstack->setTagCompound(new NBTTagCompound());
    itemstack->getTagCompound()->setBoolean("Charged", charged);
}

int ItemCrossbow::getChargeDuration(ItemStack *itemstack)
{
    const int quickCharge = enchantmentLevel(Mojang1165Enchantments::quickCharge, itemstack);
    return quickCharge == 0 ? 25 : 25 - 5 * quickCharge;
}

ItemStack *ItemCrossbow::onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *player)
{
    if (isCharged(itemstack))
    {
        // getShootingPower: 3.15 (1.6 for a firework, never loaded here).
        performShooting(world, player, itemstack, 3.15f, 1.0f);
        setCharged(itemstack, false);
        // A crossbow broken by the shot comes back with stackSize 0 and
        // PlayerController::sendUseItem empties the slot (hurtAndBreak shrink).
        return itemstack;
    }
    if (Mojang1165Items::findBowAmmoSlot(player) >= 0 || player->capabilities.isCreativeMode)
    {
        startSoundPlayed = false;
        midLoadSoundPlayed = false;
        player->setItemInUse(itemstack, getMaxItemUseDuration(itemstack));
    }
    return itemstack;
}

void ItemCrossbow::onPlayerStoppedUsing(ItemStack *itemstack, World *world, EntityPlayer *player, int timeLeft)
{
    const int used = getMaxItemUseDuration(itemstack) - timeLeft;
    float power = (float)used / (float)getChargeDuration(itemstack);
    if (power > 1.0f)
        power = 1.0f;
    if (power >= 1.0f && !isCharged(itemstack) && tryLoadProjectiles(player, itemstack))
    {
        setCharged(itemstack, true);
        world->playSoundAtEntity(player, "item.crossbow.loading_end", 1.0f,
                                 1.0f / (itemRand.nextFloat() * 0.5f + 1.0f) + 0.2f);
    }
}

void ItemCrossbow::onUsingItemTick(ItemStack *itemstack, World *world, EntityPlayer *player, int remaining)
{
    if (world->multiplayerWorld)
        return;
    const int quickCharge = enchantmentLevel(Mojang1165Enchantments::quickCharge, itemstack);
    const char *startSound = quickCharge == 1 ? "item.crossbow.quick_charge_1"
                           : quickCharge == 2 ? "item.crossbow.quick_charge_2"
                           : quickCharge == 3 ? "item.crossbow.quick_charge_3"
                           : "item.crossbow.loading_start";
    const char *middleSound = quickCharge == 0 ? "item.crossbow.loading_middle" : nullptr;
    const float progress = (float)(getMaxItemUseDuration(itemstack) - remaining) / (float)getChargeDuration(itemstack);
    if (progress < 0.2f)
    {
        startSoundPlayed = false;
        midLoadSoundPlayed = false;
    }
    if (progress >= 0.2f && !startSoundPlayed)
    {
        startSoundPlayed = true;
        world->playSoundAtEntity(player, startSound, 0.5f, 1.0f);
    }
    if (progress >= 0.5f && middleSound != nullptr && !midLoadSoundPlayed)
    {
        midLoadSoundPlayed = true;
        world->playSoundAtEntity(player, middleSound, 0.5f, 1.0f);
    }
}

int ItemCrossbow::getMaxItemUseDuration(ItemStack *itemstack)
{
    return getChargeDuration(itemstack) + 3;
}

EnumAction ItemCrossbow::getItemUseAction(ItemStack *)
{
    return EnumAction::crossbow;
}

int ItemCrossbow::getItemEnchantability()
{
    // ProjectileWeaponItem.getEnchantmentValue.
    return 1;
}

void ItemCrossbow::addInformation(ItemStack *itemstack, std::vector<std::string> &information)
{
    std::vector<ItemStack *> projectiles = chargedProjectiles(itemstack);
    if (isCharged(itemstack) && !projectiles.empty())
    {
        // "item.minecraft.crossbow.projectile" + " " + [name].
        information.push_back(StatCollector::translateToLocal("item.minecraft.crossbow.projectile") + " [" +
                              projectiles[0]->getDisplayName() + "]");
    }
    deleteAll(projectiles);
}

int ItemCrossbow::iconFor(ItemStack *itemstack, EntityLiving *holder)
{
    using namespace Mojang1165Items;
    // ItemProperties "charged" (and "firework", never loaded here).
    if (isCharged(itemstack))
        return ICON_CROSSBOW_ARROW;
    // "pulling": the holder is using this very stack; "pull": used / charge time.
    EntityPlayer *player = dynamic_cast<EntityPlayer *>(holder);
    if (player != nullptr && player->getItemInUse() == itemstack)
    {
        const float pull = (float)(itemstack->getMaxItemUseDuration() - player->getItemInUseCount()) /
                           (float)getChargeDuration(itemstack);
        if (pull >= 1.0f)
            return ICON_CROSSBOW_PULLING_2;
        if (pull >= 0.58f)
            return ICON_CROSSBOW_PULLING_1;
        return ICON_CROSSBOW_PULLING_0;
    }
    return ICON_CROSSBOW_STANDBY;
}

int ItemCrossbow::getIconIndex(ItemStack *itemstack)
{
    // The GUI resolves the model with the local player (ItemRenderer.renderGuiItem).
    Minecraft *mc = Minecraft::getMinecraft();
    return iconFor(itemstack, mc != nullptr ? mc->thePlayer : nullptr);
}
