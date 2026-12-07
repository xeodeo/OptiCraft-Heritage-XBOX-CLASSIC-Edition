#include "EntityMob.h"
#include "EnchantmentThorns.h"
#include "java/Arithmetic.h"

#include "AxisAlignedBB.h"
#include "DamageSource.h"
#include "EntityPlayer.h"
#include "ItemAxe.h"
#include "ItemShield.h"
#include "ItemStack.h"
#include "EnumSkyBlock.h"
#include "MathHelper.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"
#include "platform/PlatformConfig.h"

EntityMob::EntityMob(World *world)
	: EntityCreature(world), attackStrength(2)
{
	experienceValue = 5;
}

void EntityMob::onLivingUpdate()
{
	if (getEntityBrightness(1.0f) > 0.5f)
		entityAge += 2;
	EntityCreature::onLivingUpdate();
}

void EntityMob::onUpdate()
{
	EntityCreature::onUpdate();
	if (!worldObj->multiplayerWorld && worldObj->difficultySetting == 0)
		setEntityDead();
}

Entity *EntityMob::findPlayerToAttack()
{
	EntityPlayer *player = worldObj->getClosestVulnerablePlayerToEntity(this, 16.0);
	return player != nullptr && canEntityBeSeen(player) ? player : nullptr;
}

bool EntityMob::attackEntityFrom(Entity *entity, int_t damage)
{
	if (!EntityCreature::attackEntityFrom(entity, damage))
		return false;
	if (riddenByEntity != entity && ridingEntity != entity && entity != this)
		playerToAttack = entity;
	return true;
}

bool EntityMob::attackEntityFrom(const DamageSource &source, int_t damage)
{
	if (!EntityCreature::attackEntityFrom(source, damage))
		return false;
	Entity *entity = source.getEntity();
	if (riddenByEntity != entity && ridingEntity != entity && entity != this)
		playerToAttack = entity;
	return true;
}

bool EntityMob::attackEntityAsMob(Entity *target)
{
	if (target == nullptr)
		return false;

	Potion::initPotions();
	int_t damage = attackStrength;
	if (isPotionActive(Potion::damageBoost))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::damageBoost);
		if (effect != nullptr)
			damage += JavaArithmetic::intShl(3, effect->getAmplifier());
	}
	if (isPotionActive(Potion::weakness))
	{
		PotionEffect *effect = getActivePotionEffect(Potion::weakness);
		if (effect != nullptr)
			damage -= JavaArithmetic::intShl(2, effect->getAmplifier());
	}

	const bool hit = target->attackEntityFrom(DamageSource::causeMobDamage(this), damage);
	// Java 1.5.2: the target's Thorns armour hits back.
	if (hit && target->isLiving())
	{
		EnchantmentThorns::func_92096_a(this, static_cast<EntityLiving *>(target), rand);
		// from Mojang 1.16.5 Mob.maybeDisableShield: axe-wielding mob hitting a
		// player who is raising a shield has a 25% chance to disable it.
		if (EntityPlayer *player = dynamic_cast<EntityPlayer *>(target))
		{
			ItemStack *weapon = getHeldItem();
			if (weapon != nullptr && dynamic_cast<ItemAxe *>(weapon->getItem()) != nullptr &&
				player->isUsingItem() && ItemShield::isShield(player->getItemInUse()))
				player->disableShield(false);
		}
	}
	return hit;
}

void EntityMob::attackEntity(Entity *entity, float distance)
{
	if (entity != nullptr && attackTime <= 0 && distance < 2.0f && entity->boundingBox->maxY > boundingBox->minY &&
		entity->boundingBox->minY < boundingBox->maxY)
	{
		attackTime = 20;
		attackEntityAsMob(entity);
	}
}

float EntityMob::getBlockPathWeight(int_t x, int_t y, int_t z)
{
	return 0.5f - worldObj->getLightBrightness(x, y, z);
}

bool EntityMob::isValidLightLevel()
{
	const int_t x = MathHelper::floor_double(posX);
	const int_t y = MathHelper::floor_double(boundingBox->minY);
	const int_t z = MathHelper::floor_double(posZ);
#if PLATFORM_XBOX
	// Under the open sky in daytime the light is always too high for a
	// monster. A chunk that has just come in from the background thread may
	// not have its sky light filled in yet, which let creepers spawn in the
	// sun on fresh terrain; this keeps the vanilla result without waiting.
	if (!worldObj->isThundering() && worldObj->isDaytime() && worldObj->canBlockSeeTheSky(x, y, z))
		return false;
#endif
	if (worldObj->getSavedLightValue(EnumSkyBlock::Sky, x, y, z) > rand.nextInt(32))
		return false;

	int_t light = worldObj->getBlockLightValue(x, y, z);
	if (worldObj->isThundering())
	{
		const int_t previous = worldObj->skylightSubtracted;
		worldObj->skylightSubtracted = 10;
		light = worldObj->getBlockLightValue(x, y, z);
		worldObj->skylightSubtracted = previous;
	}
	return light <= rand.nextInt(8);
}

bool EntityMob::getCanSpawnHere()
{
	return isValidLightLevel() && EntityCreature::getCanSpawnHere();
}
