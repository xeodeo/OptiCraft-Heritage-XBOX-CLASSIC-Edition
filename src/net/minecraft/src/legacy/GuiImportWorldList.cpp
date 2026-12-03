// From erluza 574be913: PS2 world-package import list (SDL/PC dialog stripped).
#include "GuiImportWorldList.h"

#include "GuiConfirmWorldImport.h"
#include "GuiFileBrowser.h"
#include "GuiSlot.h"
#include "java/File.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
#include "platform/Input.h"
#endif

#include <algorithm>
#include <string>

namespace
{
const std::string SECTION = "\xc2\xa7";

bool isSpanish()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

std::string trText(const char *en, const char *es)
{
    return isSpanish() ? es : en;
}

void worldBrowserSelection(void *userData, const std::string &path)
{
    static_cast<GuiImportWorldList *>(userData)->acceptBrowserFile(path);
}

std::string formatWorldSize(std::int64_t bytes)
{
    if (bytes < 0)
        return isSpanish() ? "desconocido" : "unknown";
    if (bytes < 1024)
        return std::to_string(bytes) + " B";
    if (bytes < 1024 * 1024)
        return std::to_string((bytes + 1023) / 1024) + " KB";

    const std::int64_t megabytes = bytes / (1024 * 1024);
    const std::int64_t tenth = ((bytes % (1024 * 1024)) * 10) / (1024 * 1024);
    return std::to_string(megabytes) + "." + std::to_string(tenth) + " MB";
}
} // namespace

class GuiSlotImportWorlds : public GuiSlot
{
public:
    explicit GuiSlotImportWorlds(GuiImportWorldList *parentScreen)
        : GuiSlot(parentScreen->mc, parentScreen->width, parentScreen->height,
                  36, parentScreen->height - 38, 42)
        , parent(parentScreen)
    {
        setShowSelectionBox(true);
    }

    int_t getSize() override
    {
        return static_cast<int_t>(parent->getWorlds().size());
    }

    void elementClicked(int_t index, bool doubleClicked) override
    {
        const auto &worlds = parent->getWorlds();
        if (index < 0 || index >= static_cast<int_t>(worlds.size()))
            return;

        parent->setSelectedWorldIndex(index);
        if (parent->mc != nullptr && parent->mc->sndManager != nullptr)
            parent->mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

        if (doubleClicked && worlds[index].valid)
            parent->setPendingConfirmIndex(index);
    }

    bool isSelected(int_t index) override
    {
        return index == parent->getSelectedWorldIndex();
    }

    int_t getContentHeight() override
    {
        return getSize() * 42;
    }

    void drawBackground() override
    {
        parent->drawDefaultBackground();
    }

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess) override
    {
        (void)height;
        (void)tess;

        const auto &worlds = parent->getWorlds();
        if (index < 0 || index >= static_cast<int_t>(worlds.size()))
            return;

        const WorldPackInfo &world = worlds[index];
        FontRenderer *font = parent->getFont();
        if (font == nullptr)
            return;

        std::string title = world.name;
        if (!world.version.empty())
            title += " " + SECTION + "7" + world.version;
        parent->drawString(font, font->trimStringToWidth(title, 150), x + 4, y + 3, 0xFFFFFF);

        std::string description = world.description;
        if (!world.author.empty() && world.author != "Unknown")
            description += " " + SECTION + "8(" + world.author + ")";
        parent->drawString(font, font->trimStringToWidth(description, 212), x + 4, y + 15, 0x888888);

        std::string detail;
        if (!world.valid)
        {
            detail = SECTION + "c" + world.error;
        }
        else
        {
            const std::string levelName = world.levelName.empty() ? world.name : world.levelName;
            detail = SECTION + "7" + trText("Level: ", "Mundo: ") + SECTION + "f" + levelName +
                     "  " + SECTION + "7" + trText("Size: ", "Tamano: ") + SECTION + "f" +
                     formatWorldSize(world.worldBytes);
        }
        parent->drawString(font, font->trimStringToWidth(detail, 212), x + 4, y + 27, 0x888888);

        const int_t badgeWidth = 56;
        const int_t badgeHeight = 14;
        const int_t badgeX = x + 160;
        const int_t badgeY = y + 4;
        const bool ready = world.valid;
        const int_t fill = ready ? 0x80204510 : 0x80301010;
        const int_t border = ready ? 0xFF28A828 : 0xFFA82828;

        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, fill);
        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + 1, border);
        parent->drawRect(badgeX, badgeY + badgeHeight - 1, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawRect(badgeX, badgeY, badgeX + 1, badgeY + badgeHeight, border);
        parent->drawRect(badgeX + badgeWidth - 1, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawCenteredString(font,
            ready ? (SECTION + "a" + trText("READY", "LISTO"))
                  : (SECTION + "c" + trText("INVALID", "INVALIDO")),
            badgeX + badgeWidth / 2, badgeY + 3, 0xFFFFFF);
    }

private:
    GuiImportWorldList *parent;
};

GuiImportWorldList::GuiImportWorldList(GuiScreen *parent)
    : parentScreen(parent)
{
    screenTitle = trText("Import World", "Importar mundo");
    emptyMessage1 = trText("No world packages found.", "No se encontraron paquetes de mundo.");
    emptyMessage2 = trText(
        "Place .ochworld or .zip files in 'impworlds' on USB, or use Browse Files.",
        "Pon archivos .ochworld o .zip en 'impworlds' en la USB, o usa Explorar archivos.");
}

GuiImportWorldList::~GuiImportWorldList()
{
    delete slotList;
    slotList = nullptr;
}

void GuiImportWorldList::scanWorlds()
{
    availableWorlds.clear();
    selectedIndex = -1;
    debugLogs.clear();

    std::string dataDir;
    if (Minecraft::getMinecraftDir() != nullptr)
        dataDir = Minecraft::getMinecraftDir()->toString();

    WorldPackReader::ensureImportDirectories(dataDir);
    availableWorlds = WorldPackReader::scan(dataDir, &debugLogs);

    const std::string savesDir = WorldPackReader::savesDirectory(dataDir);
    debugLogs.push_back(trText("Save target: ", "Destino de guardado: ") +
        (savesDir.empty() ? trText("(unavailable)", "(no disponible)") : savesDir));
}

void GuiImportWorldList::setSelectedWorldIndex(int_t index)
{
    selectedIndex = index;
    for (GuiButton *button : controlList)
    {
        if (button->id == 1)
        {
            button->enabled = selectedIndex >= 0 &&
                selectedIndex < static_cast<int_t>(availableWorlds.size()) &&
                availableWorlds[selectedIndex].valid;
        }
    }
}

void GuiImportWorldList::initGui()
{
    if (!scanned)
    {
        scanWorlds();
        scanned = true;
    }

    delete slotList;
    slotList = nullptr;
    clearControlList();

    if (!availableWorlds.empty())
    {
        slotList = new GuiSlotImportWorlds(this);
        slotList->registerScrollButtons(controlList, 7, 8);

        controlList.push_back(new GuiButton(1, width / 2 - 155, height - 32, 100, 20,
                                            trText("Import Selected", "Importar")));
        controlList.push_back(new GuiButton(4, width / 2 - 50, height - 32, 100, 20,
                                            trText("Browse Files", "Explorar archivos")));
        controlList.push_back(new GuiButton(2, width / 2 + 55, height - 32, 100, 20,
                                            trText("Back", "Volver")));
        setSelectedWorldIndex(selectedIndex);
    }
    else
    {
        controlList.push_back(new GuiButton(4, width / 2 - 105, height - 36, 100, 20,
                                            trText("Browse Files", "Explorar archivos")));
        controlList.push_back(new GuiButton(2, width / 2 + 5, height - 36, 100, 20,
                                            trText("Back", "Volver")));
    }
}

void GuiImportWorldList::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    if (button->id == 4)
    {
        mc->displayGuiScreen(new GuiFileBrowser(this, worldBrowserSelection, this,
            {".ochworld", ".zip"}, screenTitle));
        return;
    }

    if (button->id == 1)
    {
        if (selectedIndex >= 0 && selectedIndex < static_cast<int_t>(availableWorlds.size()) &&
            availableWorlds[selectedIndex].valid)
        {
            mc->displayGuiScreen(new GuiConfirmWorldImport(this, availableWorlds[selectedIndex]));
        }
        return;
    }
    if (button->id == 2)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if (slotList != nullptr)
        slotList->actionPerformed(button);
}

void GuiImportWorldList::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiImportWorldList::updateScreen()
{
    GuiScreen::updateScreen();
    if (pendingConfirmIndex >= 0 &&
        pendingConfirmIndex < static_cast<int_t>(availableWorlds.size()) &&
        availableWorlds[pendingConfirmIndex].valid)
    {
        const int_t index = pendingConfirmIndex;
        pendingConfirmIndex = -1;
        mc->displayGuiScreen(new GuiConfirmWorldImport(this, availableWorlds[index]));
    }
}

void GuiImportWorldList::acceptBrowserFile(const std::string &path)
{
    if (path.empty())
        return;

    WorldPackInfo world;
    if (!WorldPackReader::readInfo(path, world))
    {
        fileDialogMessage = world.error.empty()
            ? trText("Selected file is not a valid world package.",
                     "El archivo elegido no es un paquete de mundo valido.")
            : world.error;
        return;
    }

    fileDialogMessage.clear();
    availableWorlds.push_back(world);
    pendingConfirmIndex = static_cast<int_t>(availableWorlds.size()) - 1;
}

void GuiImportWorldList::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiImportWorldList::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (slotList != nullptr)
    {
        slotList->drawScreen(mouseX, mouseY, partialTick);
    }
    else
    {
        drawDefaultBackground();
        drawCenteredString(fontRenderer, emptyMessage1, width / 2, 45, 0xAAAAAA);
        drawCenteredString(fontRenderer,
            fontRenderer->trimStringToWidth(emptyMessage2, width - 24),
            width / 2, 58, 0x777777);

        int_t logY = 76;
        if (!fileDialogMessage.empty())
        {
            drawCenteredString(fontRenderer,
                fontRenderer->trimStringToWidth(fileDialogMessage, width - 24),
                width / 2, logY, 0xFF7777);
            logY += 14;
        }
        drawString(fontRenderer, SECTION + "6" + trText("[Search paths]:", "[Rutas buscadas]:"),
            15, logY, 0xFFAA00);
        logY += 12;
        for (std::size_t i = 0; i < debugLogs.size() && i < 12; ++i)
        {
            drawString(fontRenderer, SECTION + "7" + fontRenderer->trimStringToWidth(debugLogs[i], width - 30),
                15, logY, 0x888888);
            logY += 10;
        }
    }

    drawCenteredString(fontRenderer, screenTitle, width / 2, 10, 0xFFFFFF);
    drawCenteredString(fontRenderer,
        SECTION + "7" + trText("Select a world package to install into your save storage",
                               "Elige un paquete de mundo para instalar en tu guardado"),
        width / 2, 23, 0x888888);

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
