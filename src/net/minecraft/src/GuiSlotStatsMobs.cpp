#include "GuiSlotStatsMobs.h"

#include "EntityList.h"
#include "FontRenderer.h"
#include "GuiStats.h"
#include "Minecraft.h"
#include "StatBase.h"
#include "StatCollector.h"
#include "StatFileWriter.h"
#include "StatList.h"
#include "Tessellator.h"

// Java 1.7.10 GuiStats$StatsMobsList: slot height is four lines of text (FONT_HEIGHT * 4 = 36).
GuiSlotStatsMobs::GuiSlotStatsMobs(GuiStats *guistats)
	: GuiSlot(GuiStats::getMc(guistats), guistats->width, guistats->height, 32, guistats->height - 64, 36)
	, parentGui(guistats)
{
	setShowSelectionBox(false);
	StatFileWriter *sfw = GuiStats::getStatFileWriter(guistats);
	// Java walks EntityList.entityEggs (a HashMap of ids); ours is ordered by id, same rows.
	for (const auto &egg : EntityList::entityEggs)
	{
		StatBase *kills = StatList::getKillEntityStat(egg.first);
		StatBase *killedBy = StatList::getEntityKilledByStat(egg.first);
		if ((kills != nullptr && sfw->writeStat(kills) > 0) || (killedBy != nullptr && sfw->writeStat(killedBy) > 0))
			entityIds.push_back(egg.first);
	}
}

int_t GuiSlotStatsMobs::getSize()
{
	return static_cast<int_t>(entityIds.size());
}

void GuiSlotStatsMobs::elementClicked(int_t, bool)
{
}

bool GuiSlotStatsMobs::isSelected(int_t)
{
	return false;
}

int_t GuiSlotStatsMobs::getContentHeight()
{
	return getSize() * 36;
}

void GuiSlotStatsMobs::drawBackground()
{
	parentGui->drawDefaultBackground();
}

void GuiSlotStatsMobs::drawSlot(int_t index, int_t x, int_t y, int_t, Tessellator *)
{
	const int_t id = entityIds[static_cast<size_t>(index)];
	FontRenderer *fr = GuiStats::getFontRenderer(parentGui);
	StatFileWriter *sfw = GuiStats::getStatFileWriter(parentGui);
	const std::string name = StatCollector::translateToLocal(
		"entity." + static_cast<const std::string &>(EntityList::getStringFromID(id)) + ".name");
	StatBase *killsStat = StatList::getKillEntityStat(id);
	StatBase *killedByStat = StatList::getEntityKilledByStat(id);
	const int_t kills = killsStat != nullptr ? sfw->writeStat(killsStat) : 0;
	const int_t killedBy = killedByStat != nullptr ? sfw->writeStat(killedByStat) : 0;
	const std::string killsLine = kills == 0
		? StatCollector::translateToLocalFormatted("stat.entityKills.none", name)
		: StatCollector::translateToLocalFormatted("stat.entityKills", std::to_string(kills), name);
	const std::string killedByLine = killedBy == 0
		? StatCollector::translateToLocalFormatted("stat.entityKilledBy.none", name)
		: StatCollector::translateToLocalFormatted("stat.entityKilledBy", name, std::to_string(killedBy));
	const int_t lineHeight = 9; // Java FontRenderer.FONT_HEIGHT
	parentGui->drawString(fr, name, x + 2 - 10, y + 1, 0xffffff);
	parentGui->drawString(fr, killsLine, x + 2, y + 1 + lineHeight, kills == 0 ? 0x606060 : 0x909090);
	parentGui->drawString(fr, killedByLine, x + 2, y + 1 + lineHeight * 2, killedBy == 0 ? 0x606060 : 0x909090);
}
