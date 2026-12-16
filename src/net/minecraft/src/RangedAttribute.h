#pragma once

#include "BaseAttribute.h"

// net.minecraft.src.RangedAttribute (Java 1.6.4): attribute clamped to [minimumValue, maximumValue]
// with an optional human-readable description used as an alias in ServersideAttributeMap.
class RangedAttribute : public BaseAttribute
{
public:
	RangedAttribute(const std::string &unlocalizedName, double defaultValue, double minValue, double maxValue);
	~RangedAttribute() override = default;

	RangedAttribute *setDescription(const std::string &desc);
	const std::string &getDescription() const { return description; }
	RangedAttribute *setShouldWatch(bool watch);

	double clampValue(double value) const override;

private:
	double minimumValue;
	double maximumValue;
	std::string description;
};
