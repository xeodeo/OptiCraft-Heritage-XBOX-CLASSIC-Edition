#include "GuiSlotServer.h"

#include <memory>

#include "FontRenderer.h"
#include "GuiButton.h"
#include "GuiMultiplayer.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "ServerNBTStorage.h"
#include "java/System.h"
#include "ThreadPollServers.h"
#include "mods/serverutils/ServerUtilsMod.h"
#include "platform/PlatformConfig.h"

#include <string>

GuiSlotServer::GuiSlotServer(GuiMultiplayer *parent)
    : GuiSlot(parent->getMinecraft(), parent->width, parent->height, 32, parent->height - 64, 36),
      parentGui(parent)
{
}

int_t GuiSlotServer::getSize()
{
    return parentGui != nullptr ? (int_t)parentGui->getServerList().size() : 0;
}

void GuiSlotServer::elementClicked(int_t index, bool doubleClicked)
{
    if (parentGui == nullptr)
        return;
    parentGui->setSelectedServer(index);
    const bool valid = index >= 0 && index < getSize();
    if (doubleClicked && valid)
        parentGui->joinServer(index);
}

bool GuiSlotServer::isSelected(int_t index)
{
    return parentGui != nullptr && index == parentGui->getSelectedServer();
}

int_t GuiSlotServer::getContentHeight()
{
    return getSize() * 36;
}

void GuiSlotServer::drawBackground()
{
    if (parentGui != nullptr)
        parentGui->drawDefaultBackground();
}

void GuiSlotServer::drawSlot(int_t index, int_t x, int_t y, int_t, Tessellator *)
{
    if (parentGui == nullptr || index < 0 || index >= getSize())
        return;

    const std::shared_ptr<ServerNBTStorage> server = parentGui->getServerList()[(std::size_t)index];
    if (server == nullptr)
        return;

    std::string name;
    std::string host;
    std::string motd;
    std::string playerCount;
    long_t lag = -2;
    bool polled = false;
    bool shouldPoll = false;
    std::size_t sampleNames = 0;
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        name = server->name;
        host = server->host;
        motd = server->motd;
        playerCount = server->playerCount;
        lag = server->lag;
        polled = server->polled;
        sampleNames = server->playerNames.size();
#ifdef PS2_PLATFORM
        constexpr int_t maxPollThreads = 1;
        const long_t now = System::currentTimeMillis();
        const bool retryDue = server->polled && server->lag == -1 &&
                              server->nextPollTime > 0 && now >= server->nextPollTime;
#else
        constexpr int_t maxPollThreads = 5;
        constexpr bool retryDue = false;
#endif
        if ((!server->polled || retryDue) && GuiMultiplayer::getThreadsPending() < maxPollThreads)
        {
            server->polled = true;
            server->lag = -2;
#ifdef PS2_PLATFORM
            server->nextPollTime = 0;
#endif
            server->motd.clear();
            server->playerCount.clear();
            polled = true;
            lag = -2;
            motd.clear();
            playerCount.clear();
            shouldPoll = true;
        }
    }

    if (shouldPoll)
    {
        GuiMultiplayer::incrementThreadsPending();
        ThreadPollServers::start(server);
    }

    const bool serverUtils = ServerUtilsMod::isActive();
    FontRenderer *font = parentGui->getFontRenderer();
    parentGui->drawString(font, name, x + 2, y + 1, 0xffffff);
    parentGui->drawString(font, font->trimStringToWidth(motd, serverUtils ? 174 : 210), x + 2, y + 12, 0x808080);
    parentGui->drawString(font, playerCount, x + (serverUtils ? 196 : 215) - font->getStringWidth(playerCount), y + 12, 0x808080);
    parentGui->drawString(font, host, x + 2, y + 23, 0x303030);

    if (serverUtils)
    {
        // Server Utils indicator badge [Y:Info] on right side of row
        parentGui->drawRect(x + 184, y + 1, x + 202, y + 11, static_cast<int_t>(0x90284868u));
        parentGui->drawCenteredString(font, "i", x + 193, y + 2, 0x88EEFF);
#if PLATFORM_PS2 || PLATFORM_XBOX
        // Player-list prompt (erluza's row button, d9ac343f): only when the server sent names,
        // so old 0xFE servers never show it.
        if (sampleNames > 0)
        {
#if PLATFORM_PS2
            const std::string prompt = "R1: " + std::to_string(sampleNames);
#else
            const std::string prompt = "Black: " + std::to_string(sampleNames);
#endif
            parentGui->drawString(font, prompt, x + 215 - font->getStringWidth(prompt), y + 23, 0x88DDFF);
        }
#endif
    }

    Minecraft *minecraft = parentGui->getMinecraft();
    if (minecraft == nullptr || minecraft->renderEngine == nullptr)
        return;
    minecraft->renderEngine->bindTexture(minecraft->renderEngine->getTexture("/gui/icons.png"));

    int_t iconColumn = 0;
    int_t iconRow = 0;
    std::string tooltip;
    if (polled && lag != -2)
    {
        if (lag < 0) iconRow = 5;
        else if (lag < 150) iconRow = 0;
        else if (lag < 300) iconRow = 1;
        else if (lag < 600) iconRow = 2;
        else if (lag < 1000) iconRow = 3;
        else iconRow = 4;
        tooltip = lag < 0 ? "(no connection)" : std::to_string(lag) + "ms";
    }
    else
    {
        iconColumn = 1;
        iconRow = (int_t)((System::currentTimeMillis() / 100 + index * 2) & 7);
        if (iconRow > 4) iconRow = 8 - iconRow;
        tooltip = "Polling..";
    }

    parentGui->drawTexturedModalRect(x + 205, y, iconColumn * 10, 176 + iconRow * 8, 10, 8);
    constexpr int_t padding = 4;
    if (currentMouseX >= x + 205 - padding && currentMouseY >= y - padding &&
        currentMouseX <= x + 215 + padding && currentMouseY <= y + 8 + padding)
    {
        parentGui->setTooltipText(tooltip);
    }
}
