#pragma once

#include "GuiScreen.h"
#include "MicrosoftAuthFlow.h"

#include <memory>
#include <string>

// From erluza 7b484725: Microsoft device-code login screen (PS2-only in this build).
// Bilingual ES/EN, works in both Legacy UI and Classic UI, fully controller-navigable,
// displays the verification URL and 2x-scaled device code clearly on CRT/TV screens.
class GuiMicrosoftLogin : public GuiScreen
{
public:
	explicit GuiMicrosoftLogin(GuiScreen *parent);
	~GuiMicrosoftLogin() override;

	void initGui() override;
	void onGuiClosed() override;
	void updateScreen() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
	bool usesSpecializedMenuNavigation() const override;
	bool suppressesPlatformPointerInput() const override;

protected:
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;
	void handleSpecializedMenuInput() override;

private:
	bool isSpanish() const;
	bool isLegacy() const;
	void stopFlow();
	void rebuildControls();
	void syncFocus();
	void moveFocus(int_t delta);
	void activateFocus();
	void leave();
	void play(const char *sound, float pitch = 1.0f);
	void drawWrappedCentered(const std::string &text, int_t centerX, int_t startY, int_t maxWidth, int_t color);

	GuiScreen *parentGui = nullptr;
	std::shared_ptr<MicrosoftAuthFlow> flow;
	MicrosoftAuthFlow::Snapshot lastSnapshot;
	bool flowRunning = false;
	bool succeeded = false;
	bool inputLatch = true;
	int_t selectedIndex = 0;
	int_t animTicks = 0;
	std::string failureText;
};
