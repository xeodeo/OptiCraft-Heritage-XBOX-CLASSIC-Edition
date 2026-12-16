#pragma once

#include <vector>

#include "AttributeInstance.h"

class BaseAttributeMap;

// net.minecraft.src.ModifiableAttributeInstance (Java 1.6.4).
// Uses a single flat vector of modifiers (typically 0-3 per attribute) instead of
// Java's 5 HashMaps/HashSets to stay lean inside the 64 MB Xbox memory budget.
class ModifiableAttributeInstance : public AttributeInstance
{
public:
	ModifiableAttributeInstance(BaseAttributeMap *attributeMap, const Attribute *attribute);
	~ModifiableAttributeInstance() override = default;

	const Attribute *getAttribute() const override { return attribute; }
	double getBaseValue() const override { return baseValue; }
	void setAttribute(double value) override;

	const std::vector<AttributeModifier> &getModifiers() const override { return modifiers; }
	const AttributeModifier *getModifier(const AttributeUuid &id) const override;
	void applyModifier(const AttributeModifier &modifier) override;
	void removeModifier(const AttributeModifier &modifier) override;
	void removeModifier(const AttributeUuid &id) override;
	void removeAllModifiers() override;

	double getAttributeValue() const override;

private:
	void flagForUpdate();
	double computeValue() const;

	BaseAttributeMap *attributeMap;
	const Attribute *attribute;
	std::vector<AttributeModifier> modifiers;
	double baseValue;
	mutable bool needsUpdate;
	mutable double cachedValue;
};
