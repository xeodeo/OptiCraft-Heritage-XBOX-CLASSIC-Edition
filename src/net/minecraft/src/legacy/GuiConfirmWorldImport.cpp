// From erluza 574be913 + e363820a: confirms Java world import, checks PS2
// Memory Card free space (mc0:/mc1:), and lets the player redirect to USB.
#include "GuiConfirmWorldImport.h"

#include "GuiImportWorldList.h"
#include "java/File.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"

#if PLATFORM_PS2
#include "ps2/storage/save/MassSavePS2.h"
#include "ps2/storage/save/Ps2MemoryCard.h"
#include "ps2/storage/save/Ps2SaveStorage.h"
#endif

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
#include "platform/Input.h"
#endif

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

#if PLATFORM_PS2
constexpr std::int64_t MEMORY_CARD_USABLE_BYTES = 7LL * 1024LL * 1024LL;

// The Memory Card also holds filesystem/directory overhead, so keep erluza's
// conservative 7 MB cap and respect a lower free-space report when available.
bool worldFitsMemoryCard(std::int64_t worldBytes)
{
    if (worldBytes > MEMORY_CARD_USABLE_BYTES)
        return false;
    const std::int64_t freeBytes = Ps2MemoryCard::getFreeBytes();
    return freeBytes < 0 || worldBytes <= freeBytes;
}

std::string destinationButtonLabel(bool useUsb)
{
    if (useUsb)
        return trText("Destination: USB Drive (mass:)", "Destino: USB (mass:)");
    const std::string mcRoot = Ps2MemoryCard::rootPath();
    return trText("Destination: Memory Card (", "Destino: Memory Card (") + mcRoot + ")";
}
#endif
} // namespace

GuiConfirmWorldImport::GuiConfirmWorldImport(GuiScreen *parent, const WorldPackInfo &world)
    : parentScreen(parent)
    , worldInfo(world)
{
}

void GuiConfirmWorldImport::initGui()
{
    clearControlList();
    useUsbDestination = false;

#if PLATFORM_PS2
    if (Ps2SaveStorage::target() == Ps2SaveStorage::Target::MemoryCard && ps2_mass_connected())
    {
        useUsbDestination = !worldFitsMemoryCard(worldInfo.worldBytes);
        controlList.push_back(new GuiButton(3, width / 2 - 155, height - 61, 310, 20,
                                            destinationButtonLabel(useUsbDestination)));
    }
    else if (Ps2SaveStorage::target() == Ps2SaveStorage::Target::MassStorage)
    {
        useUsbDestination = true;
    }
#endif

    controlList.push_back(new GuiButton(1, width / 2 - 155, height - 35, 150, 20,
                                        trText("Import World", "Importar mundo")));
    controlList.push_back(new GuiButton(2, width / 2 + 5, height - 35, 150, 20,
                                        trText("Cancel", "Cancelar")));
}

void GuiConfirmWorldImport::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    if (button->id == 2)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }

#if PLATFORM_PS2
    if (button->id == 3)
    {
        useUsbDestination = !useUsbDestination;
        button->displayString = destinationButtonLabel(useUsbDestination);
        statusMessage.clear();
        isError = false;
        return;
    }
#endif

    if (button->id != 1)
        return;

#if PLATFORM_PS2
    const Ps2SaveStorage::Target destination =
        useUsbDestination ? Ps2SaveStorage::Target::MassStorage : Ps2SaveStorage::target();
    if (destination == Ps2SaveStorage::Target::MemoryCard && !worldFitsMemoryCard(worldInfo.worldBytes))
    {
        const std::int64_t freeBytes = Ps2MemoryCard::getFreeBytes();
        isError = true;
        if (freeBytes >= 0)
        {
            statusMessage = trText("Cannot import: World needs ", "No se puede importar: necesita ") +
                formatWorldSize(worldInfo.worldBytes) +
                trText(", but Memory Card only has ", ", pero la Memory Card solo tiene ") +
                formatWorldSize(freeBytes) + trText(" free.", " libres.");
        }
        else
        {
            statusMessage = trText("Cannot import: World needs ", "No se puede importar: necesita ") +
                formatWorldSize(worldInfo.worldBytes) +
                trText(", too large for PS2 Memory Card (8 MB). Choose USB Drive.",
                       ", demasiado grande para la Memory Card (8 MB). Elige USB.");
        }
        MC_LOG_WARN("worldimport", "Blocked import to %s: needs %lld, free %lld\n",
                    Ps2MemoryCard::rootPath(), (long long)worldInfo.worldBytes, (long long)freeBytes);
        return;
    }
    std::string dataDir = Ps2SaveStorage::rootFor(destination);
#else
    std::string dataDir;
    if (Minecraft::getMinecraftDir() != nullptr)
        dataDir = Minecraft::getMinecraftDir()->toString();
#endif
    const std::string savesDir = WorldPackReader::savesDirectory(dataDir);
    const std::string desiredName = worldInfo.levelName.empty() ? worldInfo.name : worldInfo.levelName;

    std::string worldDir;
    std::string error;
    if (!WorldPackReader::importTo(worldInfo, savesDir, desiredName, worldDir, error))
    {
        isError = true;
        statusMessage = error.empty()
            ? trText("Could not import the world.", "No se pudo importar el mundo.")
            : error;
        MC_LOG_ERROR("worldimport", "Import failed for '%s': %s\n",
                     worldInfo.fileName.c_str(), statusMessage.c_str());
        return;
    }

#if PLATFORM_PS2
    if (destination != Ps2SaveStorage::target())
    {
        if (!mc->switchSaveStorage(dataDir))
        {
            isError = true;
            statusMessage = trText(
                "World imported, but the save storage could not be switched.",
                "Mundo importado, pero no se pudo cambiar el almacenamiento.");
            MC_LOG_ERROR("worldimport", "Imported to '%s' but could not switch save storage\n",
                         dataDir.c_str());
            return;
        }
        Ps2SaveStorage::setTarget(destination);
    }
#endif

    if (mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

    GuiScreen *target = parentScreen;
    auto *list = dynamic_cast<GuiImportWorldList *>(parentScreen);
    if (list != nullptr && list->getParent() != nullptr)
        target = list->getParent();
    mc->displayGuiScreen(target);
}

void GuiConfirmWorldImport::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiConfirmWorldImport::handleSpecializedMenuInput()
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

void GuiConfirmWorldImport::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, trText("Import World", "Importar mundo"), width / 2, 12, 0xFFFFFF);

    drawCenteredString(fontRenderer, SECTION + "e" + worldInfo.name, width / 2, 26, 0xFFFFFF);

    const std::string author = worldInfo.author.empty()
        ? trText("Unknown", "Desconocido")
        : worldInfo.author;
    drawCenteredString(fontRenderer,
        SECTION + "7" + trText("By: ", "Por: ") + SECTION + "f" + author +
        "   " + SECTION + "7" + trText("Version: ", "Version: ") + SECTION + "f" + worldInfo.version,
        width / 2, 38, 0xAAAAAA);

    const std::string archiveStr = formatWorldSize(worldInfo.archiveSize);
    const std::string neededStr = formatWorldSize(worldInfo.worldBytes);
    drawCenteredString(fontRenderer,
        SECTION + "f" + trText("Package: ", "Paquete: ") + SECTION + "a" + worldInfo.fileName +
        "  " + SECTION + "7(" + archiveStr + " -> " + neededStr + ")",
        width / 2, 50, 0xFFFFFF);

    bool isMemoryCard = false;
    bool usingUsb = false;
    std::string destLabel = trText("Save Storage", "Guardado");
    std::int64_t freeBytes = -1;

#if PLATFORM_PS2
    const Ps2SaveStorage::Target destination =
        useUsbDestination ? Ps2SaveStorage::Target::MassStorage : Ps2SaveStorage::target();
    if (destination == Ps2SaveStorage::Target::MemoryCard)
    {
        isMemoryCard = true;
        destLabel = std::string("Memory Card (") + Ps2MemoryCard::rootPath() + ")";
        freeBytes = Ps2MemoryCard::getFreeBytes();
    }
    else if (destination == Ps2SaveStorage::Target::MassStorage)
    {
        usingUsb = true;
        destLabel = trText("USB Mass Storage (mass:)", "Almacenamiento USB (mass:)");
    }
#endif

    std::string destDetail = SECTION + "7" + trText("Target: ", "Destino: ") +
                             SECTION + (isMemoryCard ? "e" : "a") + destLabel;
    if (freeBytes >= 0)
        destDetail += "  " + SECTION + "7" + trText("Free: ", "Libre: ") +
                      SECTION + "f" + formatWorldSize(freeBytes);
    drawCenteredString(fontRenderer, destDetail, width / 2, 62, 0xFFFFFF);

    if (isMemoryCard)
    {
        const bool tooLarge = worldInfo.worldBytes > (7LL * 1024LL * 1024LL) ||
                              (freeBytes >= 0 && worldInfo.worldBytes > freeBytes);
        if (tooLarge)
        {
            drawCenteredString(fontRenderer,
                SECTION + "c" + trText("[WARNING: LIMITED MEMORY CARD STORAGE]",
                                       "[AVISO: ESPACIO LIMITADO EN MEMORY CARD]"),
                width / 2, 78, 0xFF5555);
            drawCenteredString(fontRenderer,
                SECTION + "e" + trText("This world requires ~", "Este mundo necesita ~") +
                neededStr + trText(" uncompressed (PS2 Memory Card has 8 MB).",
                                   " sin comprimir (la Memory Card tiene 8 MB)."),
                width / 2, 90, 0xFFFF55);
            drawCenteredString(fontRenderer,
                SECTION + "e" + trText("Importing to Memory Card may fail, corrupt, or exhaust storage.",
                                       "Importar a la Memory Card puede fallar o llenar el espacio."),
                width / 2, 102, 0xFFFF55);
            std::string hint = trText(
                "Choose the USB Drive destination above (mass:) to keep this world.",
                "Elige el destino USB arriba (mass:) para guardar este mundo.");
#if PLATFORM_PS2
            if (!ps2_mass_connected())
            {
                hint = trText(
                    "Connect a USB drive, then reopen Import World to use it.",
                    "Conecta una USB y vuelve a abrir Importar mundo para usarla.");
            }
#endif
            drawCenteredString(fontRenderer, SECTION + "b" + hint, width / 2, 114, 0x55FFFF);
        }
        else
        {
            drawCenteredString(fontRenderer,
                SECTION + "e" + trText("Notice: This world requires approximately ",
                                       "Aviso: este mundo necesita aproximadamente ") +
                neededStr + trText(" of storage.", " de espacio."),
                width / 2, 80, 0xFFFF55);
            drawCenteredString(fontRenderer,
                SECTION + "7" + trText("Ensure sufficient free storage is available on your Memory Card.",
                                       "Asegurate de tener suficiente espacio libre en la Memory Card."),
                width / 2, 94, 0x888888);
            drawCenteredString(fontRenderer,
                SECTION + "7" + trText("Existing worlds are never overwritten.",
                                       "Los mundos existentes nunca se sobrescriben."),
                width / 2, 108, 0x888888);
        }
    }
    else
    {
        drawCenteredString(fontRenderer,
            SECTION + "a" + trText("Storage device: ", "Dispositivo: ") + destLabel,
            width / 2, 80, 0x55FF55);
#if PLATFORM_PS2
        const bool tooLargeForCard = usingUsb && worldInfo.worldBytes > MEMORY_CARD_USABLE_BYTES;
#else
        const bool tooLargeForCard = false;
#endif
        if (tooLargeForCard)
        {
            drawCenteredString(fontRenderer,
                SECTION + "e" + trText(
                    "This world is too large for a Memory Card, so it will be saved to USB.",
                    "Este mundo no cabe en la Memory Card, asi que se guardara en USB."),
                width / 2, 94, 0xFFFF55);
        }
        else
        {
            drawCenteredString(fontRenderer,
                SECTION + "7" + trText("Ensure sufficient free storage is available (~",
                                       "Asegurate de tener espacio libre suficiente (~") +
                neededStr + ").",
                width / 2, 94, 0x888888);
        }
        drawCenteredString(fontRenderer,
            SECTION + "7" + trText("Existing worlds are never overwritten.",
                                   "Los mundos existentes nunca se sobrescriben."),
            width / 2, 108, 0x888888);
    }

    if (!statusMessage.empty())
    {
        drawCenteredString(fontRenderer,
            fontRenderer->trimStringToWidth(statusMessage, width - 24),
            width / 2, 128, isError ? 0xFF5555 : 0x55FF55);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
