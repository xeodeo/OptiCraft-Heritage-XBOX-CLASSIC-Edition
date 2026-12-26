#pragma once

#include "GuiScreen.h"

class GameSettings;

// Java 1.7.10 net.minecraft.client.gui.GuiScreenOptionsSounds: one slider per SoundCategory
// (master, music, then the seven GameSettings::SoundCategory volumes).
class GuiScreenOptionsSounds : public GuiScreen
{
public:
	GuiScreenOptionsSounds(GuiScreen *parent, GameSettings *settings);

	void initGui() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void actionPerformed(GuiButton *button) override;

private:
	GuiScreen *parentScreen;
	GameSettings *settings;
	std::string title;
};
