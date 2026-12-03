#include "WorldInfo.h"

#include "EntityPlayer.h"
#include "NBTTagCompound.h"
#include "WorldType.h"
#include "WorldSettings.h"
#include "java/System.h"

std::string (*WorldInfo::modsSignatureProvider)() = nullptr;
const char *(*WorldInfo::gameVersionProvider)() = nullptr;

WorldInfo::WorldInfo(NBTTagCompound *nbttagcompound)
{
	WorldType::initialize();
	randomSeed = nbttagcompound->getLong("RandomSeed");
	gameType = nbttagcompound->getInteger("GameType");
	mapFeaturesEnabled = nbttagcompound->hasKey("MapFeatures") ? nbttagcompound->getBoolean("MapFeatures") : true;
	bonusChestEnabled = nbttagcompound->hasKey("bonusChestEnabled") ? nbttagcompound->getBoolean("bonusChestEnabled") : false;
	newFeaturesEnabled = nbttagcompound->hasKey("NewFeatures") ? nbttagcompound->getBoolean("NewFeatures") : false;
	hardcore = nbttagcompound->getBoolean("hardcore");
	// Java 1.5.2: old saves without "allowCommands" allow cheats only in Creative worlds.
	if (nbttagcompound->hasKey("allowCommands"))
		allowCommands = nbttagcompound->getBoolean("allowCommands");
	else
		allowCommands = (gameType == 1);
	if (nbttagcompound->hasKey("GameRules"))
		theGameRules.readGameRulesFromNBT(nbttagcompound->getCompoundTag("GameRules"));
	terrainType = WorldType::DEFAULT;
	if (nbttagcompound->hasKey("generatorName"))
	{
		terrainType = WorldType::parseWorldType(nbttagcompound->getString("generatorName"));
		if (terrainType == nullptr)
			terrainType = WorldType::DEFAULT;
		else if (terrainType->func_48626_e())
		{
			const int_t generatorVersion = nbttagcompound->hasKey("generatorVersion")
				? nbttagcompound->getInteger("generatorVersion")
				: 0;
			terrainType = terrainType->func_48629_a(generatorVersion);
		}
		if (nbttagcompound->hasKey("generatorOptions"))
			generatorOptions = nbttagcompound->getString("generatorOptions");
	}
	spawnX = nbttagcompound->getInteger("SpawnX");
	spawnY = nbttagcompound->getInteger("SpawnY");
	spawnZ = nbttagcompound->getInteger("SpawnZ");
	totalTime = nbttagcompound->getLong("Time");
	if (nbttagcompound->hasKey("DayTime"))
		worldTime = nbttagcompound->getLong("DayTime");
	else
		worldTime = totalTime;
	lastTimePlayed = nbttagcompound->getLong("LastPlayed");
	sizeOnDisk = nbttagcompound->getLong("SizeOnDisk");
	levelName = nbttagcompound->getString("LevelName");
	if (nbttagcompound->hasKey("OptiCraftVersion"))
	{
		optiCraftVersion = nbttagcompound->getString("OptiCraftVersion");
		optiCraftMods = nbttagcompound->getString("OptiCraftMods");
	}
	saveVersion = nbttagcompound->getInteger("version");
	rainTime = nbttagcompound->getInteger("rainTime");
	raining = nbttagcompound->getBoolean("raining");
	thunderTime = nbttagcompound->getInteger("thunderTime");
	thundering = nbttagcompound->getBoolean("thundering");
	if (nbttagcompound->hasKey("worldSizeType"))
	{
		worldSizeType = nbttagcompound->getInteger("worldSizeType");
		limitedWorld = (worldSizeType != 0);
	}
	else
	{
		limitedWorld = nbttagcompound->hasKey("limitedWorld") ? nbttagcompound->getBoolean("limitedWorld") : false;
		worldSizeType = limitedWorld ? 1 : 0;
	}
	playerTag = nullptr;
	player2Tag = nullptr;
	dimension = 0;
	if (nbttagcompound->hasKey("Player"))
	{
		NBTTagCompound *sourcePlayerTag = nbttagcompound->getCompoundTag("Player");
		playerTag = static_cast<NBTTagCompound *>(sourcePlayerTag->copy());
		dimension = playerTag->getInteger("Dimension");
	}
	if (nbttagcompound->hasKey("Player2"))
	{
		NBTTagCompound *sourcePlayer2Tag = nbttagcompound->getCompoundTag("Player2");
		player2Tag = static_cast<NBTTagCompound *>(sourcePlayer2Tag->copy());
	}
}

WorldInfo::WorldInfo(long_t l, const jstring &s)
{
	WorldType::initialize();
	randomSeed = l;
	terrainType = WorldType::DEFAULT;
	levelName = s;
	spawnX = 0;
	spawnY = 0;
	spawnZ = 0;
	totalTime = 0;
	worldTime = 0;
	lastTimePlayed = 0;
	sizeOnDisk = 0;
	playerTag = nullptr;
	player2Tag = nullptr;
	dimension = 0;
	saveVersion = 0;
	gameType = 0;
	mapFeaturesEnabled = true;
	hardcore = false;
	allowCommands = false;
	bonusChestEnabled = false;
	newFeaturesEnabled = false;
	raining = false;
	rainTime = 0;
	thundering = false;
	thunderTime = 0;
	limitedWorld = false;
	worldSizeType = 0;
}

WorldInfo::WorldInfo(WorldSettings *settings, const jstring &s)
{
	WorldType::initialize();
	randomSeed = settings != nullptr ? settings->getSeed() : 0;
	terrainType = settings != nullptr && settings->getTerrainType() != nullptr ? settings->getTerrainType() : WorldType::DEFAULT;
	generatorOptions = settings != nullptr ? settings->getGeneratorOptions() : jstring("");
	gameType = settings != nullptr ? settings->getGameType() : 0;
	mapFeaturesEnabled = settings == nullptr || settings->isMapFeaturesEnabled();
	hardcore = settings != nullptr && settings->getHardcoreEnabled();
	allowCommands = settings != nullptr && settings->areCommandsAllowed();
	bonusChestEnabled = settings != nullptr && settings->isBonusChestEnabled();
	newFeaturesEnabled = settings != nullptr && settings->isNewFeaturesEnabled();
	if (settings != nullptr)
		for (const auto &rule : settings->gameRuleOverrides)
			theGameRules.setOrCreateGameRule(rule.first, rule.second);
	worldSizeType = settings != nullptr ? settings->getWorldSizeType() : 0;
	limitedWorld = (worldSizeType != 0);
	levelName = s;
	spawnX = 0;
	spawnY = 0;
	spawnZ = 0;
	totalTime = 0;
	worldTime = 0;
	lastTimePlayed = 0;
	sizeOnDisk = 0;
	playerTag = nullptr;
	player2Tag = nullptr;
	dimension = 0;
	saveVersion = 0;
	raining = false;
	rainTime = 0;
	thundering = false;
	thunderTime = 0;
}

WorldInfo::WorldInfo(WorldInfo *worldinfo)
{
	randomSeed = worldinfo->randomSeed;
	terrainType = worldinfo->terrainType;
	generatorOptions = worldinfo->generatorOptions;
	gameType = worldinfo->gameType;
	mapFeaturesEnabled = worldinfo->mapFeaturesEnabled;
	hardcore = worldinfo->hardcore;
	allowCommands = worldinfo->allowCommands;
	theGameRules = worldinfo->theGameRules;
	bonusChestEnabled = worldinfo->bonusChestEnabled;
	newFeaturesEnabled = worldinfo->newFeaturesEnabled;
	limitedWorld = worldinfo->limitedWorld;
	worldSizeType = worldinfo->worldSizeType;
	spawnX = worldinfo->spawnX;
	spawnY = worldinfo->spawnY;
	spawnZ = worldinfo->spawnZ;
	totalTime = worldinfo->totalTime;
	worldTime = worldinfo->worldTime;
	lastTimePlayed = worldinfo->lastTimePlayed;
	sizeOnDisk = worldinfo->sizeOnDisk;
	playerTag = worldinfo->playerTag != nullptr
		? static_cast<NBTTagCompound *>(worldinfo->playerTag->copy())
		: nullptr;
	player2Tag = worldinfo->player2Tag != nullptr
		? static_cast<NBTTagCompound *>(worldinfo->player2Tag->copy())
		: nullptr;
	dimension = worldinfo->dimension;
	levelName = worldinfo->levelName;
	optiCraftMods = worldinfo->optiCraftMods;
	optiCraftVersion = worldinfo->optiCraftVersion;
	saveVersion = worldinfo->saveVersion;
	rainTime = worldinfo->rainTime;
	raining = worldinfo->raining;
	thunderTime = worldinfo->thunderTime;
	thundering = worldinfo->thundering;
}

WorldInfo::~WorldInfo()
{
	delete playerTag;
	playerTag = nullptr;
	delete player2Tag;
	player2Tag = nullptr;
}

NBTTagCompound *WorldInfo::getNBTTagCompound()
{
	NBTTagCompound *nbttagcompound = new NBTTagCompound();
	updateTagCompound(nbttagcompound, playerTag, player2Tag);
	return nbttagcompound;
}

NBTTagCompound *WorldInfo::getNBTTagCompoundWithPlayer(const std::vector<EntityPlayer *> &list)
{
	NBTTagCompound *nbttagcompound = new NBTTagCompound();
	EntityPlayer *entityplayer1 = nullptr;
	EntityPlayer *entityplayer2 = nullptr;
	NBTTagCompound *nbttagcompound1 = nullptr;
	NBTTagCompound *nbttagcompound2 = nullptr;
	for (EntityPlayer *p : list)
	{
		if (p == nullptr)
			continue;
		if (p->username == "Player 2")
			entityplayer2 = p;
		else if (entityplayer1 == nullptr)
			entityplayer1 = p;
	}

	if (entityplayer1 != nullptr)
	{
		nbttagcompound1 = new NBTTagCompound();
		entityplayer1->writeToNBT(nbttagcompound1);
	}
	if (entityplayer2 != nullptr)
	{
		nbttagcompound2 = new NBTTagCompound();
		entityplayer2->writeToNBT(nbttagcompound2);
	}
	updateTagCompound(nbttagcompound, nbttagcompound1, nbttagcompound2);
	return nbttagcompound;
}

NBTTagCompound *WorldInfo::getNBTTagCompoundWithPlayers(const std::vector<EntityPlayer *> &list)
{
	return getNBTTagCompoundWithPlayer(list);
}

void WorldInfo::updateTagCompound(NBTTagCompound *nbttagcompound, NBTTagCompound *nbttagcompound1, NBTTagCompound *nbttagcompound2)
{
	nbttagcompound->setLong("RandomSeed", randomSeed);
	if (terrainType != nullptr)
	{
		nbttagcompound->setString("generatorName", terrainType->func_48628_a());
		nbttagcompound->setInteger("generatorVersion", terrainType->getGeneratorVersion());
		nbttagcompound->setString("generatorOptions", generatorOptions);
	}
	nbttagcompound->setInteger("GameType", gameType);
	nbttagcompound->setBoolean("MapFeatures", mapFeaturesEnabled);
	nbttagcompound->setBoolean("bonusChestEnabled", bonusChestEnabled);
	nbttagcompound->setBoolean("NewFeatures", newFeaturesEnabled);
	nbttagcompound->setInteger("SpawnX", spawnX);
	nbttagcompound->setInteger("SpawnY", spawnY);
	nbttagcompound->setInteger("SpawnZ", spawnZ);
	nbttagcompound->setLong("Time", totalTime);
	nbttagcompound->setLong("DayTime", worldTime);
	nbttagcompound->setLong("SizeOnDisk", sizeOnDisk);
	nbttagcompound->setLong("LastPlayed", System::currentTimeMillis());
	nbttagcompound->setString("LevelName", levelName);
	if (gameVersionProvider != nullptr)
	{
		nbttagcompound->setString("OptiCraftVersion", gameVersionProvider());
		nbttagcompound->setString("OptiCraftMods", modsSignatureProvider != nullptr ? modsSignatureProvider() : std::string());
	}
	nbttagcompound->setInteger("version", saveVersion);
	nbttagcompound->setInteger("rainTime", rainTime);
	nbttagcompound->setBoolean("raining", raining);
	nbttagcompound->setInteger("thunderTime", thunderTime);
	nbttagcompound->setBoolean("thundering", thundering);
	nbttagcompound->setBoolean("hardcore", hardcore);
	nbttagcompound->setBoolean("allowCommands", allowCommands);
	nbttagcompound->setCompoundTag("GameRules", theGameRules.writeGameRulesToNBT());
	nbttagcompound->setBoolean("limitedWorld", worldSizeType != 0);
	nbttagcompound->setInteger("worldSizeType", worldSizeType);
	if (nbttagcompound1 != nullptr)
	{
		if (nbttagcompound1 == playerTag)
			nbttagcompound->setCompoundTag("Player", static_cast<NBTTagCompound *>(playerTag->copy()));
		else
			nbttagcompound->setCompoundTag("Player", nbttagcompound1);
	}
	else if (playerTag != nullptr)
	{
		nbttagcompound->setCompoundTag("Player", static_cast<NBTTagCompound *>(playerTag->copy()));
	}

	if (nbttagcompound2 != nullptr)
	{
		if (nbttagcompound2 == player2Tag)
			nbttagcompound->setCompoundTag("Player2", static_cast<NBTTagCompound *>(player2Tag->copy()));
		else
		{
			setPlayer2NBTTagCompound(static_cast<NBTTagCompound *>(nbttagcompound2->copy()));
			nbttagcompound->setCompoundTag("Player2", nbttagcompound2);
		}
	}
	else if (player2Tag != nullptr)
	{
		nbttagcompound->setCompoundTag("Player2", static_cast<NBTTagCompound *>(player2Tag->copy()));
	}
}

long_t WorldInfo::getRandomSeed() { return randomSeed; }
long_t WorldInfo::getSeed() { return randomSeed; }
int_t WorldInfo::getSpawnX() { return spawnX; }
int_t WorldInfo::getSpawnY() { return spawnY; }
int_t WorldInfo::getSpawnZ() { return spawnZ; }
long_t WorldInfo::getWorldTotalTime() { return totalTime; }
long_t WorldInfo::getWorldTime() { return worldTime; }
long_t WorldInfo::getSizeOnDisk() { return sizeOnDisk; }
NBTTagCompound *WorldInfo::getPlayerNBTTagCompound() { return playerTag; }
NBTTagCompound *WorldInfo::getPlayer2NBTTagCompound() { return player2Tag; }
int_t WorldInfo::getDimension() { return dimension; }
void WorldInfo::setSpawnX(int_t i) { spawnX = i; }
void WorldInfo::setSpawnY(int_t i) { spawnY = i; }
void WorldInfo::setSpawnZ(int_t i) { spawnZ = i; }
void WorldInfo::incrementTotalWorldTime(long_t l) { totalTime = l; }
void WorldInfo::setWorldTime(long_t l) { worldTime = l; }
void WorldInfo::setSizeOnDisk(long_t l) { sizeOnDisk = l; }
void WorldInfo::setPlayerNBTTagCompound(NBTTagCompound *nbttagcompound)
{
	if (playerTag == nbttagcompound)
		return;
	delete playerTag;
	playerTag = nbttagcompound;
}
void WorldInfo::setPlayer2NBTTagCompound(NBTTagCompound *nbttagcompound)
{
	if (player2Tag == nbttagcompound)
		return;
	delete player2Tag;
	player2Tag = nbttagcompound;
}
void WorldInfo::setSpawn(int_t i, int_t j, int_t k) { spawnX = i; spawnY = j; spawnZ = k; }
void WorldInfo::setSpawnPosition(int_t i, int_t j, int_t k) { setSpawn(i, j, k); }
jstring WorldInfo::getWorldName() { return levelName; }
void WorldInfo::setWorldName(const jstring &s) { levelName = s; }
int_t WorldInfo::getSaveVersion() { return saveVersion; }
void WorldInfo::setSaveVersion(int_t i) { saveVersion = i; }
long_t WorldInfo::getLastTimePlayed() { return lastTimePlayed; }
bool WorldInfo::getThundering() { return thundering; }
bool WorldInfo::isThundering() { return thundering; }
void WorldInfo::setThundering(bool flag) { thundering = flag; }
int_t WorldInfo::getThunderTime() { return thunderTime; }
void WorldInfo::setThunderTime(int_t i) { thunderTime = i; }
bool WorldInfo::getRaining() { return raining; }
bool WorldInfo::isRaining() { return raining; }
void WorldInfo::setRaining(bool flag) { raining = flag; }
int_t WorldInfo::getRainTime() { return rainTime; }
void WorldInfo::setRainTime(int_t i) { rainTime = i; }


int_t WorldInfo::getGameType() { return gameType; }
void WorldInfo::setGameType(int_t gameTypeValue) { gameType = gameTypeValue; }
bool WorldInfo::isMapFeaturesEnabled() { return mapFeaturesEnabled; }
bool WorldInfo::isHardcoreModeEnabled() { return hardcore; }
WorldType *WorldInfo::getTerrainType() { return terrainType; }
void WorldInfo::setTerrainType(WorldType *type) { terrainType = type != nullptr ? type : WorldType::DEFAULT; }
bool WorldInfo::isLimitedWorld() const { return worldSizeType != 0; }
void WorldInfo::setLimitedWorld(bool flag)
{
	limitedWorld = flag;
	if (flag && worldSizeType == 0)
		worldSizeType = 1;
	else if (!flag)
		worldSizeType = 0;
}
int_t WorldInfo::getWorldSizeType() const { return worldSizeType; }
void WorldInfo::setWorldSizeType(int_t type)
{
	worldSizeType = type;
	limitedWorld = (worldSizeType != 0);
}
int_t WorldInfo::getLimitedWorldMinChunk() const
{
	return worldSizeType == 2 ? -27 : -8;
}
int_t WorldInfo::getLimitedWorldMaxChunk() const
{
	return worldSizeType == 2 ? 26 : 7;
}
double WorldInfo::getLimitedWorldBoundary() const
{
	return worldSizeType == 2 ? 431.5 : 127.5;
}

