// Welcome modal for the New "101" title, from erluza 997144c6 / 7dfa6be1.
// Layout, panel art and focus handling are his; the text and the second button
// are ours (see GuiWelcome101.h).
#include "GuiWelcome101.h"

#include "Minecraft.h"
#include "GameSettings.h"
#include "GuiMainMenu.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "UiStrings.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"
#include "legacy/LegacyUiTexture.h"
#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
#include "platform/Input.h"
#endif

#include <algorithm>

namespace
{
bool s_offeredThisSession = false;

const char *const WELCOME_PANEL = "/gui/newmainmenu/welcome_panel.png";
const char *const BUTTON_GREEN = "/gui/newmainmenu/button_play.png";
const char *const BUTTON_GREY = "/gui/newmainmenu/button_exit.png";
}

GuiWelcome101::GuiWelcome101(GuiScreen *parent)
    : parentScreen(parent)
    , m_focus(0)
    , m_panel()
    , m_continueButton()
    , m_legacyButton()
    , m_buttonHeight(0)
{
}

bool GuiWelcome101::tryOffer(Minecraft *minecraft)
{
    if (s_offeredThisSession || minecraft == nullptr || minecraft->gameSettings == nullptr ||
        minecraft->gameSettings->welcome101Seen)
        return false;
    s_offeredThisSession = true;
    return true;
}

void GuiWelcome101::dismiss(bool backToLegacy)
{
    if (mc == nullptr)
        return;
    if (mc->gameSettings != nullptr)
    {
        mc->gameSettings->welcome101Seen = true;
        if (backToLegacy)
            mc->gameSettings->newMainMenu = false;
        mc->gameSettings->saveOptions();
    }
    // displayGuiScreen() runs the parent's initGui(), which rebuilds the title
    // in whatever style the option now says.
    if (parentScreen != nullptr)
        mc->displayGuiScreen(parentScreen);
    else
        mc->displayGuiScreen(new GuiMainMenu());
}

void GuiWelcome101::initGui()
{
    m_focus = 0;
    computePanel(width, height);
}

void GuiWelcome101::computePanel(int_t screenWidth, int_t screenHeight)
{
    // erluza's box, a little shorter: three text rows and no images.
    const int_t panelW = std::max<int_t>(1, std::min<int_t>(screenWidth - 40, 420));
    const int_t panelH = std::max<int_t>(1, std::min<int_t>(screenHeight - 48, 190));
    m_panel = {(screenWidth - panelW) / 2, (screenHeight - panelH) / 2, panelW, panelH};

    m_buttonHeight = 20;
    const int_t gap = 12;
    const int_t buttonW = std::max<int_t>(1, (panelW - 36 - gap) / 2);
    const int_t buttonY = m_panel.bottom() - m_buttonHeight - 12;
    m_continueButton = {m_panel.x + 12, buttonY, buttonW, m_buttonHeight};
    m_legacyButton = {m_continueButton.right() + gap, buttonY, buttonW, m_buttonHeight};
}

void GuiWelcome101::updateScreen()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    // Same pad polling as our Legacy title (GuiMainMenu::updateScreen):
    // left/right swap the two buttons, the confirm button presses one.
    if (mc == nullptr)
        return;
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_LEFT | PLATFORM_TEXT_RIGHT)) != 0)
        m_focus = 1 - m_focus;
#if PLATFORM_WII
    if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
#else
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
#endif
        dismiss(m_focus == 1);
#endif
}

void GuiWelcome101::keyTyped(char_t, int_t key)
{
#if !PLATFORM_PS2 && !PLATFORM_WII
    // Keyboard path, guarded exactly like GuiMainMenu::keyTyped so the console
    // pad (polled in updateScreen) cannot fire twice.
    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_RIGHT)
    {
        m_focus = 1 - m_focus;
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
        dismiss(m_focus == 1);
#else
    (void)key;
#endif
}

void GuiWelcome101::mouseClicked(int_t x, int_t y, int_t button)
{
    if (button != 0)
        return;
    computePanel(width, height);
    if (m_continueButton.contains(x, y))
        dismiss(false);
    else if (m_legacyButton.contains(x, y))
        dismiss(true);
}

int_t GuiWelcome101::drawWrappedText(const std::string &text, int_t x, int_t y,
                                     int_t maxWidth, int_t lineHeight, int_t color)
{
    if (fontRenderer == nullptr)
        return y;

    std::string line;
    std::string word;
    auto flushWord = [&]()
    {
        if (word.empty())
            return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && fontRenderer->getStringWidth(candidate) > maxWidth)
        {
            fontRenderer->drawString(line, x, y, color);
            y += lineHeight;
            line = word;
        }
        else
        {
            line = candidate;
        }
        word.clear();
    };

    for (char c : text)
    {
        if (c == ' ')
            flushWord();
        else
            word += c;
    }
    flushWord();
    if (!line.empty())
    {
        fontRenderer->drawString(line, x, y, color);
        y += lineHeight;
    }
    return y;
}

void GuiWelcome101::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (parentScreen != nullptr)
        parentScreen->drawScreen(mouseX, mouseY, partialTick);

    drawGradientRect(0, 0, width, height,
                     static_cast<int_t>(0xa0000000u), static_cast<int_t>(0xc0000000u));

    computePanel(width, height);
    RenderEngine *engine = mc != nullptr ? mc->renderEngine : nullptr;
    if (engine != nullptr && engine->hasResource(WELCOME_PANEL))
        legacyDrawUiTextureNineSlice(engine->getTexture(WELCOME_PANEL), m_panel.x, m_panel.y,
                                     m_panel.w, m_panel.h, 24, 24, 4, zLevel);
    else
        drawGradientRect(m_panel.x, m_panel.y, m_panel.right(), m_panel.bottom(),
                         static_cast<int_t>(0xffb2b2b6u), static_cast<int_t>(0xff48484eu));

    if (fontRenderer == nullptr)
        return;

    const float titleScale = m_panel.w >= 400 ? 1.5f : 1.2f;
    const std::string title = uiText("Welcome to the new main menu!");
    renderPushMatrix();
    renderTranslate(static_cast<float>(m_panel.x + m_panel.w / 2),
                    static_cast<float>(m_panel.y + 12), 0.0f);
    renderScale(titleScale, titleScale, 1.0f);
    fontRenderer->drawString(title, -fontRenderer->getStringWidth(title) / 2, 0,
                             static_cast<int_t>(0xffffffffu));
    renderPopMatrix();

    const int_t textX = m_panel.x + 16;
    const int_t textWidth = std::max<int_t>(1, m_panel.w - 32);
    const int_t lineHeight = 10;
    int_t y = m_panel.y + 12 + static_cast<int_t>(8 * titleScale) + 12;
    const std::string rows[3] = {
#if PLATFORM_PS2
        uiText("Move with the D-pad and choose with X."),
#else
        uiText("Move with the D-pad and choose with A."),
#endif
        uiText("The player card in the top left corner opens your skins."),
        uiText("You can go back to the Legacy menu in Options (Main Menu).")
    };
    for (const std::string &row : rows)
        y = drawWrappedText(row, textX, y, textWidth, lineHeight, static_cast<int_t>(0xfff0f0f0u)) + 4;

    const auto drawButton = [&](const NewMainMenuRect &rect, bool selected, const std::string &label)
    {
        const char *art = selected ? BUTTON_GREEN : BUTTON_GREY;
        if (engine != nullptr && engine->hasResource(art))
            legacyDrawUiTextureNineSlice(engine->getTexture(art), rect.x, rect.y, rect.w, rect.h,
                                         24, 24, 4, zLevel);
        else
            drawRect(rect.x, rect.y, rect.right(), rect.bottom(),
                     static_cast<int_t>(selected ? 0xff4a9a3au : 0xff8a8a8au));
        fontRenderer->drawString(label,
            rect.x + (rect.w - fontRenderer->getStringWidth(label)) / 2,
            rect.y + (rect.h - 8) / 2,
            static_cast<int_t>(selected ? 0xffffffffu : 0xff303030u));
    };
    drawButton(m_continueButton, m_focus == 0, uiText("Continue"));
    drawButton(m_legacyButton, m_focus == 1, uiText("Back to Legacy"));
}

bool GuiWelcome101::doesGuiPauseGame()
{
    return false;
}
