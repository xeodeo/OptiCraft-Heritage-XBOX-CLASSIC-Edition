#include "platform/ConsoleInputClock.h"
#include "LegacyUiAssets.h"

#include "LegacyUiPolicy.h"
#include "java/System.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/Tessellator.h"
#include "platform/RenderAPI.h"

namespace
{
struct LegacyTitleTextureCache
{
    RenderEngine *engine = nullptr;
    int_t texture = -1;
    bool resourceChecked = false;
    bool resourceAvailable = false;
};

// Dos caches: logo OptiCraft (principal) y logo Minecraft Edition (alterno).
// Usuario 28-11: queria que ambos se vean en el menu principal, alternandose
// cada unos segundos. El de Edition se carga solo si existe el PNG; si no,
// siempre se dibuja el principal.
LegacyTitleTextureCache g_titleTextureCache;
LegacyTitleTextureCache g_titleEditionTextureCache;

int_t resolveLegacyTitleTextureCached(LegacyTitleTextureCache &cache, RenderEngine *engine, const char *path)
{
    if (engine == nullptr || path == nullptr)
        return -1;

    if (cache.engine != engine)
    {
        cache.engine = engine;
        cache.texture = -1;
        cache.resourceChecked = false;
        cache.resourceAvailable = false;
    }

    if (!cache.resourceChecked)
    {
        cache.resourceAvailable = engine->hasResource(path);
        cache.resourceChecked = true;
    }
    if (!cache.resourceAvailable)
        return -1;

    // No early return on the cached id: getTexture() is a map lookup, and it is
    // also where a failed load gets retried. Returning the cached id kept the
    // checkerboard forever once the logo failed to load while memory was low
    // (user 09-12-2026: logo missing after leaving a world on the Xbox).

#if PLATFORM_PS2
    // The banner is drawn scaled down to ~430 px; with the default nearest
    // filter the PS2 logo came out jagged (user 02-12-2026). %blur% makes
    // setupTexture pick the GS bilinear filter.
    const int_t texture = engine->getTexture(std::string("%blur%") + path);
#else
    const int_t texture = engine->getTexture(path);
#endif
    if (!renderTextureIsValid(texture))
        return -1;

    cache.texture = texture;
    return texture;
}

int_t resolveLegacyTitleTexture(RenderEngine *engine, const char *path)
{
    return resolveLegacyTitleTextureCached(g_titleTextureCache, engine, path);
}
}

void legacyReleaseTitleTextures(Minecraft *mc)
{
    // The ids came from RenderEngine::getTexture(path): releasing the paths
    // deletes them once.
    g_titleTextureCache.texture = -1;
    g_titleEditionTextureCache.texture = -1;
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;
    const char *paths[2] = {legacyUiTitleResourcePath(), legacyUiTitleEditionResourcePath()};
    for (const char *path : paths)
    {
        if (path == nullptr)
            continue;
        mc->renderEngine->releaseTexture(path);
#if PLATFORM_PS2
        mc->renderEngine->releaseTexture(std::string("%blur%") + path);
#endif
    }
}

bool legacyDrawTitleTexture(Minecraft *mc, const LegacyMainMenuLayout &layout, int_t screenWidth,
    float_t zLevel, LegacyUiRect *outRect)
{
    if (outRect != nullptr)
        *outRect = LegacyUiRect{};
    if (mc == nullptr || mc->renderEngine == nullptr)
        return false;

    // Usuario 28-11: alternar logo OptiCraft (title.png) con logo Minecraft
    // <plataforma> Edition (title-edition.png) cada 4 s. Si el PNG edition no
    // existe en los assets, se queda solo el principal.
    const int_t primary = resolveLegacyTitleTextureCached(g_titleTextureCache, mc->renderEngine,
        legacyUiTitleResourcePath());
#if PLATFORM_PS2 || PLATFORM_XBOX
    // PS2 and Xbox show only their own Edition logo (title-ps2.png /
    // title-xbox.png), no swapping (user 06-12: on Xbox the swap read as flicker).
    const int_t edition = -1;
    (void)g_titleEditionTextureCache;
#else
    const int_t edition = resolveLegacyTitleTextureCached(g_titleEditionTextureCache, mc->renderEngine,
        legacyUiTitleEditionResourcePath());
#endif
    int_t texture = primary;
    if (edition >= 0)
    {
#if PLATFORM_PS2
        // PS2: every clock we tried (BIOS currentTimeMillis, then the
        // steady_clock behind the pad timer) stalls or steps back on the
        // console and in PCSX2, so the logo kept flipping back and forth
        // (user 02-12-2026, twice). Count drawn frames instead: it can only
        // go forward, so each logo stays up for a whole stretch.
        static unsigned int s_titleFrames = 0;
        const bool showEdition = ((s_titleFrames++ / 240u) & 1u) != 0;
#else
        const long_t halfCycleMs = 4000;
        const long_t nowMs = System::currentTimeMillis();
        const bool showEdition = ((nowMs / halfCycleMs) & 1LL) != 0;
#endif
        if (showEdition)
            texture = edition;
    }
    if (texture < 0)
        return false;
    int_t textureWidth = 0;
    int_t textureHeight = 0;
    if (!mc->renderEngine->getTextureDimensions(texture, &textureWidth, &textureHeight) ||
        textureWidth <= 0 || textureHeight <= 0)
        return false;

    const LegacyUiRect rect = legacyFitTitleRect(screenWidth, layout.titleY, layout.titleMaxWidth,
        layout.titleMaxHeight, textureWidth, textureHeight);
    if (rect.width <= 0 || rect.height <= 0)
        return false;

    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorOpaque_I(0xffffff);
    tess->addVertexWithUV(rect.x, rect.y + rect.height, zLevel, 0.0, 1.0);
    tess->addVertexWithUV(rect.x + rect.width, rect.y + rect.height, zLevel, 1.0, 1.0);
    tess->addVertexWithUV(rect.x + rect.width, rect.y, zLevel, 1.0, 0.0);
    tess->addVertexWithUV(rect.x, rect.y, zLevel, 0.0, 0.0);
    tess->draw();
    renderDisable(RenderCapability::Blend);

    if (outRect != nullptr)
        *outRect = rect;
    return true;
}
