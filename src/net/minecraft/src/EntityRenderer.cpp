#include "EntityRenderer.h"
#include "Decorate1710.h"
#include <cstdio>
#include "platform/XboxPostFx.h"
#include "platform/world/ViewDistancePolicy.h"
#include "mods/adminmode/AdminHooks.h"
#include "BossStatus.h"
#if PLATFORM_PS2
#include "ps2/diagnostics/Ps2OptimizationValidation.h"
#if MC_LOG_LEVEL >= 2
#include "platform/Log.h"
#endif
#endif
#if PLATFORM_PS2 || PLATFORM_XBOX
#include "ps2/minecraft/Ps2WeatherMath.h"
#endif
#include "Minecraft.h"
#include "Gui.h"
#include "ItemRenderer.h"
#include "EntityLivingBase.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "MouseFilter.h"
#include "RenderGlobal.h"
#include "RenderBlocks.h"
#include "EffectRenderer.h"
#include "World.h"
#include "WorldInfo.h"
#include "GameSettings.h"
#include "EnumOptions.h"
#include "legacy/LegacyLook.h"
#include "legacy/LegacyColorGradePass.h"
#include "KeyBinding.h"
#include "Config.h"
#include "PocketOptimizations.h"
#include "PlayerController.h"
#include "MovingObjectPosition.h"
#include "Vec3D.h"
#include "PlayerControllerTest.h"
#include "ActiveRenderInfo.h"
#include "AxisAlignedBB.h"
#include "Entity.h"
#include "Material.h"
#include "EntityPlayer.h"
#include "Block.h"
#include "XRayMode.h"
#include "BlockLeaves.h"
#include "EntityPlayerSP.h"
#include "MouseHelper.h"
#include "ScaledResolution.h"
#include "GuiIngame.h"
#include "GuiScreen.h"
#include "ShaderLight.h"
#include "SunGlare.h"
#include "GuiContainer.h"
#include "GuiParticle.h"
#include "ChunkProviderLoadOrGenerate.h"
#include "ChunkProvider.h"
#include "ClippingHelperImpl.h"
#include "Frustrum.h"
#include "ICamera.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "pc/lwjgl/Display.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include "InventoryPlayer.h"
#include "WorldChunkManager.h"
#include "BiomeGenBase.h"
#include "EntitySmokeFX.h"
#include "EntityRainFX.h"
#include "Tessellator.h"
#include "WorldProvider.h"
#include "IChunkProvider.h"
#include "OpenGlHelper.h"
#include "java/BufferedImage.h"
#include "java/Arithmetic.h"
#include "java/Math.h"
#include "MathHelper.h"
#include "EntityPig.h"
#include "ItemDye.h"
#include "ItemStack.h"
#include "TileEntityFlowerPot.h"
#include "BlockDeadBush.h"
#include "BlockFlower.h"
#include "BlockGrass.h"
#include "BlockTallGrass.h"
#include "platform/PlatformCompat.h"
#include "platform/Profiler.h"
#include "platform/ExtendedProfiler.h"
#include "Profiler.h"
#include "platform/RenderTerrainAPI.h"
#if PLATFORM_PS2
#include "ps2/input/Ps2PadState.h"
#endif

// GLU replacement para gluPerspective
#include <algorithm>
#include <cmath>
#include "platform/ConsoleAspectRatio.h"
#include "platform/PlatformTuning.h"
#if PLATFORM_PC_LEGACY
#include "pc/render/PcLegacyLightmapCache.h"
#endif
#if PLATFORM_HAS_VIRTUAL_KEYBOARD
#include "VirtualKeyboard.h"
#endif

#if PLATFORM_DIRECT_ANALOG_MOVEMENT
#include "platform/Input.h"
#endif

#if PLATFORM_XBOX
#include <intrin.h>
#include "client/XboxSplitScreen.h"
#include "xbox/system/XboxVideoMode.h"
#endif
#include "platform/XboxFrameSlots.h"

#if defined(PS2_PLATFORM)
namespace
{
    int ps2TerrainDaylightBucket(float daylight)
    {
        if (daylight <= 0.0f)
            return 0;
        if (daylight >= 1.0f)
            return 15;
        return static_cast<int>(daylight * 15.0f + 0.5f);
    }
}
#endif

#if PLATFORM_ENABLE_CHUNK_PREFETCH
namespace
{
    int platformPrefetchRadius(int renderDistance)
    {
        renderDistance &= 3;
        int blocks = 64 << (3 - renderDistance);
        if (blocks > 400)
            blocks = 400;

        const int rendererDiameter = blocks / 16 + 1;
        int radius = rendererDiameter / 2 + 1;
        // From erluza 574be913: follows the runtime view-distance rung on PS2;
        // returns PLATFORM_CHUNK_CACHE_RADIUS on Xbox and all other platforms.
        const int cacheRadius = platformViewDistanceChunkCacheRadius();
        if (radius > cacheRadius)
            radius = cacheRadius;
        return radius;
    }

    void prefetchNearbyChunks(IChunkProvider* chunkProvider, int centerChunkX,
                                     int centerChunkZ, int renderDistance,
                                     double movementX, double movementZ)
    {
#if PLATFORM_ENABLE_CHUNK_PREFETCH
        if (chunkProvider == nullptr)
            return;

        static int s_prefetchFrame = 0;
        if (++s_prefetchFrame < PLATFORM_PREFETCH_CHUNK_INTERVAL_FRAMES)
            return;
        s_prefetchFrame = 0;

        const int radius = platformPrefetchRadius(renderDistance);
#if PLATFORM_ASYNC_CHUNK_GENERATION || PLATFORM_INCREMENTAL_CHUNK_GENERATION
        ChunkProvider* streamingProvider = dynamic_cast<ChunkProvider*>(chunkProvider);
#endif
        int forwardX = 0;
        int forwardZ = 0;
        const double absX = movementX < 0.0 ? -movementX : movementX;
        const double absZ = movementZ < 0.0 ? -movementZ : movementZ;
        if (absX >= absZ && absX > 0.001)
            forwardX = movementX > 0.0 ? 1 : -1;
        else if (absZ > 0.001)
            forwardZ = movementZ > 0.0 ? 1 : -1;

        int queued = 0;
#if PLATFORM_ASYNC_CHUNK_GENERATION
        int_t skippedX[PLATFORM_ASYNC_GENERATION_QUEUE_LIMIT + 1] = {};
        int_t skippedZ[PLATFORM_ASYNC_GENERATION_QUEUE_LIMIT + 1] = {};
        int skippedCount = 0;
#endif
        while (queued < PLATFORM_PREFETCH_CHUNKS_PER_STEP)
        {
            int bestX = 0;
            int bestZ = 0;
            int bestScore = -0x7fffffff;
            bool found = false;

            for (int dz = -radius; dz <= radius; ++dz)
            {
                for (int dx = -radius; dx <= radius; ++dx)
                {
                    if (dx == 0 && dz == 0)
                        continue;

                    const int cx = centerChunkX + dx;
                    const int cz = centerChunkZ + dz;
                    if (chunkProvider->chunkExists(cx, cz))
                        continue;
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
                    if (streamingProvider != nullptr && streamingProvider->isChunkGenerationPending(cx, cz))
                        continue;
#endif
#if PLATFORM_ASYNC_CHUNK_GENERATION
                    bool skipped = false;
                    for (int n = 0; n < skippedCount; ++n)
                    {
                        if (skippedX[n] == cx && skippedZ[n] == cz)
                        {
                            skipped = true;
                            break;
                        }
                    }
                    if (skipped)
                        continue;
#endif

                    const int absDx = dx < 0 ? -dx : dx;
                    const int absDz = dz < 0 ? -dz : dz;
                    const int forward = dx * forwardX + dz * forwardZ;
#if PLATFORM_PS2
                    const int chebyshevDistance = std::max(absDx, absDz);
                    const int manhattanDistance = absDx + absDz;
                    const int score = -chebyshevDistance * 64 - manhattanDistance * 4 + forward * 2;
#else
                    const int distance = absDx + absDz;
                    const int score = forward * 16 - distance;
#endif
                    if (!found || score > bestScore)
                    {
                        found = true;
                        bestScore = score;
                        bestX = cx;
                        bestZ = cz;
                    }
                }
            }

            if (!found)
                break;

#if PLATFORM_ASYNC_CHUNK_GENERATION
            if (streamingProvider != nullptr)
            {
                const ChunkProvider::ChunkRequestStatus status = streamingProvider->requestChunkDetailed(bestX, bestZ);
                if (status == ChunkProvider::ChunkRequestStatus::Accepted)
                {
                    ++queued;
                    continue;
                }
                if (status == ChunkProvider::ChunkRequestStatus::QueueFull ||
                    status == ChunkProvider::ChunkRequestStatus::Inactive)
                    break;

                if (skippedCount >= PLATFORM_ASYNC_GENERATION_QUEUE_LIMIT + 1)
                    break;
                skippedX[skippedCount] = bestX;
                skippedZ[skippedCount] = bestZ;
                ++skippedCount;
                continue;
            }
#endif
            chunkProvider->provideChunk(bestX, bestZ);
            ++queued;
        }
        (void)queued;
#else
        (void)chunkProvider;
        (void)centerChunkX;
        (void)centerChunkZ;
        (void)renderDistance;
        (void)movementX;
        (void)movementZ;
#endif
    }
}
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Static members
bool EntityRenderer::anaglyphEnabled = false;
int EntityRenderer::anaglyphField = 0;

static void perspectiveGL(double fovY, double aspect, double zNear, double zFar)
{
#if PLATFORM_FLOAT_VERTEX_MATH
    // Not a cycle argument -- this runs once per frame. It is a code-size one:
    // libm's double tan() is the argument-reduction tables plus its kernel, and
    // this is the only live call to it in the port (util/GLU.cpp has none), so
    // taking the float path can drop the whole object from a link that has a
    // 16 KB instruction cache to fit into. The result feeds a float projection
    // matrix either way.
    const float halfHeight = tanf((float)fovY * ((float)M_PI / 360.0f)) * (float)zNear;
    const float halfWidth = halfHeight * (float)aspect;
    renderFrustum(-halfWidth, halfWidth, -halfHeight, halfHeight, zNear, zFar);
#else
    double fH = tan(fovY * M_PI / 360.0) * zNear;  // half-height at near plane
    double fW = fH * aspect;                          // half-width = height * aspect
    renderFrustum(-fW, fW, -fH, fH, zNear, zFar);
#endif
}

EntityRenderer::EntityRenderer(Minecraft* minecraft)
{
    farPlaneDistance = 0.0f;
    pointedEntity = nullptr;
    
    mouseFilterXAxis = new MouseFilter();
    mouseFilterYAxis = new MouseFilter();
    smoothCamYaw = 0.0f;
    smoothCamPitch = 0.0f;
    smoothCamFilterX = 0.0f;
    smoothCamFilterY = 0.0f;
    smoothCamPartialTicks = 0.0f;
    
    cameraDistance = 4.0f;       // field_22228_r
    prevCameraDistance = 4.0f;   // field_22227_s
    cameraYaw = 0.0;             // Java 1.2.5 double
    prevCameraYaw = 0.0f;        // field_22225_u
    cameraPitch = 0.0;           // Java 1.2.5 double
    prevCameraPitch = 0.0f;      // field_22223_w
    cameraRoll = 0.0f;           // field_22222_x
    prevCameraRoll = 0.0f;       // field_22221_y
    cameraRollTarget = 0.0f;     // field_22220_z
    prevCameraRollTarget = 0.0f; // field_22230_A
    
    cloudFog = false;
    zoomMode = false;
    cameraZoom = 1.0;
    cameraYawOffset = 0.0;
    cameraPitchOffset = 0.0;
    
    prevFrameTime = std::chrono::steady_clock::now();
    field_28133_I = 0;
    
    rainSoundCounter = 0;
    rainCoordsInitialized = false;
    
    
    fogColorRed = 0.0f;
    fogColorGreen = 0.0f;
    fogColorBlue = 0.0f;
    fogColor2 = 0.0f;
    fogColor1 = 0.0f;
    fovModifierHand[0] = 1.0f;
    fovModifierHand[1] = 1.0f;
    fovModifierHandPrev[0] = 1.0f;
    fovModifierHandPrev[1] = 1.0f;
    lightmapTexture = -1;
    lightmapColors.assign(256, static_cast<int_t>(0xff000000u));
    lightmapUpdateNeeded = true;
#if PLATFORM_PC_LEGACY
#  if PC_LEGACY_LIGHTMAP_CACHE
    pcLegacyLightmapCache = new PcLegacyLightmapCache(PC_LEGACY_LIGHTMAP_INTERVAL_TICKS);
#  else
    pcLegacyLightmapCache = nullptr;
#  endif
#endif
#if defined(PS2_PLATFORM)
    ps2TerrainLightBucket = -1;
    ps2TerrainLightningActive = false;
#endif
    torchFlickerX = 0.0f;
    torchFlickerDX = 0.0f;
    torchFlickerY = 0.0f;
    torchFlickerDY = 0.0f;
    
    rendererUpdateCount = 0;
    shaderIndex = postfx::OFF;
    debugViewDirection = 0;
    
    mc = minecraft;
    itemRenderer = new ItemRenderer(minecraft);
#if !defined(PS2_PLATFORM)
    BufferedImage lightmapImage(16, 16);
    lightmapTexture = minecraft->renderEngine->allocateAndSetupTexture(&lightmapImage, true);
#endif
    updatedWorldProvider = nullptr;
}

// OptiFine: regenera worldProvider->lightBrightnessTable usando ofBrightness.
// brightness=0 reproduce vanilla (k=3, minLevel=0.05); brightness=1 aclara las
// zonas oscuras (k=0 -> rampa lineal hasta 1.0).
void EntityRenderer::updateWorldLightLevels()
{
    if (mc == nullptr || mc->theWorld == nullptr || mc->theWorld->worldProvider == nullptr)
        return;

    Config::setLightLevels(mc->theWorld->worldProvider->lightBrightnessTable);
    lightmapUpdateNeeded = true;
#if PLATFORM_PC_LEGACY && PC_LEGACY_LIGHTMAP_CACHE
    if (pcLegacyLightmapCache != nullptr)
        pcLegacyLightmapCache->invalidate();
#endif
#if defined(PS2_PLATFORM)
    ps2TerrainLightBucket = ps2TerrainDaylightBucket(mc->theWorld->func_35464_b(1.0f));
    ps2TerrainLightningActive = mc->theWorld->field_27172_i > 0;
    if (mc->renderGlobal != nullptr)
        mc->renderGlobal->markAllRenderersDirty();
#endif
}

EntityRenderer::~EntityRenderer()
{
#if PLATFORM_PC_LEGACY
    delete pcLegacyLightmapCache;
    pcLegacyLightmapCache = nullptr;
#endif
    delete mouseFilterXAxis;
    delete mouseFilterYAxis;
    delete itemRenderer;
    if (lightmapTexture >= 0 && mc != nullptr && mc->renderEngine != nullptr)
        mc->renderEngine->deleteTexture(lightmapTexture);
}

void EntityRenderer::updateTorchFlicker()
{
#if PLATFORM_FLOAT_VERTEX_MATH
    const float dxFirst = static_cast<float>(Math::random());
    const float dxSecond = static_cast<float>(Math::random());
    const float dxScaleA = static_cast<float>(Math::random());
    const float dxScaleB = static_cast<float>(Math::random());
    const float dyFirst = static_cast<float>(Math::random());
    const float dySecond = static_cast<float>(Math::random());
    const float dyScaleA = static_cast<float>(Math::random());
    const float dyScaleB = static_cast<float>(Math::random());
    torchFlickerDX += (dxFirst - dxSecond) * dxScaleA * dxScaleB;
    torchFlickerDY += (dyFirst - dySecond) * dyScaleA * dyScaleB;
    torchFlickerDX *= 0.9f;
    torchFlickerDY *= 0.9f;
#else
    const double dxFirst = Math::random();
    const double dxSecond = Math::random();
    const double dxScaleA = Math::random();
    const double dxScaleB = Math::random();
    const double dyFirst = Math::random();
    const double dySecond = Math::random();
    const double dyScaleA = Math::random();
    const double dyScaleB = Math::random();
    torchFlickerDX = static_cast<float>(static_cast<double>(torchFlickerDX) +
        (dxFirst - dxSecond) * dxScaleA * dxScaleB);
    torchFlickerDY = static_cast<float>(static_cast<double>(torchFlickerDY) +
        (dyFirst - dySecond) * dyScaleA * dyScaleB);
    torchFlickerDX = static_cast<float>(static_cast<double>(torchFlickerDX) * 0.9);
    torchFlickerDY = static_cast<float>(static_cast<double>(torchFlickerDY) * 0.9);
#endif
    torchFlickerX += (torchFlickerDX - torchFlickerX);
    torchFlickerY += (torchFlickerDY - torchFlickerY);
    lightmapUpdateNeeded = true;
}

void EntityRenderer::updateLightmap()
{
    World *world = mc != nullptr ? mc->theWorld : nullptr;
    if (world == nullptr || world->worldProvider == nullptr)
        return;

    const float daylight = world->func_35464_b(1.0f);
#if PLATFORM_XBOX
    const bool shaderLight = mc->gameSettings->shaders;
    ShaderLight::Table shaderTable;
    if (shaderLight)
        ShaderLight::build(shaderTable, world->worldProvider->lightBrightnessTable, daylight,
                           world->getCelestialAngle(1.0f), world->getRainStrength(1.0f), torchFlickerX,
                           !world->worldProvider->hasNoSky, world->worldProvider->worldType == 1,
                           world->field_27172_i > 0);
#endif
    for (int_t i = 0; i < 256; ++i)
    {
        float sky = world->worldProvider->lightBrightnessTable[i / 16] * (daylight * 0.95f + 0.05f);
        float block = world->worldProvider->lightBrightnessTable[i % 16] * (torchFlickerX * 0.1f + 1.5f);
        if (world->field_27172_i > 0)
            sky = world->worldProvider->lightBrightnessTable[i / 16];

        float redSky = sky * (daylight * 0.65f + 0.35f);
        float greenSky = redSky;
        float greenBlock = block * ((block * 0.6f + 0.4f) * 0.6f + 0.4f);
        float blueBlock = block * (block * block * 0.6f + 0.4f);
        float red = redSky + block;
        float green = greenSky + greenBlock;
        float blue = sky + blueBlock;
        red = red * 0.96f + 0.03f;
        green = green * 0.96f + 0.03f;
        blue = blue * 0.96f + 0.03f;
#if PLATFORM_XBOX
        // Before the boss tint, night vision and Brightness steps: those work the same on top.
        if (shaderLight)
            ShaderLight::combine(shaderTable, i / 16, i % 16, red, green, blue);
#endif
        if (bossColorModifier > 0.0f)
        {
            red = red * (1.0f - bossColorModifier) + red * 0.7f * bossColorModifier;
            green = green * (1.0f - bossColorModifier) + green * 0.6f * bossColorModifier;
            blue = blue * (1.0f - bossColorModifier) + blue * 0.6f * bossColorModifier;
        }

#if PLATFORM_XBOX
        if (world->worldProvider->worldType == 1 && !shaderLight)
#else
        if (world->worldProvider->worldType == 1)
#endif
        {
            red = 0.22f + block * 0.75f;
            green = 0.28f + greenBlock * 0.75f;
            blue = 0.25f + blueBlock * 0.75f;
        }

        if (mc->thePlayer != nullptr && mc->thePlayer->isPotionActive(Potion::nightVision))
        {
            const float nightVision = getNightVisionBrightness(1.0f);
            float inverseBrightness = red > 0.0f ? 1.0f / red : 1.0f;
            if (green > 0.0f && inverseBrightness > 1.0f / green) inverseBrightness = 1.0f / green;
            if (blue > 0.0f && inverseBrightness > 1.0f / blue) inverseBrightness = 1.0f / blue;
            red = red * (1.0f - nightVision) + red * inverseBrightness * nightVision;
            green = green * (1.0f - nightVision) + green * inverseBrightness * nightVision;
            blue = blue * (1.0f - nightVision) + blue * inverseBrightness * nightVision;
        }

        // PS2 has no lightmap unit to switch off (Xbox's Fullbright option),
        // so its Fullbright option uses the admin FullBright gamma instead.
        const float gamma = (AdminHooks::on(AdminHooks::FullBright) || AdminHooks::on(AdminHooks::CaveFinder)
#if PLATFORM_PS2
                             || mc->gameSettings->fullbright
#endif
                             ) ? 8.0f : mc->gameSettings->ofBrightness; // admin mode FullBright, as Nodus
        red = std::min(1.0f, red);
        green = std::min(1.0f, green);
        blue = std::min(1.0f, blue);

        float gammaInvR = 1.0f - red;
        float gammaInvG = 1.0f - green;
        float gammaInvB = 1.0f - blue;
        const float gammaR = 1.0f - gammaInvR * gammaInvR * gammaInvR * gammaInvR;
        const float gammaG = 1.0f - gammaInvG * gammaInvG * gammaInvG * gammaInvG;
        const float gammaB = 1.0f - gammaInvB * gammaInvB * gammaInvB * gammaInvB;
#if PLATFORM_XBOX
        if (shaderLight)
        {
            // Java's Brightness curve lifts each channel on its own, so the weak ones catch up and
            // the orange of a torch or the blue of the night fades to grey (seen in xemu 26-12).
            // Lift the strongest channel by the same curve and keep the other two in proportion.
            const float peak = std::max(red, std::max(green, blue));
            const float lifted = std::max(gammaR, std::max(gammaG, gammaB));
            const float scale = peak > 0.0f ? (peak * (1.0f - gamma) + lifted * gamma) / peak : 1.0f;
            red *= scale;
            green *= scale;
            blue *= scale;
        }
        else
#endif
        {
            red = red * (1.0f - gamma) + gammaR * gamma;
            green = green * (1.0f - gamma) + gammaG * gamma;
            blue = blue * (1.0f - gamma) + gammaB * gamma;
        }

        red = red * 0.96f + 0.03f;
        green = green * 0.96f + 0.03f;
        blue = blue * 0.96f + 0.03f;
        red = std::min(1.0f, red);
        green = std::min(1.0f, green);
        blue = std::min(1.0f, blue);

#if PLATFORM_PS2
        if (mc->gameSettings != nullptr && mc->gameSettings->legacyLook)
            legacyLookRgb(red, green, blue);
#endif

        int_t r = static_cast<int_t>(red * 255.0f);
        int_t g = static_cast<int_t>(green * 255.0f);
        int_t b = static_cast<int_t>(blue * 255.0f);
        lightmapColors[i] = static_cast<int_t>(0xff000000u | (static_cast<uint_t>(r) << 16) |
                                               (static_cast<uint_t>(g) << 8) | static_cast<uint_t>(b));
    }

#if defined(PS2_PLATFORM)
    renderSetLightmapColors(reinterpret_cast<const std::uint32_t*>(lightmapColors.data()),
                            static_cast<int>(lightmapColors.size()));

    const int terrainLightBucket = ps2TerrainDaylightBucket(daylight);
    const bool lightningActive = world->field_27172_i > 0;
    const bool initialized = ps2TerrainLightBucket >= 0;
    // PS2 bakes this lightmap into the chunk vertex colours, so the admin
    // FullBright/CaveFinder gamma only showed on newly built chunks. Rebuild
    // when it flips, like the daylight bucket does (user 02-12-2026).
    static bool ps2FullBrightActive = false;
    const bool fullBright = AdminHooks::on(AdminHooks::FullBright) || AdminHooks::on(AdminHooks::CaveFinder) ||
                            mc->gameSettings->fullbright;
    const bool fullBrightChanged = fullBright != ps2FullBrightActive;
    ps2FullBrightActive = fullBright;
    if (initialized &&
        (terrainLightBucket != ps2TerrainLightBucket || lightningActive != ps2TerrainLightningActive ||
         fullBrightChanged) &&
        mc->renderGlobal != nullptr)
    {
        mc->renderGlobal->markAllRenderersDirty();
    }
    ps2TerrainLightBucket = terrainLightBucket;
    ps2TerrainLightningActive = lightningActive;
#else
    if (lightmapTexture >= 0)
        mc->renderEngine->updateTextureSubImage(lightmapColors, 16, 16, lightmapTexture);
#endif
#if PLATFORM_PC_LEGACY && PC_LEGACY_LIGHTMAP_CACHE
    lightmapUpdateNeeded = false;
    if (pcLegacyLightmapCache != nullptr)
    {
        pcLegacyLightmapCache->markUpdated(
            rendererUpdateCount, world->worldProvider, mc->gameSettings->ofBrightness,
            world->field_27172_i > 0, mc->gameSettings->legacyLook);
    }
#endif
}

float EntityRenderer::getNightVisionBrightness(float partialTicks)
{
    if (mc == nullptr || mc->thePlayer == nullptr)
        return 0.0f;
    PotionEffect *effect = mc->thePlayer->getActivePotionEffect(Potion::nightVision);
    if (effect == nullptr)
        return 0.0f;
    const int duration = effect->getDuration();
    return duration > 200 ? 1.0f : 0.7f + MathHelper::sin(((float)duration - partialTicks) * 3.14159265358979323846f * 0.2f) * 0.3f;
}

void EntityRenderer::disableLightmap(double)
{
    OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
    renderDisable(RenderCapability::Texture2D);
    OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
}

void EntityRenderer::enableLightmap(double)
{
#if defined(PS2_PLATFORM)
    OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
    renderEnable(RenderCapability::Texture2D);
    OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
#else
    if (lightmapTexture < 0)
        return;
#if PLATFORM_XBOX
    // Fullbright option: leave the lightmap unit off, so everything is drawn
    // at full light.
    if (mc->gameSettings->fullbright)
        return;
#endif
    OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
    renderMatrixMode(RenderMatrixMode::Texture);
    renderLoadIdentity();
    renderScale(0.00390625f, 0.00390625f, 0.00390625f);
    renderTranslate(8.0f, 8.0f, 8.0f);
    renderMatrixMode(RenderMatrixMode::ModelView);
    mc->renderEngine->bindTexture(lightmapTexture);
    renderTextureParameters(true, false, true);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Texture2D);
    OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
#endif
}

void EntityRenderer::updateRenderer()
{
    updateTorchFlicker();
#if XBOX_AUTOPILOT
    // Test builds: D:\postfxcycle.txt steps through every Super Secret Settings effect, 15 s each
    // (OFF included), so xemu measures the fps of each one unattended (xbox.perf lines).
    {
        static int s_cycle = -1;
        if (s_cycle < 0)
        {
            FILE *f = std::fopen("D:\\postfxcycle.txt", "r");
            s_cycle = f != nullptr ? 1 : 0;
            if (f != nullptr)
                std::fclose(f);
        }
        if (s_cycle == 1 && mc->theWorld != nullptr && rendererUpdateCount > 0 && rendererUpdateCount % 300 == 0)
            activateNextShader();
        // D:\shaderab.txt: the Shaders light side by side. A hut with torches in front of the player,
        // then noon, sunset and midnight with the option off and on, 12 s each (one log line per
        // step, so the host knows when to take the picture). After that it flies over new terrain.
        static int s_shaderAb = -1;
        if (s_shaderAb < 0)
        {
            FILE *f = std::fopen("D:\\shaderab.txt", "r");
            s_shaderAb = f != nullptr ? 1 : 0;
            // "sol" in the file: only the two steps that look at the sun.
            if (f != nullptr && std::fgetc(f) == 's')
                s_shaderAb = 2;
            if (f != nullptr)
                std::fclose(f);
        }
        if (s_shaderAb >= 1 && mc->theWorld != nullptr && mc->thePlayer != nullptr && !mc->theWorld->multiplayerWorld &&
            rendererUpdateCount >= 300)
        {
            World *w = mc->theWorld;
            const int step = (rendererUpdateCount - 300) / 240 + (s_shaderAb == 2 ? 6 : 0);
            const bool first = (rendererUpdateCount - 300) % 240 == 0;
            if (rendererUpdateCount == 300)
            {
                const int_t bx = MathHelper::floor_double(mc->thePlayer->posX);
                const int_t by = MathHelper::floor_double(mc->thePlayer->boundingBox->minY);
                const int_t bz = MathHelper::floor_double(mc->thePlayer->posZ);
                mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = 0.0f;
                mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 8.0f;
                for (int_t x = bx - 9; x <= bx + 9; ++x)
                    for (int_t z = bz - 1; z <= bz + 12; ++z)
                    {
                        w->setBlockWithNotify(x, by - 1, z, Block::grass->blockID);
                        for (int_t y = by; y <= by + 6; ++y)
                        {
                            const bool hut = x >= bx - 7 && x <= bx - 1 && z >= bz + 5 && z <= bz + 11 && y <= by + 4;
                            const bool wall = x == bx - 7 || x == bx - 1 || z == bz + 11 || y == by + 4;
                            w->setBlockWithNotify(x, y, z, hut && wall ? Block::cobblestone->blockID : 0);
                        }
                    }
                w->setBlockWithNotify(bx - 4, by, bz + 9, Block::torchWood->blockID);
                w->setBlockWithNotify(bx + 4, by, bz + 7, Block::torchWood->blockID);
                // Things that sway: a small tree (with its shade), grass, flowers and a pond.
                for (int_t x = bx + 1; x <= bx + 5; ++x)
                    for (int_t z = bz + 8; z <= bz + 12; ++z)
                        for (int_t y = by + 3; y <= by + 5; ++y)
                            w->setBlockWithNotify(x, y, z, Block::leaves->blockID);
                for (int_t y = by; y <= by + 4; ++y)
                    w->setBlockWithNotify(bx + 3, y, bz + 10, Block::wood->blockID);
                for (int_t x = bx; x <= bx + 8; ++x)
                    w->setBlockAndMetadataWithNotify(x, by, bz + 5, x % 3 == 0 ? Block::plantRed->blockID : Block::tallGrass->blockID,
                                                     x % 3 == 0 ? 0 : 1);
                for (int_t x = bx - 3; x <= bx + 3; ++x)
                    for (int_t z = bz + 2; z <= bz + 3; ++z)
                        w->setBlockWithNotify(x, by - 1, z, Block::waterStill->blockID);
            }
            if (step < 6)
            {
                const long_t times[3] = {6000, 12300, 18000};
                w->setWorldTime(times[step / 2]);
                mc->gameSettings->shaders = (step & 1) != 0;
                if (first)
                    MC_LOG_INFO("game", "shaderab step=%d time=%d shaders=%d\n", step, static_cast<int>(times[step / 2]), step & 1);
            }
            else if (step < 8)
            {
                // Above the trees, looking west at a low sun: glow, rays and lens spots.
                w->setWorldTime(11700);
                mc->gameSettings->shaders = true;
                SunGlare::testNoSpots = step == 6;
                // Pans slowly across the sun, so the rays and the spots can be seen moving.
                mc->thePlayer->prevRotationYaw = mc->thePlayer->rotationYaw;
                mc->thePlayer->rotationYaw = 90.0f + 24.0f * MathHelper::sin(rendererUpdateCount * 0.035f);
                if (first)
                    mc->thePlayer->prevRotationYaw = mc->thePlayer->rotationYaw;
                mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = -2.0f;
                mc->thePlayer->motionY = 0.0;
                mc->thePlayer->setPosition(mc->thePlayer->posX, 95.0, mc->thePlayer->posZ);
                if (first)
                    MC_LOG_INFO("game", "shaderab step=%d time=11700 shaders=%d\n", step, step & 1);
            }
            else
            {
                if (first)
                    MC_LOG_INFO("game", "shaderab fly x=%d z=%d\n", static_cast<int>(mc->thePlayer->posX),
                        static_cast<int>(mc->thePlayer->posZ));
                mc->thePlayer->motionY = 0.0;
                mc->thePlayer->setPosition(mc->thePlayer->posX - 0.6, 110.0, mc->thePlayer->posZ + 0.25);
            }
        }
        // D:\perfab.txt: OptiFine A/B. Every 30 s the far-mob skip flips (xbox.perf "entities");
        // 60 pigs 80-100 blocks away give it something to skip. It also builds stained glass and
        // pane walls next to the player to check the connected textures.
        static int s_ab = -1;
        if (s_ab < 0)
        {
            FILE *f = std::fopen("D:\\perfab.txt", "r");
            s_ab = f != nullptr ? 1 : 0;
            if (f != nullptr)
                std::fclose(f);
        }
        if (s_ab == 1 && mc->theWorld != nullptr && mc->thePlayer != nullptr && rendererUpdateCount > 0 && rendererUpdateCount % 600 == 0)
        {
            static bool s_pigs = false;
            if (!s_pigs && !mc->theWorld->multiplayerWorld)
            {
                s_pigs = true;
                for (int n = 0; n < 60; ++n)
                {
                    const double angle = n * 0.1047;
                    const double dist = 80.0 + (n % 5) * 5.0;
                    EntityPig *pig = new EntityPig(mc->theWorld);
                    const double px = mc->thePlayer->posX + JavaMath::cos(angle) * dist;
                    const double pz = mc->thePlayer->posZ + JavaMath::sin(angle) * dist;
                    const int_t top = mc->theWorld->getTopSolidOrLiquidBlock(MathHelper::floor_double(px), MathHelper::floor_double(pz));
                    pig->setLocationAndAngles(px, top + 1.0, pz, 0.0f, 0.0f);
                    mc->theWorld->spawnEntityInWorld(pig);
                }
                const int_t bx = MathHelper::floor_double(mc->thePlayer->posX);
                const int_t by = MathHelper::floor_double(mc->thePlayer->boundingBox->minY);
                const int_t bz = MathHelper::floor_double(mc->thePlayer->posZ) + 4;
                mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = 0.0f; // face +Z, the walls
                mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 10.0f;
                for (int_t dx = -4; dx <= 4; ++dx)
                    for (int_t dy = 0; dy < 3; ++dy)
                    {
                        // Red glass, a lone blue block in it, then yellow and red panes.
                        if (dx <= 0)
                            mc->theWorld->setBlockAndMetadataWithNotify(bx + dx, by + dy, bz, Block::stainedGlass->blockID,
                                (dx == -2 && dy == 1) ? 11 : 14);
                        else
                            mc->theWorld->setBlockAndMetadataWithNotify(bx + dx, by + dy, bz, Block::stainedGlassPane->blockID,
                                dx == 4 ? 14 : 4);
                    }
            }
            World::farSkipEnabled = ((rendererUpdateCount / 600) & 1) == 0;
            MC_LOG_INFO("game", "perfab farSkip=%d entities=%d\n", World::farSkipEnabled ? 1 : 0,
                static_cast<int>(mc->theWorld->loadedEntityList.size()));
        }
        // D:\pots.txt: 1.7 flower pots with every plant in a row 3 blocks ahead, and bonemeal on
        // grass, fern and a sunflower 5 blocks ahead (the log says what each became).
        static int s_pots = -1;
        if (s_pots < 0)
        {
            FILE *f = std::fopen("D:\\pots.txt", "r");
            s_pots = f != nullptr ? 1 : 0;
            if (f != nullptr)
                std::fclose(f);
        }
        if (s_pots == 1 && mc->theWorld != nullptr && mc->thePlayer != nullptr && !mc->theWorld->multiplayerWorld &&
            rendererUpdateCount == 300)
        {
            World *w = mc->theWorld;
            const int_t bx = MathHelper::floor_double(mc->thePlayer->posX);
            const int_t by = MathHelper::floor_double(mc->thePlayer->boundingBox->minY);
            const int_t bz = MathHelper::floor_double(mc->thePlayer->posZ);
            mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = 0.0f;
            mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 30.0f;
            const int_t plants[][2] = {
                {Block::plantRed->blockID, 0}, {Block::plantRed->blockID, 1}, {Block::plantRed->blockID, 2},
                {Block::plantRed->blockID, 3}, {Block::plantRed->blockID, 4}, {Block::plantRed->blockID, 5},
                {Block::plantRed->blockID, 6}, {Block::plantRed->blockID, 7}, {Block::plantRed->blockID, 8},
                {Block::plantYellow->blockID, 0}, {Block::sapling->blockID, 0}, {Block::sapling->blockID, 1},
                {Block::sapling->blockID, 2}, {Block::sapling->blockID, 3}, {Block::sapling->blockID, 4},
                {Block::sapling->blockID, 5}, {Block::tallGrass->blockID, 2}, {Block::cactus->blockID, 0},
                {Block::deadBush->blockID, 0}, {Block::mushroomRed->blockID, 0}};
            const int n = static_cast<int>(sizeof(plants) / sizeof(plants[0]));
            for (int p = 0; p < n; ++p)
            {
                const int_t x = bx - n / 2 + p;
                w->setBlockWithNotify(x, by - 1, bz + 3, Block::stone->blockID);
                w->setBlockWithNotify(x, by, bz + 3, Block::flowerPot->blockID);
                if (TileEntityFlowerPot *pot = dynamic_cast<TileEntityFlowerPot *>(w->getBlockTileEntity(x, by, bz + 3)))
                {
                    pot->setPlant(plants[p][0], plants[p][1]);
                    w->setBlockMetadataWithNotify(x, by, bz + 3, plants[p][1]);
                    w->markBlockNeedsUpdate(x, by, bz + 3);
                }
            }
            ItemStack bonemeal(Item::dyePowder->shiftedIndex, 64, 15);
            const int_t gz = bz + 5;
            for (int_t k = 0; k < 3; ++k)
            {
                const int_t x = bx - 2 + k * 2;
                w->setBlockWithNotify(x, by - 1, gz, Block::grass->blockID);
                w->setBlockWithNotify(x, by + 1, gz, 0);
                if (k < 2)
                    w->setBlockAndMetadataWithNotify(x, by, gz, Block::tallGrass->blockID, k + 1);
                else
                {
                    w->setBlockAndMetadataWithNotify(x, by, gz, Block::doublePlant->blockID, 0);
                    w->setBlockAndMetadataWithNotify(x, by + 1, gz, Block::doublePlant->blockID, 8);
                }
                const bool used = ItemDye::applyBonemeal(&bonemeal, w, x, by, gz);
                MC_LOG_INFO("game", "pots bonemeal %d used=%d -> id=%d meta=%d top=%d/%d\n", static_cast<int>(k), used ? 1 : 0,
                    static_cast<int>(w->getBlockId(x, by, gz)), static_cast<int>(w->getBlockMetadata(x, by, gz)),
                    static_cast<int>(w->getBlockId(x, by + 1, gz)), static_cast<int>(w->getBlockMetadata(x, by + 1, gz)));
            }
            MC_LOG_INFO("game", "pots placed=%d bonemeal left=%d\n", n, static_cast<int>(bonemeal.stackSize));
        }
        // D:\render240.txt (buzon 240): stained/plain glass panes and blocks 4 blocks ahead, a row of
        // the mesa ground blocks raised 2 ahead so their sides show, and panes in the hotbar and hand,
        // for before/after screenshots of the pane and mesa fixes.
        static int s_render240 = -1;
        if (s_render240 < 0)
        {
            FILE *f = std::fopen("D:\\render240.txt", "r");
            s_render240 = f != nullptr ? 1 : 0;
            if (f != nullptr)
                std::fclose(f);
        }
        if (s_render240 == 1 && mc->theWorld != nullptr && mc->thePlayer != nullptr && !mc->theWorld->multiplayerWorld &&
            rendererUpdateCount == 300)
        {
            World *w = mc->theWorld;
            const int_t bx = MathHelper::floor_double(mc->thePlayer->posX);
            const int_t bz = MathHelper::floor_double(mc->thePlayer->posZ);
            // The autotest spawn can be taken before its chunk exists (height 15, underground):
            // stand on the real surface, the scene one block lower so the mesa beyond shows.
            const int_t by = w->getHeightValue(bx, bz) - 1;
            w->setBlockWithNotify(bx, by, bz, Block::stone->blockID);
            w->setBlockWithNotify(bx, by + 1, bz, Block::stone->blockID);
            w->setBlockWithNotify(bx, by + 2, bz, 0);
            w->setBlockWithNotify(bx, by + 3, bz, 0);
            mc->thePlayer->setPosition(bx + 0.5, by + 2 + 1.62, bz + 0.5);
            mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = 0.0f;
            mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 25.0f;
            for (int_t x = bx - 7; x <= bx + 7; ++x)
                for (int_t z = bz + 1; z <= bz + 6; ++z)
                {
                    w->setBlockWithNotify(x, by - 1, z, Block::stone->blockID);
                    for (int_t y = by; y <= by + 3; ++y)
                        w->setBlockWithNotify(x, y, z, 0);
                }
            const int_t ground[][2] = {
                {Block::sand->blockID, 1}, {Block::dirt->blockID, 1}, {Block::dirt->blockID, 2}, {Block::grass->blockID, 0},
                {Block::hardenedClay->blockID, 0}, {Block::stainedClay->blockID, 1}, {Block::stainedClay->blockID, 0},
                {Block::stainedClay->blockID, 4}, {Block::stainedClay->blockID, 12}, {Block::stainedClay->blockID, 14},
                {Block::sand->blockID, 0}};
            const int ng = static_cast<int>(sizeof(ground) / sizeof(ground[0]));
            for (int p = 0; p < ng; ++p)
                w->setBlockAndMetadataWithNotify(bx - 5 + p, by, bz + 2, ground[p][0], ground[p][1]);
            // Grass, red sand, podzol and coarse dirt again right in front, one higher.
            const int_t front[][2] = {{Block::grass->blockID, 0}, {Block::sand->blockID, 1}, {Block::dirt->blockID, 2}, {Block::dirt->blockID, 1}};
            for (int p = 0; p < 4; ++p)
                w->setBlockAndMetadataWithNotify(bx - 1 + p, by + 1, bz + 3, front[p][0], front[p][1]);
            // Orange panes in a line two high, a lone red pane, an L of lime panes, plain panes,
            // and stained glass blocks.
            for (int_t x = bx - 6; x <= bx - 3; ++x)
                for (int_t y = by; y <= by + 1; ++y)
                    w->setBlockAndMetadataWithNotify(x, y, bz + 5, Block::stainedGlassPane->blockID, 1);
            w->setBlockAndMetadataWithNotify(bx - 1, by, bz + 5, Block::stainedGlassPane->blockID, 14);
            w->setBlockAndMetadataWithNotify(bx + 1, by, bz + 5, Block::stainedGlassPane->blockID, 5);
            w->setBlockAndMetadataWithNotify(bx + 2, by, bz + 5, Block::stainedGlassPane->blockID, 5);
            w->setBlockAndMetadataWithNotify(bx + 2, by, bz + 4, Block::stainedGlassPane->blockID, 5);
            w->setBlockWithNotify(bx + 4, by, bz + 5, Block::thinGlass->blockID);
            w->setBlockWithNotify(bx + 5, by, bz + 5, Block::thinGlass->blockID);
            w->setBlockAndMetadataWithNotify(bx + 6, by, bz + 5, Block::stainedGlass->blockID, 1);
            w->setBlockAndMetadataWithNotify(bx + 6, by + 1, bz + 5, Block::stainedGlass->blockID, 11);
            InventoryPlayer *inv = mc->thePlayer->inventory;
            const int_t items[][2] = {
                {Block::stainedGlassPane->blockID, 1}, {Block::stainedGlassPane->blockID, 14}, {Block::stainedGlassPane->blockID, 3},
                {Block::stainedGlassPane->blockID, 0}, {Block::thinGlass->blockID, 0}, {Block::stainedGlass->blockID, 1},
                {Block::stainedGlass->blockID, 11}, {Block::sand->blockID, 1}, {Block::grass->blockID, 0}};
            for (int s = 0; s < 9; ++s)
                inv->mainInventory[s] = new ItemStack(items[s][0], 1, items[s][1]);
            inv->currentItem = 0;
            MC_LOG_INFO("game", "render240 scene at %d %d %d biome=%d\n", static_cast<int>(bx), static_cast<int>(by),
                static_cast<int>(bz), static_cast<int>(w->getBiomeGenForCoords(bx, bz)->biomeID));
        }
        // Then fancy graphics at 30 s and smooth lighting at 45 s, so one run shows the grass and
        // ground of the scene in the three graphics setups the console offers.
        // At 55 s and 65 s turn to the orange pane wall and to the lime L of panes.
        if (s_render240 == 1 && mc->thePlayer != nullptr && (rendererUpdateCount == 1100 || rendererUpdateCount == 1300))
        {
            mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = rendererUpdateCount == 1100 ? 45.0f : -20.0f;
            mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 12.0f;
            MC_LOG_INFO("game", "render240 turn %d\n", static_cast<int>(rendererUpdateCount));
        }
        if (s_render240 == 1 && mc->theWorld != nullptr && (rendererUpdateCount == 600 || rendererUpdateCount == 900))
        {
            mc->gameSettings->setOptionValue(rendererUpdateCount == 600 ? EnumOptions::GRAPHICS : EnumOptions::AMBIENT_OCCLUSION, 1);
            MC_LOG_INFO("game", "render240 fancy=%d ao=%d\n", mc->gameSettings->fancyGraphics ? 1 : 0, mc->gameSettings->ambientOcclusion ? 1 : 0);
        }
    }
#endif
    // Player 1 FOV smoothing
    float targetFovMultiplier1 = 1.0f;
    EntityPlayerSP *player1 = dynamic_cast<EntityPlayerSP *>(mc->thePlayerOne ? mc->thePlayerOne : mc->thePlayer);
    if (player1 != nullptr)
        targetFovMultiplier1 = player1->getFOVMultiplier();
    fovModifierHandPrev[0] = fovModifierHand[0];
    fovModifierHand[0] += (targetFovMultiplier1 - fovModifierHand[0]) * 0.5f;

    // Player 2 FOV smoothing
    float targetFovMultiplier2 = 1.0f;
    EntityPlayerSP *player2 = dynamic_cast<EntityPlayerSP *>(mc->thePlayer2);
    if (player2 != nullptr)
        targetFovMultiplier2 = player2->getFOVMultiplier();
    fovModifierHandPrev[1] = fovModifierHand[1];
    fovModifierHand[1] += (targetFovMultiplier2 - fovModifierHand[1]) * 0.5f;

    // Interpolacion de niebla
    fogColor2 = fogColor1;
    prevCameraDistance = cameraDistance;
    prevCameraYaw = cameraYaw;
    prevCameraPitch = cameraPitch;
    prevCameraRoll = cameraRoll;
    prevCameraRollTarget = cameraRollTarget;

    if (mc->gameSettings->smoothCamera)
    {
        float sensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
        float sensitivityCubed = sensitivity * sensitivity * sensitivity * 8.0f;
        smoothCamFilterX = mouseFilterXAxis->smooth(smoothCamYaw, 0.05f * sensitivityCubed);
        smoothCamFilterY = mouseFilterYAxis->smooth(smoothCamPitch, 0.05f * sensitivityCubed);
        smoothCamPartialTicks = 0.0f;
        smoothCamYaw = 0.0f;
        smoothCamPitch = 0.0f;
    }
    
    if (mc->renderViewEntity == nullptr)
    {
        mc->renderViewEntity = mc->thePlayer;
    }
    
    if (mc->theWorld == nullptr || mc->renderViewEntity == nullptr)
    {
        rendererUpdateCount++;
        itemRenderer->updateEquippedItem();
        return;
    }

    // Calcular brillo de luz en la posicion de la entidad vista
    float lightBrightness = mc->theWorld->getLightBrightness(
        MathHelper::floor_double(mc->renderViewEntity->posX),
        MathHelper::floor_double(mc->renderViewEntity->posY),
        MathHelper::floor_double(mc->renderViewEntity->posZ)
    );
    
    float renderDistFactor = (float)(3 - mc->gameSettings->renderDistance) / 3.0f;
    float targetFog = lightBrightness * (1.0f - renderDistFactor) + renderDistFactor;
    
    fogColor1 += (targetFog - fogColor1) * 0.1f;
    rendererUpdateCount++;
    
    itemRenderer->updateEquippedItem();
    addRainParticles();

    if (BossStatus::field_82825_d)
    {
        bossColorModifier += 0.05f;
        if (bossColorModifier > 1.0f)
            bossColorModifier = 1.0f;
        BossStatus::field_82825_d = false;
        lightmapUpdateNeeded = true;
    }
    else if (bossColorModifier > 0.0f)
    {
        bossColorModifier -= 0.0125f;
        lightmapUpdateNeeded = true;
    }
}

void EntityRenderer::getMouseOver(float partialTicks)
{
    if (mc->renderViewEntity == nullptr || mc->theWorld == nullptr)
        return;

    // A dimension respawn replaces the C++ World object explicitly, unlike Java's GC.
    // Refresh this non-owning link before any ray trace follows the camera entity.
    mc->renderViewEntity->setWorld(mc->theWorld);

    const bool testController = dynamic_cast<PlayerControllerTest *>(mc->playerController) != nullptr;
    double blockReach = testController ? 32.0 : mc->playerController->getBlockReachDistance();
    delete mc->objectMouseOver;
    mc->objectMouseOver = mc->renderViewEntity->rayTrace(blockReach, partialTicks);

    double closestBlockDistance = blockReach;
    Vec3D *viewPos = mc->renderViewEntity->getPosition(partialTicks);

    double entityReach = blockReach;
    if (!testController && mc->playerController->extendedReach())
    {
        entityReach = 6.0;
        closestBlockDistance = entityReach;
    }
    else if (!testController && !AdminHooks::on(AdminHooks::Reach))
    {
        if (entityReach > 3.0)
            closestBlockDistance = 3.0;
        entityReach = closestBlockDistance;
    }

    if (mc->objectMouseOver != nullptr)
        closestBlockDistance = mc->objectMouseOver->hitVec->distanceTo(viewPos);

    Vec3D *lookVec = mc->renderViewEntity->getLook(partialTicks);
    Vec3D *lookEnd = viewPos->addVector(lookVec->xCoord * entityReach,
                                       lookVec->yCoord * entityReach,
                                       lookVec->zCoord * entityReach);

    pointedEntity = nullptr;
    const float expandSize = 1.0f;
    const auto &entities = mc->theWorld->getEntitiesWithinAABBExcludingEntity(
        mc->renderViewEntity,
        mc->renderViewEntity->boundingBox
            ->addCoord(lookVec->xCoord * entityReach,
                       lookVec->yCoord * entityReach,
                       lookVec->zCoord * entityReach)
            ->expand(expandSize, expandSize, expandSize));

    double closestEntityDistance = closestBlockDistance;
    for (Entity *entity : entities)
    {
        if (!entity->canBeCollidedWith())
            continue;
        if (entity == mc->renderViewEntity->ridingEntity && !entity->canRiderInteract())
            continue;

        const float collisionBorder = entity->getCollisionBorderSize();
        AxisAlignedBB *expandedBB = entity->boundingBox->expand(collisionBorder, collisionBorder, collisionBorder);
        MovingObjectPosition *hit = expandedBB->calculateIntercept(viewPos, lookEnd);

        if (expandedBB->isVecInside(viewPos))
        {
            if (closestEntityDistance > 0.0 || closestEntityDistance == 0.0)
            {
                pointedEntity = entity;
                closestEntityDistance = 0.0;
            }
        }
        else if (hit != nullptr)
        {
            const double hitDistance = viewPos->distanceTo(hit->hitVec);
            if (hitDistance < closestEntityDistance || closestEntityDistance == 0.0)
            {
                // Java 1.6.4 getMouseOver: the entity you ride (a horse's head is
                // right under the camera) is only aimed at when nothing else is,
                // so riding does not block hitting blocks and other mobs.
                if (entity == mc->renderViewEntity->ridingEntity)
                {
                    if (closestEntityDistance == 0.0)
                        pointedEntity = entity;
                }
                else
                {
                    pointedEntity = entity;
                    closestEntityDistance = hitDistance;
                }
            }
        }
        delete hit;
    }

    if (pointedEntity != nullptr &&
        (closestEntityDistance < closestBlockDistance || mc->objectMouseOver == nullptr))
    {
        delete mc->objectMouseOver;
        mc->objectMouseOver = new MovingObjectPosition(pointedEntity);
    }
}

float EntityRenderer::getFOVModifier(float partialTicks, bool applyFovModifiers)
{
    if (debugViewDirection > 0)
        return 90.0f;

    EntityLivingBase *entityliving = mc->renderViewEntity;
    float fov = 70.0f;
    if (applyFovModifiers)
    {
        fov += mc->gameSettings->fovSetting * 40.0f;
        const int pIdx = (mc->thePlayer2 != nullptr && mc->renderViewEntity == mc->thePlayer2) ? 1 : 0;
        // OptiFine 1.7.10 EntityRenderer.getFOVModifier:452: Dynamic FOV off keeps the set FOV.
        if (mc->gameSettings->ofDynamicFov)
            fov *= fovModifierHandPrev[pIdx] + (fovModifierHand[pIdx] - fovModifierHandPrev[pIdx]) * partialTicks;
    }

    // OptiFine 1.2.5 HD C6 (lr.java): hold the configured zoom binding,
    // enable smooth camera while zoomed, and restore fresh filters on release.
    bool zoomActive = false;
    // [FIX CRÍTICO WII] Verificación defensiva contra nullptr en ofKeyBindZoom para evitar DSI Exception / Segfault si no está instanciado.
    if (mc->gameSettings->ofKeyBindZoom != nullptr)
    {
        if (mc->gameSettings->ofKeyBindZoom->keyCode < 0)
            zoomActive = lwjgl::Mouse::isButtonDown(mc->gameSettings->ofKeyBindZoom->keyCode + 100);
        else
            zoomActive = lwjgl::Keyboard::isKeyDown(mc->gameSettings->ofKeyBindZoom->keyCode);
    }

    if (zoomActive)
    {
        if (!zoomMode)
        {
            zoomMode = true;
            mc->gameSettings->smoothCamera = true;
        }
        if (zoomMode)
            fov /= 4.0f;
    }
    else if (zoomMode)
    {
        zoomMode = false;
        mc->gameSettings->smoothCamera = false;

        delete mouseFilterXAxis;
        delete mouseFilterYAxis;
        mouseFilterXAxis = new MouseFilter();
        mouseFilterYAxis = new MouseFilter();
    }

    if (entityliving->getHealth() <= 0.0f)
    {
        const float deathTime = (float)entityliving->deathTime + partialTicks;
        fov /= (1.0f - 500.0f / (deathTime + 500.0f)) * 2.0f + 1.0f;
    }

    const int_t viewBlockId = ActiveRenderInfo::getBlockIdAtEntityViewpoint(mc->theWorld, entityliving, partialTicks);
    if (viewBlockId > 0 && viewBlockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[viewBlockId] != nullptr &&
        Block::blocksList[viewBlockId]->blockMaterial == Material::water)
    {
        fov *= 60.0f / 70.0f;
    }

    return fov + prevCameraRoll + (cameraRoll - prevCameraRoll) * partialTicks;
}

void EntityRenderer::hurtCameraEffect(float partialTicks)
{
    EntityLivingBase* entityliving = mc->renderViewEntity;
    float hurtTime = (float)entityliving->hurtTime - partialTicks;
    
    if (entityliving->getHealth() <= 0.0f)
    {
        float deathTime = (float)entityliving->deathTime + partialTicks;
        renderRotate(40.0f - 8000.0f / (deathTime + 200.0f), 0.0f, 0.0f, 1.0f);
    }
    
    if (hurtTime < 0.0f)
    {
        return;
    }
    if (AdminHooks::onFor(AdminHooks::NoFlinch, entityliving))
        return;
    
    hurtTime /= entityliving->maxHurtTime;
    hurtTime = MathHelper::sin(hurtTime * hurtTime * hurtTime * hurtTime * 3.1415927f);
    
    float attackedYaw = entityliving->attackedAtYaw;
    
    renderRotate(-attackedYaw, 0.0f, 1.0f, 0.0f);
    renderRotate(-hurtTime * 14.0f, 0.0f, 0.0f, 1.0f);
    renderRotate(attackedYaw, 0.0f, 1.0f, 0.0f);
}

void EntityRenderer::setupViewBobbing(float partialTicks)
{
    EntityPlayer* entityplayer = mc->renderViewEntity->isPlayer() ? static_cast<EntityPlayer*>(mc->renderViewEntity) : nullptr;
    
    if (entityplayer == nullptr)
    {
        return;
    }
    
    float walkDelta = entityplayer->distanceWalkedModified - entityplayer->prevDistanceWalkedModified;
    float walkProgress = -(entityplayer->distanceWalkedModified + walkDelta * partialTicks);
    float bobAmount = entityplayer->field_775_e + (entityplayer->field_774_f - entityplayer->field_775_e) * partialTicks;
    float cameraPitchBob = entityplayer->cameraPitch + (entityplayer->field_9328_R - entityplayer->cameraPitch) * partialTicks;
    
    renderTranslate(MathHelper::sin(walkProgress * 3.1415927f) * bobAmount * 0.5f,
                 -std::abs(MathHelper::cos(walkProgress * 3.1415927f) * bobAmount),
                 0.0f);
    
    renderRotate(MathHelper::sin(walkProgress * 3.1415927f) * bobAmount * 3.0f,
              0.0f, 0.0f, 1.0f);
    
    renderRotate(std::abs(MathHelper::cos(walkProgress * 3.1415927f - 0.2f) * bobAmount) * 5.0f,
              1.0f, 0.0f, 0.0f);
    
    renderRotate(cameraPitchBob, 1.0f, 0.0f, 0.0f);
}

void EntityRenderer::orientCamera(float partialTicks)
{
    EntityLivingBase* entityliving = mc->renderViewEntity;
    float eyeHeight = entityliving->yOffset - 1.62f;
    
#if PLATFORM_FLOAT_VERTEX_MATH
    float posX = static_cast<float>(entityliving->prevPosX) +
        (static_cast<float>(entityliving->posX) - static_cast<float>(entityliving->prevPosX)) * partialTicks;
    float posY = static_cast<float>(entityliving->prevPosY) +
        (static_cast<float>(entityliving->posY) - static_cast<float>(entityliving->prevPosY)) * partialTicks - eyeHeight;
    float posZ = static_cast<float>(entityliving->prevPosZ) +
        (static_cast<float>(entityliving->posZ) - static_cast<float>(entityliving->prevPosZ)) * partialTicks;
#else
    double posX = entityliving->prevPosX + (entityliving->posX - entityliving->prevPosX) * (double)partialTicks;
    double posY = (entityliving->prevPosY + (entityliving->posY - entityliving->prevPosY) * (double)partialTicks) - (double)eyeHeight;
    double posZ = entityliving->prevPosZ + (entityliving->posZ - entityliving->prevPosZ) * (double)partialTicks;
#endif
    
    renderRotate(prevCameraRollTarget + (cameraRollTarget - prevCameraRollTarget) * partialTicks,
              0.0f, 0.0f, 1.0f);
    
    if (entityliving->isPlayerSleeping())
    {
        eyeHeight += 1.0f;
        renderTranslate(0.0f, 0.3f, 0.0f);
        
        if (!mc->gameSettings->field_22273_E)
        {
            int bedX = MathHelper::floor_double(entityliving->posX);
            int bedY = MathHelper::floor_double(entityliving->posY);
            int bedZ = MathHelper::floor_double(entityliving->posZ);
            
            int blockId = mc->theWorld->getBlockId(bedX, bedY, bedZ);
            
            if (blockId == Block::blockBed->blockID)
            {
                int meta = mc->theWorld->getBlockMetadata(bedX, bedY, bedZ);
                int direction = meta & 3;
                renderRotate((float)(direction * 90), 0.0f, 1.0f, 0.0f);
            }
            
            renderRotate(entityliving->prevRotationYaw + 
                      (entityliving->rotationYaw - entityliving->prevRotationYaw) * partialTicks + 180.0f,
                      0.0f, -1.0f, 0.0f);
            
            renderRotate(entityliving->prevRotationPitch + 
                      (entityliving->rotationPitch - entityliving->prevRotationPitch) * partialTicks,
                      -1.0f, 0.0f, 0.0f);
        }
    }
    else if (mc->gameSettings->thirdPersonView && !mc->isSplitScreenActive())
    {
#if PLATFORM_FLOAT_VERTEX_MATH
        float camDist = prevCameraDistance + (cameraDistance - prevCameraDistance) * partialTicks;
#else
        double camDist = prevCameraDistance + (cameraDistance - prevCameraDistance) * partialTicks;
#endif
        
        if (mc->gameSettings->field_22273_E)
        {
            const float camYaw = static_cast<float>(prevCameraYaw + (cameraYaw - prevCameraYaw) * partialTicks);
            const float camPitch = static_cast<float>(prevCameraPitch + (cameraPitch - prevCameraPitch) * partialTicks);
            
            renderTranslate(0.0f, 0.0f, (float)(-camDist));
            renderRotate(camPitch, 1.0f, 0.0f, 0.0f);
            renderRotate(camYaw, 0.0f, 1.0f, 0.0f);
        }
        else
        {
            float entityYaw = entityliving->rotationYaw;
            float entityPitch = entityliving->rotationPitch;
            if (mc->gameSettings->thirdPersonView == 2)
                entityPitch += 180.0f;
            
#if PLATFORM_FLOAT_VERTEX_MATH
            const float offsetX = -MathHelper::sin((entityYaw / 180.0f) * 3.1415927f) *
                                  MathHelper::cos((entityPitch / 180.0f) * 3.1415927f) * camDist;
            const float offsetZ = MathHelper::cos((entityYaw / 180.0f) * 3.1415927f) *
                                  MathHelper::cos((entityPitch / 180.0f) * 3.1415927f) * camDist;
            const float offsetY = -MathHelper::sin((entityPitch / 180.0f) * 3.1415927f) * camDist;
#else
            const double offsetX = (double)(-MathHelper::sin((entityYaw / 180.0f) * 3.1415927f) *
                                             MathHelper::cos((entityPitch / 180.0f) * 3.1415927f)) * camDist;
            const double offsetZ = (double)(MathHelper::cos((entityYaw / 180.0f) * 3.1415927f) *
                                             MathHelper::cos((entityPitch / 180.0f) * 3.1415927f)) * camDist;
            const double offsetY = (double)(-MathHelper::sin((entityPitch / 180.0f) * 3.1415927f)) * camDist;
#endif
            
            // Raycast para evitar paredes en tercera persona
            for (int i = 0; i < 8; i++)
            {
                float offsetXSign = (float)((i & 1) * 2 - 1) * 0.1f;
                float offsetYSign = (float)((i >> 1 & 1) * 2 - 1) * 0.1f;
                float offsetZSign = (float)((i >> 2 & 1) * 2 - 1) * 0.1f;
                
                Vec3D* rayStart = Vec3D::createVector(
                    static_cast<double>(posX + offsetXSign),
                    static_cast<double>(posY + offsetYSign),
                    static_cast<double>(posZ + offsetZSign)
                );

                Vec3D* rayEnd = Vec3D::createVector(
                    static_cast<double>((posX - offsetX) + offsetXSign + offsetZSign),
                    static_cast<double>((posY - offsetY) + offsetYSign),
                    static_cast<double>((posZ - offsetZ) + offsetZSign)  // Nota: Java tiene bug aqui con +f8 dos veces
                );
                
                MovingObjectPosition* mop = mc->theWorld->rayTraceBlocks(rayStart, rayEnd);
                
                if (mop == nullptr)
                {
                    continue;
                }
                
                double hitDist = mop->hitVec->distanceTo(Vec3D::createVector(posX, posY, posZ));
                // rayTraceBlocks() returns a heap MovingObjectPosition (Block::collisionRayTrace
                // does `new`). Java relied on GC; here this third-person-camera loop ran up to 8
                // times per frame and leaked every hit. The hitVec is pool-owned, so only the
                // MovingObjectPosition itself must be freed.
                delete mop;

#if PLATFORM_FLOAT_VERTEX_MATH
                if (static_cast<float>(hitDist) < camDist)
                {
                    camDist = static_cast<float>(hitDist);
                }
#else
                if (hitDist < camDist)
                {
                    camDist = hitDist;
                }
#endif
            }
            
            if (mc->gameSettings->thirdPersonView == 2)
                renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(entityliving->rotationPitch - entityPitch, 1.0f, 0.0f, 0.0f);
            renderRotate(entityliving->rotationYaw - entityYaw, 0.0f, 1.0f, 0.0f);
            renderTranslate(0.0f, 0.0f, (float)(-camDist));
            renderRotate(entityYaw - entityliving->rotationYaw, 0.0f, 1.0f, 0.0f);
            renderRotate(entityPitch - entityliving->rotationPitch, 1.0f, 0.0f, 0.0f);
        }
    }
    else
    {
        // Primera persona normal
        renderTranslate(0.0f, 0.0f, -0.1f);
    }
    
    if (!mc->gameSettings->field_22273_E)
    {
        renderRotate(entityliving->prevRotationPitch + 
                  (entityliving->rotationPitch - entityliving->prevRotationPitch) * partialTicks,
                  1.0f, 0.0f, 0.0f);
        
        renderRotate(entityliving->prevRotationYaw + 
                  (entityliving->rotationYaw - entityliving->prevRotationYaw) * partialTicks + 180.0f,
                  0.0f, 1.0f, 0.0f);
    }
    
    renderTranslate(0.0f, eyeHeight, 0.0f);
    
    // Recalcular posicion para cloudFog
    posX = entityliving->prevPosX + (entityliving->posX - entityliving->prevPosX) * (double)partialTicks;
    posY = (entityliving->prevPosY + (entityliving->posY - entityliving->prevPosY) * (double)partialTicks) - (double)eyeHeight;
    posZ = entityliving->prevPosZ + (entityliving->posZ - entityliving->prevPosZ) * (double)partialTicks;
    
    cloudFog = mc->renderGlobal->isCloudFog(posX, posY, posZ, partialTicks);
}

void EntityRenderer::setupCameraTransform(float partialTicks, int anaglyphPass)
{
    farPlaneDistance = static_cast<float>(Config::getRenderDistanceFine());
    // [WII 16:9] ConsoleAspectRatio calcula la relación de aspecto anamórfica exacta según mc->gameSettings->widescreen
    // para proyectar el mundo cúbico sin estiramiento horizontal en televisores 16:9 con señal EFB 640x480.
#if PLATFORM_FLOAT_VERTEX_MATH
    float projectionAspect = static_cast<float>(ConsoleAspectRatio::getProjectionAspect(
        mc->displayWidth, mc->displayHeight, mc->gameSettings->widescreen));
#else
    double projectionAspect = ConsoleAspectRatio::getProjectionAspect(
        mc->displayWidth, mc->displayHeight, mc->gameSettings->widescreen);
#endif
#if defined(PS2_PLATFORM)
    if (mc->isSplitScreenActive() && mc->thePlayer2 != nullptr)
    {
        const bool verticalSplit = mc->gameSettings != nullptr && mc->gameSettings->splitscreenVertical;
        if (mc->gameSettings->widescreen)
        {
            if (verticalSplit)
                projectionAspect *= 0.5;
            else
                projectionAspect *= 2.0;
        }
    }
#endif
    currentProjectionAspect = static_cast<float>(projectionAspect);
    
    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();
    
    float anaglyphOffset = 0.07f;
    
    if (mc->gameSettings->anaglyph)
    {
        renderTranslate((float)(-(anaglyphPass * 2 - 1)) * anaglyphOffset, 0.0f, 0.0f);
    }
    
    // OptiFine: at least 128 so the sun and moon (100 blocks away) survive short render distances.
#if PLATFORM_XBOX
    const float clipDistance = std::max(farPlaneDistance * 2.0f, 128.0f);
#else
    const float clipDistance = farPlaneDistance * 2.0f;
#endif
    if (cameraZoom != 1.0)
    {
        renderTranslate((float)cameraYawOffset, (float)(-cameraPitchOffset), 0.0f);
        renderScaleDouble(cameraZoom, cameraZoom, 1.0);

        perspectiveGL(getFOVModifier(partialTicks, true),
                      projectionAspect,
                      PLATFORM_NEAR_PLANE, clipDistance);
    }
    else
    {
        perspectiveGL(getFOVModifier(partialTicks, true),
                      projectionAspect,
                      PLATFORM_NEAR_PLANE, clipDistance);
    }
    
    if (mc->playerController != nullptr && mc->playerController->func_35643_e())
        renderScale(1.0f, 2.0f / 3.0f, 1.0f);

    renderMatrixMode(RenderMatrixMode::ModelView);
    renderLoadIdentity();
    
    if (mc->gameSettings->anaglyph)
    {
        renderTranslate((float)(anaglyphPass * 2 - 1) * 0.1f, 0.0f, 0.0f);
    }
    
#if !PLATFORM_SKIP_CAMERA_FX
    hurtCameraEffect(partialTicks);
    
    if (mc->gameSettings->viewBobbing)
    {
        setupViewBobbing(partialTicks);
    }
    
    // Efecto de portal (Nether)
    float portalTime = mc->thePlayer->prevTimeInPortal + 
                       (mc->thePlayer->timeInPortal - mc->thePlayer->prevTimeInPortal) * partialTicks;
    
    if (portalTime > 0.0f)
    {
        float portalScale = 5.0f / (portalTime * portalTime + 5.0f) - portalTime * 0.04f;
        portalScale *= portalScale;
        const float portalRotationSpeed = mc->thePlayer->isPotionActive(Potion::confusion) ? 7.0f : 20.0f;
        
        renderRotate(((float)rendererUpdateCount + partialTicks) * portalRotationSpeed, 0.0f, 1.0f, 1.0f);
        renderScale(1.0f / portalScale, 1.0f, 1.0f);
        renderRotate(-((float)rendererUpdateCount + partialTicks) * portalRotationSpeed, 0.0f, 1.0f, 1.0f);
    }
#endif
    
    orientCamera(partialTicks);

    if (debugViewDirection > 0)
    {
        const int_t direction = debugViewDirection - 1;
        if (direction == 1) renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
        if (direction == 2) renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        if (direction == 3) renderRotate(-90.0f, 0.0f, 1.0f, 0.0f);
        if (direction == 4) renderRotate(90.0f, 1.0f, 0.0f, 0.0f);
        if (direction == 5) renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
    }
}

void EntityRenderer::renderHand(float partialTicks, int anaglyphPass)
{
    if (debugViewDirection > 0)
        return;

    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();

    const float anaglyphOffset = 0.07f;
    if (mc->gameSettings->anaglyph)
    {
        renderTranslate((float)(-(anaglyphPass * 2 - 1)) * anaglyphOffset, 0.0f, 0.0f);
    }

    if (cameraZoom != 1.0)
    {
        renderTranslate((float)cameraYawOffset, (float)(-cameraPitchOffset), 0.0f);
        renderScaleDouble(cameraZoom, cameraZoom, 1.0);
    }

    perspectiveGL(getFOVModifier(partialTicks, false),
                  currentProjectionAspect,
                  PLATFORM_NEAR_PLANE, farPlaneDistance * 2.0f);

    if (mc->playerController != nullptr && mc->playerController->func_35643_e())
        renderScale(1.0f, 2.0f / 3.0f, 1.0f);

    renderMatrixMode(RenderMatrixMode::ModelView);
    renderLoadIdentity();

    if (mc->gameSettings->anaglyph)
    {
        renderTranslate((float)(anaglyphPass * 2 - 1) * 0.1f, 0.0f, 0.0f);
    }

    renderPushMatrix();
    hurtCameraEffect(partialTicks);

    if (mc->gameSettings->viewBobbing)
    {
        setupViewBobbing(partialTicks);
    }

    if (mc->gameSettings->thirdPersonView == 0 &&
        !mc->renderViewEntity->isPlayerSleeping() &&
        !mc->gameSettings->hideGUI &&
        (mc->playerController == nullptr || !mc->playerController->func_35643_e()))
    {
        enableLightmap(partialTicks);
        itemRenderer->renderItemInFirstPerson(partialTicks);
        disableLightmap(partialTicks);
    }

    renderPopMatrix();

    if (mc->gameSettings->thirdPersonView == 0 && !mc->renderViewEntity->isPlayerSleeping())
    {
        itemRenderer->renderOverlays(partialTicks);
        hurtCameraEffect(partialTicks);
    }

    if (mc->gameSettings->viewBobbing)
    {
        setupViewBobbing(partialTicks);
    }
}

#if XBOX_AUTOPILOT
void autotest243Frame();   // xbox/system/XboxAutotest243.cpp
#endif

void EntityRenderer::updateCameraAndRender(float partialTicks)
{
#if XBOX_AUTOPILOT
    autotest243Frame();
#endif
    Profiler::profilingEnabled = Config::isProfilerEnabled();
    PlatformCompat::setSmoothInputThreadPriority(Config::isSmoothInput());

    // OptiFine C6 applies these detail settings continuously so changes remain
    // correct after a world/texture reload as well as after the option click.
    RenderBlocks::fancyGrass = Config::isGrassFancy() || Config::isBetterGrassFancy();
    if (Block::leaves != nullptr)
        Block::leaves->setGraphicsLevel(Config::isTreesFancy());
        if (Block::leaves2 != nullptr) static_cast<BlockLeaves *>(Block::leaves2)->setGraphicsLevel(Config::isTreesFancy());

    World *settingsWorld = mc->theWorld;
    if (settingsWorld != nullptr)
    {
        WorldInfo *worldInfo = settingsWorld->getWorldInfo();
        if (!Config::isWeatherEnabled() && worldInfo != nullptr
#if PLATFORM_PS2 || PLATFORM_XBOX
            // Local weather simulation settings must not clear server rain.
            // Rain/snow and splash visibility have separate rendering options.
            && !settingsWorld->multiplayerWorld
#endif
        )
        {
            worldInfo->setRaining(false);
            worldInfo->setThundering(false);
        }

        // C6 only forces time in local Creative worlds. Multiplayer time remains
        // server authoritative.
        if (!settingsWorld->multiplayerWorld && worldInfo != nullptr && worldInfo->getGameType() == 1)
        {
            const long_t time = worldInfo->getWorldTime();
            const long_t timeOfDay = time % 24000LL;
            if (Config::isTimeDayOnly())
            {
                if (timeOfDay <= 1000LL)
                    worldInfo->setWorldTime(time - timeOfDay + 1001LL);
                else if (timeOfDay >= 11000LL)
                    worldInfo->setWorldTime(time - timeOfDay + 24001LL);
            }
            else if (Config::isTimeNightOnly())
            {
                if (timeOfDay <= 14000LL)
                    worldInfo->setWorldTime(time - timeOfDay + 14001LL);
                else if (timeOfDay >= 22000LL)
                    worldInfo->setWorldTime(time - timeOfDay + 24000LL + 14001LL);
            }
        }
    }

    if (lightmapUpdateNeeded)
    {
        static int_t pocketLightmapPhase = 0;
        const int_t pocketLightmapInterval = PocketOptimizations::lightmapUpdateIntervalFrames();
        const bool pocketLightmapDue = !PocketOptimizations::enabled() ||
            ((pocketLightmapPhase++ % pocketLightmapInterval) == 0);
        if (pocketLightmapDue)
        {
#if PLATFORM_PC_LEGACY && PC_LEGACY_LIGHTMAP_CACHE
            World *lightmapWorld = mc->theWorld;
            if (lightmapWorld != nullptr && lightmapWorld->worldProvider != nullptr &&
                pcLegacyLightmapCache != nullptr &&
                pcLegacyLightmapCache->shouldUpdate(
                    rendererUpdateCount, lightmapWorld->worldProvider,
                    mc->gameSettings->ofBrightness, lightmapWorld->field_27172_i > 0,
                    mc->gameSettings->legacyLook, true))
            {
                updateLightmap();
            }
#else
            updateLightmap();
#if PLATFORM_XBOX
            // This also runs in the main menu, without a world.
            const bool sway = mc->gameSettings->shaders && mc->theWorld != nullptr;
            if (mc->theWorld != nullptr && RenderBlocks::waveTags != sway)
            {
                // Built chunks hold the tags of the old setting.
                RenderBlocks::waveTags = sway;
                mc->renderGlobal->loadRenderers();
            }
            // Turns: 0.17 and 0.26 a second, the pace of the slow sway in Complementary; 0.4 and 0.65
            // looked nervous. A gust makes it stronger and weaker. 2000 ticks are whole turns of the
            // three, so the wrap is unseen.
            const float ticks = static_cast<float>(rendererUpdateCount % 2000) + partialTicks;
            const float gust = 1.0f + 0.25f * MathHelper::sin(ticks * 0.0035f * 6.2831853f);
            renderSetWave(sway, ticks * 0.0085f, ticks * 0.013f,
                          sway ? gust * (1.0f + 0.6f * mc->theWorld->getRainStrength(partialTicks)) : 1.0f);
            if (sway)
            {
                // Same path as the sun quad of RenderGlobal.renderSky: rises at +x, sets at -x. The
                // moon is opposite. Both fade near the horizon so the swap cannot be seen.
                const float turn = mc->theWorld->getCelestialAngle(partialTicks) * 6.2831853f;
                const float height = MathHelper::cos(turn);
                const bool moon = height < -0.05f;
                const float side = moon ? -1.0f : 1.0f;
                const float direction[3] = {-MathHelper::sin(turn) * side, height * side, 0.0f};
                const float fade = std::max(0.0f, std::min(1.0f, (height * side + (moon ? -0.05f : 0.05f)) * 6.0f)) *
                                   (1.0f - mc->theWorld->getRainStrength(partialTicks));
                const float low = std::max(0.0f, 1.0f - height / 0.5f);
                // The glint is worked out per corner of each water face. With the light overhead it falls on
                // the block below the camera and lit that one whole, a white square: fade it when high.
                const float glintFade = fade * (1.0f - 0.85f * std::max(0.0f, std::min(1.0f, (height * side - 0.45f) / 0.4f)));
                const float glint[3] = {(moon ? 0.40f : 1.0f) * glintFade, (moon ? 0.48f : 0.95f - 0.35f * low) * glintFade,
                                        (moon ? 0.62f : 0.80f - 0.55f * low) * glintFade};
                // Last frame's fog colour already carries hour, weather, biome and sunset.
                const float sky[3] = {fogColorRed * 0.75f, fogColorGreen * 0.75f, fogColorBlue * 0.80f};
                renderSetWaveLight(sky, direction, glint);
            }
#endif
#endif
        }
    }

    // OptiFine: si cambio el worldProvider (p.ej. al entrar a un mundo o cambiar de
    // dimension) reaplica el brillo a la nueva tabla lightBrightnessTable.
    World* world = mc->theWorld;
    if (world != nullptr && world->worldProvider != nullptr)
    {
        if (updatedWorldProvider != world->worldProvider)
        {
            updateWorldLightLevels();
            updatedWorldProvider = world->worldProvider;
        }
    }

    bool isActive = lwjgl::Display::isActive();
    
    if (!isActive)
    {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - prevFrameTime).count();
        
        if (elapsed > 500)
        {
            mc->displayInGameMenu();
        }
    }
    else
    {
        prevFrameTime = std::chrono::steady_clock::now();
    }
    
#if PLATFORM_XBOX
    // Split screen: player 2's right stick turns its camera. Outside the
    // block below: that one is player 1's (its focus, its mouse path) and its
    // direct-camera branch is PS2 only, so the Xbox never reached this call.
    XboxSplitScreen::turnCamera(mc);
#endif
    // Manejo de camara/mouse
    if (mc->inGameHasFocus && mc->thePlayer != nullptr)
    {
#if PLATFORM_DIRECT_ANALOG_MOVEMENT
#if PLATFORM_DIRECT_CAMERA_ENABLED
        // Direct-gamepad profiles read pad state directly instead of going through the fake mouse
        // queue. This prevents automatic camera rotation from stale mouse/menu
        // deltas while keeping PC behavior untouched.
        static std::chrono::steady_clock::time_point lastPadCameraTime = std::chrono::steady_clock::now();
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        float cameraDt = std::chrono::duration_cast<std::chrono::duration<float>>(now - lastPadCameraTime).count();
        lastPadCameraTime = now;
        if (cameraDt < 0.0f) cameraDt = 0.0f;
        if (cameraDt > PLATFORM_DIRECT_CAMERA_MAX_DT) cameraDt = PLATFORM_DIRECT_CAMERA_MAX_DT;

        const PlatformGamepadSnapshot pad = platformGamepadSnapshot(0);
        if (pad.connected && !mc->isPlayerScreenActive(0))
        {
            const float rx = pad.rightX;
            const float ry = pad.rightY;
            if (rx != 0.0f || ry != 0.0f)
            {
                float sensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
                float sensitivityCubed = sensitivity * sensitivity * sensitivity * PLATFORM_DIRECT_CAMERA_SCALE;
                // Preserve the previous 60 Hz feel, but do not make the look
                // speed depend on the current rendering frame rate.
                const float frameScale = cameraDt * PLATFORM_DIRECT_CAMERA_REFERENCE_FPS;
                float deltaX = rx * sensitivityCubed * frameScale;
                float deltaY = ry * sensitivityCubed * frameScale;
#if PLATFORM_DIRECT_CAMERA_INVERT_X
                deltaX = -deltaX;
#endif
#if PLATFORM_DIRECT_CAMERA_INVERT_Y
                deltaY = -deltaY;
#endif
                int invertMultiplier = mc->gameSettings->invertMouse ? -1 : 1;
                EntityPlayerSP *p1 = mc->thePlayerOne ? mc->thePlayerOne : mc->thePlayer;
                if (p1 != nullptr)
                    p1->turnEntity(deltaX, deltaY * (float)invertMultiplier);
            }
        }
#if defined(PS2_PLATFORM)
        if (mc->isSplitScreenActive() && mc->thePlayer2 != nullptr)
        {
            const PlatformGamepadSnapshot pad2 = platformGamepadSnapshot(1);
            if (pad2.connected && !mc->isPlayerScreenActive(1))
            {
                const float rx2 = pad2.rightX;
                const float ry2 = pad2.rightY;
                if (rx2 != 0.0f || ry2 != 0.0f)
                {
                    float sensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
                    float sensitivityCubed = sensitivity * sensitivity * sensitivity * PLATFORM_DIRECT_CAMERA_SCALE;
                    const float frameScale = cameraDt * PLATFORM_DIRECT_CAMERA_REFERENCE_FPS;
                    float deltaX = rx2 * sensitivityCubed * frameScale;
                    float deltaY = ry2 * sensitivityCubed * frameScale;
#if PLATFORM_DIRECT_CAMERA_INVERT_X
                    deltaX = -deltaX;
#endif
#if PLATFORM_DIRECT_CAMERA_INVERT_Y
                    deltaY = -deltaY;
#endif
                    int invertMultiplier = mc->gameSettings->invertMouse ? -1 : 1;
                    mc->thePlayer2->turnEntity(deltaX, deltaY * (float)invertMultiplier);
                }
            }
        }
#endif
#if PLATFORM_PS2
        // From erluza 574be913: USB mouse camera look (Ps2UsbInput pushes into
        // lwjgl::Mouse while the right stick uses the direct pad path above).
        if (mc->mouseHelper != nullptr && !mc->isPlayerScreenActive(0))
        {
            mc->mouseHelper->mouseXYChange();
            if (mc->mouseHelper->deltaX != 0 || mc->mouseHelper->deltaY != 0)
            {
                float mouseSensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
                float mouseSensitivityCubed = mouseSensitivity * mouseSensitivity * mouseSensitivity * 8.0f;
                float mouseDeltaX = (float)mc->mouseHelper->deltaX * mouseSensitivityCubed;
                float mouseDeltaY = (float)mc->mouseHelper->deltaY * mouseSensitivityCubed;
                int mouseInvert = mc->gameSettings->invertMouse ? -1 : 1;
                EntityPlayerSP *mousePlayer = mc->thePlayerOne ? mc->thePlayerOne : mc->thePlayer;
                if (mousePlayer != nullptr)
                    mousePlayer->turnEntity(mouseDeltaX, mouseDeltaY * (float)mouseInvert);
            }
        }
#endif
#else
        mc->mouseHelper->mouseXYChange();
        float sensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
        float sensitivityCubed = sensitivity * sensitivity * sensitivity * 8.0f;
        float deltaX = (float)mc->mouseHelper->deltaX * sensitivityCubed;
        float deltaY = (float)mc->mouseHelper->deltaY * sensitivityCubed;
        int invertMultiplier = mc->gameSettings->invertMouse ? -1 : 1;
        mc->thePlayer->turnEntity(deltaX, deltaY * (float)invertMultiplier);
#endif
#else
        mc->mouseHelper->mouseXYChange();
        
        float sensitivity = mc->gameSettings->mouseSensitivity * 0.6f + 0.2f;
        float sensitivityCubed = sensitivity * sensitivity * sensitivity * 8.0f;
        
        float deltaX = (float)mc->mouseHelper->deltaX * sensitivityCubed;
        float deltaY = (float)mc->mouseHelper->deltaY * sensitivityCubed;
        
        int invertMultiplier = mc->gameSettings->invertMouse ? -1 : 1;
        
        if (mc->gameSettings->smoothCamera)
        {
            smoothCamYaw += deltaX;
            smoothCamPitch += deltaY;
            const float framePartial = partialTicks - smoothCamPartialTicks;
            smoothCamPartialTicks = partialTicks;
            deltaX = smoothCamFilterX * framePartial;
            deltaY = smoothCamFilterY * framePartial;
        }
        
        mc->thePlayer->turnEntity(deltaX, deltaY * (float)invertMultiplier);
#endif
    }
    
    if (mc->skipRenderWorld)
    {
        return;
    }
    
    anaglyphEnabled = mc->gameSettings->anaglyph;
    
    ScaledResolution scaledResolution(mc->gameSettings, mc->displayWidth, mc->displayHeight);
    int scaledWidth = scaledResolution.getScaledWidth();
    int scaledHeight = scaledResolution.getScaledHeight();
    
    // Posicion del mouse escalada
    int mouseX, mouseY;
    PlatformCompat::getMouseState(&mouseX, &mouseY);
    int scaledMouseX = (mouseX * scaledWidth) / mc->displayWidth;
    int scaledMouseY = (mouseY * scaledHeight) / mc->displayHeight;
    
    // Caracteres para limitFramerate: 0='\0', 1='x' (120), 2='(' (40)
    char fpsLimitChar = '\0';
    if (mc->gameSettings->limitFramerate == 1)
    {
        fpsLimitChar = 'x';  // ~120 fps
    }
    else if (mc->gameSettings->limitFramerate == 2)
    {
#if PLATFORM_XBOX
        fpsLimitChar = 30;   // 30 FPS: Present waits for every other vblank
#else
        fpsLimitChar = '(';  // ~40 fps
#endif
    }
    // [FIX CRÍTICO WII] Prevenir división por cero si fpsLimitChar es '\0' (0).
    // Si limitFramerate es 0 (ilimitado) o tiene un valor anómalo, establecemos 120L para evitar congelamiento fatal en PowerPC.
    const long limitFps = (fpsLimitChar > '\0') ? static_cast<long>(fpsLimitChar) : 120L;
    
#if PLATFORM_XBOX
    // Xbox: the gamma ramp covers the whole picture, menus and HUD included,
    // as on the console editions; it follows the option every frame.
    renderSetLegacyPresentationGamma(mc->gameSettings != nullptr && mc->gameSettings->legacyLook);
#endif
    if (mc->theWorld != nullptr)
    {
#if PLATFORM_PS2
        renderSetLegacyPresentationGamma(mc->gameSettings != nullptr && mc->gameSettings->legacyLook);
#endif
        int64_t targetTime = 0;
        if (mc->gameSettings->limitFramerate != 0)
        {
            targetTime = field_28133_I + (int64_t)(1000000000LL / limitFps);
        }

#if PLATFORM_XBOX
        xboxGpuProbeArm(mc->currentScreen != nullptr || mc->theWorld->getRainStrength(partialTicks) > 0.0f);
#endif
        if (mc->isSplitScreenActive() && mc->thePlayer2 != nullptr)
        {
            renderSplitScreen(partialTicks, targetTime);
        }
        else
        {
            renderWorld(partialTicks, targetTime);

#if PLATFORM_XBOX
            // Before the Super Secret Settings effect, so it is part of the picture they change.
            if (mc->gameSettings->shaders)
            {
                setupOverlayRendering();
                SunGlare::renderScreen(mc, partialTicks, getFOVModifier(partialTicks, true));
            }
#endif

            // Java 1.7.10 EntityRenderer.updateCameraAndRender: the shader group runs on the
            // world picture, before the HUD. Split screen has no effects (Java has no split view).
            if (shaderIndex != postfx::OFF)
                postfx::apply(shaderIndex, (static_cast<float>(rendererUpdateCount % 20) + partialTicks) / 20.0f);

#if PLATFORM_PS2
            renderSetLegacyPresentationGamma(false);
#endif

            legacyLookApplyWorldGrade(mc);

            // Renderizar GUI
            if (!mc->gameSettings->hideGUI || mc->currentScreen != nullptr)
            {
#if PLATFORM_PROFILE_RENDER_PHASES
                const std::uint32_t cycHud = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
                const PlatformDrawSnapshot hudDrawStart = platformProfileDrawSnapshot();
#endif
                mc->ingameGUI->renderGameOverlay(partialTicks, mc->currentScreen != nullptr,
                                                 scaledMouseX, scaledMouseY);
#if PLATFORM_PROFILE_RENDER_PHASES
                platformProfileRenderPhaseEnd(cycHud, PlatformRenderPhase::Hud);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
                platformProfileDrawCategory(PlatformDrawCategory::Gui, hudDrawStart);
#endif
            }
        }
    }
    else
    {
        // Menu principal / sin mundo
        renderViewport(0, 0, mc->displayWidth, mc->displayHeight);
        renderMatrixMode(RenderMatrixMode::Projection);
        renderLoadIdentity();
        renderMatrixMode(RenderMatrixMode::ModelView);
        renderLoadIdentity();
        
        setupOverlayRendering();
        
        if (mc->gameSettings->limitFramerate == 2 && !PLATFORM_XBOX)
        {
            int64_t sleepTime = (field_28133_I + (int64_t)(1000000000LL / limitFps) - 
                                std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch()).count()) / 1000000LL;
            
            if (sleepTime < 0)
            {
                sleepTime += 10;
            }
            
            if (sleepTime > 0 && sleepTime < 500)
            {
                PlatformCompat::delay((uint32_t)sleepTime);
            }
        }
        
        field_28133_I = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    
    // Renderizar pantalla actual (GUI)
    const bool screensDrawnPerViewport = mc->theWorld != nullptr && mc->isSplitScreenActive() &&
                                         mc->thePlayer2 != nullptr;
    if (mc->currentScreen != nullptr && !screensDrawnPerViewport)
    {
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot screenDrawStart = platformProfileDrawSnapshot();
#endif
#if PLATFORM_GUI_FORCE_DEPTH_DISABLED
        // Native console GUI backends must not inherit depth state from either
        // the world or the Mojang splash. Screens that render 3D items
        // explicitly enable depth around those draws.
        // The depth buffer is still cleared below because renderClear() forces
        // GX Z writes independently of the logical DepthTest state.
        renderDisable(RenderCapability::DepthTest);
#endif
        renderClear(RenderClearMask::Depth);  // 256 = GL_DEPTH_BUFFER_BIT

#if PLATFORM_PS2
        ps2SetMenuPad(mc->isScreenOwnedByPlayer2() ? 1 : 0);
#endif
#if PLATFORM_XBOX
        const bool probeScreen = xboxGpuProbeArmed();
        const double screenBacklogMs = probeScreen ? xboxGpuDrainMs() : 0.0;
        const unsigned long long screenProbeStart = __rdtsc();
#endif
        XBOX_FRAME_SLOT_BEGIN(xboxScreen);
        mc->currentScreen->drawScreen(scaledMouseX, scaledMouseY, partialTicks);
        XBOX_FRAME_SLOT_END(3, xboxScreen);
#if PLATFORM_XBOX
        if (probeScreen)
        {
            xboxGpuDrainMs();
            xboxGpuProbeResult(1, static_cast<double>(__rdtsc() - screenProbeStart) / 733333.0, screenBacklogMs);
        }
#endif


#if PLATFORM_HAS_VIRTUAL_KEYBOARD
        // On-screen keyboard overlay (drawn on top of the focused text screen).
        // Container screens leave the depth test on with item icons at a
        // higher z, which would show through the keyboard.
        if (VirtualKeyboard::instance().isActive())
        {
            renderClear(RenderClearMask::Depth);
            renderDisable(RenderCapability::DepthTest);
            renderDisable(RenderCapability::Lighting);
            renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            VirtualKeyboard::instance().render(mc->fontRenderer,
                mc->currentScreen->width, mc->currentScreen->height);
        }
#endif

        if (mc->currentScreen != nullptr && mc->currentScreen->guiParticles != nullptr)
        {
            mc->currentScreen->guiParticles->renderParticles(partialTicks);
        }
#if PLATFORM_PS2
        ps2SetMenuPad(0);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Gui, screenDrawStart);
#endif
    }
}

void EntityRenderer::renderSplitScreen(float partialTicks, int64_t renderTimeLimitNano)
{
    EntityPlayerSP *entryPlayer = mc->thePlayer;
    EntityLivingBase *entryViewEntity = mc->renderViewEntity;
    EntityPlayerSP *p1 = mc->thePlayerOne ? mc->thePlayerOne : mc->thePlayer;
    EntityPlayerSP *p2 = mc->thePlayer2;
    if (p1 == nullptr || p2 == nullptr)
        return;

    const int fullW = mc->displayWidth;
    const int fullH = mc->displayHeight;
    const bool verticalSplit = mc->gameSettings != nullptr && mc->gameSettings->splitscreenVertical;
    const int viewW = verticalSplit ? (fullW / 2) : fullW;
    const int viewH = verticalSplit ? fullH : (fullH / 2);

    MovingObjectPosition *hr1 = nullptr;

    for (int i = 0; i < 2; ++i)
    {
        EntityPlayerSP *lp = (i == 0) ? p1 : p2;
        mc->thePlayer = lp;
        mc->renderViewEntity = lp;
        mc->displayWidth = viewW;
        mc->displayHeight = viewH;
        viewportOffsetX = verticalSplit ? (i * viewW) : 0;
        viewportOffsetY = verticalSplit ? 0 : (i * viewH);

        if (itemRenderer != nullptr)
            itemRenderer->refreshItem();

        renderViewport(viewportOffsetX, viewportOffsetY, viewW, viewH);

        getMouseOver(partialTicks);
        if (i == 0)
        {
            hr1 = mc->objectMouseOver;
            mc->objectMouseOver = nullptr;
        }
        else
        {
            delete mc->objectMouseOver2;
            mc->objectMouseOver2 = mc->objectMouseOver;
            mc->objectMouseOver = nullptr;
        }

        renderWorld(partialTicks, renderTimeLimitNano);

        if (!mc->gameSettings->hideGUI || mc->currentScreen != nullptr || mc->getPlayerScreen(i) != nullptr)
        {
            setupOverlayRendering();
            ScaledResolution scaledResolution(mc->gameSettings, mc->displayWidth, mc->displayHeight);
            int scaledWidth = scaledResolution.getScaledWidth();
            int scaledHeight = scaledResolution.getScaledHeight();
            int mouseX, mouseY;
            PlatformCompat::getMouseState(&mouseX, &mouseY);
            // Player 1's pointer spans the whole display, as the screen's
            // mouse handler maps it (GuiScreen::handleMouseInput).
            int scaledMouseX = (mouseX * scaledWidth) / fullW;
            int scaledMouseY = (mouseY * scaledHeight) / fullH;
            if (i == 1)
                scaledMouseX = scaledMouseY = -1000;   // player 2 has no pointer

            GuiScreen *pScreen = mc->getPlayerScreen(i);
            const bool hasScreen = (mc->currentScreen != nullptr || pScreen != nullptr);
            mc->ingameGUI->renderGameOverlay(partialTicks, hasScreen,
                                             scaledMouseX, scaledMouseY);

            if (pScreen != nullptr)
            {
#if PLATFORM_GUI_FORCE_DEPTH_DISABLED
                renderDisable(RenderCapability::DepthTest);
#endif
                renderClear(RenderClearMask::Depth);

#if PLATFORM_PS2
                ps2SetMenuPad(i);
#endif
                const int curMouseX = static_cast<int>(mc->getPlayerCursorX(i));
                const int curMouseY = static_cast<int>(mc->getPlayerCursorY(i));
#if PLATFORM_XBOX
                if (i == 1) mc->enterPlayer2Context();
#endif
                pScreen->drawScreen(curMouseX, curMouseY, partialTicks);

                if (pScreen->guiParticles != nullptr)
                {
                    pScreen->guiParticles->renderParticles(partialTicks);
                }
#if PLATFORM_HAS_VIRTUAL_KEYBOARD
                if (VirtualKeyboard::instance().isActive())
                {
                    renderClear(RenderClearMask::Depth);
                    renderDisable(RenderCapability::DepthTest);
                    renderDisable(RenderCapability::Lighting);
                    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
                    VirtualKeyboard::instance().render(mc->fontRenderer,
                        pScreen->width, pScreen->height);
                }
#endif
#if PLATFORM_XBOX
                if (i == 1) mc->leavePlayer2Context();
#endif
            }
        }
    }

#if PLATFORM_PS2
    ps2SetMenuPad(0);
#endif

    viewportOffsetX = 0;
    viewportOffsetY = 0;
    mc->displayWidth = fullW;
    mc->displayHeight = fullH;
    mc->thePlayer = entryPlayer;
    mc->renderViewEntity = entryViewEntity;
    mc->objectMouseOver = hr1;

    renderViewport(0, 0, fullW, fullH);

    // Render 2px black divider bar between player viewports
    setupOverlayRendering();
    ScaledResolution fullResolution(mc->gameSettings, fullW, fullH);
    int guiW = fullResolution.getScaledWidth();
    int guiH = fullResolution.getScaledHeight();
    if (verticalSplit)
    {
        int midX = guiW / 2;
        Gui::drawRect(midX - 1, 0, midX + 1, guiH, 0xFF000000);
    }
    else
    {
        int midY = guiH / 2;
        Gui::drawRect(0, midY - 1, guiW, midY + 1, 0xFF000000);
    }
}

void EntityRenderer::renderWorld(float partialTicks, int64_t renderTimeLimitNano)
{
    renderEnable(RenderCapability::CullFace);
    renderEnable(RenderCapability::DepthTest);
    
    if (mc->renderViewEntity == nullptr)
    {
        mc->renderViewEntity = mc->thePlayer;
    }
    
#if !PLATFORM_SKIP_BLOCK_SELECTION_BOX || PLATFORM_ENABLE_BLOCK_RAYTRACE
    // PS2 still needs rayTrace for placing/breaking blocks and for the crack overlay.
    // Only the visual selection box is optional.
    getMouseOver(partialTicks);
#else
    mc->objectMouseOver = nullptr;
#endif
    
    EntityLivingBase* entityliving = mc->renderViewEntity;
    RenderGlobal* renderglobal = mc->renderGlobal;
    EffectRenderer* effectrenderer = mc->effectRenderer;

#if PLATFORM_XBOX
    // An open container screen (inventory, creative, chest, furnace...) covers
    // the world with a ~80 % dark overlay. Log 16-12 on the console: creative
    // open = 20 ms frames (49 fps), creative + rain = 30 fps with Present
    // waiting on the GPU. Behind it, skip what cannot be seen through the
    // overlay but costs every frame: chunk mesh building (~4 ms; resumes when
    // the screen closes), particles and the rain/snow curtain (its fill is
    // several full-screen blended layers at 720p). The sky, terrain, entities
    // and clouds are still drawn, so the world stays visible behind the GUI.
    const bool worldBehindContainer = mc->currentScreen != nullptr && !mc->isSplitScreenActive() &&
                                      dynamic_cast<GuiContainer*>(mc->currentScreen) != nullptr;
#else
    const bool worldBehindContainer = false;
#endif
    
#if PLATFORM_FLOAT_VERTEX_MATH
    const float renderPosX = static_cast<float>(entityliving->lastTickPosX) +
        (static_cast<float>(entityliving->posX) - static_cast<float>(entityliving->lastTickPosX)) * partialTicks;
    const float renderPosY = static_cast<float>(entityliving->lastTickPosY) +
        (static_cast<float>(entityliving->posY) - static_cast<float>(entityliving->lastTickPosY)) * partialTicks;
    const float renderPosZ = static_cast<float>(entityliving->lastTickPosZ) +
        (static_cast<float>(entityliving->posZ) - static_cast<float>(entityliving->lastTickPosZ)) * partialTicks;
#else
    const double renderPosX = entityliving->lastTickPosX + (entityliving->posX - entityliving->lastTickPosX) * (double)partialTicks;
    const double renderPosY = entityliving->lastTickPosY + (entityliving->posY - entityliving->lastTickPosY) * (double)partialTicks;
    const double renderPosZ = entityliving->lastTickPosZ + (entityliving->posZ - entityliving->lastTickPosZ) * (double)partialTicks;
#endif
    
    IChunkProvider* chunkProvider = mc->theWorld->getIChunkProvider();
    
    int chunkX = JavaArithmetic::intShr(MathHelper::floor_double(renderPosX), 4);
    int chunkZ = JavaArithmetic::intShr(MathHelper::floor_double(renderPosZ), 4);
    if (ChunkProviderLoadOrGenerate* chunkLoadOrGen = dynamic_cast<ChunkProviderLoadOrGenerate*>(chunkProvider))
    {
        chunkLoadOrGen->setChunkLoadRadiusFromRenderDistance(mc->gameSettings->renderDistance);
        chunkLoadOrGen->setCurrentChunkOver(chunkX, chunkZ);
    }
    else if (ChunkProvider* chunkProviderMap = dynamic_cast<ChunkProvider*>(chunkProvider))
    {
        chunkProviderMap->setChunkLoadRadiusFromRenderDistance(mc->gameSettings->renderDistance);
        chunkProviderMap->setCurrentChunkOver(chunkX, chunkZ);
#if PLATFORM_ASYNC_CHUNK_GENERATION
        // Timed apart: publishing a chunk also decorates up to four of them, and
        // since it runs inside the render pass the console log showed 40-90 ms of
        // "render" that no listed section explained (26-12).
        XBOX_FRAME_SLOT_BEGIN(xboxChunkPublish);
        chunkProviderMap->serviceAsyncChunkStreaming();
        XBOX_FRAME_SLOT_END(8, xboxChunkPublish);
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
        XBOX_FRAME_SLOT_BEGIN(xboxFrameGeneration);
        chunkProviderMap->serviceFrameGeneration();
        XBOX_FRAME_SLOT_END(9, xboxFrameGeneration);
#endif
    }
#if PLATFORM_ENABLE_CHUNK_PREFETCH
    prefetchNearbyChunks(chunkProvider, chunkX, chunkZ, mc->gameSettings->renderDistance,
                         entityliving->motionX, entityliving->motionZ);
#endif
    
    // Loop para anaglifo (0 = ojo izquierdo, 1 = ojo derecho)
    for (int eye = 0; eye < 2; eye++)
    {
        if (mc->gameSettings->anaglyph)
        {
            anaglyphField = eye;
            
            if (anaglyphField == 0)
            {
                renderColorMask(false, true, true, false);
            }
            else
            {
                renderColorMask(true, false, false, false);
            }
        }
        
        renderViewport(viewportOffsetX, viewportOffsetY, mc->displayWidth, mc->displayHeight);
        
        updateFogColor(partialTicks);


        renderClear(RenderClearMask::Color | RenderClearMask::Depth);  // 16640
        
        renderEnable(RenderCapability::CullFace);
        setupCameraTransform(partialTicks, eye);
        ActiveRenderInfo::updateRenderInfo(mc->thePlayer, mc->gameSettings->thirdPersonView == 2);
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
        renderTerrainCaptureCamera();
#endif
        
        ClippingHelperImpl::getInstance();
        
#if PLATFORM_XBOX
        // OptiFine: the sky follows its own options, not the render distance.
        if (Config::isSkyEnabled() || Config::isSunMoonEnabled() || Config::isStarsEnabled())
#else
        if (mc->gameSettings->renderDistance < 2)
#endif
        {
            setupFog(-1, partialTicks);
#if PLATFORM_PROFILE_RENDER_PHASES
            const std::uint32_t cycSky = platformProfileRenderPhaseBegin();
#endif
            renderglobal->renderSky(partialTicks);
#if PLATFORM_PROFILE_RENDER_PHASES
            platformProfileRenderPhaseEnd(cycSky, PlatformRenderPhase::Sky);
#endif
        }
        
        renderEnable(RenderCapability::Fog);
        setupFog(1, partialTicks);
        
        if (mc->gameSettings->ambientOcclusion)
        {
            renderShadeModel(RenderShadeModel::Smooth);
        }
        
        // Frustum culling
        Frustrum frustrum;
        frustrum.setPosition(renderPosX, renderPosY, renderPosZ);
        
#if PLATFORM_PROFILE_RENDER_PHASES
        const std::uint32_t cycFrustum = platformProfileRenderPhaseBegin();
#endif
        mc->renderGlobal->clipRenderersByFrustrum(&frustrum, partialTicks);
#if PLATFORM_PROFILE_RENDER_PHASES
        platformProfileRenderPhaseEnd(cycFrustum, PlatformRenderPhase::Frustum);
#endif

        // Actualizar renderers (construccion de chunks)
        if (eye == 0 && !worldBehindContainer)
        {
#if PLATFORM_MESH_BUDGET
            // One renderer budget step per rendered frame. The vanilla
            // time-limit loop below calls updateRenderers repeatedly within the
            // same frame, which defeats a per-call budget completely: the budget
            // bounds one call, the loop just makes the call again until the same
            // total work is done, and chunk loading is the same large hitch it
            // was with the meter reading "6 ms" every time.
            //
            // This is why PLATFORM_MESH_BUDGET gates both halves. Turning on the
            // budget without turning off this loop measures beautifully and
            // changes nothing the player can feel.
#if PLATFORM_PROFILE_RENDER_PHASES
            const std::uint32_t cycBuild = platformProfileRenderPhaseBegin();
#endif
            mc->renderGlobal->updateRenderers(entityliving, false);
#if PLATFORM_PROFILE_RENDER_PHASES
            platformProfileRenderPhaseEnd(cycBuild, PlatformRenderPhase::Build);
#endif
#else
#if PLATFORM_PROFILE_RENDER_PHASES
            const std::uint32_t cycBuild = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_XBOX
            // With a frame cap the vanilla loop rebuilds chunks until the frame
            // deadline, and everything drawn after it then misses the vblank
            // (30 FPS became 25). Give it a fixed slice of the frame instead.
            if (renderTimeLimitNano != 0)
            {
                const int64_t sliceEnd = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count() + 5000000LL;
                if (renderTimeLimitNano > sliceEnd)
                    renderTimeLimitNano = sliceEnd;
            }
#endif
            int64_t timeLeft;
            do
            {
                if (mc->renderGlobal->updateRenderers(entityliving, false) || renderTimeLimitNano == 0)
                {
                    break;
                }
                
                timeLeft = renderTimeLimitNano - std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
            }
            while (timeLeft >= 0 && timeLeft <= 1000000000LL);  // 0x3b9aca00
#if PLATFORM_PROFILE_RENDER_PHASES
            platformProfileRenderPhaseEnd(cycBuild, PlatformRenderPhase::Build);
#endif
#endif
        }
        
        // Renderizar solidos (paso 0)
        setupFog(0, partialTicks);
        // The Wii native terrain pass reads the tracked fog state like every
        // other renderer instead of forcing fog off, so both paths enable it
        // here rather than only in the fallback below.
        renderEnable(RenderCapability::Fog);
        const int terrainTexture = mc->renderEngine->getTexture("/terrain.png");
        const bool terrainOpaquePass = renderTerrainBeginPass(terrainTexture, RenderTerrainPass::Opaque);
        
        RenderHelper::disableStandardItemLighting();
#if PLATFORM_PROFILE_RENDER_PHASES
        const std::uint32_t cycPass0 = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot opaqueDrawStart = platformProfileDrawSnapshot();
#endif
        renderglobal->sortAndRender(entityliving, 0, partialTicks);
        if (terrainOpaquePass)
            renderTerrainEndPass(RenderTerrainPass::Opaque);
#if PLATFORM_PROFILE_RENDER_PHASES
        platformProfileRenderPhaseEnd(cycPass0, PlatformRenderPhase::Opaque);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Terrain, opaqueDrawStart);
#endif

        renderShadeModel(RenderShadeModel::Flat);
        RenderHelper::enableStandardItemLighting();
        
        // Entidades
#if PLATFORM_PROFILE_RENDER_PHASES
        const std::uint32_t cycEnts = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot entitiesDrawStart = platformProfileDrawSnapshot();
#endif
#if !PLATFORM_SKIP_WORLD_ENTITIES
        renderglobal->renderEntities(entityliving->getPosition(partialTicks), &frustrum, partialTicks);
#else
        // Low-cost profiles may skip ordinary world entities, but keep the
        // camera/player entity in third person so F5 remains usable.
        if (mc->gameSettings->thirdPersonView)
            renderglobal->renderEntities(entityliving->getPosition(partialTicks), &frustrum, partialTicks);
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
        platformProfileRenderPhaseEnd(cycEnts, PlatformRenderPhase::Entities);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Entities, entitiesDrawStart);
#endif
        
        // Efectos (particulas de destruccion de bloques, etc.)
#if !PLATFORM_SKIP_WORLD_PARTICLES
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot particlesDrawStart = platformProfileDrawSnapshot();
#endif
        enableLightmap(partialTicks);
        XBOX_FRAME_SLOT_BEGIN(xboxLitParticles);
        if (!worldBehindContainer)
            effectrenderer->renderLitParticles(entityliving, partialTicks);
        XBOX_FRAME_SLOT_END(0, xboxLitParticles);
#endif
        
        RenderHelper::disableStandardItemLighting();
        
        setupFog(0, partialTicks);
        
        // Particulas
#if !PLATFORM_SKIP_WORLD_PARTICLES
        XBOX_FRAME_SLOT_BEGIN(xboxParticles);
        if (!worldBehindContainer)
            effectrenderer->renderParticles(entityliving, partialTicks);
        XBOX_FRAME_SLOT_END(0, xboxParticles);
        disableLightmap(partialTicks);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Particles, particlesDrawStart);
#endif
#endif
        
        // Seleccion de bloque bajo agua
#if !PLATFORM_SKIP_BLOCK_SELECTION_BOX || PLATFORM_ENABLE_BLOCK_BREAK_OVERLAY
        if (mc->objectMouseOver != nullptr && 
            entityliving->isInsideOfMaterial(Material::water) && 
            entityliving->isPlayer())
        {
            EntityPlayer* entityplayer = static_cast<EntityPlayer*>(entityliving);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            const PlatformDrawSnapshot selectionDrawStart = platformProfileDrawSnapshot();
#endif
            
            renderDisable(RenderCapability::AlphaTest);
            renderglobal->drawBlockBreaking(entityplayer, mc->objectMouseOver, 0, 
                                           entityplayer->inventory->getCurrentItem(), partialTicks);
#if !PLATFORM_SKIP_BLOCK_SELECTION_BOX
            if (!XRayMode::active() || mc->objectMouseOver->typeOfHit != EnumMovingObjectType::TILE ||
                (mc->theWorld != nullptr && XRayMode::isVisibleBlock(mc->theWorld->getBlockId(mc->objectMouseOver->blockX, mc->objectMouseOver->blockY, mc->objectMouseOver->blockZ))))
            renderglobal->drawSelectionBox(entityplayer, mc->objectMouseOver, 0,
                                          entityplayer->inventory->getCurrentItem(), partialTicks);
#endif
            renderEnable(RenderCapability::AlphaTest);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            platformProfileDrawCategory(PlatformDrawCategory::Selection, selectionDrawStart);
#endif
        }
#endif
        
        // Renderizar transparentes (paso 1)
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot translucentDrawStart = platformProfileDrawSnapshot();
#endif
#if !PLATFORM_SIMPLE_TRANSPARENT_TERRAIN
#if !PLATFORM_NATIVE_TERRAIN_PIPELINE
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
#endif
        setupFog(0, partialTicks);
#if !PLATFORM_NATIVE_TERRAIN_PIPELINE
        renderEnable(RenderCapability::Blend);
        renderDisable(RenderCapability::CullFace);
#endif
        mc->renderEngine->bindTexture(mc->renderEngine->getTexture("/terrain.png"));
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
        bool nativeTransparentUsedFallback = false;
#endif
        
        if (Config::isWaterFancy())
        {
            if (mc->gameSettings->ambientOcclusion)
            {
                renderShadeModel(RenderShadeModel::Smooth);
            }
            
            // Renderizar a color de ataque para transparencias (depth peeling simple)
#if !PLATFORM_NATIVE_TERRAIN_PIPELINE
            renderColorMask(false, false, false, false);
#endif
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
            const bool nativeTransparentDepthPass = renderTerrainBeginPass(terrainTexture, RenderTerrainPass::TranslucentDepth);
            if (!nativeTransparentDepthPass)
            {
                nativeTransparentUsedFallback = true;
                renderEnable(RenderCapability::Fog);
                renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
                renderEnable(RenderCapability::Blend);
                renderDisable(RenderCapability::CullFace);
                renderColorMask(false, false, false, false);
            }
#endif
            int transparentCount = renderglobal->sortAndRender(entityliving, 1, partialTicks);
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
            if (nativeTransparentDepthPass)
                renderTerrainEndPass(RenderTerrainPass::Translucent);
#endif
            
#if !PLATFORM_NATIVE_TERRAIN_PIPELINE
            if (mc->gameSettings->anaglyph)
            {
                if (anaglyphField == 0)
                {
                    renderColorMask(false, true, true, true);
                }
                else
                {
                    renderColorMask(true, false, false, true);
                }
            }
            else
            {
                renderColorMask(true, true, true, true);
            }
#endif
            
            if (transparentCount > 0)
            {
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
                const bool nativeTransparentColorPass = renderTerrainBeginPass(terrainTexture, RenderTerrainPass::TranslucentColor);
                if (!nativeTransparentColorPass)
                {
                    nativeTransparentUsedFallback = true;
                    renderEnable(RenderCapability::Fog);
                    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
                    renderEnable(RenderCapability::Blend);
                    renderDisable(RenderCapability::CullFace);
                    renderColorMask(true, true, true, true);
                }
#endif
#if !PLATFORM_PS2
                renderglobal->renderAllRenderLists(1, partialTicks);
#endif
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
                if (nativeTransparentColorPass)
                    renderTerrainEndPass(RenderTerrainPass::Translucent);
#endif
            }
            
            renderShadeModel(RenderShadeModel::Flat);
        }
        else
        {
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
            const bool nativeTransparentPass = renderTerrainBeginPass(terrainTexture, RenderTerrainPass::TranslucentColor);
            if (!nativeTransparentPass)
            {
                nativeTransparentUsedFallback = true;
                renderEnable(RenderCapability::Fog);
                renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
                renderEnable(RenderCapability::Blend);
                renderDisable(RenderCapability::CullFace);
            }
#endif
            renderglobal->sortAndRender(entityliving, 1, partialTicks);
#if PLATFORM_NATIVE_TERRAIN_PIPELINE
            if (nativeTransparentPass)
                renderTerrainEndPass(RenderTerrainPass::Translucent);
#endif
        }
        
#if !PLATFORM_NATIVE_TERRAIN_PIPELINE
        renderDepthMask(true);
        renderEnable(RenderCapability::CullFace);
        renderDisable(RenderCapability::Blend);
#elif PLATFORM_NATIVE_TERRAIN_PIPELINE
        if (nativeTransparentUsedFallback)
        {
            renderDepthMask(true);
            renderEnable(RenderCapability::CullFace);
            renderDisable(RenderCapability::Blend);
            renderColorMask(true, true, true, true);
        }
#endif
#else
        // PS2: simple transparent pass (water, ice, glass, portals). No depth
        // peeling or color-mask tricks like the PC path above -- just alpha-blend
        // the captured pass-1 geometry over the opaque terrain. Gated by the
        // PLATFORM_SKIP_TRANSPARENT_WORLD_PASS tuning flag.
#if !PLATFORM_SKIP_TRANSPARENT_WORLD_PASS
        setupFog(0, partialTicks);
        // Texture binding, fixed-factor alpha blend, depth-write disable and
        // cull disable are PS2 terrain-pipeline state now. Keeping them out of
        // the public GL API makes pass 1 use the same native setup as pass 0 and
        // avoids translating a known fixed state every frame.
		renderTerrainBeginPass(terrainTexture, RenderTerrainPass::Translucent);
		const std::uint32_t cycPass1 = platformProfileRenderPhaseBegin();
		renderglobal->sortAndRender(entityliving, 1, partialTicks);
		renderTerrainEndPass(RenderTerrainPass::Translucent);
		platformProfileRenderPhaseEnd(cycPass1, PlatformRenderPhase::Translucent);
#endif
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Terrain, translucentDrawStart);
#endif

        // Seleccion de bloque (fuera de agua)
#if !PLATFORM_SKIP_BLOCK_SELECTION_BOX || PLATFORM_ENABLE_BLOCK_BREAK_OVERLAY
        if (cameraZoom == 1.0 && 
            entityliving->isPlayer() &&
            mc->objectMouseOver != nullptr &&
            !entityliving->isInsideOfMaterial(Material::water))
        {
            EntityPlayer* entityplayer1 = (EntityPlayer*)entityliving;
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            const PlatformDrawSnapshot selectionDrawStart2 = platformProfileDrawSnapshot();
#endif
            
            renderDisable(RenderCapability::AlphaTest);
            renderglobal->drawBlockBreaking(entityplayer1, mc->objectMouseOver, 0,
                                           entityplayer1->inventory->getCurrentItem(), partialTicks);
#if !PLATFORM_SKIP_BLOCK_SELECTION_BOX
            if (!XRayMode::active() || mc->objectMouseOver->typeOfHit != EnumMovingObjectType::TILE ||
                (mc->theWorld != nullptr && XRayMode::isVisibleBlock(mc->theWorld->getBlockId(mc->objectMouseOver->blockX, mc->objectMouseOver->blockY, mc->objectMouseOver->blockZ))))
            renderglobal->drawSelectionBox(entityplayer1, mc->objectMouseOver, 0,
                                          entityplayer1->inventory->getCurrentItem(), partialTicks);
#endif
            renderEnable(RenderCapability::AlphaTest);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            platformProfileDrawCategory(PlatformDrawCategory::Selection, selectionDrawStart2);
#endif
        }
#endif
        renderglobal->drawOthersBlockDamage(entityliving, partialTicks);
        
        // Lluvia y nieve
#if !PLATFORM_SKIP_RAIN_SNOW
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot weatherDrawStart = platformProfileDrawSnapshot();
#endif
        if (AdminHooks::g_any)
            AdminHooks::renderWorldOverlay(partialTicks);
#if PLATFORM_XBOX
        // GPU probe frame: drain before and after so the gap is the curtain's real
        // CPU+GPU cost (its CPU side alone is ~0.4 ms; the fill is what hurts).
        const bool probeWeather = !worldBehindContainer && xboxGpuProbeArmed() && mc->theWorld->getRainStrength(partialTicks) > 0.0f;
        const double weatherBacklogMs = probeWeather ? xboxGpuDrainMs() : 0.0;
        const unsigned long long weatherProbeStart = __rdtsc();
#endif
        XBOX_FRAME_SLOT_BEGIN(xboxWeather);
        if (!worldBehindContainer)
            renderRainSnow(partialTicks);
        XBOX_FRAME_SLOT_END(1, xboxWeather);
#if PLATFORM_XBOX
        if (probeWeather)
        {
            xboxGpuDrainMs();
            xboxGpuProbeResult(0, static_cast<double>(__rdtsc() - weatherProbeStart) / 733333.0, weatherBacklogMs);
        }
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Weather, weatherDrawStart);
#endif
#endif
        
        // Niebla para nubes
        renderDisable(RenderCapability::Fog);
        setupFog(0, partialTicks);
#if PLATFORM_XBOX
        // Fog really applies on the Xbox now: with the console's short distances the terrain fog
        // swallowed the clouds, so they fade between the render distance and the clip plane.
        if (!mc->renderViewEntity->isPotionActive(Potion::blindness) &&
            !mc->renderViewEntity->isInsideOfMaterial(Material::water) &&
            !mc->renderViewEntity->isInsideOfMaterial(Material::lava))
        {
            renderFogf(RenderFogParameter::Start, farPlaneDistance);
            renderFogf(RenderFogParameter::End, std::max(farPlaneDistance * 2.0f, 128.0f));
            // User 16-12: clouds turned black at some camera positions. The world
            // fog colour is scaled by the light at the camera (fogColor1: under
            // trees, by a wall, in a hole) and goes near black in the shade, worse
            // with rain. Java never shows this because it skips clouds at the Short
            // and Tiny distances the console plays at; here they are drawn and fade
            // into that fog. Fade them into the sky/weather colour instead.
            renderFogColor(cloudFogColor);
        }
#endif
        renderEnable(RenderCapability::Fog);
#if !PLATFORM_SKIP_CLOUDS
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const PlatformDrawSnapshot cloudsDrawStart = platformProfileDrawSnapshot();
#endif
        XBOX_FRAME_SLOT_BEGIN(xboxClouds);
        renderglobal->renderClouds(partialTicks);
        XBOX_FRAME_SLOT_END(2, xboxClouds);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileDrawCategory(PlatformDrawCategory::Clouds, cloudsDrawStart);
#endif
#endif
        
        renderDisable(RenderCapability::Fog);
        setupFog(1, partialTicks);
        
        // Renderizar mano y overlays
        if (cameraZoom == 1.0)
        {
            renderClear(RenderClearMask::Depth);  // 256
#if !PLATFORM_SKIP_HAND_RENDER
#if PLATFORM_PROFILE_RENDER_PHASES
            const std::uint32_t cycHand = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            const PlatformDrawSnapshot handDrawStart = platformProfileDrawSnapshot();
#endif
            renderHand(partialTicks, eye);
#if PLATFORM_PROFILE_RENDER_PHASES
            platformProfileRenderPhaseEnd(cycHand, PlatformRenderPhase::Hand);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            platformProfileDrawCategory(PlatformDrawCategory::Hand, handDrawStart);
#endif
#endif
        }
        
        if (!mc->gameSettings->anaglyph)
        {
            return;
        }
    }
    
    // Restaurar color mask
    renderColorMask(true, true, true, false);
}

void EntityRenderer::addRainParticles()
{
    if (AdminHooks::on(AdminHooks::NoRender))
        return;
    // Weather OFF in local worlds cuts all splash allocations and sound probes.
    if (!Config::isWeatherEnabled() && !mc->theWorld->multiplayerWorld)
        return;
    float rainStrength = mc->theWorld->getRainStrength(1.0f);
#if PLATFORM_PS2 || PLATFORM_XBOX
    const float soundStrength = rainStrength;
#endif
    if (!Config::isRainFancy())
        rainStrength /= 2.0f;

    if (rainStrength == 0.0f)
        return;
#if !PLATFORM_PS2 && !PLATFORM_XBOX
    if (!Config::isRainSplash())
        return;
#endif

    random.setSeed(static_cast<long_t>(rendererUpdateCount) * 312987231LL);

    EntityLivingBase* entity = mc->renderViewEntity;
    World* world = mc->theWorld;
    const int_t centerX = MathHelper::floor_double(entity->posX);
    const int_t centerY = MathHelper::floor_double(entity->posY);
    const int_t centerZ = MathHelper::floor_double(entity->posZ);
    int_t range = 10;
    if (PocketOptimizations::enabled())
        range = PocketOptimizations::rainSplashRange(range);
    double soundX = 0.0;
    double soundY = 0.0;
    double soundZ = 0.0;
    int_t rainParticleCount = 0;
    int_t particleCount = static_cast<int_t>(100.0f * rainStrength * rainStrength);
#if PLATFORM_PS2
    // Bound allocations before applying the user's particle setting.
    // Ambient sound sampling below has its own small, allocation-free budget.
    if (particleCount > PS2_RAIN_SPLASH_PARTICLES_PER_TICK)
        particleCount = PS2_RAIN_SPLASH_PARTICLES_PER_TICK;
#elif PLATFORM_XBOX
    // User 27-11 (rebote 136.1): thunder still dipped FPS at 28 splashes/tick.
    // Capping to 16/tick (with EntityRainFX's 3x splash lifetime) keeps rich
    // ground splashes while halving per-tick splash allocations and collision checks.
    //
    // User 28-11: aun con lluvia simple baja FPS. Durante tormenta (thunder>0.1)
    // el cielo esta oscuro y los splashes se ven menos; capamos a 8/tick y
    // reducimos range a 6 para reducir misses de bioma y lookups del mundo.
    if (particleCount > 16)
        particleCount = 16;
    const float thunderStrength = mc->theWorld->getThunderStrength(1.0f);
    if (thunderStrength > 0.1f)
    {
        if (particleCount > 8)
            particleCount = 8;
        range = 6;
    }
#endif

    if (mc->gameSettings->particleSetting == 1)
        particleCount >>= 1;
    else if (mc->gameSettings->particleSetting == 2)
        particleCount = 0;

    if (PocketOptimizations::enabled())
        particleCount = PocketOptimizations::rainSplashParticleCount(particleCount);

#if PLATFORM_PS2 || PLATFORM_XBOX
    if (!Config::isRainSplash())
        particleCount = 0;
    // Minimal particles/splashes-off must not mute weather. Two surface probes
    // per tick suffice for ambience and do not allocate particles themselves.
    const int_t sampleCount = std::max(particleCount, 2);
#else
    const int_t sampleCount = particleCount;
#endif
    for (int_t i = 0; i < sampleCount; ++i)
    {
        const int_t x = random.nextIntOffset(centerX, range);
        const int_t z = random.nextIntOffset(centerZ, range);
        const int_t precipitationY = world->getPrecipitationHeight(x, z);
        const int_t blockIdBelow = world->getBlockId(x, precipitationY - 1, z);
        BiomeGenBase* biome = world->getBiomeGenForCoords(x, z);

        if (precipitationY > centerY + range || precipitationY < centerY - range ||
            biome == nullptr || !biome->canSpawnLightningBolt() ||
            // 1.7.10 EntityRenderer.java:1155: temperature at the drop's height, splash only if >= 0.15.
            Decorate1710::temperatureAt(biome->biomeID, x, precipitationY, z) < 0.15f)
        {
            continue;
        }

        const float offsetX = random.nextFloat();
        const float offsetZ = random.nextFloat();
        if (blockIdBelow <= 0 || blockIdBelow >= Block::BLOCK_REGISTRY_SIZE)
            continue;

        Block* blockBelow = Block::blocksList[blockIdBelow];
        if (blockBelow == nullptr)
            continue;

        const double particleY = static_cast<double>(static_cast<float>(precipitationY) + 0.1f) - blockBelow->minY;
        if (blockBelow->blockMaterial == Material::lava)
        {
#if PLATFORM_PS2 || PLATFORM_XBOX
            if (i < particleCount)
#endif
            mc->effectRenderer->addEffect(new EntitySmokeFX(
                world, static_cast<double>(static_cast<float>(x) + offsetX), particleY,
                static_cast<double>(static_cast<float>(z) + offsetZ), 0.0, 0.0, 0.0));
        }
        else
        {
            ++rainParticleCount;
            if (random.nextInt(rainParticleCount) == 0)
            {
                soundX = static_cast<double>(static_cast<float>(x) + offsetX);
                soundY = particleY;
                soundZ = static_cast<double>(static_cast<float>(z) + offsetZ);
            }

#if PLATFORM_PS2 || PLATFORM_XBOX
            if (i < particleCount)
#endif
            mc->effectRenderer->addEffect(new EntityRainFX(
                world, static_cast<double>(static_cast<float>(x) + offsetX), particleY,
                static_cast<double>(static_cast<float>(z) + offsetZ)));
        }
    }

    if (rainParticleCount > 0 && random.nextInt(3) < rainSoundCounter++)
    {
        rainSoundCounter = 0;
#if PLATFORM_PS2 || PLATFORM_XBOX
        const float soundGain = soundStrength;
#else
        const float soundGain = 1.0f;
#endif
        if (soundY > entity->posY + 1.0 &&
            world->getPrecipitationHeight(MathHelper::floor_double(entity->posX),
                                          MathHelper::floor_double(entity->posZ)) >
                MathHelper::floor_double(entity->posY))
        {
            world->playSoundEffect(soundX, soundY, soundZ, "ambient.weather.rain", 0.1f * soundGain, 0.5f);
        }
        else
        {
            world->playSoundEffect(soundX, soundY, soundZ, "ambient.weather.rain", 0.2f * soundGain, 1.0f);
        }
    }
}

void EntityRenderer::renderRainSnow(float partialTicks)
{
    if (AdminHooks::on(AdminHooks::NoRender))
        return;
    if (!Config::isWeatherEnabled() && !mc->theWorld->multiplayerWorld)
        return;
    const float rainStrength = mc->theWorld->getRainStrength(partialTicks);
#if PLATFORM_PS2 && MC_LOG_LEVEL >= 2
    static unsigned int weatherFrames = 0;
    const bool reportWeather = ++weatherFrames >= 120;
    int weatherColumns = 0;
    if (reportWeather)
    {
        weatherFrames = 0;
        MC_LOG_DEBUG("ps2.weather", "rain=%.3f rainOff=%d splashes=%d particles=%d multiplayer=%d\n",
            (double)rainStrength, Config::isRainOff() ? 1 : 0, Config::isRainSplash() ? 1 : 0,
            (int)mc->gameSettings->particleSetting, mc->theWorld->multiplayerWorld ? 1 : 0);
    }
#endif
#ifdef PS2_OPTIMIZATION_VALIDATION
    int validationWeatherCandidates = 0;
    int validationRainColumns = 0;
    int validationSnowColumns = 0;
    int validationWeatherTextureSwitches = 0;
    const auto validationReportWeather = [&]()
    {
        Ps2OptimizationValidation::weatherFrame(rainStrength, validationWeatherCandidates,
            validationRainColumns, validationSnowColumns, validationWeatherTextureSwitches);
    };
#endif
    if (rainStrength <= 0.0f)
    {
#ifdef PS2_OPTIMIZATION_VALIDATION
        validationReportWeather();
#endif
        return;
    }

    if (Config::isRainOff())
    {
#ifdef PS2_OPTIMIZATION_VALIDATION
        validationReportWeather();
#endif
        return;
    }

    enableLightmap(static_cast<double>(partialTicks));

    if (!rainCoordsInitialized)
    {
        for (int_t z = 0; z < 32; ++z)
        {
            for (int_t x = 0; x < 32; ++x)
            {
                const float dx = static_cast<float>(x - 16);
                const float dz = static_cast<float>(z - 16);
                const float length = MathHelper::sqrt_float(dx * dx + dz * dz);
                const int_t index = z << 5 | x;
#if PLATFORM_PS2 || PLATFORM_XBOX
                // The camera column has dx=dz=0. Never submit NaN vertices to
                // console-GPU clipping: they can become screen-spanning primitives.
                rainXCoords[index] = length > 0.0f ? -dz / length : 1.0f;
                rainYCoords[index] = length > 0.0f ? dx / length : 0.0f;
#else
                rainXCoords[index] = -dz / length;
                rainYCoords[index] = dx / length;
#endif
            }
        }
        rainCoordsInitialized = true;
    }

    EntityLivingBase* entity = mc->renderViewEntity;
    World* world = mc->theWorld;
    const int_t centerX = MathHelper::floor_double(entity->posX);
    const int_t centerY = MathHelper::floor_double(entity->posY);
    const int_t centerZ = MathHelper::floor_double(entity->posZ);
    Tessellator* tessellator = &Tessellator::instance;

    renderDisable(RenderCapability::CullFace);
    renderNormal3f(0.0f, 1.0f, 0.0f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderAlphaFunc(RenderCompare::Greater, 0.01f);
#if PLATFORM_PS2 || PLATFORM_XBOX
    // Test against terrain, but do not let translucent curtains occlude one
    // another as columns change order around the moving camera (also saves
    // Z-buffer writes on NV2A and skips an unused snow.png bind before rain).
    renderDepthMask(false);
#else
    renderBindTexture(mc->renderEngine->getTexture("/environment/snow.png"));
#endif

#if PLATFORM_FLOAT_VERTEX_MATH
    const float renderPosX = static_cast<float>(entity->lastTickPosX) +
        (static_cast<float>(entity->posX) - static_cast<float>(entity->lastTickPosX)) * partialTicks;
    const float renderPosY = static_cast<float>(entity->lastTickPosY) +
        (static_cast<float>(entity->posY) - static_cast<float>(entity->lastTickPosY)) * partialTicks;
    const float renderPosZ = static_cast<float>(entity->lastTickPosZ) +
        (static_cast<float>(entity->posZ) - static_cast<float>(entity->lastTickPosZ)) * partialTicks;
#else
    const double renderPosX = entity->lastTickPosX + (entity->posX - entity->lastTickPosX) * static_cast<double>(partialTicks);
    const double renderPosY = entity->lastTickPosY + (entity->posY - entity->lastTickPosY) * static_cast<double>(partialTicks);
    const double renderPosZ = entity->lastTickPosZ + (entity->posZ - entity->lastTickPosZ) * static_cast<double>(partialTicks);
#endif
    const int_t interpolatedY = MathHelper::floor_double(renderPosY);
#if PLATFORM_PS2
    int_t range = PS2_RAIN_SNOW_RENDER_RANGE;
#elif PLATFORM_XBOX
    // User 27-11 (rebote 136.1): during thunder, radius 7 (225 columns) still
    // dipped FPS alongside dark clouds and lightning. Radius 5 submits 121
    // columns (-46% vs radius 7, -73% vs vanilla 441) while Fast uses 4 (81).
    //
    // 16-12: at 720p (2.25x the pixels of 480p) the curtain is GPU fill, not
    // CPU (0.4 ms): every ring of columns adds about one more full-screen
    // blended layer (5 rings ~4.4 layers on average, 4 rings ~3.6), so Fancy
    // drops to radius 4 there; 480p keeps 5.
    int_t range = Config::isRainFancy() ? (XboxVideoMode::isHd() ? 4 : 5) : 4;
#else
    int_t range = Config::isRainFancy() ? 10 : 5;
#endif
    if (PocketOptimizations::enabled())
        range = PocketOptimizations::weatherRenderRange(range);
    int_t activeWeatherTexture = -1;
#ifdef PS2_OPTIMIZATION_VALIDATION
    const auto validationDrawWeatherBatch = [&]()
    {
        Ps2OptimizationValidation::weatherDrawBegin(activeWeatherTexture);
        const int_t bytesDrawn = tessellator->draw();
        Ps2OptimizationValidation::weatherDrawEnd(bytesDrawn);
    };
#endif
#if !PLATFORM_PS2 && !PLATFORM_XBOX
    const float weatherTime = static_cast<float>(rendererUpdateCount) + partialTicks;
#endif

    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    for (int_t z = centerZ - range; z <= centerZ + range; ++z)
    {
        for (int_t x = centerX - range; x <= centerX + range; ++x)
        {
#if PLATFORM_XBOX
            // The camera's own column: Java builds it from 0/0 = NaN offsets, so
            // the GPU drops it and it never shows on PC. Here the NaN guard above
            // turned it into a real sheet through the eye, a whole extra layer of
            // fill at some angles. Skip it, as Java effectively does.
            if (x == centerX && z == centerZ)
                continue;
#endif
            const int_t coordIndex = (z - centerZ + 16) * 32 + x - centerX + 16;
            const float offsetX = rainXCoords[coordIndex] * 0.5f;
            const float offsetZ = rainYCoords[coordIndex] * 0.5f;
            BiomeGenBase* biome = world->getBiomeGenForCoords(x, z);
            if (biome == nullptr || (!biome->canSpawnLightningBolt() && !biome->getEnableSnow()))
                continue;
#ifdef PS2_OPTIMIZATION_VALIDATION
            ++validationWeatherCandidates;
#endif

            const int_t precipitationY = world->getPrecipitationHeight(x, z);
            int_t minY = centerY - range;
            int_t maxY = centerY + range;
            if (minY < precipitationY)
                minY = precipitationY;
            if (maxY < precipitationY)
                maxY = precipitationY;

            int_t brightnessY = precipitationY;
            if (precipitationY < interpolatedY)
                brightnessY = interpolatedY;

            if (minY == maxY)
                continue;
#if PLATFORM_PS2 && MC_LOG_LEVEL >= 2
            ++weatherColumns;
#endif

            const int_t xSquared = JavaArithmetic::intMul(x, x);
            const int_t zSquared = JavaArithmetic::intMul(z, z);
            const int_t xSeed = JavaArithmetic::intAdd(JavaArithmetic::intMul(xSquared, 3121),
                                                       JavaArithmetic::intMul(x, 45238971));
            const int_t zSeed = JavaArithmetic::intAdd(JavaArithmetic::intMul(zSquared, 418711),
                                                       JavaArithmetic::intMul(z, 13761));
#if PLATFORM_PS2 || PLATFORM_XBOX
            const unsigned int weatherSeed = ps2WeatherHash(static_cast<unsigned int>(xSeed ^ zSeed));
            const float dx = static_cast<float>(static_cast<double>(x) + 0.5 - static_cast<double>(renderPosX));
            const float dz = static_cast<float>(static_cast<double>(z) + 0.5 - static_cast<double>(renderPosZ));
            const float distanceSquared = (dx * dx + dz * dz) / static_cast<float>(range * range);
#else
            random.setSeed(static_cast<long_t>(xSeed ^ zSeed));
#endif

            // 1.7.10 EntityRenderer.java:1277: the column's temperature at its lowest drawn y, so
            // high mountains snow while their foot rains.
            const float temperature = world->getWorldChunkManager()->getTemperatureAtHeight(
                Decorate1710::temperatureAt(biome->biomeID, x, minY, z), precipitationY);

            if (temperature >= 0.15f)
            {
                if (activeWeatherTexture != 0)
                {
                    if (activeWeatherTexture >= 0)
                    {
#ifdef PS2_OPTIMIZATION_VALIDATION
                        validationDrawWeatherBatch();
#else
                        tessellator->draw();
#endif
                    }
#ifdef PS2_OPTIMIZATION_VALIDATION
                    ++validationWeatherTextureSwitches;
#endif
                    activeWeatherTexture = 0;
                    renderBindTexture(mc->renderEngine->getTexture("/environment/rain.png"));
                    tessellator->startDrawingQuads();
                }

#if PLATFORM_PS2 || PLATFORM_XBOX
                const float textureOffset = ps2RainOffset(rendererUpdateCount, partialTicks, weatherSeed);
#else
                const int_t animationSeed = JavaArithmetic::intAdd(
                    rendererUpdateCount,
                    JavaArithmetic::intAdd(xSeed, zSeed));
                const float textureOffset =
                    ((static_cast<float>(animationSeed & 31) + partialTicks) / 32.0f) *
                    (3.0f + random.nextFloat());
#endif
#if PLATFORM_PS2 || PLATFORM_XBOX
                const float opacity = ps2WeatherOpacity(distanceSquared, rainStrength, false);
#elif PLATFORM_FLOAT_VERTEX_MATH
                const float dx = static_cast<float>(
                    static_cast<double>(static_cast<float>(x) + 0.5f) - entity->posX);
                const float dz = static_cast<float>(
                    static_cast<double>(static_cast<float>(z) + 0.5f) - entity->posZ);
                const float distance = MathHelper::sqrt_float(dx * dx + dz * dz) / static_cast<float>(range);
#else
                const double dx = static_cast<double>(static_cast<float>(x) + 0.5f) - entity->posX;
                const double dz = static_cast<double>(static_cast<float>(z) + 0.5f) - entity->posZ;
                const float distance = MathHelper::sqrt_double(dx * dx + dz * dz) / static_cast<float>(range);
#endif
                const tess_coord_t minX = static_cast<tess_coord_t>(static_cast<float>(x) - offsetX) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t maxX = static_cast<tess_coord_t>(static_cast<float>(x) + offsetX) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t minZ = static_cast<tess_coord_t>(static_cast<float>(z) - offsetZ) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t maxZ = static_cast<tess_coord_t>(static_cast<float>(z) + offsetZ) + static_cast<tess_coord_t>(0.5);
#if PLATFORM_PS2
                // The GS turns STQ into fixed-point texels; V of 20..40 repeats of a
                // 256-tall texture is past its range and the curtain vanished on the
                // real PS2 (03-12-2026, only the ground splashes showed). The texture
                // repeats, so dropping the whole repeats changes nothing on screen.
                const float rawMinV = static_cast<float>(minY) / 4.0f + textureOffset;
                const float vBase = std::floor(rawMinV);
                const float minV = rawMinV - vBase;
                const float maxV = static_cast<float>(maxY) / 4.0f + textureOffset - vBase;
#else
                const float minV = static_cast<float>(minY) / 4.0f + textureOffset;
                const float maxV = static_cast<float>(maxY) / 4.0f + textureOffset;
#endif

                tessellator->setBrightness(world->getLightBrightnessForSkyBlocks(x, brightnessY, z, 0));
#if PLATFORM_PS2 || PLATFORM_XBOX
                tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f, opacity);
#else
                tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f,
                    ((1.0f - distance * distance) * 0.5f + 0.5f) * rainStrength);
#endif
                tessellator->setTranslationD(-renderPosX, -renderPosY, -renderPosZ);
                tessellator->addVertexWithUV(minX, minY, minZ, 0.0f, minV);
                tessellator->addVertexWithUV(maxX, minY, maxZ, 1.0f, minV);
                tessellator->addVertexWithUV(maxX, maxY, maxZ, 1.0f, maxV);
                tessellator->addVertexWithUV(minX, maxY, minZ, 0.0f, maxV);
                tessellator->setTranslationD(0.0, 0.0, 0.0);
#ifdef PS2_OPTIMIZATION_VALIDATION
                ++validationRainColumns;
#endif
            }
            else
            {
                if (activeWeatherTexture != 1)
                {
                    if (activeWeatherTexture >= 0)
                    {
#ifdef PS2_OPTIMIZATION_VALIDATION
                        validationDrawWeatherBatch();
#else
                        tessellator->draw();
#endif
                    }
#ifdef PS2_OPTIMIZATION_VALIDATION
                    ++validationWeatherTextureSwitches;
#endif
                    activeWeatherTexture = 1;
                    renderBindTexture(mc->renderEngine->getTexture("/environment/snow.png"));
                    tessellator->startDrawingQuads();
                }

#if PLATFORM_PS2 || PLATFORM_XBOX
                // Bounded periodic motion replaces per-column software-double
                // Gaussian sampling. Integral wrap distances keep UVs continuous.
                const float phase = (static_cast<float>(rendererUpdateCount & 2047) + partialTicks) / 2048.0f;
                const float textureU = static_cast<float>(weatherSeed & 255u) / 256.0f +
                    phase * static_cast<float>(static_cast<int>((weatherSeed >> 8) & 7u) - 3);
                const float textureJitter = static_cast<float>((weatherSeed >> 16) & 255u) / 256.0f;
                const float textureV = phase * 4.0f;
                const float opacity = ps2WeatherOpacity(distanceSquared, rainStrength, true);
#else
                const float textureV = (static_cast<float>(rendererUpdateCount & 511) + partialTicks) / 512.0f;
                const float textureRandom = random.nextFloat();
                const float textureGaussian = static_cast<float>(random.nextGaussian());
                const float textureU = textureRandom + weatherTime * 0.01f * textureGaussian;
                const float jitterRandom = random.nextFloat();
                const float jitterGaussian = static_cast<float>(random.nextGaussian());
                const float textureJitter = jitterRandom + weatherTime * jitterGaussian * 0.001f;
#if PLATFORM_FLOAT_VERTEX_MATH
                const float dx = static_cast<float>(
                    static_cast<double>(static_cast<float>(x) + 0.5f) - entity->posX);
                const float dz = static_cast<float>(
                    static_cast<double>(static_cast<float>(z) + 0.5f) - entity->posZ);
                const float distance = MathHelper::sqrt_float(dx * dx + dz * dz) / static_cast<float>(range);
#else
                const double dx = static_cast<double>(static_cast<float>(x) + 0.5f) - entity->posX;
                const double dz = static_cast<double>(static_cast<float>(z) + 0.5f) - entity->posZ;
                const float distance = MathHelper::sqrt_double(dx * dx + dz * dz) / static_cast<float>(range);
#endif
#endif
                const tess_coord_t minX = static_cast<tess_coord_t>(static_cast<float>(x) - offsetX) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t maxX = static_cast<tess_coord_t>(static_cast<float>(x) + offsetX) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t minZ = static_cast<tess_coord_t>(static_cast<float>(z) - offsetZ) + static_cast<tess_coord_t>(0.5);
                const tess_coord_t maxZ = static_cast<tess_coord_t>(static_cast<float>(z) + offsetZ) + static_cast<tess_coord_t>(0.5);
#if PLATFORM_PS2
                // The GS turns STQ into fixed-point texels; V of 20..40 repeats of a
                // 256-tall texture is past its range and the curtain vanished on the
                // real PS2 (03-12-2026, only the ground splashes showed). The texture
                // repeats, so dropping the whole repeats changes nothing on screen.
                const float rawMinV = static_cast<float>(minY) / 4.0f + textureV + textureJitter;
                const float vBase = std::floor(rawMinV);
                const float minV = rawMinV - vBase;
                const float maxV = static_cast<float>(maxY) / 4.0f + textureV + textureJitter - vBase;
#else
                const float minV = static_cast<float>(minY) / 4.0f + textureV + textureJitter;
                const float maxV = static_cast<float>(maxY) / 4.0f + textureV + textureJitter;
#endif
                const int_t packedLight = world->getLightBrightnessForSkyBlocks(x, brightnessY, z, 0);

                tessellator->setBrightness((packedLight * 3 + 15728880) / 4);
#if PLATFORM_PS2 || PLATFORM_XBOX
                tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f, opacity);
#else
                tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f,
                    ((1.0f - distance * distance) * 0.3f + 0.5f) * rainStrength);
#endif
                tessellator->setTranslationD(-renderPosX, -renderPosY, -renderPosZ);
                tessellator->addVertexWithUV(minX, minY, minZ, textureU, minV);
                tessellator->addVertexWithUV(maxX, minY, maxZ, 1.0f + textureU, minV);
                tessellator->addVertexWithUV(maxX, maxY, maxZ, 1.0f + textureU, maxV);
                tessellator->addVertexWithUV(minX, maxY, minZ, textureU, maxV);
                tessellator->setTranslationD(0.0, 0.0, 0.0);
#ifdef PS2_OPTIMIZATION_VALIDATION
                ++validationSnowColumns;
#endif
            }
        }
    }

#ifdef PS2_OPTIMIZATION_VALIDATION
    validationReportWeather();
#endif
    if (activeWeatherTexture >= 0)
    {
#ifdef PS2_OPTIMIZATION_VALIDATION
        validationDrawWeatherBatch();
#else
        tessellator->draw();
#endif
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL >= 2
    if (reportWeather)
        MC_LOG_DEBUG("ps2.weather", "submittedColumns=%d lastKind=%d\n", weatherColumns, activeWeatherTexture);
#endif

    renderEnable(RenderCapability::CullFace);
    renderDisable(RenderCapability::Blend);
    renderAlphaFunc(RenderCompare::Greater, 0.1f);
#if PLATFORM_PS2 || PLATFORM_XBOX
    renderDepthMask(true);
#endif
    disableLightmap(static_cast<double>(partialTicks));
}

void EntityRenderer::setupOverlayRendering()
{
    ScaledResolution scaledResolution(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	renderViewport(viewportOffsetX, viewportOffsetY, mc->displayWidth, mc->displayHeight);

    // Note for the Wii port: disabling GL_LIGHTING and GL_FOG here was tried, on
    // the theory that the native console lit pipeline (two colour channels, no normals in
    // GUI quads) was what turned the widgets white. It is not, and the control
    // flow rules it out on its own: GuiScreen::drawBackground disables both and
    // never restores them, so every GUI draw *after* the dirt background already
    // runs unlit -- and those are exactly the draws that fail. FontRenderer
    // disables lighting too, and its text is missing all the same.
    renderClear(RenderClearMask::Depth);  // 256
    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();

    const float guiWidth = static_cast<float>(scaledResolution.field_25121_a);
    const float guiHeight = static_cast<float>(scaledResolution.field_25120_b);
    renderOrtho(0.0, guiWidth, guiHeight, 0.0, 1000.0, 3000.0);

    renderMatrixMode(RenderMatrixMode::ModelView);
    renderLoadIdentity();
    renderTranslate(0.0f, 0.0f, -2000.0f);
}

void EntityRenderer::updateFogColor(float partialTicks)
{
    World *world = mc->theWorld;
    EntityLivingBase *entityliving = mc->renderViewEntity;

    float fogDistanceFactor = 1.0f / (float)(4 - mc->gameSettings->renderDistance);
#if PLATFORM_XBOX
    // The UCRT pow helper uses SSE2, which the Xbox CPU lacks.
    fogDistanceFactor = 1.0f - (float)JavaMath::pow(fogDistanceFactor, 0.25);
#elif PLATFORM_FLOAT_VERTEX_MATH
    fogDistanceFactor = 1.0f - std::pow(fogDistanceFactor, 0.25f);
#else
    fogDistanceFactor = 1.0f - (float)pow(fogDistanceFactor, 0.25);
#endif

    Vec3D *skyColor = world->getSkyColor(mc->renderViewEntity, partialTicks);
    const float skyR = (float)skyColor->xCoord;
    const float skyG = (float)skyColor->yCoord;
    const float skyB = (float)skyColor->zCoord;

    Vec3D *fogColor = world->getFogColor(partialTicks);
    fogColorRed = (float)fogColor->xCoord;
    fogColorGreen = (float)fogColor->yCoord;
    fogColorBlue = (float)fogColor->zCoord;

    if (mc->gameSettings->renderDistance < 2)
    {
        Vec3D *sunDirection = MathHelper::sin(world->getCelestialAngleRadians(partialTicks)) > 0.0f
            ? Vec3D::createVector(-1.0, 0.0, 0.0)
            : Vec3D::createVector(1.0, 0.0, 0.0);
        float sunriseBlend = (float)entityliving->getLook(partialTicks)->dotProduct(sunDirection);
        if (sunriseBlend < 0.0f)
            sunriseBlend = 0.0f;
        if (sunriseBlend > 0.0f)
        {
            float *sunriseColors = world->worldProvider->calcSunriseSunsetColors(
                world->getCelestialAngle(partialTicks), partialTicks);
            if (sunriseColors != nullptr)
            {
                sunriseBlend *= sunriseColors[3];
                fogColorRed = fogColorRed * (1.0f - sunriseBlend) + sunriseColors[0] * sunriseBlend;
                fogColorGreen = fogColorGreen * (1.0f - sunriseBlend) + sunriseColors[1] * sunriseBlend;
                fogColorBlue = fogColorBlue * (1.0f - sunriseBlend) + sunriseColors[2] * sunriseBlend;
            }
        }
    }

    fogColorRed += (skyR - fogColorRed) * fogDistanceFactor;
    fogColorGreen += (skyG - fogColorGreen) * fogDistanceFactor;
    fogColorBlue += (skyB - fogColorBlue) * fogDistanceFactor;

    const float rainStrength = world->getRainStrength(partialTicks);
    if (rainStrength > 0.0f)
    {
        const float rainDarkness = 1.0f - rainStrength * 0.5f;
        const float rainBlueDarkness = 1.0f - rainStrength * 0.4f;
        fogColorRed *= rainDarkness;
        fogColorGreen *= rainDarkness;
        fogColorBlue *= rainBlueDarkness;
    }

    const float thunderStrength = world->getWeightedThunderStrength(partialTicks);
    if (thunderStrength > 0.0f)
    {
        const float thunderDarkness = 1.0f - thunderStrength * 0.5f;
        fogColorRed *= thunderDarkness;
        fogColorGreen *= thunderDarkness;
        fogColorBlue *= thunderDarkness;
    }

    cloudFogColor[0] = fogColorRed;
    cloudFogColor[1] = fogColorGreen;
    cloudFogColor[2] = fogColorBlue;

    const int_t viewpointBlockId = ActiveRenderInfo::getBlockIdAtEntityViewpoint(
        mc->theWorld, entityliving, partialTicks);
    Material *viewpointMaterial = nullptr;
    if (viewpointBlockId > 0 && viewpointBlockId < Block::BLOCK_REGISTRY_SIZE &&
        Block::blocksList[viewpointBlockId] != nullptr)
    {
        viewpointMaterial = Block::blocksList[viewpointBlockId]->blockMaterial;
    }

    if (cloudFog)
    {
        Vec3D *cloudColor = world->drawClouds(partialTicks);
        fogColorRed = (float)cloudColor->xCoord;
        fogColorGreen = (float)cloudColor->yCoord;
        fogColorBlue = (float)cloudColor->zCoord;
    }
    else if (viewpointMaterial == Material::water)
    {
        fogColorRed = 0.02f;
        fogColorGreen = 0.02f;
        fogColorBlue = 0.2f;
    }
    else if (viewpointMaterial == Material::lava)
    {
        fogColorRed = 0.6f;
        fogColorGreen = 0.1f;
        fogColorBlue = 0.0f;
    }

    const float fogBrightness = fogColor2 + (fogColor1 - fogColor2) * partialTicks;
    fogColorRed *= fogBrightness;
    fogColorGreen *= fogBrightness;
    fogColorBlue *= fogBrightness;

#if PLATFORM_FLOAT_VERTEX_MATH
    const float interpolatedFogY = static_cast<float>(entityliving->lastTickPosY) +
        (static_cast<float>(entityliving->posY) - static_cast<float>(entityliving->lastTickPosY)) * partialTicks;
    float voidFog = interpolatedFogY * static_cast<float>(world->worldProvider->getVoidFogYFactor());
#else
    const double interpolatedFogY = entityliving->lastTickPosY +
        (entityliving->posY - entityliving->lastTickPosY) * (double)partialTicks;
    double voidFog = interpolatedFogY * world->worldProvider->getVoidFogYFactor();
#endif
    if (entityliving->isPotionActive(Potion::blindness))
    {
        PotionEffect *effect = entityliving->getActivePotionEffect(Potion::blindness);
        const int_t blindnessDuration = effect != nullptr ? effect->getDuration() : 0;
        if (blindnessDuration < 20)
            voidFog *= 1.0f - (float)blindnessDuration / 20.0f;
        else
            voidFog = 0.0f;
    }

    if (voidFog < 1.0f)
    {
        if (voidFog < 0.0f)
            voidFog = 0.0f;
        voidFog *= voidFog;
        fogColorRed = static_cast<float>(fogColorRed * voidFog);
        fogColorGreen = static_cast<float>(fogColorGreen * voidFog);
        fogColorBlue = static_cast<float>(fogColorBlue * voidFog);
    }

    if (entityliving->isPotionActive(Potion::nightVision))
    {
        const float nightVision = getNightVisionBrightness(partialTicks);
        float inverseBrightness = fogColorRed > 0.0f ? 1.0f / fogColorRed : 1.0f;
        if (fogColorGreen > 0.0f && inverseBrightness > 1.0f / fogColorGreen) inverseBrightness = 1.0f / fogColorGreen;
        if (fogColorBlue > 0.0f && inverseBrightness > 1.0f / fogColorBlue) inverseBrightness = 1.0f / fogColorBlue;
        fogColorRed = fogColorRed * (1.0f - nightVision) + fogColorRed * inverseBrightness * nightVision;
        fogColorGreen = fogColorGreen * (1.0f - nightVision) + fogColorGreen * inverseBrightness * nightVision;
        fogColorBlue = fogColorBlue * (1.0f - nightVision) + fogColorBlue * inverseBrightness * nightVision;
    }

#if PLATFORM_PS2
    if (mc->gameSettings != nullptr && mc->gameSettings->legacyLook)
        legacyLookRgb(fogColorRed, fogColorGreen, fogColorBlue);
#endif

    if (mc->gameSettings->anaglyph)
    {
        const float grayR = (fogColorRed * 30.0f + fogColorGreen * 59.0f + fogColorBlue * 11.0f) / 100.0f;
        const float grayG = (fogColorRed * 30.0f + fogColorGreen * 70.0f) / 100.0f;
        const float grayB = (fogColorRed * 30.0f + fogColorBlue * 70.0f) / 100.0f;
        fogColorRed = grayR;
        fogColorGreen = grayG;
        fogColorBlue = grayB;
    }

    renderClearColor(fogColorRed, fogColorGreen, fogColorBlue, 0.0f);
}

void EntityRenderer::setupFog(int fogMode, float partialTicks)
{
    EntityLivingBase *entityliving = mc->renderViewEntity;
    EntityPlayer *player = dynamic_cast<EntityPlayer *>(entityliving);
    const bool creativeMode = player != nullptr && player->capabilities.isCreativeMode;

    Potion::initPotions();

    if (fogMode == 999)
    {
        setupFogColorBuffer(0.0f, 0.0f, 0.0f, 1.0f);
        renderFogColor(fogColorBuffer);
        renderFogi(RenderFogParameter::Mode, RenderFogMode::Linear);
        renderFogf(RenderFogParameter::Start, 0.0f);
        renderFogf(RenderFogParameter::End, 8.0f);
        renderFogi(RenderFogParameter::DistanceMode, RenderFogMode::EyeRadial);
        renderTerrainSetFog(RenderFogMode::Linear, 1.0f, 0.0f, 8.0f,
                            0.0f, 0.0f, 0.0f, 1.0f);
        renderEnable(RenderCapability::ColorMaterial);
        renderColorMaterial(RenderFace::Front, RenderColorMaterialMode::Ambient);
        return;
    }

    setupFogColorBuffer(fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    renderFogColor(fogColorBuffer);
    renderNormal3f(0.0f, -1.0f, 0.0f);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    const int_t viewpointBlockId = ActiveRenderInfo::getBlockIdAtEntityViewpoint(mc->theWorld, entityliving, partialTicks);
    Material *viewpointMaterial = nullptr;
    if (viewpointBlockId > 0 && viewpointBlockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[viewpointBlockId] != nullptr)
        viewpointMaterial = Block::blocksList[viewpointBlockId]->blockMaterial;

    if (entityliving->isPotionActive(Potion::blindness))
    {
        float fogDistance = 5.0f;
        PotionEffect *effect = entityliving->getActivePotionEffect(Potion::blindness);
        const int_t duration = effect != nullptr ? effect->getDuration() : 0;
        if (duration < 20)
            fogDistance = 5.0f + (farPlaneDistance - 5.0f) * (1.0f - (float)duration / 20.0f);

        float fogStart = fogMode < 0 ? 0.0f : fogDistance * 0.25f;
        float fogEnd = fogMode < 0 ? fogDistance * 0.8f : fogDistance;
        renderFogi(RenderFogParameter::Mode, RenderFogMode::Linear);
        renderFogf(RenderFogParameter::Start, fogStart);
        renderFogf(RenderFogParameter::End, fogEnd);
        renderFogi(RenderFogParameter::DistanceMode, RenderFogMode::EyeRadial);
        renderTerrainSetFog(RenderFogMode::Linear, 1.0f, fogStart, fogEnd,
                            fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    }
    else if (cloudFog)
    {
        renderFogi(RenderFogParameter::Mode, RenderFogMode::Exp);
        renderFogf(RenderFogParameter::Density, 0.1f);
        renderTerrainSetFog(RenderFogMode::Exp, 0.1f, 0.0f, farPlaneDistance,
                            fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    }
    else if (viewpointMaterial == Material::water)
    {
        float density = entityliving->isPotionActive(Potion::waterBreathing) ? 0.05f : 0.1f;
        if (Config::isClearWater())
            density /= 5.0f;
        renderFogi(RenderFogParameter::Mode, RenderFogMode::Exp);
        renderFogf(RenderFogParameter::Density, density);
        renderTerrainSetFog(RenderFogMode::Exp, density, 0.0f, farPlaneDistance,
                            fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    }
    else if (viewpointMaterial == Material::lava)
    {
        renderFogi(RenderFogParameter::Mode, RenderFogMode::Exp);
        renderFogf(RenderFogParameter::Density, 2.0f);
        renderTerrainSetFog(RenderFogMode::Exp, 2.0f, 0.0f, farPlaneDistance,
                            fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    }
    else
    {
        float effectiveFar = farPlaneDistance;
        if (Config::isDepthFog() && mc->theWorld->worldProvider->getWorldHasNoSky() && !creativeMode)
        {
            const int_t packedBrightness = entityliving->getBrightnessForRender(partialTicks);
#if PLATFORM_FLOAT_VERTEX_MATH
            const float interpolatedFogY = static_cast<float>(entityliving->lastTickPosY) +
                (static_cast<float>(entityliving->posY) - static_cast<float>(entityliving->lastTickPosY)) * partialTicks;
            float fogFactor = static_cast<float>((packedBrightness & 15728640) >> 20) / 16.0f;
            fogFactor += (interpolatedFogY + 4.0f) / 32.0f;
#else
            const double interpolatedFogY = entityliving->lastTickPosY +
                (entityliving->posY - entityliving->lastTickPosY) * (double)partialTicks;
            double fogFactor = (double)((packedBrightness & 15728640) >> 20) / 16.0
                             + (interpolatedFogY + 4.0) / 32.0;
#endif
            if (fogFactor < 1.0f)
            {
                if (fogFactor < 0.0f)
                    fogFactor = 0.0f;
                fogFactor *= fogFactor;
                float heightFog = 100.0f * static_cast<float>(fogFactor);
                if (heightFog < 5.0f)
                    heightFog = 5.0f;
                if (effectiveFar > heightFog)
                    effectiveFar = heightFog;
            }
        }

        renderFogi(RenderFogParameter::Mode, RenderFogMode::Linear);
        if (Config::isFogFancy())
        {
            renderFogHint(RenderHintMode::Nicest);
            renderFogi(RenderFogParameter::DistanceMode, RenderFogMode::EyeRadial);
        }
        else
        {
            renderFogHint(RenderHintMode::Fastest);
        }

        float fogStart = fogMode < 0 ? 0.0f : effectiveFar * Config::getFogStart();
        float fogEnd = fogMode < 0 ? effectiveFar * 0.8f : effectiveFar;

        if (mc->theWorld->worldProvider->func_48218_b((int_t)entityliving->posX, (int_t)entityliving->posZ))
        {
#if PLATFORM_XBOX || PLATFORM_PS2
            // PS2 too (03-12-2026): with vanilla's 0.05*far the Nether was a red wall
            // in the player's face on the real console, as Xbox was before this fix.
            // On Xbox, render distance is 32..128 (default Short = 64). Vanilla's 0.05*far
            // started fog 1.6..6.4 blocks from the camera (a red wall right in front of the
            // player's face). Scale fogStart from OptiFine's Fog Start (0.2..0.8, default 0.8)
            // with a clear near floor so Short (64) gives ~23..64 blocks and Normal (128)
            // gives ~46..128 blocks, matching Java Far's mid-distance density while smoothly
            // hiding chunk edges.
            if (fogMode >= 0)
            {
                fogEnd = effectiveFar;
                const float fogStartOpt = Config::getFogStart();
                const float minClear = 12.0f * (fogStartOpt / 0.8f);
                // The End a bit clearer than the Nether (user 28-12): the fog starts at 0.56
                // of the distance instead of 0.36. It still ends at the last chunk, so the
                // edge of the loaded island stays hidden.
                const float startScale = mc->theWorld->worldProvider->worldType == 1 ? 0.7f : 0.45f;
                const float scaledStart = fogEnd * (startScale * fogStartOpt);
                fogStart = std::max(minClear, scaledStart);
                if (fogStart > fogEnd * 0.65f)
                    fogStart = fogEnd * 0.65f;
            }
            else
            {
                fogStart = 0.0f;
                fogEnd = effectiveFar * 0.8f;
            }
#else
            fogStart = effectiveFar * 0.05f;
            fogEnd = std::min(effectiveFar, 192.0f) * 0.5f;
#endif
        }

#if PLATFORM_XBOX || PLATFORM_PS2
        if (Config::isFogOff() && fogMode >= 0)
#else
        if (Config::isFogOff() && fogMode >= 0 && !mc->theWorld->worldProvider->isNether)
#endif
        {
            fogStart = effectiveFar * 4.0f;
            fogEnd = effectiveFar * 8.0f;
        }

#if PLATFORM_CHUNK_EDGE_FOG
        if (fogMode >= 0 && !mc->theWorld->worldProvider->isNether && !mc->theWorld->worldProvider->func_48218_b((int_t)entityliving->posX, (int_t)entityliving->posZ))
        {
            const float loadedEdge = (float)(platformViewDistanceVisibleRadius() * 16);
            const float chunkFogEnd = loadedEdge > 8.0f ? loadedEdge - 8.0f : loadedEdge;
            const float effectiveFogEnd = effectiveFar < chunkFogEnd ? effectiveFar : chunkFogEnd;
            fogEnd = effectiveFogEnd;
            fogStart = effectiveFogEnd * Config::getFogStart();
        }
#elif PLATFORM_CONSOLE_LOW
        if (fogMode >= 0 && !mc->theWorld->worldProvider->isNether && !mc->theWorld->worldProvider->func_48218_b((int_t)entityliving->posX, (int_t)entityliving->posZ))
        {
            const float loadedEdge = (float)(platformViewDistanceVisibleRadius() * 16);
            fogEnd = loadedEdge < effectiveFar ? loadedEdge : effectiveFar;
            fogStart = fogEnd * 0.55f;
        }
#endif

        renderFogf(RenderFogParameter::Start, fogStart);
        renderFogf(RenderFogParameter::End, fogEnd);
        renderTerrainSetFog(RenderFogMode::Linear, 1.0f, fogStart, fogEnd,
                            fogColorRed, fogColorGreen, fogColorBlue, 1.0f);
    }

    renderEnable(RenderCapability::ColorMaterial);
    renderColorMaterial(RenderFace::Front, RenderColorMaterialMode::Ambient);
}

void EntityRenderer::setupFogColorBuffer(float r, float g, float b, float a)
{
    fogColorBuffer[0] = r;
    fogColorBuffer[1] = g;
    fogColorBuffer[2] = b;
    fogColorBuffer[3] = a;
}

void EntityRenderer::activateNextShader()
{
    // Java cycles (shaderIndex + 1) % (shaderCount + 1); effects the NV2A cannot run are skipped.
    int next = shaderIndex;
    for (int guard = 0; guard <= postfx::EFFECT_COUNT; ++guard)
    {
        next = (next + 1) % (postfx::EFFECT_COUNT + 1);
        if (next == postfx::OFF || postfx::isAvailable(next))
            break;
    }
    if (next != postfx::OFF && !postfx::isAvailable(next))
        next = postfx::OFF;
    shaderIndex = next;
    if (shaderIndex == postfx::OFF)
        postfx::release();
    MC_LOG_INFO("game", "Selecting effect %s\n", postfx::effectName(shaderIndex));
}

void EntityRenderer::deactivateShader()
{
    shaderIndex = postfx::OFF;
    postfx::release();
}

bool EntityRenderer::isShaderActive() const
{
    return shaderIndex != postfx::OFF;
}

std::string EntityRenderer::getShaderGroupName() const
{
    return std::string("shaders/post/") + postfx::effectName(shaderIndex) + ".json";
}
