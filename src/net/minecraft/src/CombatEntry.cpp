#include "CombatEntry.h"

#include <cfloat>

#include "Entity.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "ItemStack.h"

CombatEntry::CombatEntry(const DamageSource &source, int_t time, float healthBefore, float damage,
                         const std::string &fallSuffix, float fallDist)
	: damageSrc(source)
	, timeTicks(time)
	, damageAmount(damage)
	, healthBeforeHit(healthBefore)
	, fallLocation(fallSuffix)
	, fallDistance(fallDist)
	, livingAttacker(false)
	, playerAttacker(false)
	, attackerEntityId(-1)
{
	Entity *attacker = source.getEntity();
	if (attacker != nullptr)
	{
		attackerEntityId = attacker->entityId;
		attackerName = attacker->getTranslatedEntityName();
		livingAttacker = attacker->isLiving();
		playerAttacker = attacker->isPlayer();
		if (livingAttacker)
		{
			EntityLivingBase *living = static_cast<EntityLivingBase *>(attacker);
			ItemStack *held = living->getHeldItem();
			if (held != nullptr && held->hasDisplayName())
				attackerItemName = held->getDisplayName();
		}
	}
}

float CombatEntry::getFallDistance() const
{
	return (damageSrc.getDamageType() == DamageSource::outOfWorld.getDamageType()) ? FLT_MAX : fallDistance;
}
