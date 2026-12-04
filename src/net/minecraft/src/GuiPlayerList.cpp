// from erluza d9ac343f (Server Utils player list), adapted to the 1.5.2 tree: pad paging
// for PS2/Xbox, Legacy hint row, and names come from Translator340Connection::pollStatus.
#include "GuiPlayerList.h"

#include <algorithm>
#include <mutex>

#include "ControlIcon.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "Gui.h"
#include "GuiButton.h"
#include "GuiSlot.h"
#include "Minecraft.h"
#include "ServerNBTStorage.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "UiStrings.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"

namespace
{
constexpr int_t BUTTON_DONE = 0;
constexpr int_t BUTTON_PREVIOUS = 1;
constexpr int_t BUTTON_NEXT = 2;
constexpr int_t LIST_TOP = 32;
constexpr int_t LIST_BOTTOM_MARGIN = 64;
constexpr int_t PLAYER_ROW_HEIGHT = 20;
constexpr int_t PLAYER_ROW_WIDTH = 218;
// The poller already caps players.sample at 256; this keeps the snapshot cheap even if
// another producer ever fills playerNames.
constexpr std::size_t MAX_PLAYER_ROWS = 256;

bool playerListIsEs()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}
} // namespace

class GuiPlayerList::GuiSlotPlayer : public GuiSlot
{
public:
    GuiSlotPlayer(Minecraft *minecraft, int_t width, int_t height, int_t top, int_t bottom,
                  const std::vector<jstring> &players)
        : GuiSlot(minecraft, width, height, top, bottom, PLAYER_ROW_HEIGHT), names(players)
    {
    }

    void setPlayers(const std::vector<jstring> &players) { names = players; }

protected:
    int_t getSize() override { return static_cast<int_t>(names.size()); }
    void elementClicked(int_t, bool) override {}
    bool isSelected(int_t) override { return false; }
    void drawBackground() override {} // GuiPlayerList::drawScreen already painted it.

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *) override
    {
        if (index < 0 || index >= static_cast<int_t>(names.size()))
            return;
        if ((index & 1) != 0)
            Gui::drawRect(x, y, x + PLAYER_ROW_WIDTH, y + height, 0x24ffffff);
        FontRenderer *font = mc != nullptr ? mc->fontRenderer : nullptr;
        if (font == nullptr)
            return;
        font->drawStringWithShadow(font->trimStringToWidth(names[static_cast<std::size_t>(index)], 200),
                                   x + 4, y + (height - 8) / 2, 0xffffff);
    }

private:
    std::vector<jstring> names;
};

GuiPlayerList::GuiPlayerList(GuiScreen *parent, const std::shared_ptr<ServerNBTStorage> &serverEntry)
    : parentScreen(parent), server(serverEntry), playerSlot(nullptr), buttonPrevious(nullptr),
      buttonNext(nullptr)
{
    refreshPlayers();
}

GuiPlayerList::~GuiPlayerList()
{
    delete playerSlot;
    playerSlot = nullptr;
}

bool GuiPlayerList::isLegacyPadUi() const
{
#if PLATFORM_XBOX || PLATFORM_PS2
    return mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI;
#else
    return false;
#endif
}

bool GuiPlayerList::usesSpecializedMenuNavigation() const
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    return true;
#else
    return false;
#endif
}

void GuiPlayerList::refreshPlayers()
{
    playerNames.clear();
    serverName.clear();
    playerNamesRevision = 0;
    if (server == nullptr)
        return;

    std::lock_guard<std::mutex> guard(server->stateMutex);
    serverName = server->name;
    playerNamesRevision = server->playerNamesRevision;
    const std::size_t count = std::min(server->playerNames.size(), MAX_PLAYER_ROWS);
    playerNames.assign(server->playerNames.begin(),
                       server->playerNames.begin() + static_cast<std::ptrdiff_t>(count));
}

void GuiPlayerList::updateScreen()
{
    if (server == nullptr)
        return;
    std::uint64_t revision = 0;
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        revision = server->playerNamesRevision;
    }
    if (revision == playerNamesRevision)
        return;
    refreshPlayers();
    if (playerSlot != nullptr)
        playerSlot->setPlayers(playerNames);
    updateNavigationButtons();
}

void GuiPlayerList::initGui()
{
    openLatch = true;
    clearControlList();
    delete playerSlot;
    playerSlot = nullptr;
    refreshPlayers();

    int_t listBottom = height - LIST_BOTTOM_MARGIN;
    if (listBottom < LIST_TOP + PLAYER_ROW_HEIGHT * 2)
        listBottom = LIST_TOP + PLAYER_ROW_HEIGHT * 2;
    playerSlot = new GuiSlotPlayer(mc, width, height, LIST_TOP, listBottom, playerNames);

    buttonPrevious = nullptr;
    buttonNext = nullptr;
    // Legacy UI on the consoles: the pad hint row replaces the buttons (like GuiServerInfo).
    if (isLegacyPadUi())
        return;
    const bool es = playerListIsEs();
    buttonPrevious = new GuiButton(BUTTON_PREVIOUS, width / 2 - 154, height - 52, 150, 20,
                                   es ? "Anterior" : "Previous");
    buttonNext = new GuiButton(BUTTON_NEXT, width / 2 + 4, height - 52, 150, 20, es ? "Siguiente" : "Next");
    controlList.push_back(buttonPrevious);
    controlList.push_back(buttonNext);
    controlList.push_back(new GuiButton(BUTTON_DONE, width / 2 - 50, height - 28, 100, 20,
                                        es ? "Volver" : uiText("Done")));
    updateNavigationButtons();
}

void GuiPlayerList::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    const bool es = playerListIsEs();
    drawDefaultBackground();

    std::string title = es ? "Jugadores" : "Players";
    if (!serverName.empty())
        title += " - " + serverName;
    title = fontRenderer->trimStringToWidth(title, width - 40);
    drawCenteredString(fontRenderer, title, width / 2, 20, 0xffffff);

    if (playerSlot != nullptr)
        playerSlot->drawScreen(mouseX, mouseY, partialTick);

    if (playerNames.empty())
    {
        const int_t centerY = (LIST_TOP + height - LIST_BOTTOM_MARGIN) / 2 - 8;
        drawCenteredString(fontRenderer, es ? "No hay nombres de jugadores." : "No player names available.",
                           width / 2, centerY, 0xa0a0a0);
        drawCenteredString(fontRenderer,
                           es ? "Este servidor solo manda el numero de jugadores."
                              : "This server only reports the player count.",
                           width / 2, centerY + 12, 0x808080);
    }

    updateNavigationButtons();
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);

#if PLATFORM_XBOX || PLATFORM_PS2
    if (isLegacyPadUi())
    {
#if PLATFORM_XBOX
        const std::string btns[] = {"B", "White", "Black"};
#else
        const std::string btns[] = {"Circle", "L1", "R1"};
#endif
        const std::string acts[] = {es ? "Volver" : "Back", es ? "Anterior" : "Previous",
                                    es ? "Siguiente" : "Next"};
        drawControlHintRow(mc, width, height - 28, btns, acts, 3);
    }
#endif
}

void GuiPlayerList::updateNavigationButtons()
{
    if (buttonPrevious != nullptr)
        buttonPrevious->enabled = playerSlot != nullptr && playerSlot->canScrollUp();
    if (buttonNext != nullptr)
        buttonNext->enabled = playerSlot != nullptr && playerSlot->canScrollDown();
}

void GuiPlayerList::scrollPage(int_t direction)
{
    if (playerSlot == nullptr)
        return;
    int_t rows = playerSlot->getVisibleRowCount();
    if (rows < 1)
        rows = 1;
    playerSlot->scrollBy(direction * rows);
    updateNavigationButtons();
}

void GuiPlayerList::close()
{
    if (mc != nullptr)
        mc->displayGuiScreen(parentScreen);
}

void GuiPlayerList::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;
    if (button->id == BUTTON_DONE)
        close();
    else if (button->id == BUTTON_PREVIOUS)
        scrollPage(-1);
    else if (button->id == BUTTON_NEXT)
        scrollPage(1);
}

void GuiPlayerList::keyTyped(char_t c, int_t key)
{
    if (key == 1) // Escape
    {
        close();
        return;
    }
    GuiScreen::keyTyped(c, key);
}

// Pad: Circle/B (or Cross/A, Triangle/Y) goes back; L1/R1 (White/Black) or the D-pad
// page one screen of names at a time. Same shape as GuiServerInfo's handler.
void GuiPlayerList::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;
    const std::uint32_t used = PLATFORM_TEXT_TYPE | PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT |
                               PLATFORM_TEXT_PREV_PAGE | PLATFORM_TEXT_NEXT_PAGE | PLATFORM_TEXT_UP |
                               PLATFORM_TEXT_DOWN;
    if (openLatch)
    {
        if ((pad.held & used) == 0)
            openLatch = false;
        return;
    }
    if ((pad.pressed & (PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_TYPE | PLATFORM_TEXT_SHIFT)) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        close();
        return;
    }
    if ((pad.pressed & (PLATFORM_TEXT_PREV_PAGE | PLATFORM_TEXT_UP)) != 0)
        scrollPage(-1);
    else if ((pad.pressed & (PLATFORM_TEXT_NEXT_PAGE | PLATFORM_TEXT_DOWN)) != 0)
        scrollPage(1);
#endif
}
