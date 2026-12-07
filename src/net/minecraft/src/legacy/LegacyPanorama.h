#pragma once

#include <algorithm>
#include <cmath>

#include "java/Type.h"

class Minecraft;

struct LegacyPanoramaUv
{
    float_t u0 = 0.0f;
    float_t v0 = 0.0f;
    float_t u1 = 1.0f;
    float_t v1 = 1.0f;
};

// Keep one source asset per background for every platform. RenderEngine
// downsizes it at upload time on Wii/PS2, preserving the original aspect ratio
// without requiring a second console-specific panorama resource.
constexpr const char *LEGACY_PANORAMA_DAY_PATH = "/legacy/panorama.png";
// TU19's night strip (Panorama_Background_N), resized to the day strip's size
// by scripts/make_night_panorama.py. Only used when the "Menu Background"
// option asks for it (user 03-12-2026).
constexpr const char *LEGACY_PANORAMA_NIGHT_PATH = "/legacy/panorama_night.png";
// Wii U Edition title strips (skinWiiU Panorama_Background_S/N), 820x144 upscaled
// to 1230x216 like the TU19 ones. Castle = base game, temples = its last title
// update (user 04-12-2026). Each strip is its own option: following the clock
// hid the temples day strip on the real PS2, whose clock is not on local time.
constexpr const char *LEGACY_PANORAMA_WIIU_CASTLE_PATH = "/legacy/panorama_wiiu_castle.png";
constexpr const char *LEGACY_PANORAMA_WIIU_CASTLE_NIGHT_PATH = "/legacy/panorama_wiiu_castle_night.png";
constexpr const char *LEGACY_PANORAMA_WIIU_TEMPLES_PATH = "/legacy/panorama_wiiu_temples.png";
constexpr const char *LEGACY_PANORAMA_WIIU_TEMPLES_NIGHT_PATH = "/legacy/panorama_wiiu_temples_night.png";

// Values of GameSettings::menuBackground: 0 Classic, 1 Night, 2 Day/Night,
// 3 Wii U castle day, 4 castle night, 5 temples day, 6 temples night,
// 7 Random (one of the six strips, picked once per boot; user 04-12-2026).
constexpr int_t LEGACY_MENU_BACKGROUND_COUNT = 8;

// Strip for GameSettings::menuBackground. Falls back to the TU19 day strip when
// the chosen file is missing, so every caller that checks hasResource() on this
// path keeps working with old data folders.
const char *legacyPanoramaResourcePath();
// Frees the menu art (panorama strip and the console Edition title logo, 2 MB
// each on Xbox once padded to power-of-two storage) while a world is being
// played; the menu loads them again when it is drawn.
void legacyReleaseMenuArt(Minecraft *mc);

// Option button label for a menuBackground value.
const char *legacyMenuBackgroundName(int_t mode);

inline float_t legacyPanoramaLoopTicks()
{
    // Legacy Console scrolls the panorama slowly and restarts from the first frame.
    return 3600.0f;
}

inline float_t legacyPanoramaLoopOffset(float_t ticks)
{
    const float_t period = legacyPanoramaLoopTicks();
    float_t wrapped = std::fmod(ticks, period);
    if (wrapped < 0.0f)
        wrapped += period;
    return wrapped / period;
}

inline int_t legacyPanoramaBlurSampleCount()
{
    return 5;
}

inline LegacyPanoramaUv legacyPanoramaUv(int_t screenWidth, int_t screenHeight,
    int_t textureWidth, int_t textureHeight, float_t horizontalOffset)
{
    LegacyPanoramaUv uv{};
    if (screenWidth <= 0 || screenHeight <= 0 || textureWidth <= 0 || textureHeight <= 0)
        return uv;

    horizontalOffset = std::max<float_t>(0.0f, std::min<float_t>(1.0f, horizontalOffset));
    const float_t screenAspect = static_cast<float_t>(screenWidth) / static_cast<float_t>(screenHeight);
    const float_t textureAspect = static_cast<float_t>(textureWidth) / static_cast<float_t>(textureHeight);

    if (textureAspect > screenAspect)
    {
        const float_t visibleU = screenAspect / textureAspect;
        uv.u0 = (1.0f - visibleU) * horizontalOffset;
        uv.u1 = uv.u0 + visibleU;
    }
    else if (textureAspect < screenAspect)
    {
        const float_t visibleV = textureAspect / screenAspect;
        uv.v0 = (1.0f - visibleV) * 0.5f;
        uv.v1 = uv.v0 + visibleV;
    }
    return uv;
}

bool legacyDrawPanorama(Minecraft *mc, int_t screenWidth, int_t screenHeight,
    int_t panoramaTimer, float_t partialTick, float_t zLevel);
