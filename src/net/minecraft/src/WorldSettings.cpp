#include "WorldSettings.h"

WorldSettings::WorldSettings(int64_t worldSeed, int_t type, bool featuresEnabled,
                             bool hardcore, WorldType *worldType, int_t sizeType) :
	seed(worldSeed), gameType(type), mapFeaturesEnabled(featuresEnabled),
	hardcoreEnabled(hardcore), terrainType(worldType), worldSizeType(sizeType)
{
}

int64_t WorldSettings::getSeed() const
{
	return seed;
}

int_t WorldSettings::getGameType() const
{
	return gameType;
}

bool WorldSettings::getHardcoreEnabled() const
{
	return hardcoreEnabled;
}

bool WorldSettings::isMapFeaturesEnabled() const
{
	return mapFeaturesEnabled;
}

WorldType *WorldSettings::getTerrainType() const
{
	return terrainType;
}

bool WorldSettings::isLimitedWorld() const
{
	return worldSizeType != 0;
}

int_t WorldSettings::getWorldSizeType() const
{
	return worldSizeType;
}

WorldSettings *WorldSettings::enableBonusChest()
{
	bonusChestEnabled = true;
	return this;
}

bool WorldSettings::isBonusChestEnabled() const
{
	return bonusChestEnabled;
}

WorldSettings *WorldSettings::enableCommands()
{
	commandsAllowed = true;
	return this;
}

bool WorldSettings::areCommandsAllowed() const
{
	return commandsAllowed;
}

WorldSettings *WorldSettings::enableNewFeatures(bool enabled)
{
	newFeaturesEnabled = enabled;
	return this;
}

bool WorldSettings::isNewFeaturesEnabled() const
{
	return newFeaturesEnabled;
}

WorldSettings *WorldSettings::func_82750_a(const jstring &options)
{
	field_82751_h = options;
	return this;
}

const jstring &WorldSettings::getGeneratorOptions() const
{
	return field_82751_h;
}



