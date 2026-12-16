#include "net/minecraft/src/UiStrings.h"
#include "LegacyLanguageOptions.h"

#include <algorithm>
#include <vector>

#include "LegacyGuiButton.h"
#include "LegacyMenuNavigation.h"
#include "pc/lwjgl/Mouse.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"

namespace
{
constexpr int_t LANGUAGE_ROW_BASE = 500;
constexpr int_t BUTTON_DONE = 599;
}

LegacyLanguageOptions::LegacyLanguageOptions(GuiScreen *parent, GameSettings *settingsValue,
    LegacyOptionsBackgroundMode backgroundModeValue)
    : LegacyOptionsScreen(parent, settingsValue, backgroundModeValue), scrollOffset(0), visibleRows(8)
{
}

void LegacyLanguageOptions::initGui()
{
    StringTranslate *translate = StringTranslate::getInstance();
    translate->filterToLatinLanguagesOnPs2();

    // One row is Done; the list keeps the rest of the screen. Before 1.6.4
    // this screen was paged with Previous/Next buttons; the scrolling list
    // gives that row back to the languages. Eight stays the cap.
    visibleRows = std::max<int_t>(3, std::min<int_t>(8,
        legacyOptionsMaxRows(width, height, LegacyOptionsLayoutPreset::Wide) - 1));
    entries.clear();
    const auto &languages = translate->getLanguageList();
    entries.reserve(languages.size());
    for (const auto &entry : languages)
        entries.push_back({entry.first, entry.second});

    // Open with the current language in view, as Java's GuiSlot list does
    // when it is scrolled to the selected entry.
    const std::string &current = settings != nullptr ? settings->language : translate->getCurrentLanguage();
    int_t currentIndex = 0;
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].code == current)
            currentIndex = static_cast<int_t>(i);
    scrollOffset = std::max<int_t>(0, std::min<int_t>(currentIndex - visibleRows / 2, maxScrollOffset()));

    configureLegacyLayout(visibleRows + 1, true, LegacyOptionsLayoutPreset::Wide);
    rebuildButtons();
    selectedControlIndex = currentIndex - scrollOffset;
    legacyApplyMenuSelection(controlList, selectedControlIndex);
}

int_t LegacyLanguageOptions::maxScrollOffset() const
{
    return std::max<int_t>(0, static_cast<int_t>(entries.size()) - visibleRows);
}

void LegacyLanguageOptions::rebuildButtons()
{
    clearControlList();
    const int_t x = legacyLayout.contentX;
    const int_t w = legacyLayout.contentWidth;
    const int_t h = legacyLayout.rowHeight;

    // Every row is created even past the end of a short list, so the button
    // index always equals the screen row (the focus logic relies on it).
    for (int_t row = 0; row < visibleRows; ++row)
    {
        const int_t index = scrollOffset + row;
        const bool valid = index >= 0 && index < static_cast<int_t>(entries.size());
        std::string label;
        if (valid)
        {
            const LegacyLanguageEntry &entry = entries[static_cast<size_t>(index)];
            label = entry.displayName;
            if (settings != nullptr && entry.code == settings->language)
                label = "> " + label;
            if (fontRenderer != nullptr)
                label = fontRenderer->trimStringToWidth(label, w - 14);
        }
        LegacyGuiButton *button = new LegacyGuiButton(LANGUAGE_ROW_BASE + row, x,
            legacyLayout.rowY(row), w - 6, h, label);
        button->enabled = valid;
        button->enabled2 = valid;
        controlList.push_back(button);
    }

    controlList.push_back(new LegacyGuiButton(BUTTON_DONE, x, legacyLayout.rowY(visibleRows), w, h, uiText("Done")));
}

void LegacyLanguageOptions::scrollTo(int_t offset, int_t focusRow)
{
    const int_t clamped = std::max<int_t>(0, std::min<int_t>(offset, maxScrollOffset()));
    const int_t keepRow = focusRow >= 0 ? focusRow : selectedControlIndex;
    const bool moved = clamped != scrollOffset;
    scrollOffset = clamped;
    rebuildButtons();
    selectedControlIndex = keepRow;
    legacyApplyMenuSelection(controlList, hoveredControlIndex >= 0 ? -1 : selectedControlIndex);
    if (moved && mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void LegacyLanguageOptions::moveLegacySelection(int_t direction)
{
    if (hoveredControlIndex < 0)
    {
        syncLegacySelection();
        const int_t row = selectedControlIndex;
        // Past the bottom visible row: scroll the list instead of jumping to
        // Done while languages remain below.
        if (direction > 0 && row == visibleRows - 1 && scrollOffset < maxScrollOffset())
        {
            scrollTo(scrollOffset + 1, row);
            return;
        }
        if (direction < 0 && row == 0 && scrollOffset > 0)
        {
            scrollTo(scrollOffset - 1, 0);
            return;
        }
    }
    LegacyOptionsScreen::moveLegacySelection(direction);
}

void LegacyLanguageOptions::adjustLegacySelection(int_t direction)
{
    // Left/Right page through the list (a screenful at a time); the rows are
    // plain buttons, so the base class would do nothing with them.
    if (selectedControlIndex >= 0 && selectedControlIndex < visibleRows && direction != 0)
        scrollTo(scrollOffset + direction * visibleRows, -1);
}

void LegacyLanguageOptions::handleMouseInput()
{
    LegacyOptionsScreen::handleMouseInput();
    // PC: the wheel scrolls the list like Java's GuiSlot.
    const int_t wheel = lwjgl::Mouse::getEventDWheel();
    if (wheel != 0)
        scrollTo(scrollOffset + (wheel > 0 ? -1 : 1), -1);
}

void LegacyLanguageOptions::applyLanguage(const LegacyLanguageEntry &entry)
{
    StringTranslate *translate = StringTranslate::getInstance();
    translate->setLanguage(entry.code);
    if (mc != nullptr && mc->fontRenderer != nullptr)
        mc->fontRenderer->setUnicodeFlag(translate->isUnicode());
    if (settings != nullptr)
    {
        settings->language = translate->getCurrentLanguage();
        settings->saveOptions();
    }
    if (fontRenderer != nullptr)
        fontRenderer->setBidiFlag(StringTranslate::isBidirectional(entry.code));
    const int_t keepRow = selectedControlIndex;
    rebuildButtons();
    selectedControlIndex = keepRow;
    legacyApplyMenuSelection(controlList, hoveredControlIndex >= 0 ? -1 : selectedControlIndex);
}

void LegacyLanguageOptions::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    if (button->id >= LANGUAGE_ROW_BASE && button->id < LANGUAGE_ROW_BASE + visibleRows)
    {
        const int_t index = scrollOffset + (button->id - LANGUAGE_ROW_BASE);
        if (index >= 0 && index < static_cast<int_t>(entries.size()))
            applyLanguage(entries[static_cast<size_t>(index)]);
        return;
    }

    if (button->id == BUTTON_DONE)
        returnToParent();
}

void LegacyLanguageOptions::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawLegacyBackground(partialTick);
    updateLegacyPointerHover(mouseX, mouseY);
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);

    // Scroll bar to the right of the rows, as Java's GuiSlot draws one when
    // the list is longer than the window.
    const int_t total = static_cast<int_t>(entries.size());
    if (total > visibleRows)
    {
        const int_t barX = legacyLayout.contentX + legacyLayout.contentWidth - 4;
        const int_t top = legacyLayout.rowY(0);
        const int_t bottom = legacyLayout.rowY(visibleRows - 1) + legacyLayout.rowHeight;
        const int_t trackH = bottom - top;
        int_t thumbH = trackH * visibleRows / total;
        if (thumbH < 8)
            thumbH = 8;
        const int_t thumbY = top + (trackH - thumbH) * scrollOffset / std::max<int_t>(1, maxScrollOffset());
        drawRect(barX, top, barX + 4, bottom, static_cast<int_t>(0xff000000u));
        drawRect(barX, thumbY, barX + 4, thumbY + thumbH, static_cast<int_t>(0xff808080u));
        drawRect(barX, thumbY, barX + 3, thumbY + thumbH - 1, static_cast<int_t>(0xffc0c0c0u));
    }
}
