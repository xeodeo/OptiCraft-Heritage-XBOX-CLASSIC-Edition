#pragma once

#include <vector>

#include "BaseAttributeMap.h"

// net.minecraft.src.ServersideAttributeMap (Java 1.6.4).
// Also matches RangedAttribute descriptions by name and tracks dirty watched instances
// (ready for Packet44UpdateAttributes in phase 9).
class ServersideAttributeMap : public BaseAttributeMap
{
public:
	ServersideAttributeMap() = default;
	~ServersideAttributeMap() override = default;

	AttributeInstance *getAttributeInstanceByName(const std::string &name) const override;
	AttributeInstance *registerAttribute(const Attribute *attribute) override;

	void onAttributeModified(ModifiableAttributeInstance *instance) override;

	std::vector<ModifiableAttributeInstance *> &getDirtyInstances() { return dirtyInstances; }
	std::vector<AttributeInstance *> getWatchedAttributes() const;

private:
	std::vector<ModifiableAttributeInstance *> dirtyInstances;
};
