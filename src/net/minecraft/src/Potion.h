#pragma once

#include <utility>
#include <vector>

#include "AttributeModifier.h"
#include "java/String.h"

class Attribute;
class BaseAttributeMap;
class EntityLivingBase;
class PotionEffect;

// net.minecraft.src.Potion (Java 1.6.4):
// includes attribute-modifier bindings (moveSpeed, moveSlowdown, damageBoost, weakness,
// healthBoost, absorption, saturation) applied/removed via EntityLivingBase.
class Potion
{
public:
	Potion(int id, bool badEffect, int liquidColor);
	virtual ~Potion() = default;

	static void initPotions();
	static Potion *getPotion(int id);

	Potion *setIconIndex(int x, int y);
	int getId() const;
	virtual void performEffect(EntityLivingBase *entity, int amplifier);
	virtual void affectEntity(EntityLivingBase *source, EntityLivingBase *target, int amplifier, double strength);
	virtual bool isInstant() const;
	virtual bool isReady(int duration, int amplifier) const;
	Potion *setPotionName(const jstring &name);
	const jstring &getName() const;
	bool hasStatusIcon() const;
	int getStatusIconIndex() const;
	bool getIsBadEffect() const;
	static jstring getDurationString(const PotionEffect &effect);
	Potion *setEffectiveness(double effectiveness);
	double getEffectiveness() const;
	Potion *setPotionUnusable();
	bool isUsable() const;
	int getLiquidColor() const;

	// Java 1.6.4 Potion attribute modifier API (func_111184_a, apply/remove, func_111183_a).
	Potion *addAttributeModifier(const Attribute *attribute, const char *uuidStr, double amount, int_t operation);
	virtual void removeAttributesModifiersFromEntity(EntityLivingBase *entity, BaseAttributeMap *attributeMap, int amplifier);
	virtual void applyAttributesModifiersToEntity(EntityLivingBase *entity, BaseAttributeMap *attributeMap, int amplifier);
	virtual double getAttributeModifierAmount(int amplifier, const AttributeModifier &modifier) const;
	// Java 1.6.4 Potion.func_111186_k: the attribute modifiers this effect applies (potion tooltips).
	const std::vector<std::pair<const Attribute *, AttributeModifier>> &getAttributeModifierMap() const { return attributeModifiers; }

	static constexpr int POTION_TYPE_COUNT = 32;
	static Potion *potionTypes[POTION_TYPE_COUNT];
	static Potion *moveSpeed;
	static Potion *moveSlowdown;
	static Potion *digSpeed;
	static Potion *digSlowdown;
	static Potion *damageBoost;
	static Potion *heal;
	static Potion *harm;
	static Potion *jump;
	static Potion *confusion;
	static Potion *regeneration;
	static Potion *resistance;
	static Potion *fireResistance;
	static Potion *waterBreathing;
	static Potion *invisibility;
	static Potion *blindness;
	static Potion *nightVision;
	static Potion *hunger;
	static Potion *weakness;
	static Potion *poison;
	static Potion *wither;
	static Potion *healthBoost;
	static Potion *absorption;
	static Potion *saturation;

	const int id;

protected:
	std::vector<std::pair<const Attribute *, AttributeModifier>> attributeModifiers;
	jstring name;
	int statusIconIndex;
	bool badEffect;
	double effectiveness;
	bool usable;
	int liquidColor;
};
