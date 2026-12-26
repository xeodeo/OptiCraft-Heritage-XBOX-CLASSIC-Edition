#include "StatBase.h"

#ifdef PS2_PLATFORM
#include "util/CompactNumberFormat.h"
#else
#include <sstream>
#include <iomanip>
#include <locale>
#endif
#include "IStatType.h"
#include "StatList.h"
#include "Achievement.h"
#include "EntityList.h"
#include "AchievementMap.h"
#include "StatTypeSimple.h"
#include "StatTypeTime.h"
#include "StatTypeDistance.h"
#include <stdexcept>

StatBase::StatBase(int_t i, const std::string &s, IStatType *istattype) :
	statId(i),
	statName(s),
	independent(false),
	statType(istattype)
{
}

StatBase::StatBase(int_t i, const std::string &s) :
	StatBase(i, s, simpleStatType)
{
}

StatBase* StatBase::setIndependent()
{
	independent = true;
	return this;
}

StatBase* StatBase::registerStat()
{
	auto it = StatList::statMap.find(statId);
	if (it != StatList::statMap.end())
	{
		const std::string message = "Duplicate stat id: " + it->second->statName +
			" and " + statName + " at id " + std::to_string(statId);
		throw std::runtime_error(message);
	}

	StatList::allStats.push_back(this);
	StatList::statMap[statId] = this;
	statGuid = AchievementMap::getGuid(statId);
	return this;
}

bool StatBase::isAchievement()
{
	return false;
}

std::string StatBase::format(int_t i)
{
	return statType->format(i);
}

std::string StatBase::toString()
{
	return statName;
}

std::string StatBase::numberFormat(int_t i)
{
#ifdef PS2_PLATFORM
	return CompactNumberFormat::integer(i);
#else
	std::ostringstream oss;
	oss.imbue(std::locale(""));
	oss << i;
	return oss.str();
#endif
}

std::string StatBase::decimalFormat(double d)
{
#ifdef PS2_PLATFORM
	return CompactNumberFormat::fixed2(d);
#else
	std::ostringstream oss;
	oss << std::fixed << std::setprecision(2) << d;
	return oss.str();
#endif
}

IStatType *StatBase::simpleStatType = new StatTypeSimple();
IStatType *StatBase::timeStatType = new StatTypeTime();
IStatType *StatBase::distanceStatType = new StatTypeDistance();

std::string StatBase::criteriaName()
{
	if (isAchievement())
		return static_cast<Achievement *>(this)->statKey;
	// Java 1.7.10 StatList.java:100-160: per block/item stats are "stat.<kind>.<numeric id>".
	struct Range { int_t base; const char *prefix; };
	static const Range kRanges[] = {
		{0x1000000, "stat.mineBlock."}, {0x1010000, "stat.craftItem."},
		{0x1020000, "stat.useItem."}, {0x1030000, "stat.breakItem."}};
	for (const Range &r : kRanges)
		if (statId >= r.base && statId < r.base + 0x10000)
			return std::string(r.prefix) + std::to_string(statId - r.base);
	if (statId >= 0x1040000 && statId < 0x1060000)
		return std::string(statId < 0x1050000 ? "stat.killEntity." : "stat.entityKilledBy.") +
			static_cast<const std::string &>(EntityList::getStringFromID(statId & 0xffff));
	struct Named { int_t id; const char *name; };
	static const Named kNamed[] = {
		{1000, "stat.startGame"}, {1001, "stat.createWorld"}, {1002, "stat.loadWorld"},
		{1003, "stat.joinMultiplayer"}, {1004, "stat.leaveGame"}, {1100, "stat.playOneMinute"},
		{2000, "stat.walkOneCm"}, {2001, "stat.swimOneCm"}, {2002, "stat.fallOneCm"}, {2003, "stat.climbOneCm"},
		{2004, "stat.flyOneCm"}, {2005, "stat.diveOneCm"}, {2006, "stat.minecartOneCm"}, {2007, "stat.boatOneCm"},
		{2008, "stat.pigOneCm"}, {2010, "stat.jump"}, {2011, "stat.drop"}, {2020, "stat.damageDealt"},
		{2021, "stat.damageTaken"}, {2022, "stat.deaths"}, {2023, "stat.mobKills"}, {2024, "stat.playerKills"},
		{2025, "stat.fishCaught"}, {2026, "stat.junkFished"}, {2027, "stat.treasureFished"}, {2028, "stat.animalsBred"}};
	for (const Named &n : kNamed)
		if (n.id == statId)
			return n.name;
	return std::string();
}
