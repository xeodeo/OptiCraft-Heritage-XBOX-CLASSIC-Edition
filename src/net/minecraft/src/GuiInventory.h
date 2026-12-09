#pragma once

#include "GuiContainer.h"
#include <vector>

class EntityPlayer;

// net.minecraft.src.GuiInventory
class GuiInventory : public GuiContainer
{
public:
	GuiInventory(EntityPlayer *player);

	void initGui() override;
	void onGuiClosed() override;
	void updateScreen() override;
	Slot *getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY) override;

protected:
	void drawGuiContainerForegroundLayer() override;

public:
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void drawGuiContainerBackgroundLayer(float_t partialTick) override;
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;

private:
	struct SavedSlotPos
	{
		int_t x;
		int_t y;
	};

	bool isLegacyUi() const;
	bool hasOffhandSlot() const;
	void applySlotLayout();
	void restoreSlotPositions();
	void drawLegacyBackground(int_t guiX, int_t guiY);
	void drawLegacySunkenBox(int_t x, int_t y, int_t w, int_t h, int_t fillColor);
	void displayDebuffEffects();

	EntityPlayer *inventoryPlayer;
	std::vector<SavedSlotPos> savedSlotPositions;
	bool legacyLayout;
	float_t xSize_lo;
	float_t ySize_lo;
};
