#pragma once

#include <vector>

#include "GuiSlot.h"

class GuiStats;
class Tessellator;

// Java 1.7.10 GuiStats$StatsMobsList: the Mobs tab, one row per mob with a spawn egg that the
// player has killed or been killed by (stat.killEntity.* / stat.entityKilledBy.*).
class GuiSlotStatsMobs : public GuiSlot
{
public:
	explicit GuiSlotStatsMobs(GuiStats *guistats);
	int_t getSize() override;

protected:
	void elementClicked(int_t index, bool doubleClicked) override;
	bool isSelected(int_t index) override;
	int_t getContentHeight() override;
	void drawBackground() override;
	void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess) override;

	GuiStats *parentGui;
	std::vector<int_t> entityIds;
};
