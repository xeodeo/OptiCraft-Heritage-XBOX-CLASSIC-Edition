#pragma once

#include <string>
#include <vector>

class GameSettings;
class RenderEngine;

namespace ClientPlatformPolicy
{
    int initialWidth();
    int initialHeight();
    std::string minecraftDirectory();
    // From erluza 574be913: candidate storage roots shown by the in-game file browser.
    std::vector<std::string> storageRoots();
    bool saveConverterUsesSavesSubdirectory();
    void applyGameSettingsDefaults(GameSettings* settings);
    void preloadStartupTextures(RenderEngine* renderEngine);
    void releaseWorldEntryAssets(RenderEngine* renderEngine);
    int panoramaSampleGrid();
    void reportCrash(const std::string& description);
}
