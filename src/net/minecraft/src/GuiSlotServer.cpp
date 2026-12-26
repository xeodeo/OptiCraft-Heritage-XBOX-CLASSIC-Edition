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
#include <cstring>
#include <vector>

#include "java/BufferedImage.h"
#include "Tessellator.h"
#include "platform/RenderAPI.h"
#include "stb_image.h"
#include "util/Memory.h"

namespace
{
bool decodeBase64(const std::string &in, std::vector<unsigned char> &out)
{
    out.clear();
    out.reserve(in.size() * 3 / 4);
    unsigned value = 0;
    int bits = 0;
    for (char ch : in)
    {
        int d;
        if (ch >= 'A' && ch <= 'Z') d = ch - 'A';
        else if (ch >= 'a' && ch <= 'z') d = ch - 'a' + 26;
        else if (ch >= '0' && ch <= '9') d = ch - '0' + 52;
        else if (ch == '+') d = 62;
        else if (ch == '/') d = 63;
        else if (ch == '=' || ch == '\r' || ch == '\n') continue;
        else return false;
        value = (value << 6) | static_cast<unsigned>(d);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<unsigned char>((value >> bits) & 0xFF));
        }
    }
    return !out.empty();
}

// Java 1.7.10 ServerListEntryNormal.func_148297_b: decode the status icon (must be 64x64) into a
// texture. Returns -1 when it is not a valid 64x64 PNG.
int_t uploadFavicon(Minecraft *mc, const std::string &base64)
{
    std::vector<unsigned char> png;
    if (mc == nullptr || mc->renderEngine == nullptr || !decodeBase64(base64, png))
        return -1;
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load_from_memory(png.data(), static_cast<int>(png.size()), &w, &h, &comp, 4);
    if (rgba == nullptr)
        return -1;
    int_t texture = -1;
    if (w == 64 && h == 64)
    {
        std::unique_ptr<unsigned char[]> pixels = Util::make_unique<unsigned char[]>(w * h * 4);
        std::memcpy(pixels.get(), rgba, static_cast<std::size_t>(w * h * 4));
        BufferedImage img(w, h, std::move(pixels));
        texture = mc->renderEngine->allocateAndSetupTexture(&img);
    }
    stbi_image_free(rgba);
    return texture;
}
} // namespace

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
    std::string favicon;
    bool faviconStale = false;
    std::string sampleTooltip;
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        faviconStale = server->faviconTextureRevision != server->faviconRevision;
        if (faviconStale)
        {
            favicon = server->favicon;
            server->faviconTextureRevision = server->faviconRevision;
        }
        name = server->name;
        host = server->host;
        motd = server->motd;
        playerCount = server->playerCount;
        lag = server->lag;
        polled = server->polled;
        sampleNames = server->playerNames.size();
        // Java 1.7.10 ServerListEntryNormal.drawEntry: hovering the player count lists the names
        // the server published (players.sample), one per line.
        for (std::size_t n = 0; n < server->playerNames.size() && n < 20; ++n)
        {
            if (!sampleTooltip.empty())
                sampleTooltip += '\n';
            sampleTooltip += server->playerNames[n];
        }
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

    Minecraft *iconMc = parentGui->getMinecraft();
    if (faviconStale && iconMc != nullptr && iconMc->renderEngine != nullptr)
    {
        if (server->faviconTexture >= 0)
            iconMc->renderEngine->deleteTexture(server->faviconTexture);
        server->faviconTexture = favicon.empty() ? -1 : uploadFavicon(iconMc, favicon);
    }
    // Java 1.7.10 ServerListEntryNormal.drawEntry: 32x32 icon at the left, text 35 px right of it.
    // Rows without an icon keep the old layout (this list is narrower than Java's 305 px).
    int_t textX = x + 2;
    int_t motdWidth = ServerUtilsMod::isActive() ? 174 : 210;
    if (server->faviconTexture >= 0 && iconMc != nullptr && iconMc->renderEngine != nullptr)
    {
        iconMc->renderEngine->bindTexture(server->faviconTexture);
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        renderEnable(RenderCapability::Blend);
        Tessellator &t = Tessellator::instance;
        t.startDrawingQuads();
        t.addVertexWithUV(x, y + 32, 0.0, 0.0, 1.0);
        t.addVertexWithUV(x + 32, y + 32, 0.0, 1.0, 1.0);
        t.addVertexWithUV(x + 32, y, 0.0, 1.0, 0.0);
        t.addVertexWithUV(x, y, 0.0, 0.0, 0.0);
        t.draw();
        renderDisable(RenderCapability::Blend);
        textX = x + 35;
        motdWidth -= 33;
    }

    const bool serverUtils = ServerUtilsMod::isActive();
    FontRenderer *font = parentGui->getFontRenderer();
    parentGui->drawString(font, name, textX, y + 1, 0xffffff);
    parentGui->drawString(font, font->trimStringToWidth(motd, motdWidth), textX, y + 12, 0x808080);
    const int_t countRight = x + (serverUtils ? 196 : 215);
    const int_t countLeft = countRight - font->getStringWidth(playerCount);
    parentGui->drawString(font, playerCount, countLeft, y + 12, 0x808080);
    parentGui->drawString(font, host, textX, y + 23, 0x303030);
    if (!sampleTooltip.empty() && currentMouseX >= countLeft && currentMouseX <= countRight &&
        currentMouseY >= y + 12 && currentMouseY <= y + 20)
        parentGui->setTooltipText(sampleTooltip);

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
