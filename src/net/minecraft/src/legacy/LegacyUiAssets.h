#pragma once

#include "LegacyMainMenuLayout.h"

class Minecraft;

// Frees the title logo(s) and forgets the cached ids (a deleted id can be
// reused by another texture). The next draw loads them again.
void legacyReleaseTitleTextures(Minecraft *mc);
bool legacyDrawTitleTexture(Minecraft *mc, const LegacyMainMenuLayout &layout, int_t screenWidth,
    float_t zLevel, LegacyUiRect *outRect);
