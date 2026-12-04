#pragma once

#include "GuiScreen.h"
#include <string>

class GuiTexturePackSlot;

// net.minecraft.src.GuiTexturePacks
class GuiTexturePacks : public GuiScreen
{
	friend class GuiTexturePackSlot;

public:
	GuiTexturePacks(GuiScreen *guiscreen);
	~GuiTexturePacks() override;

	void initGui() override;
	void updateScreen() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
	void handleSpecializedMenuInput() override;
	bool usesSpecializedMenuNavigation() const override;
	// GuiYesNo answer for "delete this pack?" (Triangle / Y on a pack row).
	void confirmClicked(bool confirmed, int_t id) override;

protected:
	void actionPerformed(GuiButton *button) override;
	void mouseClicked(int_t x, int_t y, int_t button) override;
	void mouseMovedOrUp(int_t x, int_t y, int_t button) override;

protected:
	GuiScreen *guiScreen;

	bool isLegacyMode() const;
	// LCE look: packs as stone rows (thumbnail, name, description, tick on the
	// one in use) and a "Download from the internet" button under them.
	void drawLegacyScreen(float_t partialTick);
	void openDownloader();
	void applyHighlighted();
	void askDeleteHighlighted();

private:
	int_t field_6454_o;
	// Console pad: the highlighted row (D-pad up/down moves it, A applies it).
	// In the Legacy list, index == pack count is the download button.
	int_t controllerIndex;
	int_t legacyScroll;
	bool inputLatch;
	std::string fileLocation;
	GuiTexturePackSlot *guiTexturePackSlot;
};
