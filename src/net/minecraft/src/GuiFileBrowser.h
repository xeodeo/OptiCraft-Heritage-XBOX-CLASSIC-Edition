#pragma once

#include "GuiScreen.h"

#include <string>
#include <vector>

class GuiTextField;

// From erluza 574be913: in-game file browser so PS2 players can pick a
// .ochworld or .zip world archive from anywhere on USB/storage.
enum class FileBrowserRowKind
{
    Location,
    Parent,
    Folder,
    File,
};

struct FileBrowserRow
{
    FileBrowserRowKind kind = FileBrowserRowKind::Folder;
    std::string label;
    std::string fullPath;
};

class GuiFileBrowser : public GuiScreen
{
public:
    using SelectionHandler = void (*)(void *userData, const std::string &path);

    GuiFileBrowser(GuiScreen *parent, SelectionHandler handler, void *userData,
                   const std::vector<std::string> &extensions, const std::string &title);
    ~GuiFileBrowser() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;

    bool allowsPlatformPointerInput() const override { return true; }

protected:
    bool usesSpecializedMenuNavigation() const override { return true; }

private:
    static constexpr int_t FIXED_ROW_COUNT = 2;

    void rebuildRows();
    void listLocations();
    void listFolder(const std::string &path);
    void openLocation(int_t index);
    void enterFolder(const std::string &path);
    void goUp();
    void pickFile(const std::string &path);
    void applyTypedPath();
    void focusPathField();
    void cancel();
    void finish(const std::string &path);

    void moveSelection(int_t direction);
    void activateSelection();
    void selectRow(int_t index);
    int_t visibleRowCount() const;
    int_t maxPage() const;

    void playFocusSound();
    void playScrollSound();

    bool isAcceptedFile(const std::string &name) const;
    static std::string parentPath(const std::string &path);

    GuiScreen *parentScreen;
    SelectionHandler handler;
    void *userData;
    std::vector<std::string> extensions;
    std::string screenTitle;

    std::vector<FileBrowserRow> rows;
    int_t page = 0;
    int_t selectedRow = 0;

    bool showingLocations = true;
    std::string locationRoot;
    std::string currentPath;

    GuiTextField *pathField = nullptr;
    std::string statusMessage;
    bool statusIsError = false;
};
