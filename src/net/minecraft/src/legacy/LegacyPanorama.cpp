#include "LegacyPanorama.h"

#include <ctime>

#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/Tessellator.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/legacy/LegacyUiAssets.h"
#include "platform/RenderAPI.h"

namespace
{
constexpr int_t MENU_BACKGROUND_CLASSIC = 0;
constexpr int_t MENU_BACKGROUND_NIGHT = 1;
constexpr int_t MENU_BACKGROUND_AUTO = 2;
// 3..6 = the four Wii U strips, in the same order as kWiiUStrips.
constexpr int_t MENU_BACKGROUND_WIIU_FIRST = 3;
constexpr int_t MENU_BACKGROUND_RANDOM = 7;
struct WiiUStrip { const char *path; const char *name; };
const WiiUStrip kWiiUStrips[4] = {
    {LEGACY_PANORAMA_WIIU_CASTLE_PATH, "Wii U Castle (Day)"},
    {LEGACY_PANORAMA_WIIU_CASTLE_NIGHT_PATH, "Wii U Castle (Night)"},
    {LEGACY_PANORAMA_WIIU_TEMPLES_PATH, "Wii U Temples (Day)"},
    {LEGACY_PANORAMA_WIIU_TEMPLES_NIGHT_PATH, "Wii U Temples (Night)"},
};

// hasResource() opens the file (a USB read on PS2), far too slow for a path that
// is asked for every frame, so each optional strip's presence is checked once.
// Slots: 0 TU19 night, 1..4 the Wii U strips (mode - 2).
// -1 = not checked yet, 0 = missing, 1 = present.
int_t s_optionalPanoramaPresent[5] = {-1, -1, -1, -1, -1};
// The strip handed out last time, so the other one can be released when the
// choice changes: only one panorama may sit in the PS2's 4 MB of VRAM.
const char *s_lastPanoramaPath = nullptr;
// The wall clock only matters to the minute, so it is read every few seconds
// instead of on every frame.
int_t s_clockCheckCountdown = 0;
int_t s_clockHour = -1;
// Mode drawn for "Random": picked the first time it is asked for and kept until
// the console is turned off, so the menu does not jump between strips.
int_t s_randomMode = -1;

int_t randomBackgroundMode()
{
    if (s_randomMode >= 0)
        return s_randomMode;
    // No shared RNG this early; the clock plus the CPU tick count is enough to
    // vary between boots (an unset PS2 clock still moves the tick count).
    const unsigned int seed = static_cast<unsigned int>(std::time(nullptr)) * 2654435761u ^
        static_cast<unsigned int>(std::clock());
    static const int_t kChoices[6] = {MENU_BACKGROUND_CLASSIC, MENU_BACKGROUND_NIGHT, 3, 4, 5, 6};
    s_randomMode = kChoices[(seed >> 7) % 6];
    return s_randomMode;
}

int_t localClockHour()
{
    if (--s_clockCheckCountdown > 0)
        return s_clockHour;
    s_clockCheckCountdown = 300;
    const std::time_t now = std::time(nullptr);
    const std::tm *local = std::localtime(&now);
    // A console whose clock was never set reports a date near the epoch; treat
    // it as "no clock" rather than trusting its hour.
    s_clockHour = (local != nullptr && local->tm_year >= 100) ? local->tm_hour : -1;
    return s_clockHour;
}

bool autoBackgroundIsNight(Minecraft *mc)
{
    // User 03-12-2026: night between 19:00 and 07:00 on the console's clock.
    const int_t hour = localClockHour();
    if (hour >= 0)
        return hour >= 19 || hour < 7;
    // No usable clock: TU19's UIComponent_Panorama::tick() rule, night when the
    // loaded world's time of day is past 14000, and day with no world.
    if (mc != nullptr && mc->theWorld != nullptr)
        return (mc->theWorld->getWorldTime() % 24000) > 14000;
    return false;
}

void drawPanoramaQuad(int_t screenWidth, int_t screenHeight, float_t zLevel,
    const LegacyPanoramaUv &uv, float_t uOffset, float_t vOffset, float_t alpha)
{
    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorRGBA_F(1.0f, 1.0f, 1.0f, alpha);
    tess->addVertexWithUV(0.0, screenHeight, zLevel, uv.u0 + uOffset, uv.v1 + vOffset);
    tess->addVertexWithUV(screenWidth, screenHeight, zLevel, uv.u1 + uOffset, uv.v1 + vOffset);
    tess->addVertexWithUV(screenWidth, 0.0, zLevel, uv.u1 + uOffset, uv.v0 + vOffset);
    tess->addVertexWithUV(0.0, 0.0, zLevel, uv.u0 + uOffset, uv.v0 + vOffset);
    tess->draw();
}
}

const char *legacyMenuBackgroundName(int_t mode)
{
    if (mode == MENU_BACKGROUND_NIGHT)
        return "Night";
    if (mode == MENU_BACKGROUND_AUTO)
        return "Day/Night";
    if (mode == MENU_BACKGROUND_RANDOM)
        return "Random";
    if (mode >= MENU_BACKGROUND_WIIU_FIRST && mode < MENU_BACKGROUND_WIIU_FIRST + 4)
        return kWiiUStrips[mode - MENU_BACKGROUND_WIIU_FIRST].name;
    return "Classic";
}

const char *legacyPanoramaResourcePath()
{
    Minecraft *mc = Minecraft::getMinecraft();
    int_t mode = (mc != nullptr && mc->gameSettings != nullptr)
        ? mc->gameSettings->menuBackground : MENU_BACKGROUND_CLASSIC;
    if (mode == MENU_BACKGROUND_RANDOM)
        mode = randomBackgroundMode();

    bool night = false;
    if (mode == MENU_BACKGROUND_NIGHT)
        night = true;
    else if (mode == MENU_BACKGROUND_AUTO)
        night = autoBackgroundIsNight(mc); // only "Day/Night" follows the clock

    const char *wanted = night ? LEGACY_PANORAMA_NIGHT_PATH : LEGACY_PANORAMA_DAY_PATH;
    int_t presentSlot = night ? 0 : -1;
    if (mode >= MENU_BACKGROUND_WIIU_FIRST && mode < MENU_BACKGROUND_WIIU_FIRST + 4)
    {
        wanted = kWiiUStrips[mode - MENU_BACKGROUND_WIIU_FIRST].path;
        presentSlot = mode - 2;
    }

    // The TU19 day strip is always there; any other file is checked once and
    // replaced by it when an old data folder does not have it.
    const char *path = LEGACY_PANORAMA_DAY_PATH;
    if (presentSlot < 0)
        path = wanted;
    else if (mc != nullptr && mc->renderEngine != nullptr)
    {
        if (s_optionalPanoramaPresent[presentSlot] < 0)
            s_optionalPanoramaPresent[presentSlot] = mc->renderEngine->hasResource(wanted) ? 1 : 0;
        if (s_optionalPanoramaPresent[presentSlot] == 1)
            path = wanted;
    }

    // Switching strips frees the other one right away; the night texture is
    // never loaded unless it is the one being shown.
    if (s_lastPanoramaPath != nullptr && s_lastPanoramaPath != path &&
        mc != nullptr && mc->renderEngine != nullptr)
        mc->renderEngine->releaseTexture(s_lastPanoramaPath);
    s_lastPanoramaPath = path;
    return path;
}

bool legacyDrawPanorama(Minecraft *mc, int_t screenWidth, int_t screenHeight,
    int_t panoramaTimer, float_t partialTick, float_t zLevel)
{
    if (mc == nullptr || mc->renderEngine == nullptr || screenWidth <= 0 || screenHeight <= 0)
        return false;

    const char *path = legacyPanoramaResourcePath();
    const int_t texture = mc->renderEngine->getTexture(path);
    int_t textureWidth = 0;
    int_t textureHeight = 0;
    if (!mc->renderEngine->getTextureDimensions(texture, &textureWidth, &textureHeight) ||
        textureWidth <= 0 || textureHeight <= 0)
        return false;

    const float_t ticks = static_cast<float_t>(panoramaTimer) + partialTick;
    const LegacyPanoramaUv uv = legacyPanoramaUv(screenWidth, screenHeight,
        textureWidth, textureHeight, legacyPanoramaLoopOffset(ticks));

    renderBindTexture(texture);
    renderTextureParameters(true, false, true);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, 0.0f, 0.0f, 1.0f);

    const float_t texelU = 1.0f / static_cast<float_t>(textureWidth);
    const float_t texelV = 1.0f / static_cast<float_t>(textureHeight);
    const float_t blurAlpha = 0.18f;
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, -texelU, 0.0f, blurAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, texelU, 0.0f, blurAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, 0.0f, -texelV, blurAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, 0.0f, texelV, blurAlpha);
#ifdef PS2_PLATFORM
    // The start menu can afford four extra taps, and the diagonal samples make
    // the bilinear result read as a blur instead of a one-axis softening.
    const float_t blurDiagonalAlpha = 0.10f;
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, -texelU, -texelV, blurDiagonalAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, texelU, -texelV, blurDiagonalAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, -texelU, texelV, blurDiagonalAlpha);
    drawPanoramaQuad(screenWidth, screenHeight, zLevel, uv, texelU, texelV, blurDiagonalAlpha);
#endif
    renderDisable(RenderCapability::Blend);
    return true;
}

void legacyReleaseMenuArt(Minecraft *mc)
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;
    if (s_lastPanoramaPath != nullptr)
    {
        mc->renderEngine->releaseTexture(s_lastPanoramaPath);
        s_lastPanoramaPath = nullptr;
    }
    legacyReleaseTitleTextures(mc);
}
