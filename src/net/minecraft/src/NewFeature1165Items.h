#pragma once

#include <string>

#include "java/Type.h"

class CraftingManager;
class Enchantment;
class EntityPlayer;
class Item;
class Potion;

// Mojang 1.16.5 items and enchantments the 1.16.5 Nether structures need
// (buzon 166, step 2: bastion / ruined portal loot). Only reachable in
// NewFeatures worlds: worlds without it keep the 1.5.2 enchanting, loot and
// creative lists exactly as they were.

// en_us / es_es names from the 1.16.5 language files for the keys the port
// adds outside the NewFeatures tables (enchantments, effects, items).
namespace Mojang1165Names
{
const char *find(const std::string &key, bool spanish);
}

// Item ids after the NewFeatures item table (2300..2353), never moved.
namespace Mojang1165Items
{
constexpr int FIRST_ID = 2354;
constexpr int MUSIC_DISC_PIGSTEP_ID = 2354;
constexpr int SPECTRAL_ARROW_ID = 2355;
constexpr int CROSSBOW_ID = 2356;
constexpr int SHIELD_ID = 2357;
constexpr int WARPED_FUNGUS_ON_A_STICK_ID = 2358;
constexpr int LAST_ID = 2358;

// item/generated sprites in the NewFeatures item atlas (make_newfeatures_pak.py
// MOJANG1165_ITEM_ICONS).
constexpr int ICON_MUSIC_DISC_PIGSTEP = 54;
constexpr int ICON_SPECTRAL_ARROW = 55;
// crossbow.json and its overrides.
constexpr int ICON_CROSSBOW_STANDBY = 56;
constexpr int ICON_CROSSBOW_PULLING_0 = 57;
constexpr int ICON_CROSSBOW_PULLING_1 = 58;
constexpr int ICON_CROSSBOW_PULLING_2 = 59;
constexpr int ICON_CROSSBOW_ARROW = 85;
constexpr int ICON_CROSSBOW_FIREWORK = 86;
constexpr int ICON_WARPED_FUNGUS_ON_A_STICK = 87;

extern Item *musicDiscPigstep;
extern Item *spectralArrow;
extern Item *crossbow;
extern Item *shield;
extern Item *warpedFungusOnAStick;

// Recipes (CraftingManager), gated by output like the other NewFeatures items.
void addRecipes(CraftingManager *manager);

// from Mojang 1.16.5 Player.getProjectile for a bow: the first inventory slot
// holding an arrow or a spectral arrow (-1: none).
int findBowAmmoSlot(EntityPlayer *player);

// From NewFeatures::registerItems / initCreativeTabs.
void registerItems();
void initCreativeTabs();
inline bool isItem(int itemId) { return itemId >= FIRST_ID && itemId <= LAST_ID; }
}

// from Mojang 1.16.5 MobEffects.GLOWING (numeric id 24 in 1.16.5 too):
// NEUTRAL, colour 9740385, no tick effect. Its outline is not done yet.
namespace Mojang1165Effects
{
constexpr int GLOWING_ID = 24;
extern Potion *glowing;
// From Potion::initPotions.
void init();
// mob_effect/glowing.png (18x18) in the NewFeatures item atlas at this pixel.
constexpr int GLOWING_ICON_X = 0;
constexpr int GLOWING_ICON_Y = 224;
}

namespace Mojang1165Enchantments
{
// 1.16.5 saves enchantments by name; 1.5.2 stores a numeric id in "ench".
// These ids are the port's, after the highest 1.12 id (71), so no 1.5.2 or
// later numeric id is ever reused.
constexpr int FIRST_ID = 80;
constexpr int SOUL_SPEED_ID = 80;
constexpr int QUICK_CHARGE_ID = 81;
constexpr int MULTISHOT_ID = 82;
constexpr int PIERCING_ID = 83;

extern Enchantment *soulSpeed;
extern Enchantment *quickCharge;
extern Enchantment *multishot;
extern Enchantment *piercing;

// Called from Enchantment::initEnchantments, before field_92090_c is built
// (they are left out of it: 1.5.2 random books and librarian trades).
void init();
void clear();

bool is1165(const Enchantment *enchantment);
// from Mojang 1.16.5 Enchantment.isTreasureOnly (never from the enchanting table).
bool isTreasureOnly(const Enchantment *enchantment);
// Creative books and the enchanting table only offer them in NewFeatures worlds.
bool allowedInCurrentWorld(const Enchantment *enchantment);
}

// from Mojang 1.16.5 LivingEntity soul speed (only players wear boots in the port).
namespace Mojang1165SoulSpeed
{
// EnchantmentHelper.getEnchantmentLevel(SOUL_SPEED, entity): the boots.
int level(EntityPlayer *player);
// onSoulSpeedBlock: getBlockPosBelowThatAffectsMyMovement is tag SOUL_SPEED_BLOCKS.
bool onSoulSpeedBlock(EntityPlayer *player);
// LivingEntity.baseTick part: particle + sound every 5 ticks, and
// onChangedBlock when the block position changes.
void tick(EntityPlayer *player);
// checkFallDamage on landing: removeSoulSpeed + tryAddSoulSpeed.
void landed(EntityPlayer *player);
// The ADDITION modifier on MOVEMENT_SPEED: 0.03 * (1 + level * 0.35), 0 without it.
float speedBonus(EntityPlayer *player);
// getBlockSpeedFactor: soul sand does not slow a soul speed wearer.
bool ignoresSoulSandSlowdown(EntityPlayer *player);
}
