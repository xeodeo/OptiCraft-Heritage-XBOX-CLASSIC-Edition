#include "EntityMob.h"
#include "EnchantmentHelper.h"
#include "EnchantmentThorns.h"
#include "java/Arithmetic.h"

#include "AttributeInstance.h"
#include "AxisAlignedBB.h"
#include "BaseAttributeMap.h"
#include "DamageSource.h"
#include "EntityPlayer.h"
#include "ItemAxe.h"
#include "ItemShield.h"
#include "ItemStack.h"
#include "EnumSkyBlock.h"
#include "MathHelper.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "SharedMonsterAttributes.h"
#include "World.h"
#include "WorldProvider.h"
#include "platform/PlatformConfig.h"

EntityMob::EntityMob(World *world)
	: EntityCreature(world), attackStrength(2)
{
	experienceValue = 5;
	EntityMob::applyEntityAttributes();
}

void EntityMob::applyEntityAttributes()
{
	EntityCreature::applyEntityAttributes();
	getAttributeMap()->registerAttribute(SharedMonsterAttributes::attackDamage);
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

bool EntityMob::attackEntityFrom(Entity *entity, float damage)
{
	if (!EntityCreature::attackEntityFrom(entity, damage))
		return false;
	if (riddenByEntity != entity && ridingEntity != entity && entity != this)
		playerToAttack = entity;
	return true;
}

bool EntityMob::attackEntityFrom(const DamageSource &source, float damage)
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
	// Java 1.6.4 EntityMob.attackEntityAsMob: read attackDamage attribute (which already includes
	// held weapon modifiers and Strength/Weakness potion modifiers).
	AttributeInstance *dmgAttr = getEntityAttribute(SharedMonsterAttributes::attackDamage);
	float damage = dmgAttr != nullptr ? static_cast<float>(dmgAttr->getAttributeValue()) : static_cast<float>(getAttackStrength(target));

	int_t knockback = 0;
	if (target->isLiving())
	{
		EntityLivingBase *livingTarget = static_cast<EntityLivingBase *>(target);
		damage += static_cast<float>(EnchantmentHelper::getEnchantmentModifierLiving(this, livingTarget));
		knockback += EnchantmentHelper::getKnockbackModifier(this, livingTarget);
	}

	const bool hit = target->attackEntityFrom(DamageSource::causeMobDamage(this), damage);
	if (hit)
	{
		if (knockback > 0)
		{
			target->addVelocity(
				static_cast<double>(-MathHelper::sin(rotationYaw * 3.1415927f / 180.0f) * static_cast<float>(knockback) * 0.5f),
				0.1,
				static_cast<double>(MathHelper::cos(rotationYaw * 3.1415927f / 180.0f) * static_cast<float>(knockback) * 0.5f));
			motionX *= 0.6;
			motionZ *= 0.6;
		}
		const int_t fireAspect = EnchantmentHelper::getFireAspectModifier(this);
		if (fireAspect > 0)
		{
			target->setFire(fireAspect * 4);
		}
		if (target->isLiving())
		{
			EnchantmentThorns::func_92096_a(this, static_cast<EntityLivingBase *>(target), rand);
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
	// Only where there is a sky: the End's clock stands at noon, so without the
	// hasNoSky test no enderman ever spawned on its surface.
	if (!worldObj->worldProvider->hasNoSky && !worldObj->isThundering() && worldObj->isDaytime() && worldObj->canBlockSeeTheSky(x, y, z))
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
