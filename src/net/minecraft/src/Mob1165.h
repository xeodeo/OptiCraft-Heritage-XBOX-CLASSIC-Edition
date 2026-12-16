#pragma once

#include <functional>

#include "java/Type.h"

class Entity;
class EntityAnimal;
class EntityLiving;
class EntityLivingBase;
class EntityPlayer;
class ItemStack;
class Random;
class World;

// Shared pieces of the Mojang 1.16.5 Nether mobs (hoglin, zoglin, piglin,
// piglin brute; buzon 166 step 3) that are not part of the Brain: the
// HoglinBase attack, LivingEntity.knockback with KNOCKBACK_RESISTANCE,
// Mob.serverAiStep, the 1.16.5 loot functions and the block tags they read.
namespace Mob1165
{
// EntityType of a Brain mob (the 1.16.5 code compares EntityType, so an
// EntityPiglinBrute is not a Piglin, as in Java where both extend AbstractPiglin).
enum Kind : int { NONE = 0, HOGLIN, ZOGLIN, PIGLIN, PIGLIN_BRUTE };
Kind kindOf(Entity *e);

// Block id of a NewFeatures block by its 1.16.5 name, -1 when this build has
// no such block (then a tag test on it is simply false).
int blockId(const char *key);
bool blockIs(World *world, int x, int y, int z, const char *key);
// BlockTags.HOGLIN_REPELLENTS: warped_fungus, potted_warped_fungus (no fungus
// pot in this port), nether_portal, respawn_anchor.
bool isHoglinRepellent(World *world, int x, int y, int z);

// 1.16.5 health and damage are float; this engine keeps int half-hearts.
// Fractions round to the nearest half-heart (x.5 up), so 0.5 stays a hit.
int_t damageToInt(float damage);

// Attributes.KNOCKBACK_RESISTANCE: the mob's own value, 0.1 per netherite
// armour piece on a player (ArmorItem modifiers), else 0.
double knockbackResistance(EntityLivingBase *e);
// LivingEntity.knockback(strength, x, z) (1.16.5), resistance included.
void knockback(EntityLivingBase *e, float strength, double x, double z);

// HoglinBase.hurtAndThrowTarget / throwTarget. attackDamage is the mob's
// ATTACK_DAMAGE value; attack knockback is 1.0 for both hoglin and zoglin.
bool hurtAndThrowTarget(EntityLiving *attacker, EntityLivingBase *target, float attackDamage, bool attackerIsBaby);
void throwTarget(EntityLiving *attacker, EntityLivingBase *target);

// DimensionType.piglinSafe(): true only in the Nether.
bool piglinSafe(World *world);

// Mob.serverAiStep after checkDespawn: sensing.tick, navigation.tick,
// customServerAiStep, moveControl/lookControl/jumpControl.tick.
void serverAiStep(EntityLiving *mob, const std::function<void()> &customServerAiStep);

// Plays a 1.16.5 sound event (SoundEvents1165) at the entity.
void playSound(Entity *e, const char *event, float volume, float pitch);

// Animal.handleEntityEvent(18): seven hearts (getRandomX(1), getRandomY()+0.5).
void loveHearts(EntityLivingBase *e);

// Player.usePlayerItem-like: shrink the held stack unless creative.
void usePlayerItem(EntityPlayer *player, ItemStack *stack);

// AgableMob.getSpeedUpSecondsWhenFeeding.
int speedUpSecondsWhenFeeding(int ticksUntilAdult);

// Loot functions with the loot context random (the entity's own random).
// set_count uniform(min, max): Mth.nextInt(random, min, max).
int lootUniformCount(Random &random, int min, int max);
// looting_enchant count uniform(0, 1): count + round(looting * nextFloat).
int lootLooting(Random &random, int count, int looting);
// Drops count items (stack-split by max size), Entity.spawnAtLocation(stack, 0).
void spawnAtLocation(EntityLivingBase *e, int itemId, int count, int damage = 0);

// Mob.convertTo(type, keepEquipment) for the parts the 1.5.2 entities have:
// position and angles, baby flag (setBaby), persistence; the caller has
// already built `into`. Spawns it and removes `from`. Returns false (and
// deletes `into`) when the world refuses it.
bool finishConversion(EntityLiving *from, EntityLiving *into);
}
