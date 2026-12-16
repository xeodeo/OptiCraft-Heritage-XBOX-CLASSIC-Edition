#pragma once

#include <vector>

#include "AttributeModifier.h"

class Attribute;

// net.minecraft.src.AttributeInstance (Java 1.6.4).
class AttributeInstance
{
public:
	virtual ~AttributeInstance() = default;

	virtual const Attribute *getAttribute() const = 0;
	virtual double getBaseValue() const = 0;
	virtual void setAttribute(double value) = 0;
	void setBaseValue(double value) { setAttribute(value); }

	virtual const std::vector<AttributeModifier> &getModifiers() const = 0;
	virtual const AttributeModifier *getModifier(const AttributeUuid &id) const = 0;
	virtual void applyModifier(const AttributeModifier &modifier) = 0;
	virtual void removeModifier(const AttributeModifier &modifier) = 0;
	virtual void removeModifier(const AttributeUuid &id) = 0;
	virtual void removeAllModifiers() = 0;

	virtual double getAttributeValue() const = 0;
};
