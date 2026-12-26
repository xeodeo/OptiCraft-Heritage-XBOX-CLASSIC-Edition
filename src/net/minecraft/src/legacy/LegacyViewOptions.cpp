#include "net/minecraft/src/UiStrings.h"
#include "LegacyViewOptions.h"

#include "LegacyGuiButton.h"
#include "LegacyOptionCheckbox.h"
#include "LegacyOptionSlider.h"
#include "net/minecraft/src/EnumOptions.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "platform/PlatformConfig.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldInfo.h"
#include "LegacyOptionsLayout.h"
#include "net/minecraft/src/GuiScreenOptionsSounds.h"

namespace
{
enum LegacyViewButtonId
{
    BUTTON_FOV = 400,
    BUTTON_SENSITIVITY = 401,
    BUTTON_INVERT_MOUSE = 402,
    BUTTON_DIFFICULTY = 403,
    BUTTON_MUSIC = 404,
    BUTTON_SOUND = 405,
    BUTTON_DOLBY = 406,
    BUTTON_SOUND_CATEGORIES = 407,
    BUTTON_DONE = 499
};

}

LegacyViewOptions::LegacyViewOptions(GuiScreen *parent, GameSettings *settingsValue,
    LegacyOptionsBackgroundMode backgroundModeValue)
    : LegacyOptionsScreen(parent, settingsValue, backgroundModeValue), invertMouseCheckbox(nullptr),
      dolbyCheckbox(nullptr)
{
}

void LegacyViewOptions::initGui()
{
    // +1 row: the 1.7.10 per-category volumes (GuiScreenOptionsSounds) have no LCE screen, so a
    // button opens the Java one from here too.
#if PLATFORM_XBOX
    const int_t rows = 9;
#else
    const int_t rows = 8;
#endif
    configureLegacyLayout(rows, true, LegacyOptionsLayoutPreset::Compact);
    const int_t x = legacyLayout.contentX;
    const int_t w = legacyLayout.contentWidth;
    const int_t h = legacyLayout.rowHeight;

    controlList.push_back(new LegacyOptionSlider(BUTTON_FOV, x, legacyLayout.rowY(0), w, h,
        settings, EnumOptions::FOV));
    controlList.push_back(new LegacyOptionSlider(BUTTON_SENSITIVITY, x, legacyLayout.rowY(1), w, h,
        settings, EnumOptions::SENSITIVITY));

    invertMouseCheckbox = new LegacyOptionCheckbox(BUTTON_INVERT_MOUSE, x, legacyLayout.rowY(2), w, h,
        uiText("Invert Mouse"), settings->invertMouse);
    controlList.push_back(invertMouseCheckbox);

    LegacyGuiButton *difficulty = new LegacyGuiButton(BUTTON_DIFFICULTY, x, legacyLayout.rowY(3), w, h,
        settings->getKeyBinding(EnumOptions::DIFFICULTY));
    if (mc != nullptr && mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr &&
        mc->theWorld->getWorldInfo()->isHardcoreModeEnabled())
    {
        difficulty->enabled = false;
        StringTranslate *tr = StringTranslate::getInstance();
        difficulty->displayString = tr->translateKey("options.difficulty") + ": " +
            tr->translateKey("options.difficulty.hardcore");
    }
    controlList.push_back(difficulty);

    controlList.push_back(new LegacyOptionSlider(BUTTON_MUSIC, x, legacyLayout.rowY(4), w, h,
        settings, EnumOptions::MUSIC));
    controlList.push_back(new LegacyOptionSlider(BUTTON_SOUND, x, legacyLayout.rowY(5), w, h,
        settings, EnumOptions::SOUND));

    controlList.push_back(new LegacyGuiButton(BUTTON_SOUND_CATEGORIES, x, legacyLayout.rowY(6), w, h,
        StringTranslate::getInstance()->translateKey("options.sounds")));

#if PLATFORM_XBOX
    // Plain stereo by default; Dolby Digital only when the TV/receiver takes it.
    dolbyCheckbox = new LegacyOptionCheckbox(BUTTON_DOLBY, x, legacyLayout.rowY(7), w, h,
        uiText("Dolby Digital"), settings->dolbyDigital);
    controlList.push_back(dolbyCheckbox);
#endif
    controlList.push_back(new LegacyGuiButton(BUTTON_DONE, x, legacyLayout.rowY(rows - 1), w, h, uiText("Done")));
}

void LegacyViewOptions::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    switch (button->id)
    {
    case BUTTON_INVERT_MOUSE:
        settings->setOptionValue(EnumOptions::INVERT_MOUSE, 1);
        invertMouseCheckbox->setChecked(settings->invertMouse);
        return;
    case BUTTON_DIFFICULTY:
        settings->setOptionValue(EnumOptions::DIFFICULTY, 1);
        button->displayString = settings->getKeyBinding(EnumOptions::DIFFICULTY);
        return;
#if PLATFORM_XBOX
    case BUTTON_DOLBY:
        settings->dolbyDigital = !settings->dolbyDigital;
        dolbyCheckbox->setChecked(settings->dolbyDigital);
        settings->saveOptions();
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->onSoundOptionsChanged();   // re-creates DirectSound with the new output
        return;
#endif
    case BUTTON_SOUND_CATEGORIES:
        settings->saveOptions();
        if (mc != nullptr)
            mc->displayGuiScreen(new GuiScreenOptionsSounds(this, settings));
        return;
    case BUTTON_DONE:
        returnToParent();
        return;
    default:
        return;
    }
}

void LegacyViewOptions::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawLegacyBackground(partialTick);
    updateLegacyPointerHover(mouseX, mouseY);
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
