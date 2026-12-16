#pragma once

#include <string>

// net.minecraft.src.Attribute (Java 1.6.4): base interface for an entity attribute
// such as generic.maxHealth or generic.movementSpeed.
class Attribute
{
public:
	virtual ~Attribute() = default;

	virtual const std::string &getAttributeUnlocalizedName() const = 0;
	virtual double clampValue(double value) const = 0;
	virtual double getDefaultValue() const = 0;
	virtual bool getShouldWatch() const = 0;
};
