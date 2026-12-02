#include "net/minecraft/src/UiStrings.h"
#include "LegacyUiPolicy.h"

bool legacyUiDefaultEnabled()
{
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
    return true;
#else
    return false;
#endif
}

// hardcoded badd
const char *legacyUiTitleResourcePath()
{
    return "/legacy/title.png";
}

// Usuario 28-11: queria que en el menu principal se alternen el logo OptiCraft
// (title.png) y el de Minecraft <plataforma> Edition (title-edition.png) cada
// unos segundos. El PNG se copia en data/assets/legacy/title-edition.png con el
// contenido correcto segun compilacion (PS2 Edition el que mando el 28-11, el
// de Xbox va de placeholder hasta que lo cambie).
const char *legacyUiTitleEditionResourcePath()
{
    return "/legacy/title-edition.png";
}

std::string legacyUiOptionLabel(bool enabled)
{
    return std::string(uiText("Legacy UI: ")) + (enabled ? uiText("ON") : uiText("OFF"));
}
