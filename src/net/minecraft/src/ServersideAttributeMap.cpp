#include "ServersideAttributeMap.h"

#include "Attribute.h"
#include "ModifiableAttributeInstance.h"
#include "RangedAttribute.h"

AttributeInstance *ServersideAttributeMap::getAttributeInstanceByName(const std::string &name) const
{
	AttributeInstance *inst = BaseAttributeMap::getAttributeInstanceByName(name);
	if (inst != nullptr)
		return inst;

	// Java 1.6.4 ServersideAttributeMap.field_111163_c: fallback lookup by RangedAttribute description.
	for (ModifiableAttributeInstance *candidate : instances)
	{
		const RangedAttribute *ranged = dynamic_cast<const RangedAttribute *>(candidate->getAttribute());
		if (ranged != nullptr && !ranged->getDescription().empty() && equalsIgnoreCase(ranged->getDescription(), name))
			return candidate;
	}
	return nullptr;
}

AttributeInstance *ServersideAttributeMap::registerAttribute(const Attribute *attribute)
{
	if (attribute == nullptr)
		return nullptr;

	// Idempotent in C++ so base and subclass constructors can safely call applyEntityAttributes()
	// without throwing when an attribute is already registered.
	if (AttributeInstance *existing = getAttributeInstance(attribute))
		return existing;

	ModifiableAttributeInstance *created = new ModifiableAttributeInstance(this, attribute);
	instances.push_back(created);
	return created;
}

void ServersideAttributeMap::onAttributeModified(ModifiableAttributeInstance *instance)
{
	if (instance == nullptr || instance->getAttribute() == nullptr || !instance->getAttribute()->getShouldWatch())
		return;

	for (ModifiableAttributeInstance *existing : dirtyInstances)
	{
		if (existing == instance)
			return;
	}
	dirtyInstances.push_back(instance);
}

std::vector<AttributeInstance *> ServersideAttributeMap::getWatchedAttributes() const
{
	std::vector<AttributeInstance *> result;
	for (ModifiableAttributeInstance *inst : instances)
	{
		if (inst->getAttribute() != nullptr && inst->getAttribute()->getShouldWatch())
			result.push_back(inst);
	}
	return result;
}
