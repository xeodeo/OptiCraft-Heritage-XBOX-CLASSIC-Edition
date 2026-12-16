#include "ModifiableAttributeInstance.h"

#include "Attribute.h"
#include "BaseAttributeMap.h"

ModifiableAttributeInstance::ModifiableAttributeInstance(BaseAttributeMap *attributeMapIn, const Attribute *attributeIn)
	: attributeMap(attributeMapIn),
	  attribute(attributeIn),
	  baseValue(attributeIn != nullptr ? attributeIn->getDefaultValue() : 0.0),
	  needsUpdate(true),
	  cachedValue(baseValue)
{
}

void ModifiableAttributeInstance::setAttribute(double value)
{
	if (value != baseValue)
	{
		baseValue = value;
		flagForUpdate();
	}
}

const AttributeModifier *ModifiableAttributeInstance::getModifier(const AttributeUuid &id) const
{
	for (const AttributeModifier &mod : modifiers)
	{
		if (mod.getID() == id)
			return &mod;
	}
	return nullptr;
}

void ModifiableAttributeInstance::applyModifier(const AttributeModifier &modifier)
{
	// Replace an existing modifier with the same UUID rather than throwing (safe across NBT/potion updates).
	for (AttributeModifier &mod : modifiers)
	{
		if (mod.getID() == modifier.getID())
		{
			mod = modifier;
			flagForUpdate();
			return;
		}
	}
	modifiers.push_back(modifier);
	flagForUpdate();
}

void ModifiableAttributeInstance::removeModifier(const AttributeModifier &modifier)
{
	removeModifier(modifier.getID());
}

void ModifiableAttributeInstance::removeModifier(const AttributeUuid &id)
{
	for (std::size_t i = 0; i < modifiers.size(); ++i)
	{
		if (modifiers[i].getID() == id)
		{
			modifiers.erase(modifiers.begin() + static_cast<std::ptrdiff_t>(i));
			flagForUpdate();
			return;
		}
	}
}

void ModifiableAttributeInstance::removeAllModifiers()
{
	if (!modifiers.empty())
	{
		modifiers.clear();
		flagForUpdate();
	}
}

void ModifiableAttributeInstance::flagForUpdate()
{
	needsUpdate = true;
	if (attributeMap != nullptr)
		attributeMap->onAttributeModified(this);
}

double ModifiableAttributeInstance::getAttributeValue() const
{
	if (needsUpdate)
	{
		cachedValue = computeValue();
		needsUpdate = false;
	}
	return cachedValue;
}

double ModifiableAttributeInstance::computeValue() const
{
	// Java 1.6.4 ModifiableAttributeInstance.func_111129_g:
	// op 0 adds to base, op 1 adds base*amount, op 2 multiplies running total by (1 + amount).
	double v0 = baseValue;
	for (const AttributeModifier &mod : modifiers)
	{
		if (mod.getOperation() == AttributeModifier::OPERATION_ADDITION)
			v0 += mod.getAmount();
	}

	double v1 = v0;
	for (const AttributeModifier &mod : modifiers)
	{
		if (mod.getOperation() == AttributeModifier::OPERATION_MULTIPLY_BASE)
			v1 += v0 * mod.getAmount();
	}

	for (const AttributeModifier &mod : modifiers)
	{
		if (mod.getOperation() == AttributeModifier::OPERATION_MULTIPLY_TOTAL)
			v1 *= 1.0 + mod.getAmount();
	}

	return attribute != nullptr ? attribute->clampValue(v1) : v1;
}
