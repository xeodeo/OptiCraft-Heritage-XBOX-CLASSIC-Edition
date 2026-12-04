#pragma once

#include "GuiScreen.h"
#include "NewMainMenuLayout.h"

class Minecraft;

// One-shot welcome modal for the New "101" title, from erluza 997144c6 /
// 7dfa6be1. His version announced OCH 101.2 content (300 blocks, copper,
// netherite) that this 1.5.2 port does not have, so the text explains the new
// menu instead and his three feature images are dropped. His second button
// ("Hum...?") also just closed it; here it is "Back to Legacy", which turns the
// option off again, so whoever enabled the new menu by mistake gets out in one
// press.
//
// It is offered only while the New style is active (GuiMainMenu checks), so a
// user who never touches the option never sees it. "Seen" is kept in
// options.txt (welcome101Seen); erluza's extra marker file is not ported, to
// avoid another write to the PS2 memory card / USB.
class GuiWelcome101 : public GuiScreen
{
public:
    explicit GuiWelcome101(GuiScreen *parent);

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    bool doesGuiPauseGame() override;

    // Returns true exactly once per session while the welcome has not been
    // acknowledged yet. Calling it consumes the session offer.
    static bool tryOffer(Minecraft *minecraft);

protected:
    bool usesSpecializedMenuNavigation() const override { return true; }
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;

private:
    void computePanel(int_t screenWidth, int_t screenHeight);
    void dismiss(bool backToLegacy);
    int_t drawWrappedText(const std::string &text, int_t x, int_t y,
                          int_t maxWidth, int_t lineHeight, int_t color);

    GuiScreen *parentScreen;
    int_t m_focus; // 0 = Continue, 1 = Back to Legacy
    NewMainMenuRect m_panel;
    NewMainMenuRect m_continueButton;
    NewMainMenuRect m_legacyButton;
    int_t m_buttonHeight;
};
