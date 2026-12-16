#pragma once

#include <string>
#include <vector>

#include "AttributeModifier.h"

class Attribute;
class AttributeInstance;
class ModifiableAttributeInstance;

// net.minecraft.src.BaseAttributeMap (Java 1.6.4).
// Stores instances in a compact vector (3-6 attributes per living entity) to minimize
// per-entity heap allocations on 64 MB Xbox / 32 MB PS2.
class BaseAttributeMap
{
public:
	BaseAttributeMap() = default;
	virtual ~BaseAttributeMap();

	virtual AttributeInstance *getAttributeInstance(const Attribute *attribute) const;
	virtual AttributeInstance *getAttributeInstanceByName(const std::string &name) const;
	virtual AttributeInstance *registerAttribute(const Attribute *attribute) = 0;

	const std::vector<ModifiableAttributeInstance *> &getAllAttributes() const { return instances; }

	virtual void onAttributeModified(ModifiableAttributeInstance *instance);

	void removeAttributeModifiers(const AttributeModifierList &modifiers);
	void applyAttributeModifiers(const AttributeModifierList &modifiers);

protected:
	static bool equalsIgnoreCase(const std::string &a, const std::string &b);

	std::vector<ModifiableAttributeInstance *> instances;
};
