#include "BaseAttributeMap.h"

#include <cctype>

#include "Attribute.h"
#include "ModifiableAttributeInstance.h"

BaseAttributeMap::~BaseAttributeMap()
{
	for (ModifiableAttributeInstance *inst : instances)
		delete inst;
	instances.clear();
}

bool BaseAttributeMap::equalsIgnoreCase(const std::string &a, const std::string &b)
{
	if (a.size() != b.size())
		return false;
	for (std::size_t i = 0; i < a.size(); ++i)
	{
		if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
			return false;
	}
	return true;
}

AttributeInstance *BaseAttributeMap::getAttributeInstance(const Attribute *attribute) const
{
	if (attribute == nullptr)
		return nullptr;
	for (ModifiableAttributeInstance *inst : instances)
	{
		if (inst->getAttribute() == attribute)
			return inst;
	}
	return nullptr;
}

AttributeInstance *BaseAttributeMap::getAttributeInstanceByName(const std::string &name) const
{
	for (ModifiableAttributeInstance *inst : instances)
	{
		if (inst->getAttribute() != nullptr && equalsIgnoreCase(inst->getAttribute()->getAttributeUnlocalizedName(), name))
			return inst;
	}
	return nullptr;
}

void BaseAttributeMap::onAttributeModified(ModifiableAttributeInstance *)
{
}

void BaseAttributeMap::removeAttributeModifiers(const AttributeModifierList &modifiers)
{
	for (const auto &entry : modifiers)
	{
		AttributeInstance *inst = getAttributeInstanceByName(entry.first);
		if (inst != nullptr)
			inst->removeModifier(entry.second);
	}
}

void BaseAttributeMap::applyAttributeModifiers(const AttributeModifierList &modifiers)
{
	for (const auto &entry : modifiers)
	{
		AttributeInstance *inst = getAttributeInstanceByName(entry.first);
		if (inst != nullptr)
		{
			inst->removeModifier(entry.second);
			inst->applyModifier(entry.second);
		}
	}
}
