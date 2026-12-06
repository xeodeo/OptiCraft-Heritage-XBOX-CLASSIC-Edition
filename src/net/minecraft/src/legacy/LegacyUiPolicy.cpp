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
#if defined(PS2_PLATFORM)
    // Usuario 03-12: en PS2 solo el logo "Minecraft PlayStation 2 Edition", sin
    // alternar con el de OptiCraft. Fichero propio para que no lo pise el
    // title.png comun al copiar los datos de Xbox.
    return "/legacy/title-ps2.png";
#elif defined(XBOX_PLATFORM)
    // Usuario 06-12: la Xbox igual que la PS2, solo su logo "Minecraft Xbox
    // Classic Edition" fijo. El title-edition.png viejo traia el fondo de
    // cuadros pintado y al alternar cada 4 s parecia que parpadeaba.
    return "/legacy/title-xbox.png";
#else
    return "/legacy/title.png";
#endif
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
