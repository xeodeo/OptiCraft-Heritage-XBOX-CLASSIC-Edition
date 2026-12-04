#include "MainMenuStyle.h"

#include "GameSettings.h"

// From erluza 997144c6, unchanged: New > Legacy > Classic.
MainMenuStyle resolveMainMenuStyle(bool newMainMenu, bool legacyUI)
{
    if (newMainMenu)
        return MainMenuStyle::New;
    if (legacyUI)
        return MainMenuStyle::Legacy;
    return MainMenuStyle::Classic;
}

MainMenuStyle resolveMainMenuStyle(const GameSettings *settings)
{
    if (settings == nullptr)
        return MainMenuStyle::Classic;
    return resolveMainMenuStyle(settings->newMainMenu, settings->legacyUI);
}
