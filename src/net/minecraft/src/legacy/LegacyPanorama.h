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

// Day or night strip, following GameSettings::menuBackground. Falls back to the
// day strip when the night file is missing, so every caller that checks
// hasResource() on this path keeps working with old data folders.
const char *legacyPanoramaResourcePath();

// "Classic" / "Night" / "Day/Night" for the option button.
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
