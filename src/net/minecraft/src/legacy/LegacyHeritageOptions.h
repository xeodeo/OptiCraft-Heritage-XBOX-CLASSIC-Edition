#pragma once

#include <string>

#include "LegacyOptionsScreen.h"

class GameSettings;
class GuiButton;
class GuiTextField;
class LegacyOptionCheckbox;

// "Menu Background" option (user 03-12-2026). It belongs in Heritage, but on a
// 480-line screen Heritage is already full (PS2 has the split screen row too),
// so then it goes to Video Options instead. Both screens ask this same question
// so the option shows up in exactly one of them.
bool legacyMenuBackgroundInHeritage(int_t screenWidth, int_t screenHeight);
std::string legacyMenuBackgroundButtonText(const GameSettings *settings);
// Next value (Classic -> Night -> Day/Night), saved to options.txt.
void legacyCycleMenuBackground(GameSettings *settings);

// "Main Menu: Legacy / New (101)" option (user 04-12-2026, New title from
// erluza 997144c6). It sits right after Menu Background. Heritage takes it only
// when it has room for both rows; otherwise it goes to Video Options, so it
// shows up in exactly one screen, like Menu Background.
bool legacyMainMenuStyleInHeritage(int_t screenWidth, int_t screenHeight);
std::string legacyMainMenuStyleButtonText(const GameSettings *settings);
// Flip GameSettings::newMainMenu and save options.txt.
void legacyToggleMainMenuStyle(GameSettings *settings);

class LegacyHeritageOptions : public LegacyOptionsScreen
{
public:
    LegacyHeritageOptions(GuiScreen *parent, GameSettings *settings,
        LegacyOptionsBackgroundMode backgroundMode = LegacyOptionsBackgroundMode::Panorama);
    ~LegacyHeritageOptions() override;

    void initGui() override;
    void updateScreen() override;
    void onGuiClosed() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;
    void actionPerformed(GuiButton *button) override;
    void returnToParent() override;

private:
    void saveIdentity();
    void saveAndClose();

    GuiTextField *nameField;
    GuiTextField *nameField2;   // Xbox split screen: player 2's name
    LegacyOptionCheckbox *legacyUiCheckbox;
    LegacyOptionCheckbox *legacyLookCheckbox;
    LegacyOptionCheckbox *legacyCraftingCheckbox;
    LegacyOptionCheckbox *xboxStyleCraftingCheckbox;
    LegacyOptionCheckbox *legacyCreativeCheckbox;
    LegacyOptionCheckbox *onScreenHintsCheckbox;

    LegacyOptionCheckbox *alternativeControlsCheckbox;
};
