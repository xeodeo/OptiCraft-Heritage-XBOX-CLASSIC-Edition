#include "RangedAttribute.h"

RangedAttribute::RangedAttribute(const std::string &unlocalizedNameIn, double defaultValueIn, double minValueIn, double maxValueIn)
	: BaseAttribute(unlocalizedNameIn, defaultValueIn), minimumValue(minValueIn), maximumValue(maxValueIn)
{
	if (minimumValue > maximumValue)
	{
		double tmp = minimumValue;
		minimumValue = maximumValue;
		maximumValue = tmp;
	}
}

RangedAttribute *RangedAttribute::setDescription(const std::string &desc)
{
	description = desc;
	return this;
}

RangedAttribute *RangedAttribute::setShouldWatch(bool watch)
{
	BaseAttribute::setShouldWatch(watch);
	return this;
}

double RangedAttribute::clampValue(double value) const
{
	if (value < minimumValue)
		value = minimumValue;
	if (value > maximumValue)
		value = maximumValue;
	return value;
}
