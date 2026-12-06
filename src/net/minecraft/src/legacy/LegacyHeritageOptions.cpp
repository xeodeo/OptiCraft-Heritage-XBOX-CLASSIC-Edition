#include "net/minecraft/src/UiStrings.h"
#include "LegacyHeritageOptions.h"

#include "LegacyGuiButton.h"
#include "LegacyHeritagePolicy.h"
#include "LegacyOptionCheckbox.h"
#include "LegacyOptionText.h"
#include "LegacyOptionMetrics.h"
#include "LegacyOptionStyle.h"
#include "LegacyPanorama.h"
#include "net/minecraft/src/EnumOptions.h"
#include "net/minecraft/src/EntityRenderer.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/GuiDeadzoneSettings.h"
#include "net/minecraft/src/GuiTextField.h"
#include "net/minecraft/src/GuiTextFieldSelector.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/ScaledResolution.h"
#include "net/minecraft/src/Session.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/PlatformConfig.h"
#include "platform/PlatformUserSettings.h"

namespace
{
constexpr int_t BUTTON_ASPECT_RATIO = 603;
constexpr int_t BUTTON_LEGACY_UI = 604;
constexpr int_t BUTTON_LEGACY_LOOK = 605;
constexpr int_t BUTTON_ALTERNATIVE_CONTROLS = 601;
constexpr int_t BUTTON_DEADZONE = 602;
constexpr int_t BUTTON_DONE = 600;
constexpr int_t BUTTON_EDIT_PLAYER_NAME = 606;
constexpr int_t BUTTON_SPLITSCREEN_LAYOUT = 607;
constexpr int_t BUTTON_EDIT_PLAYER_NAME2 = 608;
constexpr int_t BUTTON_LEGACY_CRAFTING = 609;
constexpr int_t BUTTON_LEGACY_CREATIVE = 610;
constexpr int_t BUTTON_XBOX_STYLE_CRAFTING = 611;
constexpr int_t BUTTON_ON_SCREEN_HINTS = 612;
constexpr int_t BUTTON_MENU_BACKGROUND = 613;
constexpr int_t BUTTON_MAIN_MENU_STYLE = 614;

int_t heritageBaseRowCount()
{
    int_t rowCount = 8; // player name label, player name field, Legacy UI, Legacy Look, Legacy Crafting, Legacy Creative, On-Screen Hints, Done
#if PLATFORM_HAS_ASPECT_RATIO_OPTION
    ++rowCount;
#endif
#if PLATFORM_PS2
    ++rowCount;
#endif
#ifdef WII_PLATFORM
    ++rowCount;
#endif

#if PLATFORM_HAS_CONTROLLER_CALIBRATION
    ++rowCount;
#endif
    return rowCount;
}

}

bool legacyMenuBackgroundInHeritage(int_t screenWidth, int_t screenHeight)
{
#if PLATFORM_XBOX || PLATFORM_PS2
    // User 06-12: on the Xbox at 720p it landed in Heritage options and could
    // not be found; keep it in Video Options on both consoles, like the PS2.
    (void)screenWidth;
    (void)screenHeight;
    return false;
#endif
    return heritageBaseRowCount() + 1 <=
        legacyOptionsMaxRows(screenWidth, screenHeight, LegacyOptionsLayoutPreset::Compact);
}

std::string legacyMenuBackgroundButtonText(const GameSettings *settings)
{
    const int_t mode = settings != nullptr ? settings->menuBackground : 0;
    return uiText("Menu Background") + ": " + uiText(legacyMenuBackgroundName(mode));
}

bool legacyMainMenuStyleInHeritage(int_t screenWidth, int_t screenHeight)
{
#if PLATFORM_XBOX || PLATFORM_PS2
    // Same as Menu Background: always in Video Options on the consoles.
    (void)screenWidth;
    (void)screenHeight;
    return false;
#endif
    // Needs both extra rows (Menu Background + Main Menu); on the 480-line
    // consoles Heritage is already full, so both end up in Video Options.
    return heritageBaseRowCount() + 2 <=
        legacyOptionsMaxRows(screenWidth, screenHeight, LegacyOptionsLayoutPreset::Compact);
}

std::string legacyMainMenuStyleButtonText(const GameSettings *settings)
{
    const bool newMenu = settings != nullptr && settings->newMainMenu;
    return uiText("Main Menu") + ": " + uiText(newMenu ? "New (101)" : "Legacy");
}

void legacyToggleMainMenuStyle(GameSettings *settings)
{
    if (settings == nullptr)
        return;
    settings->newMainMenu = !settings->newMainMenu;
    settings->saveOptions();
}

void legacyCycleMenuBackground(GameSettings *settings)
{
    if (settings == nullptr)
        return;
    settings->menuBackground = (settings->menuBackground + 1) % LEGACY_MENU_BACKGROUND_COUNT;
    settings->saveOptions();
}

LegacyHeritageOptions::LegacyHeritageOptions(GuiScreen *parent, GameSettings *settingsValue,
    LegacyOptionsBackgroundMode backgroundModeValue)
    : LegacyOptionsScreen(parent, settingsValue, backgroundModeValue), nameField(nullptr), nameField2(nullptr), legacyUiCheckbox(nullptr),
      legacyLookCheckbox(nullptr), legacyCraftingCheckbox(nullptr), xboxStyleCraftingCheckbox(nullptr), legacyCreativeCheckbox(nullptr),
      onScreenHintsCheckbox(nullptr), alternativeControlsCheckbox(nullptr)
{
}

LegacyHeritageOptions::~LegacyHeritageOptions()
{
    delete nameField;
    nameField = nullptr;
    delete nameField2;
    nameField2 = nullptr;
}

void LegacyHeritageOptions::initGui()
{
    int_t rowCount = heritageBaseRowCount();
    const bool showMenuBackground = legacyMenuBackgroundInHeritage(width, height);
    if (showMenuBackground)
        ++rowCount;
    const bool showMainMenuStyle = legacyMainMenuStyleInHeritage(width, height);
    if (showMainMenuStyle)
        ++rowCount;

    configureLegacyLayout(rowCount, true, LegacyOptionsLayoutPreset::Compact);
    const int_t x = legacyLayout.contentX;
    const int_t w = legacyLayout.contentWidth;
    const int_t h = legacyLayout.rowHeight;
    int_t row = 0;

    delete nameField;
    const int_t nameFieldInset = 2;
#if PLATFORM_XBOX || PLATFORM_PS2
    // Player 1 and player 2 (split screen) names side by side.
    const int_t nameW = std::max<int_t>(1, (w - nameFieldInset * 4) / 2);
#else
    const int_t nameW = std::max<int_t>(1, w - nameFieldInset * 2);
#endif
    nameField = new GuiTextField(this, fontRenderer, x + nameFieldInset, legacyLayout.rowY(row + 1),
        nameW, h,
        settings != nullptr ? settings->playerName : "Player");
    nameField->setMaxStringLength(16);
    nameField->setFocused(false);
    controlList.push_back(new GuiTextFieldSelector(BUTTON_EDIT_PLAYER_NAME,
        x + nameFieldInset, legacyLayout.rowY(row + 1), nameW, h));

#if PLATFORM_XBOX || PLATFORM_PS2
    delete nameField2;
    const int_t name2X = x + w - nameFieldInset - nameW;
    nameField2 = new GuiTextField(this, fontRenderer, name2X, legacyLayout.rowY(row + 1), nameW, h,
        settings != nullptr ? settings->playerName2 : "Player 2");
    nameField2->setMaxStringLength(16);
    nameField2->setFocused(false);
    controlList.push_back(new GuiTextFieldSelector(BUTTON_EDIT_PLAYER_NAME2,
        name2X, legacyLayout.rowY(row + 1), nameW, h));
#endif
    row += 2;

#if PLATFORM_HAS_ASPECT_RATIO_OPTION
    controlList.push_back(new LegacyGuiButton(BUTTON_ASPECT_RATIO, x, legacyLayout.rowY(row++), w, h,
        settings->getKeyBinding(EnumOptions::ASPECT_RATIO)));
#endif

#if PLATFORM_PS2
    controlList.push_back(new LegacyGuiButton(BUTTON_SPLITSCREEN_LAYOUT, x, legacyLayout.rowY(row++), w, h,
        settings->getKeyBinding(EnumOptions::SPLITSCREEN_LAYOUT)));
#endif

    legacyUiCheckbox = new LegacyOptionCheckbox(BUTTON_LEGACY_UI, x, legacyLayout.rowY(row++), w, h,
        uiText("Legacy UI"), settings->legacyUI);
    controlList.push_back(legacyUiCheckbox);

    legacyLookCheckbox = new LegacyOptionCheckbox(BUTTON_LEGACY_LOOK, x, legacyLayout.rowY(row++), w, h,
        uiText("Legacy Look"), settings->legacyLook);
    controlList.push_back(legacyLookCheckbox);

#if PLATFORM_XBOX || PLATFORM_PS2
    xboxStyleCraftingCheckbox = new LegacyOptionCheckbox(BUTTON_XBOX_STYLE_CRAFTING, x, legacyLayout.rowY(row++), w, h,
        uiText("Console Crafting"), settings->xboxStyleCrafting);
    controlList.push_back(xboxStyleCraftingCheckbox);
#else
    legacyCraftingCheckbox = new LegacyOptionCheckbox(BUTTON_LEGACY_CRAFTING, x, legacyLayout.rowY(row++), w, h,
        uiText("Legacy Crafting"), settings->legacyCrafting);
    controlList.push_back(legacyCraftingCheckbox);
#endif

    legacyCreativeCheckbox = new LegacyOptionCheckbox(BUTTON_LEGACY_CREATIVE, x, legacyLayout.rowY(row++), w, h,
        uiText("Legacy Creative"), settings->legacyCreative);
    controlList.push_back(legacyCreativeCheckbox);

    onScreenHintsCheckbox = new LegacyOptionCheckbox(BUTTON_ON_SCREEN_HINTS, x, legacyLayout.rowY(row++), w, h,
        uiText("On-Screen Hints"), settings->onScreenHints);
    controlList.push_back(onScreenHintsCheckbox);

    if (showMenuBackground)
        controlList.push_back(new LegacyGuiButton(BUTTON_MENU_BACKGROUND, x, legacyLayout.rowY(row++), w, h,
            legacyMenuBackgroundButtonText(settings)));
    if (showMainMenuStyle)
        controlList.push_back(new LegacyGuiButton(BUTTON_MAIN_MENU_STYLE, x, legacyLayout.rowY(row++), w, h,
            legacyMainMenuStyleButtonText(settings)));

#ifdef WII_PLATFORM
    alternativeControlsCheckbox = new LegacyOptionCheckbox(BUTTON_ALTERNATIVE_CONTROLS, x,
        legacyLayout.rowY(row++), w, h, uiText("Alternative Controls"), settings->alternativeControllerLayout);
    controlList.push_back(alternativeControlsCheckbox);
#endif

#if PLATFORM_HAS_CONTROLLER_CALIBRATION
    controlList.push_back(new LegacyGuiButton(BUTTON_DEADZONE, x, legacyLayout.rowY(row++), w, h,
        uiText("Deadzone Settings")));
#endif

    controlList.push_back(new LegacyGuiButton(BUTTON_DONE, x, legacyLayout.rowY(row), w, h, uiText("Done")));
}

void LegacyHeritageOptions::saveIdentity()
{
    if (settings == nullptr)
        return;
    settings->playerName = sanitizeHeritagePlayerName(nameField != nullptr ? nameField->getText() : "");
    if (nameField != nullptr)
        nameField->setText(settings->playerName);
    if (nameField2 != nullptr)
    {
        settings->playerName2 = sanitizeHeritagePlayerName(nameField2->getText());
        nameField2->setText(settings->playerName2);
    }
    if (mc != nullptr && mc->session != nullptr)
        mc->session->username = settings->playerName;
}

void LegacyHeritageOptions::saveAndClose()
{
    returnToParent();
}

void LegacyHeritageOptions::updateScreen()
{
    LegacyOptionsScreen::updateScreen();
    if (nameField != nullptr)
        nameField->updateCursorCounter();
    if (nameField2 != nullptr)
        nameField2->updateCursorCounter();
}

void LegacyHeritageOptions::onGuiClosed()
{
    if (nameField != nullptr)
        nameField->setFocused(false);
    if (nameField2 != nullptr)
        nameField2->setFocused(false);
}

void LegacyHeritageOptions::keyTyped(char_t c, int_t key)
{
    if (nameField2 != nullptr && nameField2->getFocused())
    {
        if (c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
        {
            saveIdentity();
            settings->saveOptions();
            nameField2->setFocused(false);
            return;
        }
        nameField2->textboxKeyTyped(c, key);
        return;
    }
    if (nameField != nullptr && nameField->getFocused())
    {
        if (c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
        {
            saveIdentity();
            settings->saveOptions();
            nameField->setFocused(false);
            return;
        }
        nameField->textboxKeyTyped(c, key);
        return;
    }
    if (handleLegacyNavigationKey(key))
        return;
}

void LegacyHeritageOptions::mouseClicked(int_t x, int_t y, int_t button)
{
    GuiScreen::mouseClicked(x, y, button);
    if (nameField != nullptr)
        nameField->mouseClicked(x, y, button);
    if (nameField2 != nullptr)
        nameField2->mouseClicked(x, y, button);
}

void LegacyHeritageOptions::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled || settings == nullptr)
        return;

    if (button->id == BUTTON_EDIT_PLAYER_NAME)
    {
        if (nameField != nullptr)
            nameField->setFocused(true);
        return;
    }
    if (button->id == BUTTON_EDIT_PLAYER_NAME2)
    {
        if (nameField2 != nullptr)
            nameField2->setFocused(true);
        return;
    }

    // Toggling an option may save or reconstruct the screen. Preserve the name
    // before either operation so it cannot revert to the value loaded at entry.
    saveIdentity();

#if PLATFORM_HAS_ASPECT_RATIO_OPTION
    if (button->id == BUTTON_ASPECT_RATIO)
    {
        settings->setOptionValue(EnumOptions::ASPECT_RATIO, 1);
        ScaledResolution sr(settings, mc->displayWidth, mc->displayHeight);
        setWorldAndResolution(mc, sr.getScaledWidth(), sr.getScaledHeight());
        return;
    }
#endif

    if (button->id == BUTTON_SPLITSCREEN_LAYOUT)
    {
        settings->setOptionValue(EnumOptions::SPLITSCREEN_LAYOUT, 1);
        button->displayString = settings->getKeyBinding(EnumOptions::SPLITSCREEN_LAYOUT);
        settings->saveOptions();
        return;
    }

    if (button->id == BUTTON_LEGACY_UI)
    {
        const int_t previousScale = settings->guiScale;
        settings->setLegacyUiEnabled(!settings->legacyUI);
        settings->saveOptions();
        if (settings->guiScale != previousScale && mc != nullptr)
        {
            ScaledResolution sr(settings, mc->displayWidth, mc->displayHeight);
            setWorldAndResolution(mc, sr.getScaledWidth(), sr.getScaledHeight());
            return;
        }
        if (legacyUiCheckbox != nullptr)
            legacyUiCheckbox->setChecked(settings->legacyUI);
        return;
    }

    if (button->id == BUTTON_LEGACY_LOOK)
    {
        settings->legacyLook = !settings->legacyLook;
        if (legacyLookCheckbox != nullptr)
            legacyLookCheckbox->setChecked(settings->legacyLook);
        settings->saveOptions();
        if (mc != nullptr && mc->entityRenderer != nullptr)
            mc->entityRenderer->updateWorldLightLevels();
        return;
    }

    if (button->id == BUTTON_LEGACY_CRAFTING)
    {
        settings->legacyCrafting = !settings->legacyCrafting;
        settings->applyLegacyCraftingBindings();

        if (legacyCraftingCheckbox != nullptr)
            legacyCraftingCheckbox->setChecked(settings->legacyCrafting);
        settings->saveOptions();
        return;
    }

    if (button->id == BUTTON_XBOX_STYLE_CRAFTING)
    {
        settings->xboxStyleCrafting = !settings->xboxStyleCrafting;
        if (xboxStyleCraftingCheckbox != nullptr)
            xboxStyleCraftingCheckbox->setChecked(settings->xboxStyleCrafting);
        settings->saveOptions();
        return;
    }

    if (button->id == BUTTON_LEGACY_CREATIVE)
    {
        settings->legacyCreative = !settings->legacyCreative;
        if (legacyCreativeCheckbox != nullptr)
            legacyCreativeCheckbox->setChecked(settings->legacyCreative);
        settings->saveOptions();
        return;
    }

    if (button->id == BUTTON_MENU_BACKGROUND)
    {
        legacyCycleMenuBackground(settings);
        button->displayString = legacyMenuBackgroundButtonText(settings);
        return;
    }

    if (button->id == BUTTON_MAIN_MENU_STYLE)
    {
        legacyToggleMainMenuStyle(settings);
        button->displayString = legacyMainMenuStyleButtonText(settings);
        return;
    }

    if (button->id == BUTTON_ON_SCREEN_HINTS)
    {
        settings->onScreenHints = !settings->onScreenHints;
        if (onScreenHintsCheckbox != nullptr)
            onScreenHintsCheckbox->setChecked(settings->onScreenHints);
        settings->saveOptions();
        return;
    }


#ifdef WII_PLATFORM
    if (button->id == BUTTON_ALTERNATIVE_CONTROLS)
    {
        settings->alternativeControllerLayout = !settings->alternativeControllerLayout;
        PlatformUserSettings::setAlternativeControls(settings->alternativeControllerLayout);
        if (alternativeControlsCheckbox != nullptr)
            alternativeControlsCheckbox->setChecked(settings->alternativeControllerLayout);
        settings->saveOptions();
        return;
    }
#endif

#if PLATFORM_HAS_CONTROLLER_CALIBRATION
    if (button->id == BUTTON_DEADZONE)
    {
        settings->saveOptions();
        mc->displayGuiScreen(new GuiDeadzoneSettings(this, settings));
        return;
    }
#endif

    if (button->id == BUTTON_DONE)
    {
        saveAndClose();
        return;
    }
}

void LegacyHeritageOptions::returnToParent()
{
    saveIdentity();
    LegacyOptionsScreen::returnToParent();
}

void LegacyHeritageOptions::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawLegacyBackground(partialTick);
    legacyDrawOptionText(fontRenderer, uiText("Player Name"), legacyLayout.contentX + 2,
        legacyOptionTextY(legacyLayout.rowY(0), legacyLayout.rowHeight), legacyOptionNormalTextColor());
    if (nameField != nullptr)
        nameField->drawTextBox();
    if (nameField2 != nullptr)
    {
        legacyDrawOptionText(fontRenderer, uiText("Player 2 Name"),
            legacyLayout.contentX + legacyLayout.contentWidth / 2 + 2,
            legacyOptionTextY(legacyLayout.rowY(0), legacyLayout.rowHeight), legacyOptionNormalTextColor());
        nameField2->drawTextBox();
    }
    updateLegacyPointerHover(mouseX, mouseY);
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
