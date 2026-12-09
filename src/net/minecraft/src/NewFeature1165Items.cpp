#include "NewFeature1165Items.h"

#include <cstring>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockFence.h"
#include "BlockFenceGate.h"
#include "BlockWall.h"
#include "CraftingManager.h"
#include "CreativeTabs.h"
#include "Item.h"
#include "Potion.h"
#include "Enchantment.h"
#include "EnchantmentHelper.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "ItemCrossbow.h"
#include "ItemRecord.h"
#include "ItemShield.h"
#include "ItemWarpedFungusOnAStick.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NewFeature1165Blocks.h"
#include "NewFeatures.h"
#include "World.h"

namespace Mojang1165Names
{
namespace
{
struct Name
{
    const char *key;
    const char *english;
    const char *spanish;
};

// en_us.json / es_es.json of 1.16.5.
const Name kNames[] = {
    {"soul_speed", "Soul Speed", "Velocidad del alma"},
    {"music_disc_pigstep", "Music Disc", "Disco de música"},
    {"spectral_arrow", "Spectral Arrow", "Flecha espectral"},
    {"potion.glowing", "Glowing", "Luminiscencia"},
    {"crossbow", "Crossbow", "Ballesta"},
    {"shield", "Shield", "Escudo"},
    {"warped_fungus_on_a_stick", "Warped Fungus on a Stick", "Caña con hongo distorsionado"},
    {"item.minecraft.crossbow.projectile", "Projectile:", "Proyectil:"},
    {"quick_charge", "Quick Charge", "Carga rápida"},
    {"multishot", "Multishot", "Multidisparo"},
    {"piercing", "Piercing", "Perforación"},
    // entity.minecraft.<name>, under the 1.5.2 EntityList names (entity.<Name>.name).
    {"entity.Hoglin", "Hoglin", "Hoglin"},
    {"entity.Zoglin", "Zoglin", "Zoglin"},
    {"entity.Piglin", "Piglin", "Piglin"},
    {"entity.PiglinBrute", "Piglin Brute", "Piglin bruto"},
    {"entity.Strider", "Strider", "Lavagante"},
};
}

const char *find(const std::string &key, bool spanish)
{
    for (const Name &name : kNames)
    {
        if (key == name.key)
            return spanish ? name.spanish : name.english;
    }
    return nullptr;
}
}

namespace
{
// from Mojang 1.16.5 SoulSpeedEnchantment: VERY_RARE (weight 1), ARMOR_FEET,
// cost level * 10 .. + 15, max level 3, treasure only, not tradeable, not
// discoverable.
class EnchantmentSoulSpeed : public Enchantment
{
public:
    explicit EnchantmentSoulSpeed(int id) : Enchantment(id, 1, EnumEnchantmentType::armor_feet)
    {
        setName("soul_speed");
    }
    int getMinEnchantability(int level) const override { return level * 10; }
    int getMaxEnchantability(int level) const override { return getMinEnchantability(level) + 15; }
    int getMaxLevel() const override { return 3; }
};

// from Mojang 1.16.5 QuickChargeEnchantment: UNCOMMON (5), CROSSBOW,
// cost 12 + (level - 1) * 20 .. 50, max level 3.
class EnchantmentQuickCharge : public Enchantment
{
public:
    explicit EnchantmentQuickCharge(int id) : Enchantment(id, 5, EnumEnchantmentType::crossbow)
    {
        setName("quick_charge");
    }
    int getMinEnchantability(int level) const override { return 12 + (level - 1) * 20; }
    int getMaxEnchantability(int) const override { return 50; }
    int getMaxLevel() const override { return 3; }
};

// from Mojang 1.16.5 MultiShotEnchantment: RARE (2), CROSSBOW, cost 20 .. 50,
// max level 1, not with Piercing.
class EnchantmentMultishot : public Enchantment
{
public:
    explicit EnchantmentMultishot(int id) : Enchantment(id, 2, EnumEnchantmentType::crossbow)
    {
        setName("multishot");
    }
    int getMinEnchantability(int) const override { return 20; }
    int getMaxEnchantability(int) const override { return 50; }
    int getMaxLevel() const override { return 1; }
    bool canApplyTogether(const Enchantment *other) const override
    {
        return Enchantment::canApplyTogether(other) && other != Mojang1165Enchantments::piercing;
    }
};

// from Mojang 1.16.5 ArrowPiercingEnchantment: COMMON (10), CROSSBOW,
// cost 1 + (level - 1) * 10 .. 50, max level 4, not with Multishot.
class EnchantmentPiercing : public Enchantment
{
public:
    explicit EnchantmentPiercing(int id) : Enchantment(id, 10, EnumEnchantmentType::crossbow)
    {
        setName("piercing");
    }
    int getMinEnchantability(int level) const override { return 1 + (level - 1) * 10; }
    int getMaxEnchantability(int) const override { return 50; }
    int getMaxLevel() const override { return 4; }
    bool canApplyTogether(const Enchantment *other) const override
    {
        return Enchantment::canApplyTogether(other) && other != Mojang1165Enchantments::multishot;
    }
};
}

namespace Mojang1165Items
{
Item *musicDiscPigstep = nullptr;
Item *spectralArrow = nullptr;
Item *crossbow = nullptr;
Item *shield = nullptr;
Item *warpedFungusOnAStick = nullptr;

void registerItems()
{
    if (musicDiscPigstep != nullptr)
        return;
    // from Mojang 1.16.5 Items.MUSIC_DISC_PIGSTEP: RecordItem(13, MUSIC_DISC_PIGSTEP),
    // stacks to 1, rare; "Lena Raine - Pigstep" (item.minecraft.music_disc_pigstep.desc).
    // Plays streaming/pigstep (records/pigstep of the 1.16.5 assets).
    musicDiscPigstep = (new ItemRecord(MUSIC_DISC_PIGSTEP_ID - 256, "pigstep", "Lena Raine - Pigstep", 13))
        ->setTextureFile("/newfeatures_items.png")
        ->setIconIndex(ICON_MUSIC_DISC_PIGSTEP)
        ->setItemName("music_disc_pigstep");

    // from Mojang 1.16.5 Items.SPECTRAL_ARROW (SpectralArrowItem): stacks of 64.
    spectralArrow = (new Item(SPECTRAL_ARROW_ID - 256))
        ->setTextureFile("/newfeatures_items.png")
        ->setIconIndex(ICON_SPECTRAL_ARROW)
        ->setItemName("spectral_arrow");

    // from Mojang 1.16.5 Items.CROSSBOW (CrossbowItem, see ItemCrossbow).
    crossbow = (new ItemCrossbow(CROSSBOW_ID - 256))
        ->setTextureFile("/newfeatures_items.png")
        ->setIconIndex(ICON_CROSSBOW_STANDBY)
        ->setItemName("crossbow");

    // from Mojang 1.16.5 Items.SHIELD (ShieldItem, see ItemShield).
    shield = (new ItemShield(SHIELD_ID - 256))
        ->setItemName("shield");

    // from Mojang 1.16.5 Items.WARPED_FUNGUS_ON_A_STICK (FoodOnAStickItem, durability 100).
    warpedFungusOnAStick = (new ItemWarpedFungusOnAStick(WARPED_FUNGUS_ON_A_STICK_ID - 256))
        ->setTextureFile("/newfeatures_items.png")
        ->setIconIndex(ICON_WARPED_FUNGUS_ON_A_STICK)
        ->setItemName("warped_fungus_on_a_stick");
}

void addRecipes(CraftingManager *manager)
{
    // from Mojang 1.16.5 recipe spectral_arrow: glowstone dust around an arrow -> 2.
    if (manager != nullptr && spectralArrow != nullptr && Item::arrow != nullptr && Item::lightStoneDust != nullptr)
        manager->addRecipe(new ItemStack(spectralArrow, 2), { " # ", "#X#", " # ", '#', Item::lightStoneDust, 'X', Item::arrow });
    // from Mojang 1.16.5 recipe crossbow: "#&#", "~$~", " # " (stick, iron
    // ingot, string, tripwire hook).
    if (manager != nullptr && crossbow != nullptr && Item::stick != nullptr && Item::ingotIron != nullptr &&
        Item::silk != nullptr && Block::tripWireSource != nullptr)
        manager->addRecipe(new ItemStack(crossbow, 1), { "#&#", "~$~", " # ", '#', Item::stick, '&', Item::ingotIron,
                                                         '~', Item::silk, '$', Block::tripWireSource });
    // from Mojang 1.16.5 recipe shield: "WoW", "WWW", " W " (any planks + iron ingot).
    if (manager != nullptr && shield != nullptr && Item::ingotIron != nullptr)
    {
        if (Block::planks != nullptr)
            manager->addRecipe(new ItemStack(shield, 1), { "W#W", "WWW", " W ", 'W', Block::planks, '#', Item::ingotIron });
        static const char *const kPlankKeys[] = {
            "crimson_planks", "warped_planks", "mangrove_planks", "cherry_planks",
            "bamboo_planks",  "acacia_planks", "dark_oak_planks", "pale_oak_planks",
            "poplar_planks",
        };
        for (const char *key : kPlankKeys)
        {
            Block *plank = NewFeatures::findBlockByKey(key);
            if (plank != nullptr)
                manager->addRecipe(new ItemStack(shield, 1), { "W#W", "WWW", " W ", 'W', plank, '#', Item::ingotIron });
        }
    }
    // from Mojang 1.16.5 recipe warped_fungus_on_a_stick: "# ", " X" (fishing rod + warped fungus).
    if (manager != nullptr && warpedFungusOnAStick != nullptr && Item::fishingRod != nullptr && Block::warpedFungus != nullptr)
        manager->addRecipe(new ItemStack(warpedFungusOnAStick, 1), { "# ", " X", '#', Item::fishingRod, 'X', Block::warpedFungus });
}

int findBowAmmoSlot(EntityPlayer *player)
{
    if (player == nullptr || player->inventory == nullptr)
        return -1;
    for (int i = 0; i < 36; ++i)
    {
        ItemStack *stack = player->inventory->mainInventory[i];
        if (stack == nullptr)
            continue;
        if ((Item::arrow != nullptr && stack->itemID == Item::arrow->shiftedIndex) ||
            (spectralArrow != nullptr && stack->itemID == spectralArrow->shiftedIndex))
            return i;
    }
    return -1;
}

void initCreativeTabs()
{
    // TAB_MISC, as the other music discs.
    if (musicDiscPigstep != nullptr)
        musicDiscPigstep->setCreativeTab(CreativeTabs::tabMisc);
    // TAB_COMBAT, as the arrow.
    if (spectralArrow != nullptr)
        spectralArrow->setCreativeTab(CreativeTabs::tabCombat);
    // TAB_COMBAT.
    if (crossbow != nullptr)
        crossbow->setCreativeTab(CreativeTabs::tabCombat);
    // TAB_COMBAT, as Mojang 1.16.5 Items.SHIELD.
    if (shield != nullptr)
        shield->setCreativeTab(CreativeTabs::tabCombat);
    // TAB_TRANSPORTATION, as Mojang 1.16.5 Items.WARPED_FUNGUS_ON_A_STICK.
    if (warpedFungusOnAStick != nullptr)
        warpedFungusOnAStick->setCreativeTab(CreativeTabs::tabTransport);
}
}

namespace Mojang1165Effects
{
Potion *glowing = nullptr;

void init()
{
    // No status icon index: GuiInventory draws it from the NewFeatures atlas.
    glowing = (new Potion(GLOWING_ID, false, 9740385))->setPotionName("potion.glowing");
}
}

namespace Mojang1165Enchantments
{
Enchantment *soulSpeed = nullptr;
Enchantment *quickCharge = nullptr;
Enchantment *multishot = nullptr;
Enchantment *piercing = nullptr;

void init()
{
    soulSpeed = new EnchantmentSoulSpeed(SOUL_SPEED_ID);
    quickCharge = new EnchantmentQuickCharge(QUICK_CHARGE_ID);
    multishot = new EnchantmentMultishot(MULTISHOT_ID);
    piercing = new EnchantmentPiercing(PIERCING_ID);
}

void clear()
{
    soulSpeed = nullptr;
    quickCharge = nullptr;
    multishot = nullptr;
    piercing = nullptr;
}

bool is1165(const Enchantment *enchantment)
{
    return enchantment != nullptr && enchantment->effectId >= FIRST_ID;
}

bool isTreasureOnly(const Enchantment *enchantment)
{
    return enchantment != nullptr && enchantment == soulSpeed;
}

bool allowedInCurrentWorld(const Enchantment *enchantment)
{
    return !is1165(enchantment) || NewFeatures::enabledForCurrentWorld();
}
}

namespace Mojang1165SoulSpeed
{
namespace
{
// Tag SOUL_SPEED_BLOCKS: soul_sand, soul_soil.
bool isSoulSpeedBlock(int_t id)
{
    return id > 0 && ((Block::slowSand != nullptr && id == Block::slowSand->blockID) ||
                      (Block::soulSoil != nullptr && id == Block::soulSoil->blockID));
}

// Entity.getOnPos / getBlockStateOn: the block 0.2 below the feet, or the one
// under it when that is air and the lower one is a fence, wall or fence gate.
int_t blockIdOn(EntityPlayer *player)
{
    World *world = player->worldObj;
    const int_t x = MathHelper::floor_double(player->posX);
    const int_t y = MathHelper::floor_double(player->boundingBox->minY - 0.20000000298023224);
    const int_t z = MathHelper::floor_double(player->posZ);
    int_t id = world->getBlockId(x, y, z);
    if (id == 0)
    {
        const int_t below = world->getBlockId(x, y - 1, z);
        Block *block = below > 0 ? Block::blocksList[below] : nullptr;
        if (block != nullptr && (dynamic_cast<BlockFence *>(block) != nullptr ||
                                 dynamic_cast<BlockFenceGate *>(block) != nullptr ||
                                 dynamic_cast<BlockWall *>(block) != nullptr ||
                                 dynamic_cast<NewFeatureWall *>(block) != nullptr))
            id = below;
    }
    return id;
}

// removeSoulSpeed + tryAddSoulSpeed, as onChangedBlock and checkFallDamage
// run them (shouldRemoveSoulSpeed: the block on is not air; no elytra here).
void refresh(EntityPlayer *player, bool removeFirst)
{
    const bool onAir = blockIdOn(player) == 0;
    if (removeFirst)
        player->soulSpeedBoost = 0.0f;
    if (onAir)
        return;
    const int lvl = level(player);
    if (lvl > 0 && onSoulSpeedBlock(player))
    {
        player->soulSpeedBoost = 0.03f * (1.0f + (float)lvl * 0.35f);
        // 4% per change: the boots wear (ItemStack.hurtAndBreak, not in creative).
        if (player->getRNG().nextFloat() < 0.04f && !player->capabilities.isCreativeMode)
        {
            ItemStack *&boots = player->inventory->armorInventory[0];
            if (boots != nullptr)
            {
                boots->damageItem(1, player);
                if (boots->stackSize == 0)
                {
                    boots->onItemDestroyedByUse(player);
                    delete boots;
                    boots = nullptr;
                }
            }
        }
    }
}
}

int level(EntityPlayer *player)
{
    if (player == nullptr || player->inventory == nullptr || Mojang1165Enchantments::soulSpeed == nullptr)
        return 0;
    return EnchantmentHelper::getEnchantmentLevel(Mojang1165Enchantments::SOUL_SPEED_ID,
                                                  player->inventory->armorInventory[0]);
}

bool onSoulSpeedBlock(EntityPlayer *player)
{
    const int_t x = MathHelper::floor_double(player->posX);
    const int_t y = MathHelper::floor_double(player->boundingBox->minY - 0.5000001);
    const int_t z = MathHelper::floor_double(player->posZ);
    return isSoulSpeedBlock(player->worldObj->getBlockId(x, y, z));
}

void tick(EntityPlayer *player)
{
    if (player == nullptr || player->worldObj == nullptr)
        return;

    // canSpawnSoulSpeedParticle / spawnSoulSpeedParticle.
    if (player->ticksExisted % 5 == 0 && player->motionX != 0.0 && player->motionZ != 0.0 &&
        level(player) > 0 && onSoulSpeedBlock(player))
    {
        Random &random = player->getRNG();
        const double feetY = player->boundingBox->minY;
        const double px = player->posX + (random.nextDouble() - 0.5) * (double)player->width;
        const double pz = player->posZ + (random.nextDouble() - 0.5) * (double)player->width;
        player->worldObj->spawnParticle("soul", px, feetY + 0.1, pz,
                                        player->motionX * -0.2, 0.1, player->motionZ * -0.2);
        const float volume = random.nextFloat() * 0.4f + random.nextFloat() > 0.9f ? 0.6f : 0.0f;
        const float pitch = 0.6f + random.nextFloat() * 0.4f;
        // A 0 volume is not heard (SoundEngine.play skips it).
        if (volume > 0.0f)
            player->worldObj->playSoundAtEntity(player, "particle.soul_escape", volume, pitch);
    }

    // onChangedBlock when blockPosition() changes (server side).
    if (player->worldObj->multiplayerWorld)
        return;
    const int_t x = MathHelper::floor_double(player->posX);
    const int_t y = MathHelper::floor_double(player->boundingBox->minY);
    const int_t z = MathHelper::floor_double(player->posZ);
    if (x == player->soulSpeedLastX && y == player->soulSpeedLastY && z == player->soulSpeedLastZ)
        return;
    player->soulSpeedLastX = x;
    player->soulSpeedLastY = y;
    player->soulSpeedLastZ = z;
    refresh(player, blockIdOn(player) != 0);
}

void landed(EntityPlayer *player)
{
    if (player == nullptr || player->worldObj == nullptr || player->worldObj->multiplayerWorld)
        return;
    refresh(player, true);
}

float speedBonus(EntityPlayer *player)
{
    return player != nullptr ? player->soulSpeedBoost : 0.0f;
}

bool ignoresSoulSandSlowdown(EntityPlayer *player)
{
    return player != nullptr && level(player) > 0 && onSoulSpeedBlock(player);
}
}
