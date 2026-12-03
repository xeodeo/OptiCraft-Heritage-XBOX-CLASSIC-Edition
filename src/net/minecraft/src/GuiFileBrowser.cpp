// From erluza 574be913: console-friendly in-game file browser (no SDL/PC code).
#include "GuiFileBrowser.h"

#include "FileBrowserPaths.h"
#include "FontRenderer.h"
#include "GuiTextField.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "java/String.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/ClientPlatformPolicy.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"
#include "platform/storage/PathUtils.h"

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
#include "platform/Input.h"
#endif

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace
{
constexpr int_t BROWSER_TITLE_Y = 8;
constexpr int_t BROWSER_WHERE_Y = 20;
constexpr int_t BROWSER_FIELD_Y = 30;
constexpr int_t BROWSER_FIELD_HEIGHT = 16;
constexpr int_t BROWSER_LIST_TOP = 52;
constexpr int_t BROWSER_ROW_HEIGHT = 20;
constexpr int_t BROWSER_MARGIN = 10;
constexpr int_t BROWSER_BOTTOM_MARGIN = 30;

struct NamedEntry
{
    std::string name;
    bool directory = false;
};

bool isSpanish()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

std::string trText(const char *en, const char *es)
{
    return isSpanish() ? es : en;
}

std::string lowerCase(const std::string &text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::string trimAscii(const std::string &text)
{
    std::size_t start = 0;
    while (start < text.size() && static_cast<unsigned char>(text[start]) <= ' ')
        ++start;
    std::size_t end = text.size();
    while (end > start && static_cast<unsigned char>(text[end - 1]) <= ' ')
        --end;
    return text.substr(start, end - start);
}

bool entryLess(const NamedEntry &a, const NamedEntry &b)
{
    if (a.directory != b.directory)
        return a.directory;
    const std::string lowerA = lowerCase(a.name);
    const std::string lowerB = lowerCase(b.name);
    if (lowerA != lowerB)
        return lowerA < lowerB;
    return a.name < b.name;
}
} // namespace

GuiFileBrowser::GuiFileBrowser(GuiScreen *parent, SelectionHandler handler, void *userData,
    const std::vector<std::string> &extensions, const std::string &title)
    : parentScreen(parent)
    , handler(handler)
    , userData(userData)
    , extensions(extensions)
    , screenTitle(title)
{
    for (std::string &extension : this->extensions)
        extension = lowerCase(extension);
}

GuiFileBrowser::~GuiFileBrowser()
{
    delete pathField;
    pathField = nullptr;
}

void GuiFileBrowser::initGui()
{
    delete pathField;
    pathField = new GuiTextField(this, fontRenderer, BROWSER_MARGIN, BROWSER_FIELD_Y,
        width - BROWSER_MARGIN * 2, BROWSER_FIELD_HEIGHT, jstring(""));
    pathField->setMaxStringLength(200);

    listLocations();
}

void GuiFileBrowser::listLocations()
{
    showingLocations = true;
    locationRoot.clear();
    currentPath.clear();
    rows.clear();
    statusMessage.clear();
    statusIsError = false;

    for (const std::string &root : ClientPlatformPolicy::storageRoots())
    {
        if (root.empty())
            continue;
        if (!PlatformStorage::pathIsDirectory(root))
            continue;
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::Location;
        row.label = root;
        row.fullPath = root;
        rows.push_back(row);
    }

    page = 0;
    selectedRow = 0;
    rebuildRows();
}

void GuiFileBrowser::listFolder(const std::string &path)
{
    showingLocations = false;
    currentPath = path;

    std::vector<std::string> entries;
    const bool listed = PlatformStorage::listPathEntries(path, entries);

    rows.clear();
    statusMessage.clear();
    statusIsError = false;

    {
        FileBrowserRow up;
        up.kind = FileBrowserRowKind::Parent;
        up.label = "..";
        up.fullPath = parentPath(path);
        rows.push_back(up);
    }

    if (!listed)
    {
        statusMessage = trText("This folder could not be read.", "No se pudo leer esta carpeta.");
        statusIsError = true;
        page = 0;
        selectedRow = FIXED_ROW_COUNT;
        rebuildRows();
        return;
    }

    std::vector<NamedEntry> folders;
    std::vector<NamedEntry> files;
    for (const std::string &entry : entries)
    {
        if (entry.empty())
            continue;
        NamedEntry named;
        named.name = entry;
        named.directory = PlatformStorage::pathIsDirectory(PlatformStorage::join(path, entry));
        if (named.directory)
            folders.push_back(named);
        else if (isAcceptedFile(entry))
            files.push_back(named);
    }

    std::sort(folders.begin(), folders.end(), entryLess);
    std::sort(files.begin(), files.end(), entryLess);

    for (const NamedEntry &folder : folders)
    {
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::Folder;
        row.label = folder.name;
        row.fullPath = PlatformStorage::join(path, folder.name);
        rows.push_back(row);
    }
    for (const NamedEntry &file : files)
    {
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::File;
        row.label = file.name;
        row.fullPath = PlatformStorage::join(path, file.name);
        rows.push_back(row);
    }

    page = 0;
    selectedRow = FIXED_ROW_COUNT;
    rebuildRows();
}

void GuiFileBrowser::openLocation(int_t index)
{
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    locationRoot = rows[index].fullPath;
    listFolder(locationRoot);
}

void GuiFileBrowser::enterFolder(const std::string &path)
{
    if (path.empty())
        return;
    listFolder(path);
}

void GuiFileBrowser::goUp()
{
    if (showingLocations)
        return;
    if (currentPath == locationRoot)
    {
        listLocations();
        return;
    }
    const std::string up = parentPath(currentPath);
    if (up.empty())
    {
        listLocations();
        return;
    }
    listFolder(up);
}

void GuiFileBrowser::pickFile(const std::string &path)
{
    if (!PlatformStorage::exists(path) || PlatformStorage::getFileSize(path) < 0)
    {
        statusMessage = trText("This file could not be read.", "No se pudo leer este archivo.");
        statusIsError = true;
        return;
    }
    finish(path);
}

void GuiFileBrowser::applyTypedPath()
{
    if (pathField == nullptr)
        return;

    const std::string typed = trimAscii(pathField->getText());
    if (typed.empty())
    {
        statusMessage = trText("Enter a path.", "Introduce una ruta.");
        statusIsError = true;
        return;
    }

    const std::string normalized = PlatformStorage::normalizeSlashes(typed);
    if (PlatformStorage::pathIsDirectory(normalized))
    {
        pathField->setText(jstring(""));
        enterFolder(normalized);
        return;
    }
    if (!PlatformStorage::exists(normalized))
    {
        statusMessage = trText("The path does not exist.", "La ruta no existe.");
        statusIsError = true;
        return;
    }
    const std::string name = FileBrowserPaths::baseName(normalized);
    if (!isAcceptedFile(name))
    {
        statusMessage = trText("That file type is not supported here.",
                               "Ese tipo de archivo no es compatible aqui.");
        statusIsError = true;
        return;
    }
    pathField->setText(jstring(""));
    pickFile(normalized);
}

void GuiFileBrowser::focusPathField()
{
    if (pathField == nullptr)
        return;
    pathField->setFocused(true);
    pathField->setCursorPositionEnd();
}

void GuiFileBrowser::cancel()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
    finish(std::string());
}

void GuiFileBrowser::finish(const std::string &path)
{
    if (handler != nullptr)
        handler(userData, path);
    if (mc != nullptr)
        mc->displayGuiScreen(parentScreen);
}

bool GuiFileBrowser::isAcceptedFile(const std::string &name) const
{
    return FileBrowserPaths::hasAcceptedExtension(name, extensions);
}

std::string GuiFileBrowser::parentPath(const std::string &path)
{
    return FileBrowserPaths::parentPath(path);
}

int_t GuiFileBrowser::visibleRowCount() const
{
    const int_t available = (height - BROWSER_BOTTOM_MARGIN) - BROWSER_LIST_TOP -
        FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
    return std::max<int_t>(1, available / BROWSER_ROW_HEIGHT);
}

int_t GuiFileBrowser::maxPage() const
{
    if (rows.empty())
        return 0;
    const int_t pageSize = visibleRowCount();
    return (static_cast<int_t>(rows.size()) - 1) / pageSize;
}

void GuiFileBrowser::rebuildRows()
{
    page = std::max<int_t>(0, std::min<int_t>(page, maxPage()));
}

void GuiFileBrowser::selectRow(int_t index)
{
    const int_t last = FIXED_ROW_COUNT + static_cast<int_t>(rows.size()) - 1;
    selectedRow = std::max<int_t>(0, std::min<int_t>(index, last));
}

void GuiFileBrowser::moveSelection(int_t direction)
{
    if (direction == 0)
        return;

    const int_t last = FIXED_ROW_COUNT + static_cast<int_t>(rows.size()) - 1;
    if (direction < 0)
    {
        const int_t pageSize = visibleRowCount();
        const int_t entryIndex = selectedRow - FIXED_ROW_COUNT;
        if (selectedRow >= FIXED_ROW_COUNT && entryIndex == page * pageSize && page > 0)
        {
            --page;
            selectedRow = FIXED_ROW_COUNT + (page + 1) * pageSize - 1;
            rebuildRows();
            playScrollSound();
            return;
        }
        if (selectedRow > 0)
        {
            selectRow(selectedRow - 1);
            playFocusSound();
        }
        return;
    }

    if (selectedRow >= last)
        return;

    const int_t next = selectedRow + 1;
    const int_t pageSize = visibleRowCount();
    const int_t entryIndex = next - FIXED_ROW_COUNT;
    if (entryIndex >= (page + 1) * pageSize)
    {
        page = entryIndex / pageSize;
        selectedRow = next;
        rebuildRows();
        playScrollSound();
        return;
    }

    selectRow(next);
    playFocusSound();
}

void GuiFileBrowser::activateSelection()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);
    if (selectedRow == 0)
    {
        focusPathField();
        return;
    }
    if (selectedRow == 1)
    {
        cancel();
        return;
    }

    const int_t index = selectedRow - FIXED_ROW_COUNT;
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    const FileBrowserRow row = rows[index];
    switch (row.kind)
    {
    case FileBrowserRowKind::Location:
        openLocation(index);
        break;
    case FileBrowserRowKind::Parent:
        goUp();
        break;
    case FileBrowserRowKind::Folder:
        enterFolder(row.fullPath);
        break;
    case FileBrowserRowKind::File:
        pickFile(row.fullPath);
        break;
    default:
        break;
    }
}

void GuiFileBrowser::playFocusSound()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void GuiFileBrowser::playScrollSound()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.scroll", 1.0f, 1.0f);
}

void GuiFileBrowser::keyTyped(char_t c, int_t key)
{
    if (key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        cancel();
        return;
    }

    if (pathField != nullptr && pathField->getFocused())
    {
        if (key == lwjgl::Keyboard::KEY_RETURN || c == '\r')
        {
            applyTypedPath();
            return;
        }
        pathField->textboxKeyTyped(c, key);
        return;
    }

    if (key == lwjgl::Keyboard::KEY_UP)
    {
        moveSelection(-1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        moveSelection(1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        activateSelection();
        return;
    }
}

void GuiFileBrowser::mouseClicked(int_t x, int_t y, int_t button)
{
    if (pathField != nullptr)
        pathField->mouseClicked(x, y, button);

    if (button != 0 || x < BROWSER_MARGIN || x >= width - BROWSER_MARGIN ||
        y < BROWSER_LIST_TOP)
        return;

    const int_t visualRow = (y - BROWSER_LIST_TOP) / BROWSER_ROW_HEIGHT;
    if (visualRow < 0 || visualRow >= FIXED_ROW_COUNT + visibleRowCount())
        return;
    if (visualRow < FIXED_ROW_COUNT)
    {
        selectRow(visualRow);
        activateSelection();
        return;
    }

    const int_t index = page * visibleRowCount() + visualRow - FIXED_ROW_COUNT;
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    selectRow(FIXED_ROW_COUNT + index);
    activateSelection();
}

void GuiFileBrowser::updateScreen()
{
    GuiScreen::updateScreen();

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX
    if (platformTextInputExclusive())
        return;

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

#if PLATFORM_PS2 || PLATFORM_XBOX
    if ((pad.pressed & (PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT)) != 0)
    {
        cancel();
        return;
    }
#endif
    if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
        moveSelection(-1);
    else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
        moveSelection(1);

#if PLATFORM_PS2 || PLATFORM_XBOX
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#elif PLATFORM_WII
    if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#endif
#if PLATFORM_WII
    if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
        cancel();
#endif
#endif
}

void GuiFileBrowser::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, screenTitle, width / 2, BROWSER_TITLE_Y, 0xFFFFFF);

    const std::string where = showingLocations
        ? trText("Locations", "Ubicaciones")
        : currentPath;
    if (fontRenderer != nullptr)
        drawCenteredString(fontRenderer, fontRenderer->trimStringToWidth(where, width - 20),
            width / 2, BROWSER_WHERE_Y, 0xAAAAAA);
    else
        drawCenteredString(fontRenderer, where, width / 2, BROWSER_WHERE_Y, 0xAAAAAA);

    if (pathField != nullptr)
        pathField->drawTextBox();

    const int_t rowX = BROWSER_MARGIN;
    const int_t rowWidth = std::max<int_t>(40, width - BROWSER_MARGIN * 2);
    const auto drawListRow = [&](int_t displayRow, int_t selectionRow, const std::string &label,
        bool directory, bool file)
    {
        const int_t rowY = BROWSER_LIST_TOP + displayRow * BROWSER_ROW_HEIGHT;
        const bool selected = selectedRow == selectionRow;
        const bool hovered = mouseX >= rowX && mouseX < rowX + rowWidth &&
            mouseY >= rowY && mouseY < rowY + BROWSER_ROW_HEIGHT;
        const int_t fill = selected ? 0xB0406088 : (hovered ? 0x90405070 : 0x70303030);
        drawRect(rowX, rowY, rowX + rowWidth, rowY + BROWSER_ROW_HEIGHT, fill);
        drawRect(rowX, rowY + BROWSER_ROW_HEIGHT - 1, rowX + rowWidth, rowY + BROWSER_ROW_HEIGHT,
            selected ? 0xC0A0B8E8 : 0x60404040);

        std::string prefix;
        if (directory)
            prefix = "[DIR]  ";
        else if (file)
            prefix = "[FILE] ";
        const std::string text = fontRenderer != nullptr
            ? fontRenderer->trimStringToWidth(prefix + label, rowWidth - 16)
            : prefix + label;
        drawString(fontRenderer, text, rowX + 8, rowY + 6,
            selected ? 0xFFFFFF : (directory ? 0xE0E0A0 : 0xD0D0D0));
    };

    drawListRow(0, 0, trText("Type path", "Escribir ruta"), false, false);
    drawListRow(1, 1, trText("Cancel", "Cancelar"), false, false);
    const int_t first = page * visibleRowCount();
    const int_t count = std::min<int_t>(visibleRowCount(),
        std::max<int_t>(0, static_cast<int_t>(rows.size()) - first));
    for (int_t i = 0; i < count; ++i)
    {
        const FileBrowserRow &row = rows[first + i];
        drawListRow(FIXED_ROW_COUNT + i, FIXED_ROW_COUNT + first + i, row.label,
            row.kind == FileBrowserRowKind::Location || row.kind == FileBrowserRowKind::Folder ||
            row.kind == FileBrowserRowKind::Parent,
            row.kind == FileBrowserRowKind::File);
    }

    if (!statusMessage.empty())
    {
        const std::string message = fontRenderer != nullptr
            ? fontRenderer->trimStringToWidth(statusMessage, width - 20)
            : statusMessage;
        drawCenteredString(fontRenderer, message, width / 2, height - BROWSER_BOTTOM_MARGIN + 4,
            statusIsError ? 0xFF5555 : 0x55FF55);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
