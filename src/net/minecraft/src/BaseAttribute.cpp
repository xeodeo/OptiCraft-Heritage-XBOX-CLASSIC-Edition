#include "BaseAttribute.h"

BaseAttribute::BaseAttribute(const std::string &unlocalizedNameIn, double defaultValueIn)
	: unlocalizedName(unlocalizedNameIn), defaultValue(defaultValueIn), shouldWatch(false)
{
}

BaseAttribute *BaseAttribute::setShouldWatch(bool watch)
{
	shouldWatch = watch;
	return this;
}
