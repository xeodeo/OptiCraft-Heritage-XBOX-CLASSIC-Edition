#pragma once

#include "GuiScreen.h"

class StatFileWriter;

// net.minecraft.src.GuiAchievements
class GuiAchievements : public GuiScreen
{
public:
	GuiAchievements(StatFileWriter *statfilewriter);

	void initGui() override;
	// Java 1.7.10 IProgressMeter: the server's record has arrived.
	void doneLoading() { loading = false; }
	void updateScreen() override;
	bool doesGuiPauseGame() override;
	bool allowsPlatformPointerInput() const override { return true; }
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;

private:
	void drawTitle();
	void drawAchievementsPanel(int_t mouseX, int_t mouseY, float_t partialTick);
	void setZoom(float_t newZoom);

	static int_t minScrollX();
	static int_t minScrollY();
	static int_t maxScrollX();
	static int_t maxScrollY();

protected:
	int_t bgWidth;
	int_t bgHeight;
	int_t lastMouseX;
	int_t lastMouseY;
	float_t lastScrollX;
	float_t lastScrollY;
	float_t scrollX;
	float_t scrollY;
	float_t targetScrollX;
	float_t targetScrollY;
	// Java 1.7.10 GuiAchievements.field_146570_r: map zoom 1..2 (mouse wheel; LB/RB on the pad).
	float_t zoom = 1.0f;

private:
	int_t mouseState;
	bool loading = false;
	StatFileWriter *statFileWriter;
};
