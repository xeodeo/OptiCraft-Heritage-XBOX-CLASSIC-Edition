#include "Potion.h"
#include "NewFeature1165Items.h"
#include "java/Arithmetic.h"

#include <algorithm>
#include <sstream>

#include "AttributeInstance.h"
#include "BaseAttributeMap.h"
#include "DamageSource.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "FoodStats.h"
#include "PotionEffect.h"
#include "PotionHealth.h"
#include "SharedMonsterAttributes.h"
#include "World.h"

namespace
{
// Java 1.6.4 PotionAttackDamage: Weakness subtracts 0.5*(amp+1) (op 0); Strength multiplies +130%*(amp+1) (op 2).
class PotionAttackDamage : public Potion
{
public:
	PotionAttackDamage(int potionId, bool isBadEffect, int color)
		: Potion(potionId, isBadEffect, color) {}

	double getAttributeModifierAmount(int amplifier, const AttributeModifier &) const override
	{
		return id == Potion::weakness->id
			? static_cast<double>(-0.5f * static_cast<float>(amplifier + 1))
			: 1.3 * static_cast<double>(amplifier + 1);
	}
};

// Java 1.6.4 PotionHealthBoost: clamps current health down if maxHealth drops when effect ends.
class PotionHealthBoost : public Potion
{
public:
	PotionHealthBoost(int potionId, bool isBadEffect, int color)
		: Potion(potionId, isBadEffect, color) {}

	void removeAttributesModifiersFromEntity(EntityLivingBase *entity, BaseAttributeMap *attributeMap, int amplifier) override
	{
		Potion::removeAttributesModifiersFromEntity(entity, attributeMap, amplifier);
		if (entity != nullptr && entity->getHealth() > entity->getMaxHealth())
			entity->setHealth(entity->getMaxHealth());
	}
};

// Java 1.6.4 PotionAbsoption: grants/removes 4 * (amp + 1) absorption health points.
class PotionAbsorption : public Potion
{
public:
	PotionAbsorption(int potionId, bool isBadEffect, int color)
		: Potion(potionId, isBadEffect, color) {}

	void removeAttributesModifiersFromEntity(EntityLivingBase *entity, BaseAttributeMap *attributeMap, int amplifier) override
	{
		if (entity != nullptr)
			entity->setAbsorptionAmount(entity->getAbsorptionAmount() - static_cast<float>(4 * (amplifier + 1)));
		Potion::removeAttributesModifiersFromEntity(entity, attributeMap, amplifier);
	}

	void applyAttributesModifiersToEntity(EntityLivingBase *entity, BaseAttributeMap *attributeMap, int amplifier) override
	{
		if (entity != nullptr)
			entity->setAbsorptionAmount(entity->getAbsorptionAmount() + static_cast<float>(4 * (amplifier + 1)));
		Potion::applyAttributesModifiersToEntity(entity, attributeMap, amplifier);
	}
};
}

Potion *Potion::potionTypes[Potion::POTION_TYPE_COUNT] = {};
Potion *Potion::moveSpeed = nullptr;
Potion *Potion::moveSlowdown = nullptr;
Potion *Potion::digSpeed = nullptr;
Potion *Potion::digSlowdown = nullptr;
Potion *Potion::damageBoost = nullptr;
Potion *Potion::heal = nullptr;
Potion *Potion::harm = nullptr;
Potion *Potion::jump = nullptr;
Potion *Potion::confusion = nullptr;
Potion *Potion::regeneration = nullptr;
Potion *Potion::resistance = nullptr;
Potion *Potion::fireResistance = nullptr;
Potion *Potion::waterBreathing = nullptr;
Potion *Potion::invisibility = nullptr;
Potion *Potion::blindness = nullptr;
Potion *Potion::nightVision = nullptr;
Potion *Potion::hunger = nullptr;
Potion *Potion::weakness = nullptr;
Potion *Potion::poison = nullptr;
Potion *Potion::wither = nullptr;
Potion *Potion::healthBoost = nullptr;
Potion *Potion::absorption = nullptr;
Potion *Potion::saturation = nullptr;

Potion::Potion(int potionId, bool isBadEffect, int color) :
	id(potionId), name(), statusIconIndex(-1), badEffect(isBadEffect),
	effectiveness(isBadEffect ? 0.5 : 1.0), usable(false), liquidColor(color)
{
	if (id >= 0 && id < POTION_TYPE_COUNT)
		potionTypes[id] = this;
}

void Potion::initPotions()
{
	if (moveSpeed != nullptr)
		return;

	// Java 1.6.4 Potion.java:11-48 with exact attribute modifier UUIDs and operations.
	moveSpeed = (new Potion(1, false, 8171462))
		->setPotionName("potion.moveSpeed")->setIconIndex(0, 0)
		->addAttributeModifier(SharedMonsterAttributes::movementSpeed, "91AEAA56-376B-4498-935B-2F7F68070635", 0.20000000298023224, 2);
	moveSlowdown = (new Potion(2, true, 5926017))
		->setPotionName("potion.moveSlowdown")->setIconIndex(1, 0)
		->addAttributeModifier(SharedMonsterAttributes::movementSpeed, "7107DE5E-7CE8-4030-940E-514C1F160890", -0.15000000596046448, 2);
	digSpeed = (new Potion(3, false, 14270531))->setPotionName("potion.digSpeed")->setIconIndex(2, 0)->setEffectiveness(1.5);
	digSlowdown = (new Potion(4, true, 4866583))->setPotionName("potion.digSlowDown")->setIconIndex(3, 0);
	damageBoost = (new PotionAttackDamage(5, false, 9643043))
		->setPotionName("potion.damageBoost")->setIconIndex(4, 0)
		->addAttributeModifier(SharedMonsterAttributes::attackDamage, "648D7064-6A60-4F59-8ABE-C2C23A6DD7A9", 3.0, 2);
	heal = (new PotionHealth(6, false, 16262179))->setPotionName("potion.heal");
	harm = (new PotionHealth(7, true, 4393481))->setPotionName("potion.harm");
	jump = (new Potion(8, false, 7889559))->setPotionName("potion.jump")->setIconIndex(2, 1);
	confusion = (new Potion(9, true, 5578058))->setPotionName("potion.confusion")->setIconIndex(3, 1)->setEffectiveness(0.25);
	regeneration = (new Potion(10, false, 13458603))->setPotionName("potion.regeneration")->setIconIndex(7, 0)->setEffectiveness(0.25);
	resistance = (new Potion(11, false, 10044730))->setPotionName("potion.resistance")->setIconIndex(6, 1);
	fireResistance = (new Potion(12, false, 14981690))->setPotionName("potion.fireResistance")->setIconIndex(7, 1);
	waterBreathing = (new Potion(13, false, 3035801))->setPotionName("potion.waterBreathing")->setIconIndex(0, 2);
	invisibility = (new Potion(14, false, 8356754))->setPotionName("potion.invisibility")->setIconIndex(0, 1);
	blindness = (new Potion(15, true, 2039587))->setPotionName("potion.blindness")->setIconIndex(5, 1)->setEffectiveness(0.25);
	nightVision = (new Potion(16, false, 2039713))->setPotionName("potion.nightVision")->setIconIndex(4, 1);
	hunger = (new Potion(17, true, 5797459))->setPotionName("potion.hunger")->setIconIndex(1, 1);
	weakness = (new PotionAttackDamage(18, true, 4738376))
		->setPotionName("potion.weakness")->setIconIndex(5, 0)
		->addAttributeModifier(SharedMonsterAttributes::attackDamage, "22653B89-116E-49DC-9B6B-9971489B5BE5", 2.0, 0);
	poison = (new Potion(19, true, 5149489))->setPotionName("potion.poison")->setIconIndex(6, 0)->setEffectiveness(0.25);
	wither = (new Potion(20, true, 3484199))->setPotionName("potion.wither")->setIconIndex(1, 2)->setEffectiveness(0.25);
	healthBoost = (new PotionHealthBoost(21, false, 16284963))
		->setPotionName("potion.healthBoost")->setIconIndex(2, 2)
		->addAttributeModifier(SharedMonsterAttributes::maxHealth, "5D6F0BA2-1186-46AC-B896-C61C5CEE99CC", 4.0, 0);
	absorption = (new PotionAbsorption(22, false, 2445989))->setPotionName("potion.absorption")->setIconIndex(2, 2);
	saturation = (new PotionHealth(23, false, 16262179))->setPotionName("potion.saturation");
	Mojang1165Effects::init();
}

Potion *Potion::getPotion(int potionId)
{
	initPotions();
	return potionId >= 0 && potionId < POTION_TYPE_COUNT ? potionTypes[potionId] : nullptr;
}

Potion *Potion::setIconIndex(int x, int y)
{
	statusIconIndex = x + y * 8;
	return this;
}

int Potion::getId() const
{
	return id;
}

void Potion::performEffect(EntityLivingBase *entity, int amplifier)
{
	if (entity == nullptr)
		return;
	initPotions();

	if (id == regeneration->id)
	{
		if (entity->getHealth() < entity->getMaxHealth())
			entity->heal(1.0f);
	}
	else if (id == poison->id)
	{
		if (entity->getHealth() > 1.0f)
			entity->attackEntityFrom(DamageSource::magic, 1.0f);
	}
	else if (wither != nullptr && id == wither->id)
	{
		entity->attackEntityFrom(DamageSource::wither, 1.0f);
	}
	else if (id == hunger->id && entity->isPlayer())
	{
		static_cast<EntityPlayer *>(entity)->addExhaustion(0.025f * static_cast<float>(amplifier + 1));
	}
	else if (saturation != nullptr && id == saturation->id && entity->isPlayer())
	{
		if (entity->worldObj != nullptr && !entity->worldObj->multiplayerWorld)
			static_cast<EntityPlayer *>(entity)->getFoodStats()->addStats(amplifier + 1, 1.0f);
	}
	else if ((id != heal->id || entity->isEntityUndead()) && (id != harm->id || !entity->isEntityUndead()))
	{
		if ((id == harm->id && !entity->isEntityUndead()) || (id == heal->id && entity->isEntityUndead()))
			entity->attackEntityFrom(DamageSource::magic, static_cast<float>(JavaArithmetic::intShl(6, amplifier)));
	}
	else
	{
		// Java 1.6.4 Potion.java:110: Instant Health heals 4 << amp (reduced from 6 << amp in 1.5.2).
		entity->heal(static_cast<float>(std::max<int_t>(JavaArithmetic::intShl(4, amplifier), 0)));
	}
}

void Potion::affectEntity(EntityLivingBase *source, EntityLivingBase *target, int amplifier, double strength)
{
	if (target == nullptr)
		return;
	initPotions();

	if ((id != heal->id || target->isEntityUndead()) && (id != harm->id || !target->isEntityUndead()))
	{
		if ((id == harm->id && !target->isEntityUndead()) || (id == heal->id && target->isEntityUndead()))
		{
			const int amount = JavaArithmetic::doubleToInt(strength * static_cast<double>(JavaArithmetic::intShl(6, amplifier)) + 0.5);
			if (source == nullptr)
				target->attackEntityFrom(DamageSource::magic, static_cast<float>(amount));
			else
				target->attackEntityFrom(DamageSource::causeIndirectMagicDamage(target, source), static_cast<float>(amount));
		}
	}
	else
	{
		const int amount = JavaArithmetic::doubleToInt(strength * static_cast<double>(JavaArithmetic::intShl(4, amplifier)) + 0.5);
		target->heal(static_cast<float>(amount));
	}
}

bool Potion::isInstant() const
{
	return false;
}

bool Potion::isReady(int duration, int amplifier) const
{
	// Java 1.6.4 Potion.isReady: regeneration slowed to 50 >> amp, poison stays 25 >> amp, wither 40 >> amp.
	if (id == 10)
	{
		int interval = JavaArithmetic::intShr(50, amplifier);
		return interval > 0 ? duration % interval == 0 : true;
	}
	if (id == 19)
	{
		int interval = JavaArithmetic::intShr(25, amplifier);
		return interval > 0 ? duration % interval == 0 : true;
	}
	if (id == 20)
	{
		int interval = JavaArithmetic::intShr(40, amplifier);
		return interval > 0 ? duration % interval == 0 : true;
	}
	return id == 17;
}

Potion *Potion::setPotionName(const jstring &potionName)
{
	name = potionName;
	return this;
}

const jstring &Potion::getName() const
{
	return name;
}

bool Potion::hasStatusIcon() const
{
	return statusIconIndex >= 0;
}

int Potion::getStatusIconIndex() const
{
	return statusIconIndex;
}

bool Potion::getIsBadEffect() const
{
	return badEffect;
}

jstring Potion::getDurationString(const PotionEffect &effect)
{
	if (effect.getIsPotionDurationMax())
		return "**:**";
	int seconds = effect.getDuration() / 20;
	int minutes = seconds / 60;
	seconds %= 60;
	std::ostringstream stream;
	stream << minutes << ':';
	if (seconds < 10)
		stream << '0';
	stream << seconds;
	return stream.str();
}

Potion *Potion::setEffectiveness(double value)
{
	effectiveness = value;
	return this;
}

double Potion::getEffectiveness() const
{
	return effectiveness;
}

Potion *Potion::setPotionUnusable()
{
	usable = true;
	return this;
}

bool Potion::isUsable() const
{
	return usable;
}

int Potion::getLiquidColor() const
{
	return liquidColor;
}

Potion *Potion::addAttributeModifier(const Attribute *attribute, const char *uuidStr, double amount, int_t operation)
{
	if (attribute != nullptr && uuidStr != nullptr)
	{
		AttributeModifier mod(AttributeUuid::fromString(uuidStr), name, amount, operation);
		attributeModifiers.push_back(std::make_pair(attribute, mod));
	}
	return this;
}

void Potion::removeAttributesModifiersFromEntity(EntityLivingBase *, BaseAttributeMap *attributeMap, int)
{
	if (attributeMap == nullptr)
		return;
	for (const auto &entry : attributeModifiers)
	{
		AttributeInstance *inst = attributeMap->getAttributeInstance(entry.first);
		if (inst != nullptr)
			inst->removeModifier(entry.second);
	}
}

void Potion::applyAttributesModifiersToEntity(EntityLivingBase *, BaseAttributeMap *attributeMap, int amplifier)
{
	if (attributeMap == nullptr)
		return;
	for (const auto &entry : attributeModifiers)
	{
		AttributeInstance *inst = attributeMap->getAttributeInstance(entry.first);
		if (inst != nullptr)
		{
			const AttributeModifier &baseMod = entry.second;
			inst->removeModifier(baseMod);
			inst->applyModifier(AttributeModifier(
				baseMod.getID(),
				static_cast<const std::string &>(name) + " " + std::to_string(amplifier),
				getAttributeModifierAmount(amplifier, baseMod),
				baseMod.getOperation()));
		}
	}
}

double Potion::getAttributeModifierAmount(int amplifier, const AttributeModifier &modifier) const
{
	return modifier.getAmount() * static_cast<double>(amplifier + 1);
}
