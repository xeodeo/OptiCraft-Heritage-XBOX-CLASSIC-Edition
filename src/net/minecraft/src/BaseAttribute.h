#pragma once

#include "Attribute.h"

// net.minecraft.src.BaseAttribute (Java 1.6.4).
class BaseAttribute : public Attribute
{
public:
	BaseAttribute(const std::string &unlocalizedName, double defaultValue);
	~BaseAttribute() override = default;

	const std::string &getAttributeUnlocalizedName() const override { return unlocalizedName; }
	double getDefaultValue() const override { return defaultValue; }
	bool getShouldWatch() const override { return shouldWatch; }
	BaseAttribute *setShouldWatch(bool watch);

private:
	std::string unlocalizedName;
	double defaultValue;
	bool shouldWatch;
};
