#include "net/minecraft/src/BossStatus.h"
#include "mods/adminmode/AdminHooks.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"
#include "net/minecraft/src/WorldInfo.h"
#include "net/minecraft/src/NewFeatures.h"
#include "net/minecraft/src/Blocks164.h"
#include "net/minecraft/src/ConnectedTextures.h"
#include "net/minecraft/src/NBTTagCompound.h"
#include "client/Minecraft.h"
#if XBOX_AUTOPILOT
#include "net/minecraft/src/EntityBoat.h"
#endif
#include "platform/Log.h"
#include "xbox/system/XboxWatchdog.h"
#include "platform/ConsoleAspectRatio.h"
#include "platform/PlatformTuning.h"
#include "platform/PlatformCompat.h"
#include "platform/world/StreamingFrameBudget.h"
#include "platform/world/ViewDistancePolicy.h"
#include "platform/ClientPlatformPolicy.h"
#include "platform/Input.h"
#if PLATFORM_PS2
#include "ps2/input/Ps2InputMapper.h"
#include "ps2/input/Ps2PadState.h"
#include "ps2/input/Ps2PadKeyCodes.h"
#endif
#include "platform/Diagnostics.h"
#include "platform/Profiler.h"
#include "platform/WorldLoadTrace.h"
#include "platform/NetCodeSection.h"
#include "client/ClientProfiler.h"
#include "mods/ModManager.h"
#include "net/minecraft/src/DynamicLights.h"

#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <memory>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <unordered_set>
#include <typeinfo>
#if defined(_WIN32) && !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
#include <windows.h>
#endif
#include "platform/RenderAPI.h"
#if PLATFORM_CLIENT_PAID_CHECK
#include <thread>
#endif
#include "pc/lwjgl/Display.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"

#include "java/File.h"
#include "java/String.h"
#include "java/System.h"
#include "java/Runtime.h"

#include "net/minecraft/src/AchievementList.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#include "net/minecraft/src/BiomeGenBase.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockPistonExtension.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/ChunkBlockMap.h"
#include "net/minecraft/src/CreativeTabs.h"
#include "net/minecraft/src/EnumOptionsMappingHelper.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemBlock.h"
#include "net/minecraft/src/ItemShield.h"
#include "net/minecraft/src/ItemSword.h"
#include "net/minecraft/src/Material.h"
#include "net/minecraft/src/BlockGrass.h"
#include "net/minecraft/src/ChunkCoordinates.h"
#include "net/minecraft/src/ChunkProviderLoadOrGenerate.h"
#include "net/minecraft/src/ChunkProvider.h"
#if PLATFORM_XBOX
void xboxSoundMemoryPressure(bool low);  // platform/audio/SoundManager_XBOX.cpp
#endif
#include "net/minecraft/src/ColorizerFoliage.h"
#include "net/minecraft/src/ColorizerGrass.h"
#include "net/minecraft/src/ColorizerWater.h"
#include "net/minecraft/src/EffectRenderer.h"
#include "net/minecraft/src/EntityClientPlayerMP.h"
#include "net/minecraft/src/EntityPlayer.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/EntityHorse.h"
#include "net/minecraft/src/EntityRenderer.h"
#include "net/minecraft/src/EnumMovingObjectType.h"
#include "net/minecraft/src/EnumOptions.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GameResources.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/Config.h"
#include "net/minecraft/src/GuiParticle.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/KeyBinding.h"
#include "net/minecraft/src/GLAllocation.h"
#include "net/minecraft/src/GuiAchievement.h"
#include "net/minecraft/src/GuiChat.h"
#include "net/minecraft/src/GuiConflictWarning.h"
#include "net/minecraft/src/MinecraftException.h"
#include "net/minecraft/src/GuiConnecting.h"
#include "net/minecraft/src/GuiErrorScreen.h"
#include "net/minecraft/src/GuiGameOver.h"
#include "net/minecraft/src/GuiIngame.h"
#include "net/minecraft/src/GuiIngameMenu.h"
#include "net/minecraft/src/GuiInventory.h"
#include "net/minecraft/src/legacy/LegacyCraftingScreen.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/GuiContainerCreative.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/GuiMultiplayer.h"
#include "java/Random.h"
#include "net/minecraft/src/VirtualKeyboard.h"
#include "net/minecraft/src/GuiSleepMP.h"
#include "net/minecraft/src/GuiUnused.h"
#include "net/minecraft/src/IChunkProvider.h"
#include "net/minecraft/src/ISaveFormat.h"
#include "net/minecraft/src/ISaveHandler.h"
#include "net/minecraft/src/ItemRenderer.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/TileEntityChest.h"
#include "net/minecraft/src/BlockChest.h"
#include "net/minecraft/src/ISaveHandler.h"
#include "net/minecraft/src/LoadingScreenRenderer.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/ModelBiped.h"
#include "net/minecraft/src/MouseHelper.h"
#include "net/minecraft/src/MovementInputFromOptions.h"
#include "net/minecraft/src/MovingObjectPosition.h"
#include "client/Ps2SplitScreen.h"
#include "client/XboxSplitScreen.h"
#if PLATFORM_XBOX
#include "xbox/input/XboxPad.h"
#endif
#include "net/minecraft/src/NetClientHandler.h"
#include "net/minecraft/src/Packet.h"
#include "net/minecraft/src/OpenGlHelper.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/PlayerControllerMP.h"
#include "net/minecraft/src/PlayerControllerSP.h"
#include "net/minecraft/src/PlayerControllerTest.h"
#include "net/minecraft/src/EnumGameType.h"
#include "net/minecraft/src/GameRules.h"
#include "net/minecraft/src/InventoryEnderChest.h"
#include "net/minecraft/src/commands/ICommandSender.h"
#include "net/minecraft/src/commands/ServerCommandManager.h"
#include "net/minecraft/src/RenderBlocks.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/RenderGlobal.h"
#include "net/minecraft/src/RenderManager.h"
#include "net/minecraft/src/AnvilSaveConverter.h"
#include "net/minecraft/src/WorldPackReader.h"
#include "net/minecraft/src/ScaledResolution.h"
#include <utility>
#include "net/minecraft/src/ScreenShotHelper.h"
#include "net/minecraft/src/Session.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StatFileWriter.h"
#include "net/minecraft/src/StatList.h"
#include "net/minecraft/src/StatStringFormatKeyInv.h"
#include "net/minecraft/src/PortalTransferQueue.h"
#include "net/minecraft/src/Teleporter.h"
#include "net/minecraft/src/Tessellator.h"
#include "net/minecraft/src/legacy/startup/StartupPresentation.h"
#include "net/minecraft/src/legacy/LegacyDebugOptions.h"
#include "net/minecraft/src/legacy/LegacyPanorama.h"
#if PLATFORM_XBOX || PLATFORM_PS2
#include "net/minecraft/src/legacy/XboxCraftingScreen.h"
#endif
#if PLATFORM_XBOX
#include "net/minecraft/src/legacy/LegacyCraftingScreen.h"
#include "xbox/input/XboxPadKeyCodes.h"
#endif

namespace
{
#if defined(_WIN32) && !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(XBOX_PLATFORM)
    bool validateProcessHeap(const char *stage)
    {
        const char *label = stage != nullptr ? stage : "<unknown>";
        DWORD count = GetProcessHeaps(0, nullptr);
        if (count == 0)
        {
            MC_LOG_ERROR("heap", "GetProcessHeaps failed at %s error=%lu\n", label, (unsigned long)GetLastError());
            return false;
        }

        // Keep the validator allocation-free: allocating a std::vector here can itself
        // trip over already-corrupted heap metadata and hide the phase that damaged it.
        HANDLE heaps[128] = {};
        const DWORD capacity = static_cast<DWORD>(sizeof(heaps) / sizeof(heaps[0]));
        DWORD written = GetProcessHeaps(capacity, heaps);
        if (written == 0)
        {
            MC_LOG_ERROR("heap", "GetProcessHeaps enumeration failed at %s error=%lu\n", label, (unsigned long)GetLastError());
            return false;
        }
        if (written > capacity)
        {
            MC_LOG_ERROR("heap", "Too many process heaps at %s count=%lu capacity=%lu\n",
                label, (unsigned long)written, (unsigned long)capacity);
            written = capacity;
        }

        bool allValid = true;
        for (DWORD i = 0; i < written; ++i)
        {
            HANDLE heap = heaps[i];
            if (heap == nullptr)
                continue;
            if (HeapValidate(heap, 0, nullptr) == FALSE)
            {
                MC_LOG_ERROR("heap", "Heap invalid at %s index=%lu handle=%p processHeap=%d\n",
                    label, (unsigned long)i, static_cast<void *>(heap), heap == GetProcessHeap() ? 1 : 0);
                allValid = false;
            }
        }
        return allValid;
    }
#else
    bool validateProcessHeap(const char *) { return true; }
#endif

#if PLATFORM_DEFER_PORTAL_TRANSITION
    bool pendingPortalTransition = false;
    bool runningPortalTransition = false;
    int_t pendingPortalTargetDimension = 0;
#endif

    void configureChunkProviderCache(IChunkProvider *provider, int_t chunkX, int_t chunkZ, int_t renderDistance)
    {
        if (provider == nullptr)
            return;

        if (ChunkProviderLoadOrGenerate *cplg = dynamic_cast<ChunkProviderLoadOrGenerate *>(provider))
        {
            cplg->setChunkLoadRadiusFromRenderDistance(renderDistance);
            cplg->setCurrentChunkOver(chunkX, chunkZ);
            return;
        }

        if (ChunkProvider *cp = dynamic_cast<ChunkProvider *>(provider))
        {
            cp->setChunkLoadRadiusFromRenderDistance(renderDistance);
            cp->setCurrentChunkOver(chunkX, chunkZ);
        }
    }
}

#include "net/minecraft/src/TextureCompassFX.h"
#include "net/minecraft/src/TextureFlamesFX.h"
#include "net/minecraft/src/TextureLavaFX.h"
#include "net/minecraft/src/TextureLavaFlowFX.h"
#include "net/minecraft/src/TexturePackList.h"
#include "net/minecraft/src/TexturePortalFX.h"
#include "net/minecraft/src/TextureWatchFX.h"
#include "net/minecraft/src/TextureWaterFX.h"
#include "net/minecraft/src/TextureWaterFlowFX.h"
#include "java/JavaNetwork.h"
#include "net/minecraft/src/ThreadDownloadResources.h"
#include "net/minecraft/src/ThreadSleepForever.h"
#include "net/minecraft/src/Timer.h"
#include "net/minecraft/src/UnexpectedThrowable.h"
#include "net/minecraft/src/Vec3D.h"
#include "net/minecraft/src/World.h"

// Client boot breadcrumbs use one neutral category. Platform log sinks decide
// whether to mirror them to a persistent boot log.
#if PLATFORM_PS2
// PS2: wait for each boot line to leave over UDP so the last line seen on the
// PC is really where a hard hang happened (see ps2NetLogSettle).
extern "C" void ps2NetLogSettle();
// newlib mallinfo: bytes handed out / free inside the arena. The log's "free=" is only the sbrk gap,
// which never grows back after free(), so it cannot tell a leak from reuse (04-12).
extern "C" long ps2_dbg_malloc_used_kb();
extern "C" long ps2_dbg_malloc_free_kb();
#define PLATFORM_BOOT_LOG(...) do { MC_LOG_INFO("client.boot", __VA_ARGS__); ps2NetLogSettle(); } while (0)
#else
#define PLATFORM_BOOT_LOG(...) MC_LOG_INFO("client.boot", __VA_ARGS__)
#endif
#define PLATFORM_BOOT_PREFIX "[CLIENT]"
#include "net/minecraft/src/WorldProvider.h"
#include "net/minecraft/src/GuiWinGame.h"
#include "net/minecraft/src/IntCache.h"
#include "net/minecraft/src/WorldRenderer.h"
#include "net/minecraft/src/WorldClient.h"

// ─── Static members ───────────────────────────────────────────────────────────

#if PLATFORM_HAS_LIMITED_MEMORY
byte_t  Minecraft::field_28006_b[1] = {};
#else
byte_t  Minecraft::field_28006_b[0xa00000] = {};
#endif
long_t  Minecraft::frameTimes[512]          = {};
long_t  Minecraft::tickTimes[512]           = {};
int_t   Minecraft::numRecordedFrameTimes    = 0;
#if PLATFORM_CLIENT_PAID_CHECK
std::atomic<long_t> Minecraft::hasPaidCheckTime{0L};
#else
long_t Minecraft::hasPaidCheckTime = 0L;
#endif
Minecraft *Minecraft::theMinecraft          = nullptr;
File      *Minecraft::minecraftDir          = nullptr;

// ─── Constructor / Destructor ─────────────────────────────────────────────────

Minecraft::Minecraft(int_t width, int_t height, bool flag) :
    playerController(nullptr),
    displayWidth(width),
    displayHeight(height),
    theWorld(nullptr),
    renderGlobal(nullptr),
    thePlayer(nullptr),
    thePlayerOne(nullptr),
    thePlayer2(nullptr),
    renderViewEntity(nullptr),
    effectRenderer(nullptr),
    session(nullptr),
    minecraftUri(),
    // Java 1.2.5 declares Minecraft.hideQuitButton = false and only MinecraftApplet
    // raises it for an embedded run without stand-alone=true. Defaulting to true here
    // put the stand-alone menu on the applet layout: a full-width Options button at
    // y+72, no Quit button, and GuiButtonLanguage at y+84 overlapping it.
    hideQuitButton(false),
    isGamePaused(false),
    renderEngine(nullptr),
    fontRenderer(nullptr),
    standardGalacticFontRenderer(nullptr),
    currentScreen(nullptr),
    loadingScreen(nullptr),
    entityRenderer(nullptr),
    ticksRan(0),
    guiAchievement(nullptr),
    ingameGUI(nullptr),
    skipRenderWorld(false),
    field_9242_w(nullptr),
    objectMouseOver(nullptr),
    objectMouseOver2(nullptr),
    gameSettings(nullptr),
    sndManager(nullptr),
    mouseHelper(nullptr),
    texturePackList(nullptr),
    running(true),
    debug(),
    cpuUsagePercent(0.0f),
    gpuUsagePercent(0.0f),
    inGameHasFocus(false),
    isRaining(false),
    screenOwnedByPlayer2(false),
    splitScreenActive(false),
    fullscreen(flag),
    hasCrashed(false),
    timer(nullptr),
    downloadResourcesThread(nullptr),
    timerHackThread(nullptr),
    leftClickCounter(0),
    rightClickDelayTimer(0),
    tempDisplayWidth(width),
    tempDisplayHeight(height),
    mcDataDir(nullptr),
    saveLoader(nullptr),
    statFileWriter(nullptr),
    serverName(),
    serverPort(0),
    textureWaterFX(nullptr),
    textureLavaFX(nullptr),
    isTakingScreenshot(false),
    prevFrameTime(-1L),
    mouseTicksRan(0),
    systemTime(System::currentTimeMillis()),
    joinPlayerCounter(0)
{
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " ctor: static init begin\n");
    Material::initialize();
    Block::initialize();
    ChunkBlockMap::initialize();
    Item::initItems();
    CreativeTabs::initialize();
    WorldType::initialize();
    BiomeGenBase::initialize();
    AchievementList::initialize();
    EnumOptionsMappingHelper::initialize();
    Session::initialize();
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " ctor: static init done, allocating subsystems\n");

    timer        = new Timer(20.0f);
    loadingScreen = new LoadingScreenRenderer(this);
    guiAchievement = new GuiAchievement(this);
    field_9242_w   = new ModelBiped(0.0f);
    sndManager     = new SoundManager();
    textureWaterFX = new TextureWaterFX();
    textureLavaFX  = new TextureLavaFX();

    playerScreens[0] = nullptr;
    playerScreens[1] = nullptr;
    playerCursorX[0] = 160.0f;
    playerCursorY[0] = 120.0f;
    playerCursorInitialized[0] = false;
    playerCursorX[1] = 160.0f;
    playerCursorY[1] = 120.0f;
    playerCursorInitialized[1] = false;
    ignorePauseMenuTicks = 0;

    StatList::initStats();
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " ctor: done\n");

    theMinecraft = this;

    // Desktop only. This is Java's timer-granularity hack: a thread parked in
    // Thread.sleep(Long.MAX_VALUE) purely to keep Windows' system timer at 1 ms
    // resolution. It buys nothing on a console, and on the Wii it actively hangs
    // the boot -- std::thread over libogc plus a 0x7fffffff-millisecond sleep
    // (~24 days, which overflows on the way to nanoseconds) turns run() into a
    // hot loop that starves the main thread. Symptom: the game stops dead
    // between the constructor and startGame().
#if PLATFORM_CLIENT_TIMER_HACK_THREAD
    timerHackThread = new ThreadSleepForever(this, "Timer hack thread");
#endif
}

Minecraft::~Minecraft()
{
    // Stop every worker before releasing objects they can reference. Java's GC
    // kept those graphs alive implicitly; C++ needs an explicit shutdown order.
    running = false;

    delete timerHackThread;
    timerHackThread = nullptr;

    if (downloadResourcesThread != nullptr)
    {
        try { downloadResourcesThread->closeMinecraft(); } catch (...) {}
        delete downloadResourcesThread;
        downloadResourcesThread = nullptr;
    }

    // StatStringFormatKeyInv stores a raw Minecraft*. Drop it while `this` is
    // still valid; setStatStringFormatter owns/replaces the formatter.
    if (AchievementList::openInventory != nullptr)
        AchievementList::openInventory->setStatStringFormatter(nullptr);

    // Screens are GC-managed in Java and can appear in both the active stack
    // and the deferred-delete queue. Destroy each pointer exactly once.
    std::unordered_set<GuiScreen *> screens;
    screens.insert(ownedGuiScreens.begin(), ownedGuiScreens.end());
    screens.insert(guiScreensToDelete.begin(), guiScreensToDelete.end());
    if (currentScreen != nullptr)
        screens.insert(currentScreen);
    for (GuiScreen *screen : screens)
        delete screen;
    ownedGuiScreens.clear();
    guiScreensToDelete.clear();
    currentScreen = nullptr;

    // Detach render-side references before deleting worlds/entities.
    if (renderGlobal != nullptr)
        renderGlobal->changeWorld(nullptr);
    if (effectRenderer != nullptr)
        effectRenderer->clearEffects(nullptr);
    if (RenderManager::instance != nullptr)
        RenderManager::instance->setWorld(nullptr);

    flushDeferredPlayers();

    std::unordered_set<World *> worlds;
    worlds.insert(worldsToDelete.begin(), worldsToDelete.end());
    if (theWorld != nullptr)
    {
        if (thePlayer2 != nullptr)
            theWorld->detachEntityForWorldChange(thePlayer2);
        worlds.insert(theWorld);
    }
    for (World *world : worlds)
        delete world;
    worldsToDelete.clear();
    theWorld = nullptr;
    thePlayer = nullptr;
    thePlayerOne = nullptr;
    delete thePlayer2;
    thePlayer2 = nullptr;
    renderViewEntity = nullptr;

    delete renderGlobal;
    renderGlobal = nullptr;
    delete effectRenderer;
    effectRenderer = nullptr;
    delete entityRenderer;
    entityRenderer = nullptr;
    delete ingameGUI;
    ingameGUI = nullptr;

    delete RenderManager::instance;

    delete objectMouseOver;
    objectMouseOver = nullptr;
    delete objectMouseOver2;
    objectMouseOver2 = nullptr;

    // Objects below only borrow each other. Delete consumers before providers.
    delete standardGalacticFontRenderer;
    standardGalacticFontRenderer = nullptr;
    delete fontRenderer;
    fontRenderer = nullptr;
    delete renderEngine;
    renderEngine = nullptr;
    delete texturePackList;
    texturePackList = nullptr;
    delete gameSettings;
    gameSettings = nullptr;

    // Desktop StatFileWriter may own a StatsSyncher worker, so Session must
    // stay alive until after this delete. Console-local stats do not create it.
    delete statFileWriter;
    statFileWriter = nullptr;
    delete saveLoader;
    saveLoader = nullptr;
    delete mouseHelper;
    mouseHelper = nullptr;

    delete playerController;
    playerController = nullptr;
    delete loadingScreen;
    loadingScreen = nullptr;
    delete guiAchievement;
    guiAchievement = nullptr;
    delete field_9242_w;
    field_9242_w = nullptr;

    if (sndManager != nullptr)
    {
        try { sndManager->closeMinecraft(); } catch (...) {}
        delete sndManager;
        sndManager = nullptr;
    }

    delete textureWaterFX;
    textureWaterFX = nullptr;
    delete textureLavaFX;
    textureLavaFX = nullptr;
    delete timer;
    timer = nullptr;
    delete session;
    session = nullptr;

    ModManager::getInstance().shutdown();

    if (theMinecraft == this)
        theMinecraft = nullptr;
}

// ─── Static start ─────────────────────────────────────────────────────────────

void Minecraft::start(const jstring *username, const jstring *sessionId)
{
    Minecraft *mc = new Minecraft(
        ClientPlatformPolicy::initialWidth(),
        ClientPlatformPolicy::initialHeight(),
        false);
    mc->session = new Session(
        *username,
        *sessionId
    );
    mc->run();
    delete mc;
}

Minecraft *Minecraft::getMinecraft()
{
    return theMinecraft;
}

// ─── Crash handler ───────────────────────────────────────────────────────────

void Minecraft::onMinecraftCrash(UnexpectedThrowable *unexpectedthrowable)
{
    hasCrashed = true;
    displayUnexpectedThrowable(unexpectedthrowable);
}

void Minecraft::displayUnexpectedThrowable(UnexpectedThrowable *unexpectedthrowable)
{
    ClientPlatformPolicy::reportCrash(unexpectedthrowable ? unexpectedthrowable->description : "Unknown crash");
}

// ─── Server ──────────────────────────────────────────────────────────────────

void Minecraft::setServer(const std::string &s, int_t i)
{
    serverName = s;
    serverPort = i;
}

// ─── Directory helpers ────────────────────────────────────────────────────────

File *Minecraft::getMinecraftDir()
{
    if (minecraftDir == nullptr)
    {
        minecraftDir = File::open(ClientPlatformPolicy::minecraftDirectory());
        minecraftDir->mkdirs();
    }
    return minecraftDir;
}

File *Minecraft::getAppDir(const std::string & /*s*/)
{
    return getMinecraftDir();
}

// ─── startGame ───────────────────────────────────────────────────────────────

void Minecraft::startGame()
{
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " startGame begin\n");
    if (fullscreen)
    {
        lwjgl::Display::setFullscreen(true);
        displayWidth  = lwjgl::Display::getDisplayMode().getWidth();
        displayHeight = lwjgl::Display::getDisplayMode().getHeight();
        if (displayWidth  <= 0) displayWidth  = 1;
        if (displayHeight <= 0) displayHeight = 1;
    }
    else
    {
        lwjgl::Display::setDisplayMode(lwjgl::DisplayMode(displayWidth, displayHeight));
    }

    lwjgl::Display::setTitle("Minecraft Minecraft 1.7.10");
    lwjgl::Display::create();
    MC_LOG_DEBUG("client.display", "Display created %dx%d\n", displayWidth, displayHeight);

    OpenGlHelper::initializeTextures();

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " getMinecraftDir begin\n");
    mcDataDir = getMinecraftDir();
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " getMinecraftDir ready: %s\n", mcDataDir ? mcDataDir->toString().c_str() : "(null)");
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " SaveConverter begin\n");
    if (ClientPlatformPolicy::saveConverterUsesSavesSubdirectory())
    {
        std::unique_ptr<File> savesDirectory(File::open(*mcDataDir, "saves"));
        saveLoader = new AnvilSaveConverter(savesDirectory->toString());
    }
    else
    {
        saveLoader = new AnvilSaveConverter(mcDataDir->toString());
    }
#if PLATFORM_PS2
    // From erluza 574be913: create impworlds/ alongside the PS2 save/install folder.
    WorldPackReader::ensureImportDirectories(mcDataDir->toString());
#endif
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " SaveConverter ready\n");
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " GameSettings begin\n");
    gameSettings = new GameSettings(this, mcDataDir->toString());
    ClientPlatformPolicy::applyGameSettingsDefaults(gameSettings);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " GameSettings ready\n");
    MC_LOG_DEBUG("client.config", "renderDistance=%d preload=%d blocks cache=%d unload=%d "
           "gen=%d/tick mesh=%d/%dms loadMin=%dms warmup=%dms\n",
           (int)gameSettings->renderDistance,
           (int)PLATFORM_PRELOAD_RADIUS_BLOCKS,
           (int)platformViewDistanceChunkCacheRadius(),
           (int)platformViewDistanceChunkUnloadRadius(),
           (int)PLATFORM_GENERATE_CHUNKS_PER_TICK,
           (int)PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME,
           (int)PLATFORM_CHUNK_BUILD_BUDGET_MS,
           (int)PLATFORM_LOAD_TERRAIN_MIN_MS,
           (int)PLATFORM_LOAD_TERRAIN_WARMUP_MS);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " TexturePackList begin\n");
    texturePackList = new TexturePackList(this, mcDataDir->toString());
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " TexturePackList ready\n");
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " RenderEngine begin\n");
    renderEngine = new RenderEngine(texturePackList, gameSettings);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " RenderEngine ready\n");
    platformMemoryCheckpoint("startGame RenderEngine");
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " FontRenderer begin\n");
    fontRenderer = new FontRenderer(gameSettings, "/font/default.png", renderEngine);
    fontRenderer->setUnicodeFlag(StringTranslate::getInstance()->isUnicode());
    fontRenderer->setBidiFlag(StringTranslate::isBidirectional(gameSettings->language));
#if !PLATFORM_PS2
    standardGalacticFontRenderer = new FontRenderer(gameSettings, "/font/alternate.png", renderEngine);
#endif
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " FontRenderer ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " Colorizers begin\n");
    {
        std::vector<int_t> colorMap = renderEngine->readTextureImageData("/misc/watercolor.png");
        MC_LOG_DEBUG("client.resources", "water colormap=%u (expected 65536)\n", (unsigned)colorMap.size());
        ColorizerWater::setWaterBiomeColorizer(colorMap);
    }
    {
        std::vector<int_t> colorMap = renderEngine->readTextureImageData("/misc/grasscolor.png");
        MC_LOG_DEBUG("client.resources", "grass colormap=%u (expected 65536)\n", (unsigned)colorMap.size());
        ColorizerGrass::setGrassBiomeColorizer(colorMap);
    }
    {
        std::vector<int_t> colorMap = renderEngine->readTextureImageData("/misc/foliagecolor.png");
        MC_LOG_DEBUG("client.resources", "foliage colormap=%u (expected 65536)\n", (unsigned)colorMap.size());
        ColorizerFoliage::setFoliageBiomeColorizer(colorMap);
    }
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " Colorizers ready\n");
    platformMemoryCheckpoint("startGame Colorizers");

    ClientPlatformPolicy::preloadStartupTextures(renderEngine);
    platformMemoryCheckpoint("startGame texture preload");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " render helpers begin\n");
    new RenderManager();  // constructor sets RenderManager::instance = this
    entityRenderer = new EntityRenderer(this);
    RenderManager::instance->itemRenderer = new ItemRenderer(this);
    statFileWriter = new StatFileWriter(session, mcDataDir->toString());
    AchievementList::openInventory->setStatStringFormatter(new StatStringFormatKeyInv(this));
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " render helpers ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " sound settings begin\n");
    sndManager->loadSoundSettings(gameSettings);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " sound settings ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " startup presentation begin\n");
    LegacyStartup::run(this);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " startup presentation done\n");

    mouseHelper = new MouseHelper(nullptr);

    checkGLError("Pre startup");

    renderEnable(RenderCapability::Texture2D);
    renderShadeModel(RenderShadeModel::Smooth);
    renderClearDepth(1.0);
    renderEnable(RenderCapability::DepthTest);
    renderDepthFunc(RenderCompare::LessEqual);
    renderEnable(RenderCapability::AlphaTest);
    renderAlphaFunc(RenderCompare::Greater, 0.1f);
    renderCullFace(RenderFace::Back);
    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();
    renderMatrixMode(RenderMatrixMode::ModelView);

    checkGLError("Startup");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " render capabilities ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " texture FX begin\n");
    // OptiFine C6 keeps the standard dynamic texture objects registered even
    // when their animation category is disabled. RenderEngine decides whether
    // generated frames advance or a custom texture remains on its static frame.
    renderEngine->registerTextureFX(textureLavaFX, false);
    renderEngine->registerTextureFX(textureWaterFX, false);
    renderEngine->registerTextureFX(new TexturePortalFX());
    renderEngine->registerTextureFX(new TextureCompassFX(this));
    renderEngine->registerTextureFX(new TextureWatchFX(this));
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " texture FX core ready\n");
    renderEngine->registerTextureFX(new TextureWaterFlowFX());
    renderEngine->registerTextureFX(new TextureLavaFlowFX());
    renderEngine->registerTextureFX(new TextureFlamesFX(0));
    renderEngine->registerTextureFX(new TextureFlamesFX(1));

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " texture FX ready\n");
    platformMemoryCheckpoint("startGame textureFX");
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " RenderGlobal begin\n");
    renderGlobal = new RenderGlobal(this, renderEngine);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " RenderGlobal ready\n");
    platformMemoryCheckpoint("startGame RenderGlobal");
    renderViewport(0, 0, displayWidth, displayHeight);
    effectRenderer = new EffectRenderer(theWorld, renderEngine);

    try
    {
        downloadResourcesThread = new ThreadDownloadResources(
            mcDataDir->toString(), this);
        downloadResourcesThread->start();
        MC_LOG_DEBUG("client.resources", "resource thread start requested\n");
    }
    catch (...) {}

    checkGLError("Post startup");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " IngameGUI begin\n");
    ingameGUI = new GuiIngame(this);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " IngameGUI ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " ModManager init begin\n");
    ModManager::getInstance().init(this);
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " ModManager init ready\n");

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " displayGuiScreen begin\n");
    if (!serverName.empty())
        displayGuiScreen(new GuiConnecting(this, serverName, serverPort));
    else
        displayGuiScreen(new GuiMainMenu());
    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " startGame end currentScreen=%p\n", (void*)currentScreen);
    platformMemoryCheckpoint("startGame end");
    // Static constructors in the server-protocol code have run by now; drop the
    // launch reference so its section leaves RAM until a server is used
    // (platform/NetCodeSection.h, buzon 244).
    NetCodeSection::dropBootReference();
}

// ─── loadScreen ──────────────────────────────────────────────────────────────

void Minecraft::loadScreen()
{
    ScaledResolution scaledresolution(gameSettings, displayWidth, displayHeight);
    renderClear(RenderClearMask::Color | RenderClearMask::Depth);
    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();
    renderOrtho(0.0, scaledresolution.field_25121_a, scaledresolution.field_25120_b, 0.0, 1000.0, 3000.0);
    renderMatrixMode(RenderMatrixMode::ModelView);
    renderLoadIdentity();
    renderTranslate(0.0f, 0.0f, -2000.0f);
    renderViewport(0, 0, displayWidth, displayHeight);
    renderClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    Tessellator *tessellator = &Tessellator::instance;
    renderDisable(RenderCapability::Lighting);
    renderEnable(RenderCapability::Texture2D);
    renderDisable(RenderCapability::Fog);
    renderBindTexture(renderEngine->getTexture("/title/mojang.png"));
    tessellator->startDrawingQuads();
    tessellator->setColorOpaque_I(0xffffff);
    tessellator->addVertexWithUV(0.0,          displayHeight, 0.0, 0.0, 0.0);
    tessellator->addVertexWithUV(displayWidth,  displayHeight, 0.0, 0.0, 0.0);
    tessellator->addVertexWithUV(displayWidth,  0.0,           0.0, 0.0, 0.0);
    tessellator->addVertexWithUV(0.0,           0.0,           0.0, 0.0, 0.0);
    tessellator->draw();

    int_t c  = 0x100;
    int_t c1 = 0x100;
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    tessellator->setColorOpaque_I(0xffffff);
    drawSplashScreenTexturedModalRect((scaledresolution.getScaledWidth() - c) / 2,
                (scaledresolution.getScaledHeight() - c1) / 2,
                0, 0, c, c1);

    renderDisable(RenderCapability::Lighting);
    renderDisable(RenderCapability::Fog);
    renderEnable(RenderCapability::AlphaTest);
    renderAlphaFunc(RenderCompare::Greater, 0.1f);
    lwjgl::Display::swapBuffers();
}

void Minecraft::drawSplashScreenTexturedModalRect(int_t i, int_t j, int_t k, int_t l, int_t i1, int_t j1)
{
    float f  = 0.00390625f;
    float f1 = 0.00390625f;
    Tessellator *tessellator = &Tessellator::instance;
    tessellator->startDrawingQuads();
    tessellator->addVertexWithUV(i + 0,  j + j1, 0.0, (float)(k + 0)  * f,  (float)(l + j1) * f1);
    tessellator->addVertexWithUV(i + i1, j + j1, 0.0, (float)(k + i1) * f,  (float)(l + j1) * f1);
    tessellator->addVertexWithUV(i + i1, j + 0,  0.0, (float)(k + i1) * f,  (float)(l + 0)  * f1);
    tessellator->addVertexWithUV(i + 0,  j + 0,  0.0, (float)(k + 0)  * f,  (float)(l + 0)  * f1);
    tessellator->draw();
}

// ─── GL error check ──────────────────────────────────────────────────────────

void Minecraft::checkGLError(const std::string &s)
{
    const int err = renderGetError();
    if (err == 0)
        return;

    static unsigned errorCount = 0;
    const unsigned count = ++errorCount;
    if (count <= 4 || (count & (count - 1)) == 0)
        MC_LOG_ERROR("render", "render error at=%s code=0x%x count=%u\n",
                     s.c_str(), (unsigned)err, count);
}

// ─── shutdown / focus ────────────────────────────────────────────────────────

void Minecraft::shutdown()
{
    running = false;
}

void Minecraft::setIngameFocus()
{
    if (mouseHelper == nullptr || !lwjgl::Display::isActive())
        return;
    if (inGameHasFocus)
        return;
    inGameHasFocus = true;
    mouseHelper->grabMouseCursor();
    displayGuiScreen(nullptr);
    leftClickCounter  = 10000;
    mouseTicksRan     = ticksRan + 10000;
}

void Minecraft::setIngameNotInFocus()
{
    if (!inGameHasFocus)
        return;
    if (mouseHelper == nullptr)
    {
        inGameHasFocus = false;
        return;
    }
    KeyBinding::unPressAllKeys();
    if (thePlayer != nullptr)
        thePlayer->resetPlayerKeyState();
    inGameHasFocus = false;
    mouseHelper->ungrabMouseCursor();
}

#if PLATFORM_EXIT_PROCESS_ON_SHUTDOWN
#if XBOX_AUTOPILOT
// D:\autoexit.txt "ticks hold": leaves from the main menu after that many ticks;
// hold=0 skips holdForExit() to reproduce the crash it prevents.
static bool s_testSkipHold = false;
#endif
static void exitProcess()
{
#if XBOX_AUTOPILOT
    if (s_testSkipHold)
        exit(0);
#endif
    // exit() runs static destructors, some of them in the network section.
    if (!NetCodeSection::holdForExit())
        _exit(0);
    exit(0);
}
#endif

void Minecraft::shutdownMinecraftApplet()
{
    try
    {
        if (gameSettings != nullptr)
            gameSettings->flushPendingSave(true);
        statFileWriter->prepareStatsForSync();
        statFileWriter->syncStats();

        try
        {
            if (downloadResourcesThread != nullptr)
                downloadResourcesThread->closeMinecraft();
        }
        catch (...) {}

        MC_LOG_INFO("client", "Stopping!\n");

        try { changeWorld1(nullptr); } catch (...) {}
        // No habra mas runTick que vacie la cola diferida: borrar el jugador y
        // los mundos ahora (en shutdown no hay ningun World::tick() en la pila).
        try { flushDeferredPlayers(); } catch (...) {}
        try
        {
            for (World *w : worldsToDelete)
                delete w;
            worldsToDelete.clear();
            AxisAlignedBB::trimBoundingBoxPool();
            Vec3D::trimVectorPool();
        }
        catch (...) {}
        try { GLAllocation::deleteTexturesAndDisplayLists(); } catch (...) {}

        sndManager->closeMinecraft();
    }
    catch (...)
    {
        lwjgl::Display::swapBuffers();
#if PLATFORM_EXIT_PROCESS_ON_SHUTDOWN
        if (!hasCrashed)
            exitProcess();
#else
        return;
#endif
    }
    lwjgl::Display::swapBuffers();
#if PLATFORM_EXIT_PROCESS_ON_SHUTDOWN
    if (!hasCrashed)
        exitProcess();
#else
    return;
#endif
}

// ─── Main game loop ──────────────────────────────────────────────────────────

void Minecraft::run()
{
    running = true;

    PLATFORM_BOOT_LOG(PLATFORM_BOOT_PREFIX " run() begin\n");

    XboxWatchdog_Init();

    try
    {
        startGame();
    }
    catch (const std::exception &e)
    {
        MC_LOG_ERROR("client", "startGame exception: %s\n", e.what());
        onMinecraftCrash(new UnexpectedThrowable(std::string("Failed to start game: ") + e.what()));
        return;
    }
    catch (...)
    {
        MC_LOG_ERROR("client", "startGame exception: unknown\n");
        onMinecraftCrash(new UnexpectedThrowable("Failed to start game"));
        return;
    }

    try
    {
        long_t l = System::currentTimeMillis();
        int_t i  = 0;

        // CPU/GPU frame-time split for the F3 overlay (see cpuUsagePercent /
        // gpuUsagePercent in Minecraft.h). Accumulated every loop iteration,
        // turned into a percentage once a second below.
        long_t cpuGpuFrameNs = 0L;
        long_t cpuGpuSwapNs = 0L;


        while (running)
        {
#if XBOX_WATCHDOG_ENABLED
            g_mainFrameCount++;
            g_mainPhase = "frameBegin";
            g_mainSubphase = "-";
#endif
            try
            {
                const long_t clientFrameStartNs = System::nanoTime();
                long_t clientRenderNs = 0;
                ClientProfiler::frameBegin();
                PlatformStreamingFrameBudget::beginFrame();
                AxisAlignedBB::clearBoundingBoxPool();
                Vec3D::initialize();

                if (lwjgl::Display::isCloseRequested())
                    shutdown();

                if (isGamePaused && theWorld != nullptr)
                {
                    float f = timer->renderPartialTicks;
                    timer->updateTimer();
                    timer->renderPartialTicks = f;
                }
                else
                {
                    timer->updateTimer();
                }

                long_t l1 = System::nanoTime();
                const int_t clientTicksThisFrame = timer->elapsedTicks;
                for (int_t j = 0; j < timer->elapsedTicks; j++)
                {
                    ticksRan++;
                    try
                    {
                        runTick();
                    }
                    catch (const MinecraftException &)
                    {
                        // Java only catches MinecraftException here (the session-lock conflict).
                        // Any other exception must propagate so the real error surfaces instead of
                        // being misreported as a "Level save conflict".
                        World *leakedWorld = theWorld;
                        theWorld = nullptr;
                        changeWorld1(nullptr);
                        // Java relied on GC here; with theWorld nulled, changeWorld1 sees no
                        // oldWorld and skips the save (correct for a lock conflict). Free it ourselves.
                        delete leakedWorld;
                        displayGuiScreen(new GuiConflictWarning());
                    }
                }
                long_t l2 = System::nanoTime() - l1;
                ClientProfiler::ticks(l2, clientTicksThisFrame);
                checkGLError("Pre render");
                RenderBlocks::fancyGrass = gameSettings->fancyGraphics;
                sndManager->setListenerPosition(thePlayer, timer->renderPartialTicks);
                renderEnable(RenderCapability::Texture2D);

                const long_t clientLightingStartNs = System::nanoTime();
                XBOX_WATCHDOG_PHASE("light");
                if (theWorld != nullptr)
                    theWorld->updatingLighting();
                ClientProfiler::lighting(System::nanoTime() - clientLightingStartNs);

                const long_t swapStartNs = System::nanoTime();
                if (!lwjgl::Keyboard::isKeyDown(0x41))
                {
                    XBOX_WATCHDOG_PHASE("display_normal");
                    lwjgl::Display::update();
                }
                ClientProfiler::displayUpdate(System::nanoTime() - swapStartNs);
                const long_t swapEndNs = System::nanoTime();
                cpuGpuSwapNs += swapEndNs - swapStartNs;
                cpuGpuFrameNs += swapEndNs - l1;

                if (thePlayer != nullptr && thePlayer->isEntityInsideOpaqueBlock())
                    gameSettings->thirdPersonView = 0;

                if (!skipRenderWorld)
                {
                    if (playerController != nullptr)
                        playerController->setPartialTime(timer->renderPartialTicks);

                    static int_t heapValidationRenderFrames = 0;
                    const bool validateHeapThisFrame = heapValidationRenderFrames < 16;
                    if (validateHeapThisFrame)
                        validateProcessHeap("before world render");

                    const long_t clientRenderStartNs = System::nanoTime();
                    XBOX_WATCHDOG_PHASE("render");
                    entityRenderer->updateCameraAndRender(timer->renderPartialTicks);
                    clientRenderNs = System::nanoTime() - clientRenderStartNs;
                    ClientProfiler::render(clientRenderNs);

                    if (validateHeapThisFrame)
                    {
                        validateProcessHeap("after world render");
                        ++heapValidationRenderFrames;
                    }
                }

                ClientProfiler::frameEnd(
                    System::nanoTime() - clientFrameStartNs,
                    l2, clientRenderNs, clientTicksThisFrame,
                    WorldRenderer::chunksUpdated, theWorld, renderGlobal);

                if (!lwjgl::Display::isActive())
                {
                    if (fullscreen)
                        toggleFullscreen();
                    PlatformCompat::delay(10);
                }

#if PLATFORM_SHOW_LAGOMETER
                if (gameSettings->showDebugInfo)
                    displayDebugInfo(l2);
                else
                    prevFrameTime = System::nanoTime();
#else
                // Lagometer compiled out (PLATFORM_SHOW_LAGOMETER). Only the
                // frame-time histogram goes away; the F3 text readout is drawn
                // by GuiIngame and is unaffected. Keep the timestamp fresh so
                // re-enabling never starts from a stale delta.
                (void)l2;
                prevFrameTime = System::nanoTime();
#endif

                guiAchievement->updateAchievementWindow();

                // Last point in the iteration at which anything draws, and the
                // reason this sits here rather than after screenshotListener():
                // the alternate swap below has to stay the next call the backend
                // sees, so that the key-held path still presents the frame this
                // closes rather than an empty one.
                //
                // On the normal path the next Display::update() is a whole tick
                // and a lighting pass away, and closing the frame now lets the
                // backend overlap its present work with them instead of doing it
                // inside the swap. Everything between here and that swap changes
                // tracked state only; nothing submits geometry.
                renderSubmitFrame();

                if (lwjgl::Keyboard::isKeyDown(0x41))
                {
                    XBOX_WATCHDOG_PHASE("display_held");
                    lwjgl::Display::update();
                }

                screenshotListener();

                // Resize check (no AWT canvas; use Display size directly)
                {
                    int_t w = lwjgl::Display::getDisplayMode().getWidth();
                    int_t h = lwjgl::Display::getDisplayMode().getHeight();
                    if (!fullscreen && (w != displayWidth || h != displayHeight))
                    {
                        displayWidth  = (w  <= 0) ? 1 : w;
                        displayHeight = (h <= 0) ? 1 : h;
                        resize(displayWidth, displayHeight);
                    }
                }

                checkGLError("Post render");

#if PLATFORM_ASYNC_CHUNK_GENERATION && PLATFORM_XBOX
                if (theWorld != nullptr && theWorld->getIChunkProvider() != nullptr)
                {
                    if (ChunkProvider* p = dynamic_cast<ChunkProvider*>(theWorld->getIChunkProvider()))
                    {
                        if (p->hasPendingAsyncWork())
                        {
                            PlatformCompat::delay(1);
                        }
                    }
                }
#endif
                i++;
                // With two players on one console a pause menu (either one's)
                // must not stop the other player, as on the Legacy editions.
                isGamePaused = !isMultiplayerWorld() &&
                               currentScreen != nullptr &&
                               currentScreen->doesGuiPauseGame() &&
                               !(splitScreenActive && thePlayer2 != nullptr);

                while (System::currentTimeMillis() >= l + 1000L)
                {
                    debug = std::to_string(i) + " fps, " +
                            std::to_string(WorldRenderer::chunksUpdated) + " chunk updates";
                    if (cpuGpuFrameNs > 0L)
                    {
                        gpuUsagePercent = (float)(100.0 * (double)cpuGpuSwapNs / (double)cpuGpuFrameNs);
                        cpuUsagePercent = 100.0f - gpuUsagePercent;
                    }
                    cpuGpuFrameNs = 0L;
                    cpuGpuSwapNs = 0L;
                    WorldRenderer::chunksUpdated = 0;
                    l += 1000L;
                    i = 0;

                }
            }
            catch (const MinecraftException &)
            {
                World *leakedWorld = theWorld;
                theWorld = nullptr;
                changeWorld1(nullptr);
                // See note above: free the orphaned world the Java GC would have collected.
                delete leakedWorld;
                displayGuiScreen(new GuiConflictWarning());
            }
            catch (const std::bad_alloc &)
            {
                // Java: catch(OutOfMemoryError)
                platformCaptureBadAlloc();
                MC_LOG_ERROR("memory", "out of memory in stage '%s'\n", WorldLoadTrace::takeFailedStage());
                freeMemoryForCrash();
                MC_LOG_ERROR("memory", "after OOM cleanup: free=%ldKB\n", platformHeapFreeKb());
                try
                {
#if PLATFORM_RETURN_TO_MENU_ON_OOM
                    // The failed world has been released above; continuing it
                    // would risk saving incomplete state.  This switch only hides
                    // the verbose diagnostic page and returns safely to the menu.
                    displayGuiScreen(new GuiMainMenu());
#else
                    displayGuiScreen(new GuiErrorScreen());
#endif
                }
                catch (...)
                {
                    MC_LOG_ERROR("memory", "OOM recovery screen failed; clearing screen without hanging\n");
                    try { displayGuiScreen(nullptr); } catch (...) {}
                }
            }
        }
    }
    catch (const std::exception &throwable)
    {
        // Java: catch(Throwable) -> print stack trace + onMinecraftCrash.
        // Surface the real error instead of swallowing it.
        freeMemoryForCrash();
        MC_LOG_ERROR("crash", "Unexpected error: %s\n", throwable.what());
        // On PS2/Wii, Minecraft::displayUnexpectedThrowable() only ever shows
        // unexpectedthrowable->description on screen -- MinecraftImpl's
        // fuller PanelCrashReport (which pulls what() back out of the stored
        // exception_ptr) is PC-only, see start(). Fold what() in here so the
        // console crash screen names the actual exception instead of always
        // reading "Unexpected error" with no way to tell one crash from another
        // without a USB Gecko / Dolphin log.
        onMinecraftCrash(new UnexpectedThrowable(std::string("Unexpected error: ") + throwable.what()));
    }
    catch (...)
    {
        freeMemoryForCrash();
        MC_LOG_ERROR("crash", "Unexpected error (non-std exception)\n");
        onMinecraftCrash(new UnexpectedThrowable("Unexpected error"));
    }

    shutdownMinecraftApplet();
}

// ─── freeMemoryForCrash ────────────────────────────────────────────────────────────

void Minecraft::freeMemoryForCrash()
{
    try { std::memset(field_28006_b, 0, sizeof(field_28006_b)); } catch (...) {}
    try
    {
        if (effectRenderer != nullptr)
            effectRenderer->clearEffects(nullptr);
    }
    catch (...) {}
    try
    {
        if (renderGlobal != nullptr)
            renderGlobal->clearWorldRenderers();
    }
    catch (...) {}
    try
    {
        if (renderEngine != nullptr)
            renderEngine->clearDecodedTextureCache();
    }
    catch (...) {}
    try
    {
        AxisAlignedBB::trimBoundingBoxPool();
        Vec3D::trimVectorPool();
    }
    catch (...) {}

    // On low-memory OOM teardown, drop the world directly without trying to
    // allocate NBT save trees (which failed with cascading bad_alloc) and
    // delete deferred worlds immediately so the main menu has free RAM.
    const long freeKbBeforeWorld = platformHeapFreeKb();
    if (theWorld != nullptr && freeKbBeforeWorld >= 0 && freeKbBeforeWorld < 4096)
    {
        World *failedWorld = theWorld;
        theWorld = nullptr;
        thePlayer = nullptr;
        thePlayerOne = nullptr;
        renderViewEntity = nullptr;
        try
        {
            if (renderGlobal != nullptr)
                renderGlobal->changeWorld(nullptr);
        }
        catch (...) {}
        try
        {
            if (effectRenderer != nullptr)
                effectRenderer->clearEffects(nullptr);
        }
        catch (...) {}
        try { delete failedWorld; } catch (...) {}
    }
    else
    {
        try { changeWorld1(nullptr); } catch (...) {}
    }

    try
    {
        std::vector<World *> worlds;
        worlds.swap(worldsToDelete);
        for (World *w : worlds)
            delete w;
    }
    catch (...) {}
    try
    {
        std::vector<EntityPlayerSP *> players;
        players.swap(playersToDelete);
        for (EntityPlayerSP *p : players)
            delete p;
    }
    catch (...) {}
    try
    {
        AxisAlignedBB::trimBoundingBoxPool();
        Vec3D::trimVectorPool();
        IntCache::releaseAll();
    }
    catch (...) {}
}

// ─── screenshotListener ──────────────────────────────────────────────────────

void Minecraft::screenshotListener()
{
    // F2 = 0x3C
    if (lwjgl::Keyboard::isKeyDown(0x3C))
    {
        if (!isTakingScreenshot)
        {
            isTakingScreenshot = true;
            ingameGUI->addChatMessage(
                ScreenShotHelper::saveScreenshot(
                    minecraftDir->toString(), displayWidth, displayHeight));
        }
    }
    else
    {
        isTakingScreenshot = false;
    }
}

// ─── displayDebugInfo ────────────────────────────────────────────────────────

void Minecraft::displayDebugInfo(long_t l)
{
    constexpr long_t l1 = 0xfe502aL;
    const int_t logicalDisplayWidth = ConsoleAspectRatio::getLogicalWidth(
        displayWidth, displayHeight, gameSettings->widescreen);
    const int_t logicalDisplayHeight = ConsoleAspectRatio::getLogicalHeight(displayHeight);

    if (prevFrameTime == -1L)
        prevFrameTime = System::nanoTime();

    long_t l2 = System::nanoTime();
    tickTimes[numRecordedFrameTimes & (512 - 1)] = l;
    frameTimes[numRecordedFrameTimes++ & (512 - 1)] = l2 - prevFrameTime;
    prevFrameTime = l2;

    renderClear(RenderClearMask::Depth);
    renderMatrixMode(RenderMatrixMode::Projection);
    renderLoadIdentity();
    renderOrtho(0.0, logicalDisplayWidth, logicalDisplayHeight, 0.0, 1000.0, 3000.0);
    renderMatrixMode(RenderMatrixMode::ModelView);
    renderLoadIdentity();
    renderTranslate(0.0f, 0.0f, -2000.0f);
    renderLineWidth(1.0f);
    renderDisable(RenderCapability::Texture2D);

    Tessellator *tessellator = &Tessellator::instance;
    int_t i = (int_t)(l1 / 0x30d40L);

    tessellator->startDrawing(renderPrimitiveValue(RenderPrimitive::Quads));
    tessellator->setColorOpaque_I(0x20000000);
    tessellator->addVertex(0.0,               logicalDisplayHeight - i, 0.0);
    tessellator->addVertex(0.0,               logicalDisplayHeight,     0.0);
    tessellator->addVertex(512,               logicalDisplayHeight,     0.0);
    tessellator->addVertex(512,               logicalDisplayHeight - i, 0.0);
    tessellator->setColorOpaque_I(0x20200000);
    tessellator->addVertex(0.0,               logicalDisplayHeight - i * 2, 0.0);
    tessellator->addVertex(0.0,               logicalDisplayHeight - i,     0.0);
    tessellator->addVertex(512,               logicalDisplayHeight - i,     0.0);
    tessellator->addVertex(512,               logicalDisplayHeight - i * 2, 0.0);
    tessellator->draw();

    long_t l3 = 0L;
    for (int_t j = 0; j < 512; j++)
        l3 += frameTimes[j];

    int_t k = (int_t)(l3 / 0x30d40L / 512L);

    tessellator->startDrawing(renderPrimitiveValue(RenderPrimitive::Quads));
    tessellator->setColorOpaque_I(0x20400000);
    tessellator->addVertex(0.0,  logicalDisplayHeight - k, 0.0);
    tessellator->addVertex(0.0,  logicalDisplayHeight,     0.0);
    tessellator->addVertex(512,  logicalDisplayHeight,     0.0);
    tessellator->addVertex(512,  logicalDisplayHeight - k, 0.0);
    tessellator->draw();

    tessellator->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
    for (int_t i1 = 0; i1 < 512; i1++)
    {
        int_t j1 = ((i1 - numRecordedFrameTimes & 511) * 255) / 512;
        int_t k1 = (j1 * j1) / 255;
        k1 = (k1 * k1) / 255;
        int_t i2 = (k1 * k1) / 255;
        i2 = (i2 * i2) / 255;
        if (frameTimes[i1] > l1)
            tessellator->setColorOpaque_I(0xff000000 + k1 * 0x10000);
        else
            tessellator->setColorOpaque_I(0xff000000 + k1 * 256);

        long_t l4 = frameTimes[i1] / 0x30d40L;
        long_t l5 = tickTimes[i1]  / 0x30d40L;
        tessellator->addVertex((float)i1 + 0.5f, (float)(logicalDisplayHeight - l4) + 0.5f, 0.0);
        tessellator->addVertex((float)i1 + 0.5f, (float)logicalDisplayHeight        + 0.5f, 0.0);
        tessellator->setColorOpaque_I(0xff000000 + k1 * 0x10000 + k1 * 256 + k1);
        tessellator->addVertex((float)i1 + 0.5f, (float)(logicalDisplayHeight - l4)       + 0.5f, 0.0);
        tessellator->addVertex((float)i1 + 0.5f, (float)(logicalDisplayHeight - (l4 - l5)) + 0.5f, 0.0);
    }
    tessellator->draw();
    renderEnable(RenderCapability::Texture2D);
}

void Minecraft::displayInGameMenu()
{
    if (currentScreen != nullptr)
        return;
    displayGuiScreen(new GuiIngameMenu());
}

// ─── displayGuiScreen ────────────────────────────────────────────────────────

void Minecraft::displayGuiScreen(GuiScreen *guiscreen)
{
    if (dynamic_cast<GuiUnused *>(currentScreen) != nullptr)
        return;
    // Back to the game: write the options changed in the menus now, once.
    if (guiscreen == nullptr && gameSettings != nullptr)
        gameSettings->flushPendingSave(true);
    if (currentScreen != nullptr)
        currentScreen->onGuiClosed();
#if PLATFORM_HAS_VIRTUAL_KEYBOARD
    // A text field of the old screen must not keep the on-screen keyboard:
    // the next screen (a second Create World or Add Server) would otherwise
    // inherit a stale focusedField pointer or locked text-input pad state.
    VirtualKeyboard::instance().releaseFocus();
#endif
#if PLATFORM_SYNC_STATS_ON_GUI_CHANGE
    if (dynamic_cast<GuiMainMenu *>(guiscreen) != nullptr)
        statFileWriter->prepareStatsForSync();
    statFileWriter->syncStats();
#endif

    if (guiscreen == nullptr && theWorld == nullptr)
        guiscreen = new GuiMainMenu();
    else if (guiscreen == nullptr && thePlayer != nullptr && thePlayer->getHealth() <= 0.0f)
        guiscreen = new GuiGameOver();

    if (dynamic_cast<GuiMainMenu *>(guiscreen) != nullptr)
        ingameGUI->clearChatMessages();

    currentScreen = guiscreen;
    MC_LOG_INFO("gui", "screen -> %s\n", guiscreen != nullptr ? typeid(*guiscreen).name() : "(none)");
#if PLATFORM_XBOX
    // The loading screens draw the menu panorama again after world entry
    // released it; release it once more when play actually starts.
    static World *s_menuAssetsReleasedFor = nullptr;
    if (guiscreen == nullptr && theWorld != nullptr && theWorld != s_menuAssetsReleasedFor)
    {
        s_menuAssetsReleasedFor = theWorld;
        ClientPlatformPolicy::releaseWorldEntryAssets(renderEngine);
    }
#endif
    if (guiscreen != nullptr)
    {
        // Track every screen we create. Java relied on GC; in C++ a screen and its
        // buttons leak unless we free them. We can't free on every transition because
        // child screens keep a parentScreen pointer (back-stack), so we defer to
        // purgeOwnedGuiScreens(), called once the whole stack is abandoned.
        // If this exact pointer was scrapped but not yet freed, revive it.
        for (size_t i = 0; i < guiScreensToDelete.size(); i++)
            if (guiScreensToDelete[i] == guiscreen)
            {
                guiScreensToDelete.erase(guiScreensToDelete.begin() + i);
                break;
            }
        bool tracked = false;
        for (GuiScreen *s : ownedGuiScreens)
            if (s == guiscreen) { tracked = true; break; }
        if (!tracked)
            ownedGuiScreens.push_back(guiscreen);

        setIngameNotInFocus();
        ScaledResolution scaledresolution(gameSettings, displayWidth, displayHeight);
        int_t i = scaledresolution.getScaledWidth();
        int_t j = scaledresolution.getScaledHeight();
        guiscreen->setWorldAndResolution(this, i, j);
        skipRenderWorld = false;
    }
    else
    {
        setIngameFocus();
        // Back to gameplay: the menu stack is fully abandoned, so no screen references
        // another anymore -> safe to destroy them all at once.
        purgeOwnedGuiScreens();
        if (screenOwnedByPlayer2)
        {
            screenOwnedByPlayer2 = false;
            if (thePlayerOne != nullptr)
                thePlayer = thePlayerOne;
#if PLATFORM_PS2
            ps2SetMenuPad(0);
            ps2SetMenuOwnerPad(-1);
#elif PLATFORM_XBOX
            XboxPad::setMenuPlayer(0);
#endif
        }
        else
        {
            screenOwnedByPlayer2 = false;
#if PLATFORM_PS2
            ps2SetMenuOwnerPad(-1);
#endif
        }
    }
}

void Minecraft::scheduleGuiScreenDeletion(GuiScreen *screen)
{
    if (screen == nullptr)
        return;
    for (GuiScreen *s : guiScreensToDelete)
    {
        if (s == screen)
            return;
    }
    guiScreensToDelete.push_back(screen);
}

void Minecraft::purgeOwnedGuiScreens()
{
    // DEFER the actual delete: this is reached from inside a screen's own input
    // handler (a screen closing itself via displayGuiScreen(nullptr)), so deleting
    // synchronously would free a screen whose method is still on the stack
    // (use-after-free, e.g. a GuiTextField touched after the screen dies). The
    // scrap list is flushed at the top of runTick where no screen code is running.
    for (GuiScreen *s : ownedGuiScreens)
    {
        if (s != currentScreen && s != playerScreens[0] && s != playerScreens[1] && s != otherPlayerScreen)
            scheduleGuiScreenDeletion(s);
    }
    ownedGuiScreens.clear();
    if (currentScreen != nullptr)
        ownedGuiScreens.push_back(currentScreen);
    if (playerScreens[0] != nullptr && playerScreens[0] != currentScreen)
        ownedGuiScreens.push_back(playerScreens[0]);
    if (playerScreens[1] != nullptr && playerScreens[1] != currentScreen)
        ownedGuiScreens.push_back(playerScreens[1]);
}

void Minecraft::displayPlayerScreen(int playerIndex, GuiScreen *screen)
{
    if (playerIndex < 0 || playerIndex >= 2)
        return;

#if PLATFORM_XBOX
    if (playerIndex == 1)
    {
        const bool wasInContext = inPlayer2Context();
        if (!wasInContext) enterPlayer2Context();
        displayGuiScreen(screen);
        if (!wasInContext) leavePlayer2Context();
    }
    else
    {
        const bool wasInContext = inPlayer2Context();
        if (wasInContext) leavePlayer2Context();
        displayGuiScreen(screen);
        if (wasInContext) enterPlayer2Context();
    }
#else
    if (!isSplitScreenActive())
    {
        if (playerIndex == 0)
            displayGuiScreen(screen);
        return;
    }

    if (playerScreens[playerIndex] != nullptr)
    {
        playerScreens[playerIndex]->onGuiClosed();
        scheduleGuiScreenDeletion(playerScreens[playerIndex]);
        playerScreens[playerIndex] = nullptr;
    }

    playerScreens[playerIndex] = screen;
    if (screen != nullptr)
    {
        screen->setOwnerPlayerIndex(playerIndex);

        for (size_t i = 0; i < guiScreensToDelete.size(); i++)
        {
            if (guiScreensToDelete[i] == screen)
            {
                guiScreensToDelete.erase(guiScreensToDelete.begin() + i);
                break;
            }
        }
        bool tracked = false;
        for (GuiScreen *s : ownedGuiScreens)
        {
            if (s == screen) { tracked = true; break; }
        }
        if (!tracked)
            ownedGuiScreens.push_back(screen);

        const bool verticalSplit = gameSettings != nullptr && gameSettings->splitscreenVertical;
        const int viewW = verticalSplit ? (displayWidth / 2) : displayWidth;
        const int viewH = verticalSplit ? displayHeight : (displayHeight / 2);
        ScaledResolution scaledresolution(gameSettings, viewW, viewH);
        int w = scaledresolution.getScaledWidth();
        int h = scaledresolution.getScaledHeight();
        screen->setWorldAndResolution(this, w, h);
        resetPlayerCursor(playerIndex, static_cast<float>(w) * 0.5f, static_cast<float>(h) * 0.5f);
    }
    else
    {
        purgeOwnedGuiScreens();
    }
#endif
}

GuiScreen *Minecraft::getPlayerScreen(int playerIndex) const
{
#if PLATFORM_XBOX
    if (playerIndex == 1) return player2Screen();
    if (playerIndex == 0) return player1Screen();
    return nullptr;
#else
    if (playerIndex >= 0 && playerIndex < 2)
        return playerScreens[playerIndex];
    return nullptr;
#endif
}

void Minecraft::closePlayerScreen(int playerIndex)
{
    displayPlayerScreen(playerIndex, nullptr);
    if (playerIndex == 0)
    {
        ignorePauseMenuTicks = 3;
#if PLATFORM_PS2 || PLATFORM_WII
        lwjgl::Keyboard::clearEvents();
#endif
    }
}

bool Minecraft::isPlayerScreenActive(int playerIndex) const
{
#if PLATFORM_XBOX
    return getPlayerScreen(playerIndex) != nullptr;
#else
    if (playerIndex >= 0 && playerIndex < 2)
        return playerScreens[playerIndex] != nullptr;
    return false;
#endif
}

float Minecraft::getPlayerCursorX(int playerIndex) const
{
    if (playerIndex >= 0 && playerIndex < 2)
        return playerCursorX[playerIndex];
    return 0.0f;
}

float Minecraft::getPlayerCursorY(int playerIndex) const
{
    if (playerIndex >= 0 && playerIndex < 2)
        return playerCursorY[playerIndex];
    return 0.0f;
}

void Minecraft::setPlayerCursor(int playerIndex, float x, float y)
{
    if (playerIndex >= 0 && playerIndex < 2)
    {
        playerCursorX[playerIndex] = x;
        playerCursorY[playerIndex] = y;
        playerCursorInitialized[playerIndex] = true;
    }
}

void Minecraft::resetPlayerCursor(int playerIndex, float defaultX, float defaultY)
{
    if (playerIndex >= 0 && playerIndex < 2)
    {
        playerCursorX[playerIndex] = defaultX;
        playerCursorY[playerIndex] = defaultY;
        playerCursorInitialized[playerIndex] = true;
    }
}

// ─── Mouse click helpers ──────────────────────────────────────────────────────

void Minecraft::clickMouse(int_t i, bool flag)
{
    if (!flag)
        leftClickCounter = 0;
    if (i == 0 && leftClickCounter > 0)
        return;

    if (flag && objectMouseOver != nullptr &&
        objectMouseOver->typeOfHit == EnumMovingObjectType::TILE && i == 0)
    {
        int_t j = objectMouseOver->blockX;
        int_t k = objectMouseOver->blockY;
        int_t lv = objectMouseOver->blockZ;
        playerController->sendBlockRemoving(j, k, lv, objectMouseOver->sideHit);
        if (thePlayer->canPlayerEdit(j, k, lv))
        {
            effectRenderer->addBlockHitEffects(j, k, lv, objectMouseOver->sideHit);
            thePlayer->swingItem();
        }
    }
    else if (!(player2Mining && !inPlayer2Context()))
    {
        playerController->resetBlockRemoving();
    }
}

void Minecraft::clickMouse(int_t i)
{
    if (i == 0 && leftClickCounter > 0)
        return;
    if (i == 0)
        thePlayer->swingItem();
    if (i == 1)
        rightClickDelayTimer = 4;

    bool flag = true;
    bool rightActed = false;
    if (objectMouseOver == nullptr)
    {
        if (i == 0 && playerController->isNotCreative())
            leftClickCounter = 10;
    }
    else if (objectMouseOver->typeOfHit == EnumMovingObjectType::ENTITY)
    {
        if (i == 0)
            playerController->attackEntity(thePlayer, objectMouseOver->entityHit);
        if (i == 1)
            playerController->interactWithEntity(thePlayer, objectMouseOver->entityHit);
    }
    else if (objectMouseOver->typeOfHit == EnumMovingObjectType::TILE)
    {
        int_t j  = objectMouseOver->blockX;
        int_t k  = objectMouseOver->blockY;
        int_t lv = objectMouseOver->blockZ;
        int_t i1 = objectMouseOver->sideHit;
        if (i == 0)
        {
            playerController->clickBlock(j, k, lv, objectMouseOver->sideHit);
        }
        else
        {
            ItemStack *itemstack1 = thePlayer->inventory->getCurrentItem();
            int_t j1 = (itemstack1 == nullptr) ? 0 : itemstack1->stackSize;
            if (playerController->sendPlaceBlock(thePlayer, theWorld, itemstack1, j, k, lv, i1))
            {
                flag = false;
                rightActed = true;
                if (AdminHooks::on(AdminHooks::Build))
                    AdminHooks::onBlockPlaced(j, k, lv, i1);
                thePlayer->swingItem();
                if (itemstack1 == nullptr)
                    return;
                if (itemstack1->stackSize == 0)
                {
                    delete itemstack1;
                    thePlayer->inventory->mainInventory[thePlayer->inventory->currentItem] = nullptr;
                }
                else if (itemstack1->stackSize != j1 || playerController->isInCreativeMode())
                {
                    entityRenderer->getItemRenderer()->resetEquippedProgressAfterBlockPlace();
                }
            }

        }
    }

    InventoryPlayer *inv = thePlayer->inventory;
    const bool localOffhand = inv != nullptr && inv->offhandInventory != nullptr &&
        theWorld != nullptr && !theWorld->multiplayerWorld && NewFeatures::enabledForWorld(theWorld) &&
        inv->currentItem >= 0 && inv->currentItem < 9;
    if (flag && i == 1)
    {
        ItemStack *itemstack = inv != nullptr ? inv->getCurrentItem() : nullptr;
        // 1.16.5 removed sword blocking in favour of the shield: when holding
        // a sword in the main hand and a shield in the offhand, skip 1.5.2
        // sword blocking so LT raises the shield instead (sword alone still blocks).
        const bool deferSwordToOffhandShield = localOffhand && itemstack != nullptr &&
            dynamic_cast<ItemSword *>(itemstack->getItem()) != nullptr &&
            ItemShield::isShield(inv->offhandInventory);
        if (itemstack != nullptr && !deferSwordToOffhandShield &&
            playerController->sendUseItem(thePlayer, theWorld, itemstack))
        {
            rightActed = true;
            entityRenderer->getItemRenderer()->resetEquippedProgressAfterItemUse();
        }
    }

    // 1.16.5 Minecraft.startUseItem: try MAIN_HAND, then OFF_HAND, stopping at
    // the first hand that did something. The 1.5.2 use code only knows the
    // selected hotbar slot, so the offhand stack is put there for the second
    // try and swapped back after; an item it starts using (food, bow, shield)
    // is then followed in the offhand by EntityPlayer::itemInUseOffhand.
    if (i == 1 && !rightActed && !thePlayer->isUsingItem() && localOffhand)
    {
        inv->swapOffhand();
        ItemStack *off = inv->getCurrentItem();
        bool offActed = false;
        if (objectMouseOver != nullptr && objectMouseOver->typeOfHit == EnumMovingObjectType::TILE)
        {
            const int_t size = off->stackSize;
            if (playerController->sendPlaceBlock(thePlayer, theWorld, off, objectMouseOver->blockX, objectMouseOver->blockY,
                                                 objectMouseOver->blockZ, objectMouseOver->sideHit))
            {
                offActed = true;
                thePlayer->swingItem();
                ItemStack *now = inv->mainInventory[inv->currentItem];
                if (now != nullptr && now->stackSize == 0)
                {
                    delete now;
                    inv->mainInventory[inv->currentItem] = nullptr;
                }
                else if (now != nullptr && (now->stackSize != size || playerController->isInCreativeMode()))
                    entityRenderer->getItemRenderer()->resetOffhandEquippedProgress();
            }
        }
        if (!offActed && inv->getCurrentItem() != nullptr &&
            playerController->sendUseItem(thePlayer, theWorld, inv->getCurrentItem()))
            entityRenderer->getItemRenderer()->resetOffhandEquippedProgress();
        const bool startedUsing = thePlayer->isUsingItem();
        inv->swapOffhand();
        if (startedUsing)
            thePlayer->markItemInUseOffhand(inv->offhandInventory);
    }
}

void Minecraft::clickMiddleMouseButton()
{
    if (objectMouseOver == nullptr || theWorld == nullptr || thePlayer == nullptr)
        return;

    const bool creative = thePlayer->capabilities.isCreativeMode;
    int_t itemId = theWorld->getBlockId(objectMouseOver->blockX, objectMouseOver->blockY, objectMouseOver->blockZ);
    if (!creative)
    {
        if (itemId == Block::grass->blockID) itemId = Block::dirt->blockID;
        if (itemId == Block::stairDouble->blockID) itemId = Block::stairSingle->blockID;
        if (itemId == Block::bedrock->blockID) itemId = Block::stone->blockID;
    }
    // Java 1.6.4 BlockPistonExtension.idPicked: the piston head picks its piston (sticky if
    // meta bit 8); before, picking the head gave nothing.
    if (itemId == Block::pistonExtension->blockID)
    {
        const int_t headMeta = theWorld->getBlockMetadata(objectMouseOver->blockX, objectMouseOver->blockY, objectMouseOver->blockZ);
        itemId = (headMeta & 8) != 0 ? Block::pistonStickyBase->blockID : Block::pistonBase->blockID;
    }

    int_t metadata = 0;
    bool matchDamage = false;
    if (itemId > 0 && itemId < Item::ITEM_LIST_SIZE && Item::itemsList[itemId] != nullptr &&
        Item::itemsList[itemId]->getHasSubtypes())
    {
        metadata = theWorld->getBlockMetadata(objectMouseOver->blockX, objectMouseOver->blockY, objectMouseOver->blockZ);
        matchDamage = true;
    }

    if (itemId > 0 && itemId < Item::ITEM_LIST_SIZE && dynamic_cast<ItemBlock *>(Item::itemsList[itemId]) != nullptr)
    {
        Block *block = itemId < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[itemId] : nullptr;
        if (block != nullptr)
        {
            const int_t droppedId = block->idDropped(metadata, thePlayer->worldObj->rand, 0);
            if (droppedId > 0)
                itemId = droppedId;
        }
    }

    thePlayer->inventory->setCurrentItem(itemId, metadata, matchDamage, creative);
    if (creative && thePlayer->inventorySlots != nullptr)
    {
        const int_t slot = static_cast<int_t>(thePlayer->inventorySlots->slots.size()) - 9 +
                           thePlayer->inventory->currentItem;
        playerController->sendSlotPacket(thePlayer->inventory->getStackInSlot(thePlayer->inventory->currentItem), slot);
    }
}

// ─── toggleFullscreen ────────────────────────────────────────────────────────

void Minecraft::toggleFullscreen()
{
    try
    {
        fullscreen = !fullscreen;
        if (fullscreen)
        {
            lwjgl::Display::setFullscreen(true);
            displayWidth  = lwjgl::Display::getDisplayMode().getWidth();
            displayHeight = lwjgl::Display::getDisplayMode().getHeight();
            if (displayWidth  <= 0) displayWidth  = 1;
            if (displayHeight <= 0) displayHeight = 1;
        }
        else
        {
            displayWidth  = tempDisplayWidth;
            displayHeight = tempDisplayHeight;
            if (displayWidth  <= 0) displayWidth  = 1;
            if (displayHeight <= 0) displayHeight = 1;
            lwjgl::Display::setDisplayMode(lwjgl::DisplayMode(displayWidth, displayHeight));
        }
        if (currentScreen != nullptr)
            resize(displayWidth, displayHeight);

        lwjgl::Display::setFullscreen(fullscreen);
        lwjgl::Display::update();
    }
    catch (...) {}
}

void Minecraft::resize(int_t i, int_t j)
{
    if (i <= 0) i = 1;
    if (j <= 0) j = 1;
    displayWidth  = i;
    displayHeight = j;
    if (currentScreen != nullptr)
    {
        ScaledResolution scaledresolution(gameSettings, i, j);
        int_t k = scaledresolution.getScaledWidth();
        int_t lv = scaledresolution.getScaledHeight();
        currentScreen->setWorldAndResolution(this, k, lv);
    }
}

// ─── startCheckHasPaidThread (check paid) ───────────────────────────────────────────────

void Minecraft::startCheckHasPaidThread()
{
#if PLATFORM_CLIENT_PAID_CHECK
    if (session == nullptr)
        return;

    // Java's Thread object is GC-managed. Do not detach a C++ worker that keeps
    // a raw Minecraft* alive: copy the only data the request needs instead.
    const std::string username = session->username;
    const std::string sessionId = session->sessionId;
    std::thread([username, sessionId]()
    {
        const std::string url = "https://login.minecraft.net/session?name="
            + username + "&session=" + sessionId;
        if (JavaNetwork::getResponseCode(url) == 400)
            Minecraft::hasPaidCheckTime.store(System::currentTimeMillis(), std::memory_order_relaxed);
    }).detach();
#endif
}

// ─── runTick ─────────────────────────────────────────────────────────────────

#if XBOX_AUTOPILOT
// Autotest world cycle (D:\autocycle.txt, read by GuiMainMenu): rounds left,
// ticks to stay in each world, rounds done.
int g_autocycleLeft = 0;
int g_autocycleWorldTicks = 0;
int g_autocycleRound = 0;
bool autotest243Tick(Minecraft *mc);   // xbox/system/XboxAutotest243.cpp
bool autotest245Tick(Minecraft *mc);   // xbox/system/XboxAutotest245.cpp

// Autotest network sequence (buzon 244), D:\autoseq.txt:
//   "rounds listSeconds worldSeconds serverSeconds" then one "host port version"
//   line per round. Each round: menu -> server list (pings start) -> menu ->
//   single-player world -> menu -> join that server -> menu, logging free
//   memory and the OCPROTO reference count at every step, so the section is
//   seen loading and freeing while ping threads outlive their screen.
namespace
{
struct AutoSeqTarget
{
    char host[128];
    int port;
    int version;
};
enum AutoSeqPhase { SEQ_OFF, SEQ_MENU, SEQ_LIST, SEQ_MENU2, SEQ_WORLD, SEQ_MENU3, SEQ_SERVER, SEQ_DONE };
AutoSeqPhase s_seqPhase = SEQ_OFF;
int s_seqTicks = 0;
int s_seqRound = 0;
int s_seqRounds = 0;
int s_seqListTicks = 0, s_seqWorldTicks = 0, s_seqServerTicks = 0;
AutoSeqTarget s_seqTargets[8];
bool s_seqRead = false;
}
#endif

#if XBOX_AUTOPILOT
// Test builds (buzon 250): D:\autochest.txt puts four double chests across chunk
// borders away from the resident spawn area -- normal and trapped, split along X
// and along Z -- with items in both halves, then:
//  1. backs off diagonally until the far halves' chunks are unloaded while the
//     near halves' chunk is still in the map, and checks no near half still
//     points at a freed far half;
//  2. flies far enough for every chunk to unload, comes back, checks both halves,
//     their link and their items, and opens two of them (a "SNAP" line asks the
//     PC to capture the screen, see buzon-xbox/scripts-claude/compilar);
//  3. saves, quits, loads the same world again and checks once more.
// "done OK" only if every check passed.
void Minecraft::autotestChestStep(int)
{
    static int s_enabled = -1;
    static int s_tick = 0;            // counts calls, survives the world reload
    static int s_stage = 0, s_stageTick = 0;
    static int s_cx = 0, s_cz = 0;    // corner block: last column/row of the home chunk
    static int s_hcx = 0, s_hcz = 0;  // home chunk
    static bool s_ok = true;
    static std::string s_folder;
    static TileEntityChest *s_far[4] = {nullptr, nullptr, nullptr, nullptr};
    const int y = 100;
    if (s_enabled < 0)
    {
        s_enabled = 0;
        if (FILE *f = std::fopen("D:\\autochest.txt", "r"))
        {
            s_enabled = 1;
            std::fclose(f);
        }
    }
    if (s_enabled != 1 || s_stage >= 100)
        return;
    ++s_tick;
    const int since = s_tick - s_stageTick;
    auto next = [&](int stage) { s_stage = stage; s_stageTick = s_tick; };
    // Pair p: half 0 in the home chunk, half 1 across the border (+X for 0/1, +Z for 2/3).
    auto pos = [&](int p, int half, int &x, int &z) {
        if (p < 2) { x = s_cx + half; z = s_cz - (p == 0 ? 11 : 7); }
        else       { x = s_cx - (p == 2 ? 11 : 7); z = s_cz + half; }
    };
    static const char *kNames[4] = {"X normal", "X trapped", "Z normal", "Z trapped"};
    auto listed = [&](int x, int z) -> TileEntityChest * {
        for (TileEntity *te : theWorld->loadedTileEntityList)
            if (te != nullptr && !te->isInvalid() && te->xCoord == x && te->yCoord == y && te->zCoord == z)
                return dynamic_cast<TileEntityChest *>(te);
        return nullptr;
    };
    auto count = [](TileEntityChest *c, int slot) -> int {
        ItemStack *st = c != nullptr ? c->getStackInSlot(slot) : nullptr;
        return st != nullptr ? st->stackSize : -1;
    };
    auto fly = [&](double x, double yy, double z, float yaw, float pitch) {
        thePlayer->capabilities.isFlying = true;
        thePlayer->setPosition(x, yy, z);
        thePlayer->motionX = thePlayer->motionY = thePlayer->motionZ = 0.0;
        thePlayer->rotationYaw = thePlayer->prevRotationYaw = yaw;
        thePlayer->rotationPitch = thePlayer->prevRotationPitch = pitch;
    };
    auto hold = [&]() {
        fly(thePlayer->posX, thePlayer->posY, thePlayer->posZ, thePlayer->rotationYaw, thePlayer->rotationPitch);
    };
    // Standing south-west... of the corner, looking at all four pairs from above.
    auto view = [&]() { fly(s_cx - 12.5, y + 7.0, s_cz - 12.5, -45.0f, 30.0f); };
    // Every pair linked both ways with its items: half h holds stone (p*2+h+1) in
    // slot 0 and cobblestone (p*2+h+11) in slot 26.
    auto checkAll = [&](const char *when) {
        bool all = true;
        for (int p = 0; p < 4; ++p)
        {
            int x0, z0, x1, z1;
            pos(p, 0, x0, z0);
            pos(p, 1, x1, z1);
            TileEntityChest *a = listed(x0, z0), *c = listed(x1, z1);
            if (a != nullptr) a->checkForAdjacentChests();
            if (c != nullptr) c->checkForAdjacentChests();
            TileEntityChest *aLink = a == nullptr ? nullptr : (p < 2 ? a->adjacentChestXPos : a->adjacentChestZPos);
            TileEntityChest *cLink = c == nullptr ? nullptr : (p < 2 ? c->adjacentChestXNeg : c->adjacentChestZNeg);
            const bool linked = a != nullptr && c != nullptr && aLink == c && cLink == a;
            const bool items = count(a, 0) == p * 2 + 1 && count(a, 26) == p * 2 + 11 &&
                               count(c, 0) == p * 2 + 2 && count(c, 26) == p * 2 + 12;
            MC_LOG_INFO("autochest", "%s %s: halves %p %p linked=%d items %d+%d %d+%d %s\n", when, kNames[p], (void *)a,
                        (void *)c, (int)linked, count(a, 0), count(a, 26), count(c, 0), count(c, 26),
                        linked && items ? "ok" : "BAD");
            all = all && linked && items;
        }
        s_ok = s_ok && all;
        return all;
    };
    auto openChest = [&](int p, const char *snap) {
        int x, z;
        pos(p, 0, x, z);
        BlockChest *block = dynamic_cast<BlockChest *>(Block::blocksList[theWorld->getBlockId(x, y, z)]);
        IInventory *inv = block != nullptr ? block->getInventory(theWorld, x, y, z) : nullptr;
        // canInteractWith closes a chest screen beyond 8 blocks: stand next to it.
        fly(x - 2.5, y + 2.0, z - 2.5, -45.0f, 35.0f);
        int size = inv != nullptr ? inv->getSizeInventory() : 0, total = 0;
        for (int i = 0; i < size; ++i)
            if (ItemStack *st = inv->getStackInSlot(i))
                total += st->stackSize;
        const int expect = (p * 2 + 1) + (p * 2 + 11) + (p * 2 + 2) + (p * 2 + 12);
        MC_LOG_INFO("autochest", "open %s: %d slots, %d items (expected 54 and %d) %s\n", kNames[p], size, total, expect,
                    size == 54 && total == expect ? "ok" : "BAD");
        s_ok = s_ok && size == 54 && total == expect;
        if (inv != nullptr)
            thePlayer->displayGUIChest(inv);
        MC_LOG_INFO("autochest", "SNAP %s\n", snap);
    };

    if (s_stage == 0)
    {
        if (s_tick < 300)
            return;
        const ChunkCoordinates spawn = theWorld->getSpawnPoint();
        s_hcx = (spawn.x >> 4) + 40;
        s_hcz = spawn.z >> 4;
        s_cx = s_hcx * 16 + 15;
        s_cz = s_hcz * 16 + 15;
        view();
        MC_LOG_INFO("autochest", "home chunk %d %d corner %d %d\n", s_hcx, s_hcz, s_cx, s_cz);
        next(1);
    }
    else if (s_stage == 1)
    {
        hold();
        if (since < 400)
            return;
        for (int p = 0; p < 4; ++p)
            for (int h = 0; h < 2; ++h)
            {
                int x, z;
                pos(p, h, x, z);
                theWorld->setBlock(x, y, z, ((p & 1) ? Block::chestTrapped : Block::chest)->blockID);
                if (TileEntityChest *c = dynamic_cast<TileEntityChest *>(theWorld->getBlockTileEntity(x, y, z)))
                {
                    c->setInventorySlotContents(0, new ItemStack(Block::stone, p * 2 + h + 1));
                    c->setInventorySlotContents(26, new ItemStack(Block::cobblestone, p * 2 + h + 11));
                }
            }
        next(2);
    }
    else if (s_stage == 2)
    {
        hold();
        if (since == 80)
        {
            checkAll("placed");
            for (int p = 0; p < 4; ++p)
            {
                int x, z;
                pos(p, 1, x, z);
                s_far[p] = listed(x, z);
            }
            MC_LOG_INFO("autochest", "SNAP placed\n");
        }
        else if (since == 160)
            next(3);
    }
    else if (s_stage == 3)
    {
        // Back off diagonally (north-west) one chunk at a time.
        hold();
        if (since % 40 != 0)
            return;
        const bool home = theWorld->chunkExists(s_hcx, s_hcz);
        const bool east = theWorld->chunkExists(s_hcx + 1, s_hcz);
        const bool south = theWorld->chunkExists(s_hcx, s_hcz + 1);
        if (!east && !south)
        {
            MC_LOG_INFO("autochest", "player %d %d: home chunk %s, east and south chunks gone\n", (int)thePlayer->posX,
                        (int)thePlayer->posZ, home ? "still in the map" : "gone too");
            next(4);
        }
        else if (since > 2400)
        {
            MC_LOG_INFO("autochest", "far chunks never unloaded\n");
            s_ok = false;
            next(5);
        }
        else
            fly(thePlayer->posX - 16.0, y + 10.0, thePlayer->posZ - 16.0, -45.0f, 30.0f);
    }
    else if (s_stage == 4)
    {
        hold();
        if (since != 200)
            return;
        // The near halves are alive, the far ones freed: none may still point at them.
        for (int p = 0; p < 4; ++p)
        {
            int x, z;
            pos(p, 0, x, z);
            TileEntityChest *a = listed(x, z);
            TileEntityChest *link = a == nullptr ? nullptr : (p < 2 ? a->adjacentChestXPos : a->adjacentChestZPos);
            const bool stale = link != nullptr && link == s_far[p];
            MC_LOG_INFO("autochest", "far half away, %s: near %p link %p (old far %p) checked=%d %s\n", kNames[p],
                        (void *)a, (void *)link, (void *)s_far[p], a ? (int)a->adjacentChestChecked : -1,
                        stale ? "STALE" : "ok");
            s_ok = s_ok && !stale;
        }
        next(5);
    }
    else if (s_stage == 5)
    {
        fly(s_cx - 640.0, y + 10.0, s_cz, -45.0f, 30.0f);
        next(6);
    }
    else if (s_stage == 6)
    {
        hold();
        if (since != 300)
            return;
        MC_LOG_INFO("autochest", "far away: home chunk %s, east %s, south %s free=%ldKB\n",
                    theWorld->chunkExists(s_hcx, s_hcz) ? "in map" : "gone",
                    theWorld->chunkExists(s_hcx + 1, s_hcz) ? "in map" : "gone",
                    theWorld->chunkExists(s_hcx, s_hcz + 1) ? "in map" : "gone", platformHeapFreeKb());
        view();
        next(7);
    }
    else if (s_stage == 7)
    {
        hold();
        if (since == 400)
        {
            checkAll("back");
            MC_LOG_INFO("autochest", "SNAP back\n");
        }
        else if (since == 460)
            openChest(0, "open-x-normal");
        else if (since == 520)
            {
            displayGuiScreen(nullptr);
            view();
        }
        else if (since == 540)
            openChest(3, "open-z-trapped");
        else if (since == 600)
            {
            displayGuiScreen(nullptr);
            view();
        }
        else if (since == 620)
        {
            // Same steps as GuiIngameMenu's "Save and Quit", then load it again.
            s_folder = theWorld->getSaveHandler() != nullptr ? theWorld->getSaveHandler()->getSaveDirectoryName() : "";
            MC_LOG_INFO("autochest", "save and quit, reload '%s'\n", s_folder.c_str());
            statFileWriter->readStat(StatList::leaveGameStat, 1);
            changeWorld1(nullptr);
            next(8);
            startWorld(s_folder, s_folder, static_cast<WorldSettings *>(nullptr));
            displayGuiScreen(nullptr);
        }
    }
    else if (s_stage == 8)
    {
        if (since < 400)
            return;
        view();
        if (since == 400)
            return;
        checkAll("reloaded");
        MC_LOG_INFO("autochest", "SNAP reloaded\n");
        next(9);
    }
    else if (s_stage == 9)
    {
        hold();
        if (since == 60)
            openChest(1, "reloaded-open-x-trapped");
        else if (since == 120)
            {
            displayGuiScreen(nullptr);
            view();
        }
        else if (since == 140)
            openChest(2, "reloaded-open-z-normal");
        else if (since == 200)
        {
            displayGuiScreen(nullptr);
            MC_LOG_INFO("autochest", "done %s\n", s_ok ? "OK" : "FAIL");
            next(100);
        }
    }
}
#endif

void Minecraft::runTick()
{
    if (gameSettings != nullptr && gameSettings->savePending)
        gameSettings->flushPendingSave(false);
#if XBOX_AUTOPILOT
    if (autotest243Tick(this) || autotest245Tick(this))
        return;
    // Same steps as GuiIngameMenu's "Save and Quit" so the cycle measures the
    // real leave-world path.
    {
        static World *s_cycleWorld = nullptr;
        static int s_cycleTicks = 0;
        if (theWorld != s_cycleWorld)
        {
            s_cycleWorld = theWorld;
            s_cycleTicks = 0;
            if (theWorld != nullptr)
                theWorld->autotestGenRegions(); // only with D:\\gentest.txt on the disc
        }
        else if (g_autocycleWorldTicks > 0 && theWorld != nullptr && ++s_cycleTicks == g_autocycleWorldTicks)
        {
            MC_LOG_INFO("memory", "autocycle quit round=%d free=%ldKB\n", g_autocycleRound, platformHeapFreeKb());
            statFileWriter->readStat(StatList::leaveGameStat, 1);
            changeWorld1(nullptr);
            displayGuiScreen(new GuiMainMenu());
            return;
        }
        if (g_autocycleWorldTicks > 0 && theWorld != nullptr && thePlayer != nullptr)
            autotestChestStep(s_cycleTicks);
    }
    // D:\autoexit.txt "ticks hold": see exitProcess(). Waits for autocycle to finish.
    {
        static int s_exitTicks = -1, s_menuTicks = 0;
        if (s_exitTicks < 0)
        {
            s_exitTicks = 0;
            if (FILE *f = std::fopen("D:\\autoexit.txt", "r"))
            {
                int ticks = 0, hold = 1;
                if (std::fscanf(f, "%d %d", &ticks, &hold) >= 1)
                    s_exitTicks = ticks;
                s_testSkipHold = hold == 0;
                std::fclose(f);
            }
        }
        const bool idleMenu = theWorld == nullptr && g_autocycleLeft == 0 && dynamic_cast<GuiMainMenu *>(currentScreen) != nullptr;
        s_menuTicks = idleMenu ? s_menuTicks + 1 : 0;
        if (s_exitTicks > 0 && s_menuTicks == s_exitTicks)
        {
            MC_LOG_INFO("memory", "autoexit skipHold=%d refs=%d\n", s_testSkipHold ? 1 : 0, NetCodeSection::refCount());
            shutdown();
        }
    }
    if (!s_seqRead)
    {
        s_seqRead = true;
        if (FILE *f = std::fopen("D:\\autoseq.txt", "r"))
        {
            int listSec = 0, worldSec = 0, serverSec = 0;
            if (std::fscanf(f, "%d %d %d %d", &s_seqRounds, &listSec, &worldSec, &serverSec) == 4 &&
                s_seqRounds > 0 && s_seqRounds <= 8)
            {
                for (int i = 0; i < s_seqRounds; ++i)
                {
                    s_seqTargets[i] = AutoSeqTarget{};
                    if (std::fscanf(f, "%127s %d %d", s_seqTargets[i].host, &s_seqTargets[i].port,
                                    &s_seqTargets[i].version) != 3)
                        s_seqRounds = i;
                }
                s_seqListTicks = listSec * 20;
                s_seqWorldTicks = worldSec * 20;
                s_seqServerTicks = serverSec * 20;
                s_seqPhase = s_seqRounds > 0 ? SEQ_MENU : SEQ_OFF;
            }
            std::fclose(f);
        }
    }
    if (s_seqPhase != SEQ_OFF && s_seqPhase != SEQ_DONE)
    {
        ++s_seqTicks;
        auto seqLog = [&](const char *step) {
            MC_LOG_INFO("memory", "autoseq round=%d %s free=%ldKB netRefs=%d pings=%d\n", s_seqRound, step,
                        platformHeapFreeKb(), NetCodeSection::refCount(), (int)GuiMultiplayer::getThreadsPending());
        };
        auto seqNext = [&](AutoSeqPhase next) { s_seqPhase = next; s_seqTicks = 0; };
        const bool atMenu = theWorld == nullptr && dynamic_cast<GuiMainMenu *>(currentScreen) != nullptr;
        switch (s_seqPhase)
        {
        case SEQ_MENU:
            if (atMenu && s_seqTicks >= 300)
            {
                if (s_seqRound >= s_seqRounds)
                {
                    seqLog("end");
                    seqNext(SEQ_DONE);
                    break;
                }
                ++s_seqRound;
                seqLog("menu");
                // The server list only runs in round 1 (buzon 244: pings left
                // running while the rounds after it play).
                if (s_seqListTicks <= 0 || s_seqRound > 1)
                {
                    seqNext(s_seqWorldTicks > 0 ? SEQ_MENU2 : SEQ_MENU3);
                    s_seqTicks = 1000; // already waited at this menu
                    break;
                }
                displayGuiScreen(new GuiMultiplayer(new GuiMainMenu()));
                seqNext(SEQ_LIST);
            }
            break;
        case SEQ_LIST:
            if (s_seqTicks == 100)
                seqLog("list-open");
            if (s_seqTicks >= s_seqListTicks)
            {
                seqLog("list-leave");
                displayGuiScreen(new GuiMainMenu());
                seqNext(s_seqWorldTicks > 0 ? SEQ_MENU2 : SEQ_MENU3);
            }
            break;
        case SEQ_MENU2:
            if (atMenu && s_seqTicks >= 100)
            {
                seqLog("menu-after-list");
                Random random;
                char folder[32];
                std::snprintf(folder, sizeof(folder), "seq%08x", static_cast<unsigned>(random.nextInt()));
                delete playerController;
                playerController = new PlayerControllerCreative(this);
                WorldSettings settings(20261008LL + s_seqRound, 1, true, false, WorldType::DEFAULT, 0);
                startWorld(folder, folder, &settings);
                displayGuiScreen(nullptr);
                seqNext(SEQ_WORLD);
            }
            break;
        case SEQ_WORLD:
            if (theWorld != nullptr && s_seqTicks >= s_seqWorldTicks)
            {
                seqLog("world");
                statFileWriter->readStat(StatList::leaveGameStat, 1);
                changeWorld1(nullptr);
                displayGuiScreen(new GuiMainMenu());
                seqNext(SEQ_MENU3);
            }
            break;
        case SEQ_MENU3:
            if (atMenu && s_seqTicks >= 300)
            {
                const AutoSeqTarget &t = s_seqTargets[s_seqRound - 1];
                seqLog("menu-after-world");
                if (std::strcmp(t.host, "local") == 0)
                {
                    // "local" target: a single-player world instead of a server.
                    Random random;
                    char folder[32];
                    std::snprintf(folder, sizeof(folder), "seq%08x", static_cast<unsigned>(random.nextInt()));
                    delete playerController;
                    playerController = new PlayerControllerCreative(this);
                    WorldSettings settings(20261008LL + s_seqRound, 1, true, false, WorldType::DEFAULT, 0);
                    startWorld(folder, folder, &settings);
                    displayGuiScreen(nullptr);
                    seqNext(SEQ_SERVER);
                    break;
                }
                // "hog" target: connect to the xemu host (10.0.2.2) with memory
                // filled right before XLoadSection, so the real load fails.
                const bool hog = std::strcmp(t.host, "hog") == 0;
                const char *host = hog ? "10.0.2.2" : t.host;
                NetCodeSection::setTestHog(hog);
                MC_LOG_INFO("memory", "autoseq round=%d connect %s:%d v%d%s\n", s_seqRound, host, t.port, t.version,
                            hog ? " (memory filled before load)" : "");
                displayGuiScreen(new GuiConnecting(this, host, t.port, t.version));
                seqNext(SEQ_SERVER);
            }
            break;
        case SEQ_SERVER:
        {
            static int s_inGameTicks = 0;
            if (s_seqTicks == 1)
                s_inGameTicks = 0;
            if (theWorld != nullptr)
            {
                if (++s_inGameTicks == 100)
                    seqLog(isMultiplayerWorld() ? "server-ingame" : "local-ingame");
                if (s_inGameTicks >= s_seqServerTicks)
                {
                    seqLog(isMultiplayerWorld() ? "server-leave" : "local-leave");
                    if (isMultiplayerWorld())
                        theWorld->sendQuittingDisconnectingPacket();
                    else
                        statFileWriter->readStat(StatList::leaveGameStat, 1);
                    changeWorld1(nullptr);
                    displayGuiScreen(new GuiMainMenu());
                    seqNext(SEQ_MENU);
                }
            }
            else if (theWorld == nullptr && dynamic_cast<GuiConnecting *>(currentScreen) == nullptr && s_seqTicks > 20)
            {
                // Connection failed or was dropped: GuiConnectFailed or similar.
                NetCodeSection::setTestHog(false);
                seqLog("connect-failed");
                displayGuiScreen(new GuiMainMenu());
                seqNext(SEQ_MENU);
            }
            else if (theWorld == nullptr && s_seqTicks >= 20 * 90)
            {
                // Still connecting after 90 s: leave like the Cancel button does.
                seqLog("connect-timeout");
                displayGuiScreen(new GuiMainMenu());
                seqNext(SEQ_MENU);
            }
            break;
        }
        default:
            break;
        }
    }
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
    // Log builds: what textures are still resident 10 s into a world (menu art,
    // online leftovers), once per world or dimension.
    {
        static World *s_inventoryWorld = nullptr;
        static int s_inventoryTicks = 0;
        if (theWorld != s_inventoryWorld)
        {
            s_inventoryWorld = theWorld;
            s_inventoryTicks = 0;
        }
        else if (theWorld != nullptr && renderEngine != nullptr && ++s_inventoryTicks == 200)
            renderEngine->logTextureInventory("world +10s");
    }
#endif
#if defined(XBOX_PLATFORM) && defined(XBOX_NETLOG_HOST)
    // Diagnostic heartbeat (encargo 135, 1.4): only compiled into UDP-netlog
    // builds so we can verify console->PC UDP 9999 traffic even while sitting
    // in the main menu before entering a world.
    if (ticksRan > 0 && (ticksRan % 100) == 0)
        MC_LOG_WARN("tick", "alive %d\n", static_cast<int>(ticksRan));
#endif
    if (portalTeleporter != nullptr)
        portalTeleporter->tick(ticksRan);

    if (rightClickDelayTimer > 0)
        --rightClickDelayTimer;

    ModManager::getInstance().onTick();

#if PLATFORM_DEFER_PORTAL_TRANSITION
    if (pendingPortalTransition)
    {
        const int_t targetDimension = pendingPortalTargetDimension;
        pendingPortalTransition = false;
        runningPortalTransition = true;
        usePortal(targetDimension);
        runningPortalTransition = false;
    }
#endif

    // Safe point to free GUI screens scrapped by purgeOwnedGuiScreens(): no screen
    // handler is on the call stack here.
    if (!guiScreensToDelete.empty())
    {
        validateProcessHeap("before deferred GUI destruction");
        std::vector<GuiScreen *> toDelete;
        toDelete.swap(guiScreensToDelete);
        std::unordered_set<GuiScreen *> seen;
        for (GuiScreen *s : toDelete)
        {
            if (s == nullptr || seen.count(s) > 0)
                continue;
            seen.insert(s);
            MC_LOG_DEBUG("heap", "Deleting deferred GUI ptr=%p type=%s\n",
                static_cast<void *>(s), typeid(*s).name());
            delete s;
            if (!validateProcessHeap("after deferred GUI destruction"))
                break;
        }
    }

    // Safe point to free players abandoned by portal/world transitions.
    flushDeferredPlayers();

    // Safe point to free worlds abandoned by changeWorld(): no World::tick() is on the
    // call stack here (the MP dimension-change path defers the delete to right here).
    if (!worldsToDelete.empty())
    {
        validateProcessHeap("before deferred World destruction");
        // The local player is the one object that can cross a World boundary.  Scrub it
        // again immediately before destroying the abandoned worlds: packet handling may
        // have replaced/respawned it after changeWorld() performed its first detach.
        // This also makes the ownership rule explicit for every path that queues a World.
        // Players replaced by respawn() belong to the current world only (it deletes
        // them once, dead); drop any pointer an abandoned world still keeps.
        for (World *w : worldsToDelete)
            if (w != nullptr && w != theWorld)
                for (Entity *retired : retiredLocalPlayers)
                    w->forgetEntityPointer(retired);
        // Keep the last few: a retired player can outlive several flushes inside
        // worlds abandoned later (two dimension changes per respawn). A stale entry
        // only ever removes a pointer from a world that is about to be deleted.
        if (retiredLocalPlayers.size() > 16)
            retiredLocalPlayers.erase(retiredLocalPlayers.begin(), retiredLocalPlayers.end() - 16);
        if (thePlayer != nullptr && theWorld != nullptr)
        {
            for (World *w : worldsToDelete)
                if (w != nullptr && w != theWorld)
                    w->detachEntityForWorldChange(thePlayer);

            thePlayer->setWorld(theWorld);
            renderViewEntity = thePlayer;
        }

        {
            char tag[48];
            std::snprintf(tag, sizeof(tag), "world delete x%u pre",
                          (unsigned)worldsToDelete.size());
            platformMemoryCheckpoint(tag);
        }
        std::vector<World *> worlds;
        worlds.swap(worldsToDelete);
        std::unordered_set<World *> seenWorlds;
        for (World *w : worlds)
        {
            if (w == nullptr || seenWorlds.count(w) > 0)
                continue;
            seenWorlds.insert(w);
            MC_LOG_DEBUG("heap", "Deleting deferred World ptr=%p\n", static_cast<void *>(w));
#if PLATFORM_PS2
            MC_LOG_INFO("world", "[exit] deleting old world\n"); ps2NetLogSettle();
#endif
            delete w;
#if PLATFORM_PS2
            MC_LOG_INFO("world", "[exit] old world deleted (malloc used %ldKB, free in arena %ldKB)\n", ps2_dbg_malloc_used_kb(), ps2_dbg_malloc_free_kb()); ps2NetLogSettle();
#endif
            if (!validateProcessHeap("after deferred World destruction"))
                break;
        }
        platformMemoryCheckpoint("world delete post");

        // When returning to the main menu there is no active world left, so the
        // temporary Java-style math pools can release their overflow heap storage.
        // clearBoundingBoxPool()/Vec3D::initialize() only reset the per-frame index;
        // they intentionally keep overflow entries for reuse while a world is active.
        if (theWorld == nullptr)
        {
            AxisAlignedBB::trimBoundingBoxPool();
            Vec3D::trimVectorPool();
            // The biome layers' scratch pool is static: without this the arrays
            // of the last world's searches stayed allocated in the menu and the
            // next world started that much shorter (buzon 239).
            IntCache::releaseAll();
#if PLATFORM_XBOX
            if (renderEngine != nullptr)
                renderEngine->releaseWorldOnlyTextures();
#endif
            platformMemoryCheckpoint("back-to-menu post-trim");

            // WorldClient only borrows NetClientHandler. Once its old world is gone,
            // the multiplayer controller can release the handler, join its network
            // threads, and finally destroy the native socket at this safe point.
            if (dynamic_cast<PlayerControllerMP *>(playerController) != nullptr)
            {
                delete playerController;
                playerController = nullptr;
            }
        }
    }
    // Also tear down PlayerControllerMP if a disconnect left theWorld == nullptr
    // without a pending World in worldsToDelete (e.g. kicked during login/terrain load),
    // so NetworkManager + ModernJavaAdapter (.ocproto table, queues, threads) never linger.
    if (theWorld == nullptr && worldsToDelete.empty() &&
        dynamic_cast<PlayerControllerMP *>(playerController) != nullptr)
    {
        delete playerController;
        playerController = nullptr;
    }

    #if PLATFORM_XBOX
    // The menu panorama (1230x216 -> 2048x256) and title-xbox.png (995x312 ->
    // 1024x512) stayed resident in game: 4 MB of the 64 MB. Console log 07-12-2026:
    // ~2 MB free in the Nether, under the 3 MB chunk generation gate. Free them
    // whenever the game is being played (no screen open); the pause/main menu
    // loads them again if it draws them.
    if (theWorld != nullptr && currentScreen == nullptr && (ticksRan % 20) == 10)
        legacyReleaseMenuArt(this);
    if (theWorld != nullptr && (ticksRan % 20) == 0)
    {
        const long freeKb = platformHeapFreeKb();
        // Sound cache: 3.5 MB when there is room, 1 MB under pressure (the
        // relief below freed nothing on the console otherwise). Hysteresis so
        // it does not flip every second around the threshold.
        static bool s_soundLowMemory = false;
        if (freeKb >= 0 && freeKb < 4096 && !s_soundLowMemory)
        {
            s_soundLowMemory = true;
            xboxSoundMemoryPressure(true);
        }
        else if (freeKb >= 8192 && s_soundLowMemory)
        {
            s_soundLowMemory = false;
            xboxSoundMemoryPressure(false);
        }
        if (freeKb >= 0 && freeKb < 4096)
        {
            if (effectRenderer != nullptr)
                effectRenderer->clearEffects(theWorld);
            if (renderEngine != nullptr)
                renderEngine->clearDecodedTextureCache();
            AxisAlignedBB::trimBoundingBoxPool();
            Vec3D::trimVectorPool();
            MC_LOG_WARN("memory", "low memory relief: free=%ldKB -> %ldKB\n", freeKb, platformHeapFreeKb());
#if MC_LOG_LEVEL >= 1
            // Console 07-12-2026: free fell to 212 KB with the pause menu open and
            // relief freed nothing. Name what is resident, once per world.
            static World *s_lowMemInventoryWorld = nullptr;
            if (s_lowMemInventoryWorld != theWorld && renderEngine != nullptr)
            {
                s_lowMemInventoryWorld = theWorld;
                renderEngine->logTextureInventory("low memory");
            }
#endif
        }
    }
    #endif

    #if PLATFORM_CLIENT_PAID_CHECK
    if (ticksRan == 6000)
        startCheckHasPaidThread();
    #endif

    long_t clientPhaseStartNs = System::nanoTime();
    statFileWriter->updateStatsSync();
    ClientProfiler::tickPhase("stats", System::nanoTime() - clientPhaseStartNs);

    clientPhaseStartNs = System::nanoTime();
    ingameGUI->updateTick();
    entityRenderer->getMouseOver(1.0f);
    ClientProfiler::tickPhase("mouseOver", System::nanoTime() - clientPhaseStartNs);

    if (thePlayer != nullptr)
    {
        clientPhaseStartNs = System::nanoTime();
        IChunkProvider *ichunkprovider = theWorld->getIChunkProvider();
        int_t jv = MathHelper::floor_float((float)thePlayer->posX) >> 4;
        int_t i1 = MathHelper::floor_float((float)thePlayer->posZ) >> 4;
        configureChunkProviderCache(ichunkprovider, jv, i1, gameSettings->renderDistance);
        ClientProfiler::tickPhase("chunkCacheCfg", System::nanoTime() - clientPhaseStartNs);
    }

    if (!isGamePaused && theWorld != nullptr)
    {
        clientPhaseStartNs = System::nanoTime();
        playerController->updateController();
        ClientProfiler::tickPhase("controller", System::nanoTime() - clientPhaseStartNs);
    }

    // PS2 background asset jobs must progress even when a renderer cached the
    // numeric texture ID after the first request. Without this pump, a transient
    // USB/PAK failure could leave the checkerboard bound forever.
    renderEngine->updateBackgroundTextureLoads();
    renderBindTexture(renderEngine->getTexture("/terrain.png"));

    if (!isGamePaused)
    {
        clientPhaseStartNs = System::nanoTime();
        static int_t s_dynamicTexturePhase = 0;
        const int_t everyN = PLATFORM_DYNAMIC_TEXTURE_INTERVAL_TICKS;
        const bool runDynamicTextures = (everyN <= 1) || ((s_dynamicTexturePhase % everyN) == 0);
        ++s_dynamicTexturePhase;
        if (runDynamicTextures)
            renderEngine->updateDynamicTextures();
        ClientProfiler::tickPhase("dynTex", System::nanoTime() - clientPhaseStartNs);
    }

    if (currentScreen == nullptr && thePlayer != nullptr)
    {
        if (thePlayer->getHealth() <= 0.0f)
        {
            if (isPlayerScreenActive(0))
                closePlayerScreen(0);
            displayGuiScreen(nullptr);
        }
        else if (thePlayer->isPlayerSleeping() && theWorld != nullptr && theWorld->multiplayerWorld)
            displayGuiScreen(new GuiSleepMP());
    }
    else if (currentScreen != nullptr &&
             dynamic_cast<GuiSleepMP *>(currentScreen) != nullptr &&
             !thePlayer->isPlayerSleeping())
    {
        displayGuiScreen(nullptr);
    }

    if (ignorePauseMenuTicks > 0)
        --ignorePauseMenuTicks;

    if (currentScreen != nullptr)
    {
        leftClickCounter = 10000;
        mouseTicksRan    = ticksRan + 10000;
    }

    if (currentScreen != nullptr)
    {
#if PLATFORM_PS2
        ps2SetMenuPad(isScreenOwnedByPlayer2() ? 1 : 0);
#endif
        GuiScreen *screenBefore = currentScreen;
        currentScreen->handleInput();
        if (currentScreen != nullptr && currentScreen == screenBefore)
        {
            if (currentScreen->guiParticles != nullptr)
                currentScreen->guiParticles->updateParticles();
            currentScreen->updateScreen();
        }
#if PLATFORM_PS2
        ps2SetMenuPad(0);
#endif
    }
    else
    {
#if PLATFORM_PS2
        const Ps2PadSnapshot &pad0 = ps2PadGetSnapshot(0);
        static unsigned short s_prevPad0HeldInTick = 0;
        const unsigned short pad0PressedInTick = static_cast<unsigned short>(pad0.held & ~s_prevPad0HeldInTick);
        s_prevPad0HeldInTick = pad0.held;

        if (isPlayerScreenActive(0))
        {
            if (pad0PressedInTick & (PS2_PAD_CIRCLE | PS2_PAD_START))
            {
                closePlayerScreen(0);
            }
        }
#endif

        for (int pIdx = 0; pIdx < 2; ++pIdx)
        {
            if (playerScreens[pIdx] != nullptr)
            {
#if PLATFORM_PS2
                ps2SetMenuPad(pIdx);
#endif
                GuiScreen *screenBefore = playerScreens[pIdx];
                playerScreens[pIdx]->handleInput();
                if (playerScreens[pIdx] != nullptr && playerScreens[pIdx] == screenBefore)
                {
                    if (playerScreens[pIdx]->guiParticles != nullptr)
                        playerScreens[pIdx]->guiParticles->updateParticles();
                    playerScreens[pIdx]->updateScreen();
                }
            }
        }
#if PLATFORM_PS2
        ps2SetMenuPad(0);
#endif
    }

    if (currentScreen == nullptr || currentScreen->field_948_f)
    {
        clientPhaseStartNs = System::nanoTime();
        while (lwjgl::Mouse::next())
        {
            if (isPlayerScreenActive(0))
                continue;

            const int_t eventButton = lwjgl::Mouse::getEventButton();
            const bool eventState = lwjgl::Mouse::getEventButtonState();
            if (eventButton >= 0)
            {
                KeyBinding::setKeyBindState(eventButton - 100, eventState);
                if (eventState)
                    KeyBinding::onTick(eventButton - 100);
            }

            long_t lv = System::currentTimeMillis() - systemTime;
            if (lv <= 200L)
            {
                int_t wheel = lwjgl::Mouse::getEventDWheel();
                if (wheel != 0)
                {
                    thePlayer->inventory->changeCurrentItem(wheel);
                    if (gameSettings->field_22275_C)
                    {
                        if (wheel > 0) wheel = 1;
                        if (wheel < 0) wheel = -1;
                        gameSettings->field_22272_F += (float)wheel * 0.25f;
                    }
                }

                if (currentScreen == nullptr)
                {
                    if (!inGameHasFocus && eventState)
                        setIngameFocus();
                }
                else
                {
                    currentScreen->handleMouseInput();
                }
            }
        }

        if (leftClickCounter > 0)
            --leftClickCounter;

        while (lwjgl::Keyboard::next())
        {
            const int_t eventKey = lwjgl::Keyboard::getEventKey();
            const bool eventState = lwjgl::Keyboard::getEventKeyState();
            KeyBinding::setKeyBindState(eventKey, eventState);
            if (eventState)
                KeyBinding::onTick(eventKey);

            if (!eventState)
                continue;

            if (eventKey == lwjgl::Keyboard::KEY_F11)
            {
                toggleFullscreen();
                continue;
            }

            if (currentScreen != nullptr)
            {
                currentScreen->handleKeyboardInput();
                continue;
            }

            if (eventKey == lwjgl::Keyboard::KEY_ESCAPE)
            {
                if (ignorePauseMenuTicks > 0)
                    continue;
                displayInGameMenu();
            }
            if (eventKey == lwjgl::Keyboard::KEY_S && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
                forceReload();
            if (eventKey == lwjgl::Keyboard::KEY_A && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
                renderGlobal->loadRenderers();
            if (eventKey == lwjgl::Keyboard::KEY_T && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
                refreshResources();
            if (eventKey == lwjgl::Keyboard::KEY_F && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
            {
                bool shift = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_LSHIFT) ||
                             lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_RSHIFT);
                gameSettings->setOptionValue(EnumOptions::RENDER_DISTANCE, shift ? -1 : 1);
            }
            if (eventKey == lwjgl::Keyboard::KEY_F1)
                gameSettings->hideGUI = !gameSettings->hideGUI;
            if (eventKey == lwjgl::Keyboard::KEY_F3)
            {
                if (gameSettings->legacyUI)
                    displayGuiScreen(new LegacyDebugOptions(nullptr, gameSettings));
                else
                    gameSettings->showDebugInfo = !gameSettings->showDebugInfo;
            }
            if (eventKey == lwjgl::Keyboard::KEY_F5 &&
                (gameSettings->keyBindTogglePerspective == nullptr || gameSettings->keyBindTogglePerspective->keyCode != lwjgl::Keyboard::KEY_F5))
            {
                if (!isSplitScreenActive())
                {
                    ++gameSettings->thirdPersonView;
                    if (gameSettings->thirdPersonView > 2)
                        gameSettings->thirdPersonView = 0;
                }
            }
            if (eventKey == lwjgl::Keyboard::KEY_F8)
                gameSettings->smoothCamera = !gameSettings->smoothCamera;
#if PLATFORM_XBOX || PLATFORM_PS2
            // X (Xbox) / Square (PS2) opens the console crafting menu (2x2),
            // unless the player bound an action to it.
            int actionKey = 0;
#if PLATFORM_XBOX
            actionKey = XBOX_KEY_X;
#else
            actionKey = PS2_KEY_SQUARE;
#endif
            if (eventKey == actionKey && gameSettings->xboxStyleCrafting && thePlayer != nullptr &&
                !playerController->isInCreativeMode())
            {
                bool bound = false;
                for (KeyBinding *binding : gameSettings->keyBindings)
                    bound = bound || (binding != nullptr && binding->keyCode == actionKey);
                if (!bound)
                    displayGuiScreen(new XboxCraftingScreen(thePlayer));
            }
#endif

            for (int_t slot = 0; slot < 9; ++slot)
            {
                if (eventKey == lwjgl::Keyboard::KEY_1 + slot)
                    thePlayer->inventory->currentItem = slot;
            }

            // Keep the OptiFine-style standalone fog binding as an extension.
            // F3+F above follows the vanilla 1.2.5 path.
            if (eventKey == gameSettings->keyBindToggleFog->keyCode &&
                !lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
            {
                bool shift = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_LSHIFT) ||
                             lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_RSHIFT);
                gameSettings->setOptionValue(EnumOptions::RENDER_DISTANCE, shift ? -1 : 1);
            }
        }

        while (gameSettings->keyBindInventory->isPressed())
        {
            // Java 1.6.4: on a horse the inventory key opens the horse's
            // saddle/armour/chest screen instead (EntityHorse::openGUI).
            if (!(isSplitScreenActive() && isPlayerScreenActive(0)) &&
                EntityHorse::handleInventoryKeyWhileRiding(thePlayer))
                continue;
            // Java 1.7.10: the server gives the "Taking Inventory" achievement.
            if (NetClientHandler *net = getJava17Connection())
                net->sendClientStatus(3);
            if (isSplitScreenActive())
            {
                if (isPlayerScreenActive(0))
                    closePlayerScreen(0);
                else
                {
                    if (playerController->isInCreativeMode())
                        displayPlayerScreen(0, new GuiContainerCreative(thePlayer));
                    else
                        displayPlayerScreen(0, new GuiInventory(thePlayer));
                }
                continue;
            }
            if (playerController->isInCreativeMode())
                displayGuiScreen(new GuiContainerCreative(thePlayer));
            else
                displayGuiScreen(new GuiInventory(thePlayer));
        }

        while (gameSettings->keyBindCrafting != nullptr && gameSettings->keyBindCrafting->isPressed())
        {
            if (playerController->isInCreativeMode() || (!gameSettings->legacyCrafting && !gameSettings->xboxStyleCrafting))
                continue;
#if !PLATFORM_XBOX
            // Xbox split screen opens player 1's screens through the player
            // context (displayGuiScreen below), not the PS2 per-player slots.
            if (isSplitScreenActive())
            {
                if (isPlayerScreenActive(0))
                    closePlayerScreen(0);
                else
                {
#if PLATFORM_XBOX || PLATFORM_PS2
                    if (gameSettings->xboxStyleCrafting)
                        displayPlayerScreen(0, new XboxCraftingScreen(thePlayer));
                    else
#endif
                    #if !(PLATFORM_XBOX || PLATFORM_PS2)
            if (gameSettings->legacyCrafting && gameSettings->legacyUI)
#else
            if (false)
#endif
                        displayPlayerScreen(0, new LegacyCraftingScreen(thePlayer->inventory, theWorld, 0, 0, 0, true, thePlayer));
                }
                continue;
            }
#endif
#if PLATFORM_XBOX || PLATFORM_PS2
            if (gameSettings->xboxStyleCrafting)
                displayGuiScreen(new XboxCraftingScreen(thePlayer));
            else
#endif
            #if !(PLATFORM_XBOX || PLATFORM_PS2)
            if (gameSettings->legacyCrafting && gameSettings->legacyUI)
#else
            if (false)
#endif
                displayGuiScreen(new LegacyCraftingScreen(thePlayer->inventory, theWorld, 0, 0, 0, true, thePlayer));
        }

        while (gameSettings->keyBindDrop->isPressed())
        {
            if (!isPlayerScreenActive(0))
                thePlayer->dropCurrentItem();
        }

        // 1.16.5 SWAP_ITEM_WITH_OFFHAND. Local NewFeatures worlds only: the
        // 1.5.2 server has no offhand slot.
        while (gameSettings->keyBindSwapHands != nullptr && gameSettings->keyBindSwapHands->isPressed())
        {
            if (!isPlayerScreenActive(0) && thePlayer != nullptr && thePlayer->inventory != nullptr &&
                theWorld != nullptr && !theWorld->multiplayerWorld && NewFeatures::enabledForWorld(theWorld) &&
                !thePlayer->isUsingItem())
                thePlayer->inventory->swapOffhand();
        }

        while (gameSettings->keyBindPrevItem != nullptr && gameSettings->keyBindPrevItem->isPressed())
        {
            if (!isPlayerScreenActive(0) && thePlayer != nullptr && thePlayer->inventory != nullptr)
                thePlayer->inventory->changeCurrentItem(1);
        }

        while (gameSettings->keyBindNextItem != nullptr && gameSettings->keyBindNextItem->isPressed())
        {
            if (!isPlayerScreenActive(0) && thePlayer != nullptr && thePlayer->inventory != nullptr)
                thePlayer->inventory->changeCurrentItem(-1);
        }

        while (gameSettings->keyBindTogglePerspective != nullptr && gameSettings->keyBindTogglePerspective->isPressed())
        {
            if (!isSplitScreenActive())
            {
                ++gameSettings->thirdPersonView;
                if (gameSettings->thirdPersonView > 2)
                    gameSettings->thirdPersonView = 0;
            }
        }

        while (gameSettings->keyBindChat->isPressed())
            displayGuiScreen(new GuiChat());
#if PLATFORM_PS2
        // From erluza 574be913: USB keyboard 'T' requests chat cleanly without
        // leaking 't' into the newly opened GuiChat text field.
        if (Ps2InputMapper::consumeChatRequest() && currentScreen == nullptr)
            displayGuiScreen(new GuiChat());
#endif

        if (currentScreen == nullptr &&
            (lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_SLASH) ||
             lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_DIVIDE)))
        {
            displayGuiScreen(new GuiChat("/"));
        }

        if (thePlayer->isUsingItem())
        {
            if (!gameSettings->keyBindUseItem->pressed)
            {
                playerController->onStoppedUsingItem(thePlayer);
                rightClickDelayTimer = 4;
            }

            while (gameSettings->keyBindAttack->isPressed()) {}
            while (gameSettings->keyBindUseItem->isPressed()) {}
            while (gameSettings->keyBindPickBlock->isPressed()) {}
        }
        else
        {
            while (gameSettings->keyBindAttack->isPressed())
            {
                if (!isPlayerScreenActive(0))
                    clickMouse(0);
            }
            while (gameSettings->keyBindUseItem->isPressed())
            {
                if (!isPlayerScreenActive(0))
                    clickMouse(1);
            }
            while (gameSettings->keyBindPickBlock->isPressed())
            {
                if (!isPlayerScreenActive(0))
                    clickMiddleMouseButton();
            }
        }

        if (gameSettings->keyBindUseItem->pressed && rightClickDelayTimer == 0 && !thePlayer->isUsingItem() && !isPlayerScreenActive(0))
            clickMouse(1);

        clickMouse(0, currentScreen == nullptr && !isPlayerScreenActive(0) && !thePlayer->isUsingItem() && gameSettings->keyBindAttack->pressed && inGameHasFocus);
        ClientProfiler::tickPhase("input", System::nanoTime() - clientPhaseStartNs);
    }

#if defined(PS2_PLATFORM)
    Ps2SplitScreen::tick(this);
#elif defined(XBOX_PLATFORM)
    XboxSplitScreen::tick(this);
#endif

    if (theWorld != nullptr)
    {
        if (thePlayer != nullptr)
        {
            joinPlayerCounter++;
            if (joinPlayerCounter == 30)
            {
                joinPlayerCounter = 0;
                clientPhaseStartNs = System::nanoTime();
                XBOX_WATCHDOG_PHASE("joinChunks");
                theWorld->joinEntityInSurroundings(thePlayer);
                ClientProfiler::tickPhase("joinChunks", System::nanoTime() - clientPhaseStartNs);
            }
        }
        if (theWorld->getWorldInfo() != nullptr && theWorld->getWorldInfo()->isHardcoreModeEnabled())
            theWorld->difficultySetting = 3;
        else
            theWorld->difficultySetting = gameSettings->difficulty;
        if (theWorld->multiplayerWorld)
            theWorld->difficultySetting = 1;

        if (!isGamePaused)
        {
            clientPhaseStartNs = System::nanoTime();
            XBOX_WATCHDOG_PHASE("erTick");
            entityRenderer->updateRenderer();
            ClientProfiler::tickPhase("erTick", System::nanoTime() - clientPhaseStartNs);
        }
        if (!isGamePaused)
            renderGlobal->updateClouds();
        if (!isGamePaused)
        {
            if (theWorld->field_27172_i > 0)
                theWorld->field_27172_i--;
            clientPhaseStartNs = System::nanoTime();
            XBOX_WATCHDOG_PHASE("entities");
#if XBOX_AUTOPILOT
            EntityBoat::autopilotTestTick(this); // buzon 225 boat test (D:\\barco.txt)
#endif
            theWorld->updateEntities();
            ClientProfiler::tickPhase("entities", System::nanoTime() - clientPhaseStartNs);
#if defined(PS2_PLATFORM)
            Ps2SplitScreen::postTick(this);
#elif defined(XBOX_PLATFORM)
            XboxSplitScreen::postTick(this);
#endif
        }
        if (!isGamePaused || isMultiplayerWorld())
        {
            theWorld->setAllowedMobSpawns(theWorld->difficultySetting > 0, true);
            clientPhaseStartNs = System::nanoTime();
            XBOX_WATCHDOG_PHASE("worldTick");
            theWorld->tick();
            ClientProfiler::tickPhase("worldTick", System::nanoTime() - clientPhaseStartNs);
            DynamicLights::tick(this);
        }
        if (!isGamePaused && theWorld != nullptr)
        {
            clientPhaseStartNs = System::nanoTime();
            theWorld->randomDisplayUpdates(
                MathHelper::floor_double(thePlayer->posX),
                MathHelper::floor_double(thePlayer->posY),
                MathHelper::floor_double(thePlayer->posZ));
            ClientProfiler::tickPhase("randomDisplay", System::nanoTime() - clientPhaseStartNs);
        }
        if (!isGamePaused)
        {
            clientPhaseStartNs = System::nanoTime();
            effectRenderer->updateEffects();
            ClientProfiler::tickPhase("effects", System::nanoTime() - clientPhaseStartNs);
        }
    }
#if !(PLATFORM_XBOX || PLATFORM_PS2)
    else
    {
        // Outside a world 1.2.5 does not advance the music timer; Xbox and PS2
        // keep that, so only GuiMainMenu drives it on the other platforms.
        if (sndManager != nullptr)
            sndManager->playRandomMusicIfReady();
    }
#endif
#if PLATFORM_XBOX
    // Java 1.7.10 Minecraft.runTick: mcMusicTicker.update() whenever the game
    // is not paused, in a world or in the menu, with the type from
    // getAmbientMusicType(). The 1.2.5 timer it replaces only ran inside
    // PlayerControllerSP/MP, so creative worlds were silent (buzon 239).
    if (!isGamePaused && sndManager != nullptr)
    {
        int musicType = SoundManager::MUSIC_MENU;
        if (dynamic_cast<GuiWinGame *>(currentScreen) != nullptr)
            musicType = SoundManager::MUSIC_CREDITS;
        else if (thePlayer != nullptr && thePlayer->worldObj != nullptr &&
                 thePlayer->worldObj->worldProvider != nullptr)
        {
            const WorldProvider *provider = thePlayer->worldObj->worldProvider;
            if (provider->isHellWorld)
                musicType = SoundManager::MUSIC_NETHER;
            else if (provider->worldType == 1)
                musicType = !BossStatus::bossName.empty() && BossStatus::statusBarLength > 0
                                ? SoundManager::MUSIC_END_BOSS : SoundManager::MUSIC_END;
            else
                musicType = thePlayer->capabilities.isCreativeMode && thePlayer->capabilities.allowFlying
                                ? SoundManager::MUSIC_CREATIVE : SoundManager::MUSIC_GAME;
        }
        sndManager->updateMusicTicker(musicType);
    }
#endif

    systemTime = System::currentTimeMillis();
}

// ─── forceReload ─────────────────────────────────────────────────────────────

FontRenderer *Minecraft::getStandardGalacticFontRenderer()
{
    if (standardGalacticFontRenderer == nullptr && gameSettings != nullptr && renderEngine != nullptr)
        standardGalacticFontRenderer = new FontRenderer(gameSettings, "/font/alternate.png", renderEngine);
    return standardGalacticFontRenderer != nullptr ? standardGalacticFontRenderer : fontRenderer;
}

void Minecraft::refreshResources()
{
    if (renderEngine == nullptr)
        return;

    renderEngine->refreshTextures();
    if (fontRenderer != nullptr)
        fontRenderer->refresh(renderEngine);
    if (standardGalacticFontRenderer != nullptr)
        standardGalacticFontRenderer->refresh(renderEngine);
}

void Minecraft::forceReload()
{
    MC_LOG_DEBUG("client", "FORCING RELOAD!\n");

    // The old code replaced sndManager without closing/deleting the previous
    // one. Every forced reload leaked the three SoundPool containers and their
    // SoundPoolEntry allocations.
    if (sndManager != nullptr)
    {
        sndManager->closeMinecraft();
        delete sndManager;
        sndManager = nullptr;
    }

    sndManager = new SoundManager();
    sndManager->loadSoundSettings(gameSettings);

    if (downloadResourcesThread != nullptr)
        downloadResourcesThread->reloadResources();
}

// ─── isMultiplayerWorld ──────────────────────────────────────────────────────

bool Minecraft::isMultiplayerWorld()
{
    return theWorld != nullptr && theWorld->multiplayerWorld;
}

bool Minecraft::isDebugKeepInventoryEnabled()
{
    return gameSettings != nullptr && gameSettings->debugKeepInventory && !isMultiplayerWorld();
}

// ─── World loading ───────────────────────────────────────────────────────────

void Minecraft::startWorld(const std::string &s, const std::string &s1, long_t l)
{
    WorldType::initialize();
    WorldSettings settings(l, 0, true, false, WorldType::DEFAULT);
    startWorld(s, s1, &settings);
}

void Minecraft::startWorld(const std::string &s, const std::string &s1, WorldSettings *settings)
{
    startWorld(saveLoader, s, s1, settings);
}

void Minecraft::startWorld(ISaveFormat *saveFormat, const std::string &s, const std::string &s1, WorldSettings *settings)
{
    startWorld(saveFormat, s, s1, settings, WorldLoadOptions());
}

void Minecraft::startWorld(ISaveFormat *saveFormat, const std::string &s, const std::string &s1, WorldSettings *settings,
                           const WorldLoadOptions &options)
{
    if (saveFormat == nullptr)
        return;

    // On constrained consoles, release resources that only belong to the menu
    // stack before the World constructor starts allocating chunks and storage.
    ClientPlatformPolicy::releaseWorldEntryAssets(renderEngine);
    // The Legacy save icon (GuiIngame::renderSaveIcon) is first drawn at the
    // first autosave, a minute into play: loading its two PNGs there cost a
    // 49 ms HUD frame on the console (log 25-12, hud=49.0 in the autosave
    // frame, 1 ms at every later autosave). Load them now, behind the
    // loading screen; getTexture() keeps them for the session.
    if (renderEngine != nullptr)
    {
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        const long_t iconT0 = System::nanoTime();
#endif
        renderEngine->getTexture("/gui/save_chest.png");
        renderEngine->getTexture("/gui/save_arrow.png");
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        MC_LOG_INFO("hud", "save icon textures preloaded in %.1fms\n",
                    (double)(System::nanoTime() - iconT0) / 1.0e6);
#endif
    }

    // Brackets the whole creation path, not just the constructor: everything the
    // loading screen waits on -- the World object, the initial spawn search and
    // the spawn-chunk preload inside changeWorld2 -- runs under this scope, and
    // WorldLoadTrace is inert outside it.
    WORLD_LOAD_SCOPE("startWorld");
    WorldLoadTrace::step("changeWorld1");
    changeWorld1(nullptr);
    if (saveFormat->isOldMapFormat(s))
    {
        WorldLoadTrace::step("convertMapFormat");
        loadingScreen->printText("Converting World to " + saveFormat->getSaveFormatName());
        loadingScreen->displayLoadingString("This may take a while :)");
        if (!saveFormat->convertMapFormat(s, loadingScreen))
            return;
    }

    WorldLoadTrace::step("getSaveLoader");
    ISaveHandler *isavehandler = saveFormat->getSaveLoader(s, false);
    WorldLoadTrace::step("new World");
    platformHardwareCheckpoint("before new World");
    World *world = new World(isavehandler, s1, settings);
    world->setNaturalMobSpawningEnabled(options.naturalMobSpawningEnabled);
    platformHardwareCheckpoint("after new World");
    WorldLoadTrace::step("changeWorld2");
    if (world->isNewWorld)
    {
        statFileWriter->readStat(StatList::createWorldStat, 1);
        statFileWriter->readStat(StatList::startGameStat, 1);
        changeWorld2(world, "Generating level");
    }
    else
    {
        statFileWriter->readStat(StatList::loadWorldStat, 1);
        statFileWriter->readStat(StatList::startGameStat, 1);
        changeWorld2(world, "Loading level");
    }
}

#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
namespace
{
// Log builds: the dimension change stalled 10.7 s on the console with only
// gen 764 ms and load 29 ms measured (07-12-2026). Time each step.
struct PortalSteps
{
    long_t start = System::nanoTime();
    long_t last = start;
    char text[256] = {};
    int len = 0;
    void mark(const char *name)
    {
        const long_t now = System::nanoTime();
        if (len < (int)sizeof(text) - 32)
            len += std::snprintf(text + len, sizeof(text) - len, " %s=%.0f", name, (double)(now - last) / 1.0e6);
        last = now;
    }
    void finish(int from, int to)
    {
        MC_LOG_INFO("world", "portal %d->%d %.0fms:%s\n", from, to, (double)(System::nanoTime() - start) / 1.0e6, text);
    }
};
}
#define PORTAL_STEP(steps, name) (steps).mark(name)
#else
struct PortalSteps { void finish(int, int) {} };
#define PORTAL_STEP(steps, name) ((void)0)
#endif

void Minecraft::usePortal(int_t targetDimension)
{
#if PLATFORM_DEFER_PORTAL_TRANSITION
    if (!runningPortalTransition)
    {
        pendingPortalTargetDimension = targetDimension;
        pendingPortalTransition = true;
        return;
    }
#endif

    if (thePlayer == nullptr || theWorld == nullptr)
        return;

    for (int pIdx = 0; pIdx < 2; ++pIdx)
    {
        if (playerScreens[pIdx] != nullptr)
        {
            playerScreens[pIdx]->onGuiClosed();
            scheduleGuiScreenDeletion(playerScreens[pIdx]);
            playerScreens[pIdx] = nullptr;
        }
    }
    if (currentScreen != nullptr)
        displayGuiScreen(nullptr);
    screenOwnedByPlayer2 = false;

    const int_t previousDimension = thePlayer->dimension;
    WorldProvider *destinationProvider = WorldProvider::getProviderForDimension(targetDimension);
    if (destinationProvider == nullptr)
        return;

    MC_LOG_DEBUG("world", "Changing dimension %d -> %d\n",
                 (int)previousDimension, (int)targetDimension);

    thePlayer->dimension = targetDimension;
    theWorld->setEntityDead(thePlayer);
    thePlayer->isDead = false;

    double targetX = thePlayer->posX;
    double targetZ = thePlayer->posZ;
    double coordinateScale = 1.0;
    if (previousDimension > -1 && targetDimension == -1)
        coordinateScale = 0.125;
    else if (previousDimension == -1 && targetDimension > -1)
        coordinateScale = 8.0;

    targetX *= coordinateScale;
    targetZ *= coordinateScale;

    World *oldWorld = theWorld;
    World *destinationWorld = nullptr;
    std::string transitionMessage;
    PortalSteps steps;

    // Enqueue any non-player entities already touching a Nether portal on the
    // same tick as the player before constructing destinationWorld (which takes
    // ownership of the in-memory PortalTransferQueue).
    if (targetDimension == -1 || (previousDimension == -1 && targetDimension == 0))
        oldWorld->flushInPortalEntities(targetDimension);

    if (targetDimension == -1)
    {
        thePlayer->setLocationAndAngles(targetX, thePlayer->posY, targetZ,
                                        thePlayer->rotationYaw, thePlayer->rotationPitch);
        if (thePlayer->isEntityAlive())
            oldWorld->updateEntityWithOptionalForce(thePlayer, false);

        destinationWorld = new World(oldWorld, destinationProvider);
        PORTAL_STEP(steps, "newWorld");
        transitionMessage = "Entering the Nether";
    }
    else if (targetDimension == 0)
    {
        destinationWorld = new World(oldWorld, destinationProvider);
        if (previousDimension == -1)
        {
            if (thePlayer->isEntityAlive())
            {
                thePlayer->setLocationAndAngles(targetX, thePlayer->posY, targetZ,
                                                thePlayer->rotationYaw, thePlayer->rotationPitch);
                oldWorld->updateEntityWithOptionalForce(thePlayer, false);
            }
            transitionMessage = "Leaving the Nether";
        }
        else
        {
            ChunkCoordinates spawn = destinationWorld->getSpawnPoint();
            targetX = (double)spawn.x + 0.5;
            targetZ = (double)spawn.z + 0.5;
            thePlayer->setLocationAndAngles(targetX, (double)spawn.y + (double)thePlayer->yOffset, targetZ,
                                            thePlayer->rotationYaw, 0.0f);
            transitionMessage = "Leaving the End";
        }
    }
    else
    {
        destinationWorld = new World(oldWorld, destinationProvider);
        std::unique_ptr<ChunkCoordinates> entrance(destinationWorld->getEntrancePortalLocation());
        if (entrance != nullptr)
        {
            targetX = (double)entrance->x + 0.5;
            thePlayer->posY = (double)entrance->y + (double)thePlayer->yOffset;
            targetZ = (double)entrance->z + 0.5;
        }
        else
        {
            targetX = 100.5;
            thePlayer->posY = 50.0 + (double)thePlayer->yOffset;
            targetZ = 0.5;
        }

        thePlayer->setLocationAndAngles(targetX, thePlayer->posY, targetZ, 90.0f, 0.0f);
        if (thePlayer->isEntityAlive())
            destinationWorld->updateEntityWithOptionalForce(thePlayer, false);
        transitionMessage = "Entering the End";
    }

    // Clear playerTag so destinationWorld does not restore stale coordinates/dimension.
    if (destinationWorld != nullptr && destinationWorld->getWorldInfo() != nullptr)
        destinationWorld->getWorldInfo()->setPlayerNBTTagCompound(nullptr);

#if PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL
    for (int pIdx = 0; pIdx < 2; ++pIdx)
    {
        if (playerScreens[pIdx] != nullptr)
        {
            playerScreens[pIdx]->onGuiClosed();
            scheduleGuiScreenDeletion(playerScreens[pIdx]);
            playerScreens[pIdx] = nullptr;
        }
    }
    if (thePlayer2 != nullptr)
    {
        if (oldWorld != nullptr && oldWorld->getWorldInfo() != nullptr)
        {
            NBTTagCompound *p2Tag = new NBTTagCompound();
            thePlayer2->writeToNBT(p2Tag);
            oldWorld->getWorldInfo()->setPlayer2NBTTagCompound(p2Tag);
        }
        oldWorld->detachEntityForWorldChange(thePlayer2);
    }
    oldWorld->detachEntityForWorldChange(thePlayer);
    PORTAL_STEP(steps, "pre");
    oldWorld->saveWorldIndirectly(loadingScreen);
    PORTAL_STEP(steps, "save");
    renderViewEntity = nullptr;
    if (renderGlobal != nullptr)
        renderGlobal->changeWorld(nullptr);
    if (effectRenderer != nullptr)
        effectRenderer->clearEffects(nullptr);
    theWorld = nullptr;
    platformMemoryCheckpoint("portal old world pre-delete");
    delete oldWorld;
    platformMemoryCheckpoint("portal old world deleted");
    PORTAL_STEP(steps, "deleteOld");
#endif

    changeWorld(destinationWorld, transitionMessage, thePlayer);
    PORTAL_STEP(steps, "changeWorld");
    thePlayer->worldObj = theWorld;

    if (thePlayer->isEntityAlive())
    {
        if (previousDimension < 1)
        {
            thePlayer->setLocationAndAngles(targetX, thePlayer->posY, targetZ,
                                            thePlayer->rotationYaw, thePlayer->rotationPitch);
            theWorld->updateEntityWithOptionalForce(thePlayer, false);
            if (portalTeleporter == nullptr)
                portalTeleporter = std::make_unique<Teleporter>();
            portalTeleporter->placeInPortal(theWorld, thePlayer);
            PORTAL_STEP(steps, "placeInPortal");
            theWorld->drainPendingPortalEntities(
                portalTeleporter.get(),
                static_cast<int_t>(PortalTransferQueue::kMaxPendingPerDimension),
                true);
        }
        else if (targetDimension == 0)
        {
            thePlayer->preparePlayerToSpawn();
        }

        thePlayer->prevPosX = thePlayer->lastTickPosX = thePlayer->posX;
        thePlayer->prevPosY = thePlayer->lastTickPosY = thePlayer->posY;
        thePlayer->prevPosZ = thePlayer->lastTickPosZ = thePlayer->posZ;
        thePlayer->prevRotationYaw = thePlayer->rotationYaw;
        thePlayer->prevRotationPitch = thePlayer->rotationPitch;
        thePlayer->prevRenderArmPitch = thePlayer->renderArmPitch = 0.0f;
        thePlayer->prevRenderArmYaw = thePlayer->renderArmYaw = 0.0f;
        thePlayer->timeInPortal = 0.0f;
        thePlayer->prevTimeInPortal = 0.0f;
        thePlayer->timeUntilPortal = 100;
        thePlayer->motionX = thePlayer->motionY = thePlayer->motionZ = 0.0;
        thePlayer->fallDistance = 0.0f;
    }

    thePlayerOne = thePlayer;
    renderViewEntity = thePlayer;
    steps.finish((int)previousDimension, (int)targetDimension);
}

void Minecraft::flushDeferredPlayers()
{
    if (playersToDelete.empty())
        return;

    std::vector<EntityPlayerSP *> players;
    players.swap(playersToDelete);
    std::unordered_set<EntityPlayerSP *> seen;
    for (EntityPlayerSP *player : players)
    {
        if (player == nullptr || seen.count(player) > 0)
            continue;
        seen.insert(player);
        if (player == thePlayer || player == thePlayerOne || player == thePlayer2 ||
            player == renderViewEntity)
            continue;
        MC_LOG_DEBUG("heap", "Deleting deferred player ptr=%p\n", static_cast<void *>(player));
        delete player;
    }
}

void Minecraft::changeWorld1(World *world)
{
    changeWorld2(world, "");
}

void Minecraft::changeWorld2(World *world, const std::string &s)
{
    changeWorld(world, s, nullptr);
}

void Minecraft::changeWorld(World *world, const std::string &s, EntityPlayerSP *entityplayer)
{
    World *oldWorld = theWorld;
#if PLATFORM_PS2
    // 04-12: the real PS2 froze on "Save and Quit" with nothing in the log after the pause menu.
    // These steps (exit only) show where it stops.
    if (world == nullptr) { MC_LOG_INFO("world", "[exit] start (malloc used %ldKB, free in arena %ldKB)\n", ps2_dbg_malloc_used_kb(), ps2_dbg_malloc_free_kb()); ps2NetLogSettle(); }
#endif
    // The boss bar and the Wither's darkening must not carry over to the next world.
    BossStatus::statusBarLength = 0;
    if (entityRenderer != nullptr)
        entityRenderer->resetBossColorModifier();
    if (oldWorld != world && portalTeleporter != nullptr &&
        (oldWorld == nullptr || world == nullptr || oldWorld->getSaveHandler() != world->getSaveHandler()))
        portalTeleporter->clearDestinationCoordinateCache();
#ifdef PS2_PLATFORM
    // A remote world has no local chunks or level data to save. More importantly,
    // forcing synchronous storage / threaded-I/O drains while the PS2 network stack
    // is being torn down can stall the IOP during disconnect. Keep dirty stats in
    // RAM and let the next normal sync point (or app shutdown) persist them.
    const bool ps2MultiplayerExit = oldWorld != nullptr && oldWorld->multiplayerWorld && world == nullptr;
#else
    constexpr bool ps2MultiplayerExit = false;
#endif
    EntityPlayerSP *transferredPlayer = entityplayer;
    if (transferredPlayer == nullptr && world != nullptr && world->multiplayerWorld)
        transferredPlayer = thePlayer;

#if PLATFORM_XBOX
    discardPlayer2Screen();
#else
    for (int pIdx = 0; pIdx < 2; ++pIdx)
    {
        if (playerScreens[pIdx] != nullptr)
        {
            playerScreens[pIdx]->onGuiClosed();
            scheduleGuiScreenDeletion(playerScreens[pIdx]);
            playerScreens[pIdx] = nullptr;
        }
    }
#endif

    if (screenOwnedByPlayer2)
        screenOwnedByPlayer2 = false;

    if (thePlayerOne != nullptr)
        thePlayer = thePlayerOne;

    if (oldWorld != nullptr && thePlayer2 != nullptr)
    {
        if (oldWorld->getWorldInfo() != nullptr)
        {
            NBTTagCompound *p2Tag = new NBTTagCompound();
            thePlayer2->writeToNBT(p2Tag);
            oldWorld->getWorldInfo()->setPlayer2NBTTagCompound(p2Tag);
        }
        oldWorld->detachEntityForWorldChange(thePlayer2);
    }
    if (oldWorld != nullptr && transferredPlayer != nullptr)
        oldWorld->detachEntityForWorldChange(transferredPlayer);

    statFileWriter->prepareStatsForSync();
    if (!ps2MultiplayerExit)
        statFileWriter->syncStats();
#if PLATFORM_PS2
    if (world == nullptr) { MC_LOG_INFO("world", "[exit] stats synced, saving world\n"); ps2NetLogSettle(); }
#endif
    renderViewEntity = nullptr;
    loadingScreen->printText(s);
    loadingScreen->displayLoadingString("");
    const long_t loadScreenStart = System::currentTimeMillis();
    sndManager->playStreaming("", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

    if (oldWorld != nullptr && !ps2MultiplayerExit)
        oldWorld->saveWorldIndirectly(loadingScreen);
#if PLATFORM_PS2
    if (world == nullptr) { MC_LOG_INFO("world", "[exit] world saved\n"); ps2NetLogSettle(); }
#endif

    DynamicLights::reset();
    theWorld = world;
    // Lazy-load newfeatures.pak only when entering a NewFeatures=ON world
    // so vanilla worlds pay 0 extra VRAM on PS2/Xbox.
    if (world != nullptr && renderEngine != nullptr && NewFeatures::enabledForWorld(world))
        NewFeatures::loadAssets(renderEngine);
    // Java 1.6.4 blocks atlas: its texture id must be known before the chunk
    // workers mesh this world (they cannot call RenderEngine themselves).
    if (world != nullptr && renderEngine != nullptr)
    {
        Blocks164::loadTexture(renderEngine);
        ConnectedTextures::ensureUpdated(renderEngine);
    }
    if (renderEngine != nullptr && world == nullptr)
        renderEngine->setBackgroundTextureLoadingEnabled(false);

    // Un jugador TRANSFERIDO (portal SP, o cambio de dimension MP) conserva el mismo
    // objeto EntityPlayer, pero su worldObj seguia apuntando al mundo viejo. Como ese
    // mundo se libera (diferido) al terminar el cambio, dejaba worldObj colgando y el
    // siguiente getMouseOver()->rayTrace()->worldObj->rayTraceBlocks() crasheaba con
    // this=0xFFFF... Reasignarlo al nuevo mundo aqui. (En la carga normal SP el jugador
    // se obtiene del propio mundo via findEntityByClass, asi que ya trae el worldObj correcto.)
    if (transferredPlayer != nullptr && world != nullptr)
        transferredPlayer->setWorld(world);

    if (world != nullptr)
    {
        platformMemoryCheckpoint("changeWorld enter");
        playerController->onWorldChanged(world);
        if (!isMultiplayerWorld())
        {
            if (entityplayer == nullptr)
                thePlayer = (EntityPlayerSP *)world->findEntityByClass(typeid(EntityPlayerSP));
        }
        else if (thePlayer != nullptr)
        {
            thePlayer->preparePlayerToSpawn();
            if (world != nullptr)
                world->entityJoinedWorld(thePlayer);
        }

        if (!world->multiplayerWorld)
        {
            platformMemoryCheckpoint("changeWorld pre-preload");
            preloadWorld(s);
            platformMemoryCheckpoint("changeWorld post-preload");
        }

        if (thePlayer == nullptr)
        {
            thePlayer = (EntityPlayerSP *)playerController->createPlayer(world);
            platformMemoryCheckpoint("changeWorld player created");
            // Entity::preparePlayerToSpawn walks posY upward until the spawn box
            // stops colliding, with no iteration cap. Marked on both sides
            // because an unbounded search loop is the one call in this block
            // that can fail to return rather than fail loudly.
            thePlayer->preparePlayerToSpawn();
            platformMemoryCheckpoint("changeWorld player spawned");
            playerController->flipPlayer(thePlayer);
        }
        platformMemoryCheckpoint("changeWorld player ready");

        delete thePlayer->movementInput;
        thePlayer->movementInput = new MovementInputFromOptions(gameSettings);

        playerController->initializePlayer(thePlayer);
        if (!world->multiplayerWorld && world->getWorldInfo() != nullptr)
        {
            int_t effectiveGameType = thePlayer->getPlayerGameType();
            if (effectiveGameType == EnumGameType::NOT_SET)
                effectiveGameType = world->getWorldInfo()->getGameType();
            setPlayerGameType(thePlayer, effectiveGameType);
        }
        platformMemoryCheckpoint("changeWorld controller ready");

        if (entityplayer != nullptr)
            world->emptyMethod1();

        IChunkProvider *ichunkprovider = world->getIChunkProvider();
        int_t ii = MathHelper::floor_float((float)thePlayer->posX) >> 4;
        int_t jj = MathHelper::floor_float((float)thePlayer->posZ) >> 4;
        configureChunkProviderCache(ichunkprovider, ii, jj, gameSettings->renderDistance);

        platformMemoryCheckpoint("changeWorld pre-spawnChunks");
        world->spawnPlayerWithLoadedChunks(thePlayer);
        platformMemoryCheckpoint("changeWorld post-spawnChunks");
        if (world->isNewWorld)
        {
#if PLATFORM_SKIP_NEW_WORLD_FULL_SAVE
            MC_LOG_DEBUG("save", "new world initial full save skipped by platform policy\n");
#else
            world->saveWorldIndirectly(loadingScreen);
#endif
        }

        renderViewEntity = thePlayer;
        thePlayerOne = thePlayer;
        discardPlayer2Screen();
        if (thePlayer2 != nullptr)
        {
            if (std::find(playersToDelete.begin(), playersToDelete.end(), thePlayer2) == playersToDelete.end())
                playersToDelete.push_back(thePlayer2);
            thePlayer2 = nullptr;
        }
        delete objectMouseOver2;
        objectMouseOver2 = nullptr;
        splitScreenActive = false;
        screenOwnedByPlayer2 = false;
#if PLATFORM_PS2
        ps2SetMenuPad(0);
        ps2SetMenuOwnerPad(-1);
#elif PLATFORM_XBOX
        XboxPad::setMenuPlayer(0);
#endif
    }
    else
    {
        thePlayer = nullptr;
        thePlayerOne = nullptr;
        discardPlayer2Screen();
        if (thePlayer2 != nullptr)
        {
            if (std::find(playersToDelete.begin(), playersToDelete.end(), thePlayer2) == playersToDelete.end())
                playersToDelete.push_back(thePlayer2);
            thePlayer2 = nullptr;
        }
        delete objectMouseOver2;
        objectMouseOver2 = nullptr;
        splitScreenActive = false;
        screenOwnedByPlayer2 = false;
#if PLATFORM_PS2
        ps2SetMenuPad(0);
        ps2SetMenuOwnerPad(-1);
#elif PLATFORM_XBOX
        XboxPad::setMenuPlayer(0);
#endif
    }

    if (renderGlobal != nullptr)
        renderGlobal->changeWorld(world);
    platformMemoryCheckpoint("changeWorld renderGlobal ready");
    if (effectRenderer != nullptr)
        effectRenderer->clearEffects(world);

    // RenderGlobal has just queued every section in the new renderer grid.
    // Build nearby meshes while the loading screen is still visible so the
    // first gameplay frames do not inherit the full renderer backlog. Normal
    // local world entry also keeps a short minimum presentation time, measured
    // from the start of changeWorld(); portal transfers are never delayed just
    // to satisfy that minimum.
    const long_t preloadedChunkWarmupMs =
        static_cast<long_t>(Config::getPreloadedChunks()) * 250L;
    const long_t warmupBudgetMs = PLATFORM_LOAD_TERRAIN_WARMUP_MS + preloadedChunkWarmupMs;
    if (world != nullptr && !world->multiplayerWorld && thePlayer != nullptr &&
        renderGlobal != nullptr && (warmupBudgetMs > 0 || PLATFORM_LOAD_TERRAIN_MIN_MS > 0))
    {
        loadingScreen->displayLoadingString("Preparing terrain");
        const bool enforceMinimumLoadTime = entityplayer == nullptr;
        const long_t warmupStart = System::currentTimeMillis();
        const long_t minimumEnd = loadScreenStart + PLATFORM_LOAD_TERRAIN_MIN_MS;
        const long_t warmupEnd = warmupStart + warmupBudgetMs;
        const int_t warmupQueuedAtStart = renderGlobal->pendingRendererUpdateCount();
        bool meshesReady = warmupQueuedAtStart == 0;
#if PLATFORM_WII && PLATFORM_ASYNC_CHUNK_GENERATION
        ChunkProvider *warmupChunkProvider = dynamic_cast<ChunkProvider *>(world->getIChunkProvider());
#endif

        do
        {
            if (!meshesReady)
            {
                renderGlobal->updateRenderers(thePlayer, false);
                meshesReady = renderGlobal->pendingRendererUpdateCount() == 0;
            }

#if PLATFORM_WII && PLATFORM_ASYNC_CHUNK_GENERATION
            // A Wii renderer can enqueue missing ChunkCache dependencies while
            // updateRenderers() runs. Dispatch/publish them immediately and yield
            // so the lower-priority generation LWP gets CPU before the next retry.
            if (warmupChunkProvider != nullptr && !meshesReady)
                warmupChunkProvider->serviceAsyncChunkStreaming();
            if (!meshesReady)
                PlatformCompat::delay(1);
#endif

            const long_t now = System::currentTimeMillis();
            if (meshesReady && enforceMinimumLoadTime && now < minimumEnd)
                PlatformCompat::delay(1);

            const long_t elapsed = now - warmupStart;
            const int_t progress = warmupBudgetMs > 0
                ? (int_t)((elapsed * 100L) / warmupBudgetMs)
                : 100;
            loadingScreen->setLoadingProgress(progress > 100 ? 100 : progress);
        }
        while ((!meshesReady || (enforceMinimumLoadTime && System::currentTimeMillis() < minimumEnd)) &&
               System::currentTimeMillis() < warmupEnd);

        loadingScreen->setLoadingProgress(100);
        if (meshesReady)
        {
            platformMemoryCheckpoint("changeWorld warmup complete");
        }
        else
        {
            const int_t stillQueued = renderGlobal->pendingRendererUpdateCount();
            const int_t built = warmupQueuedAtStart - stillQueued;
            MC_LOG_INFO("client.load", "warmup capped: built %d/%d sections in %dms\n",
                   (int)built, (int)warmupQueuedAtStart,
                   (int)warmupBudgetMs);
            platformMemoryCheckpoint("changeWorld warmup capped");
        }
    }

    // El borrado del mundo viejo se DIFIERE al inicio del proximo runTick. Motivo:
    // en multiplayer, changeWorld puede ejecutarse en medio del tick del mundo viejo
    // (WorldClient::tick() -> processReadPackets() -> handleRespawn() -> changeWorld()
    // al cambiar de dimension). Borrarlo aqui de forma sincrona liberaria el World cuyo
    // tick() sigue en la pila -> use-after-free al volver (this->pendingBlockChanges, etc.).
    // Mismo patron que guiScreensToDelete.
    if (oldWorld != nullptr && oldWorld != world)
    {
        if (std::find(worldsToDelete.begin(), worldsToDelete.end(), oldWorld) == worldsToDelete.end())
            worldsToDelete.push_back(oldWorld);
    }
    if (world == nullptr)
    {
        AxisAlignedBB::clearBoundingBoxPool();
        Vec3D::initialize();
#if PLATFORM_PS2
        MC_LOG_INFO("world", "[exit] changeWorld done\n"); ps2NetLogSettle();
#endif
    }
    else if (renderEngine != nullptr)
    {
        renderEngine->setBackgroundTextureLoadingEnabled(true);
    }

#if !(PLATFORM_XBOX || PLATFORM_PS2)
    // Original behaviour on Xbox and PS2: entering a world does not force a
    // track, the first one arrives after the usual random wait.
    if (world != nullptr && sndManager != nullptr)
    {
        sndManager->triggerMusicNow();
    }
#endif


    systemTime = 0L;
}

// ─── respawn ─────────────────────────────────────────────────────────────────

void Minecraft::respawn(bool flag, int_t i, bool copyPlayerState)
{
    if (!theWorld->multiplayerWorld && !theWorld->worldProvider->canRespawnHere())
    {
#if PLATFORM_DEFER_PORTAL_TRANSITION
        // Respawning out of the End (or the Nether): the dimension change has
        // to happen NOW. Deferred to the next tick (the portal-collision
        // path), the rest of this function first rebuilt the player inside the
        // old dimension with dimension 0, and the late usePortal(0) then took
        // the player for an Overworld traveller: it kept those coordinates and
        // built a Nether portal there. respawn() runs from a screen or the win
        // screen, never from inside the world's entity loop, so switching here
        // is safe.
        const bool wasRunning = runningPortalTransition;
        runningPortalTransition = true;
        usePortal(0);
        runningPortalTransition = wasRunning;
#else
        usePortal(0);
#endif
    }

    ChunkCoordinates *chunkcoordinates  = nullptr; // borrowed from the old player
    ChunkCoordinates *chunkcoordinates1 = nullptr;
    ChunkCoordinates fallbackSpawn;
    bool ownsBedSpawn = false;
    bool flag1 = true;

    IChunkProvider *ichunkprovider = theWorld->getIChunkProvider();

    bool oldSpawnForced = false;
    int_t oldPlayerGameType = EnumGameType::NOT_SET;
    if (thePlayer != nullptr)
    {
        oldSpawnForced = thePlayer->isSpawnForced();
        oldPlayerGameType = thePlayer->getPlayerGameType();
    }

    if (thePlayer != nullptr && !flag)
    {
        chunkcoordinates = thePlayer->getPlayerSpawnCoordinate();
        if (chunkcoordinates != nullptr)
        {
            // Configure chunk cache over bed location prior to bed validity check.
            // In bounded worlds / memory-constrained platforms, chunks outside the current
            // player position return blankChunk (air), which erroneously triggers "tile.bed.notValid".
            configureChunkProviderCache(ichunkprovider, chunkcoordinates->x >> 4, chunkcoordinates->z >> 4, gameSettings->renderDistance);

            if (oldSpawnForced)
            {
                chunkcoordinates1 = new ChunkCoordinates(chunkcoordinates->x, chunkcoordinates->y, chunkcoordinates->z);
                ownsBedSpawn = true;
            }
            else
            {
                chunkcoordinates1 = EntityPlayer::getNearestBedSpawnLocation(theWorld, chunkcoordinates);
                ownsBedSpawn = chunkcoordinates1 != nullptr;
                if (chunkcoordinates1 == nullptr)
                    thePlayer->addChatMessage("tile.bed.notValid");
            }
        }
    }

    if (chunkcoordinates1 == nullptr)
    {
        fallbackSpawn = theWorld->getSpawnPoint();
        chunkcoordinates1 = &fallbackSpawn;
        flag1 = false;
    }

    configureChunkProviderCache(ichunkprovider, chunkcoordinates1->x >> 4, chunkcoordinates1->z >> 4, gameSettings->renderDistance);

    {
        XBOX_WATCHDOG_SUBPHASE("worldTick", "respawn:updateEnt");
        theWorld->setSpawnLocation();
        theWorld->updateEntityList();
    }
    int_t j = 0;
    EntityPlayerSP *oldPlayer = thePlayer;
    if (thePlayer != nullptr)
    {
        j = thePlayer->entityId;
        theWorld->setEntityDead(thePlayer);
        if (theWorld->multiplayerWorld)
        {
            // No world owns the replaced player any more: it is freed exactly once by
            // flushDeferredPlayers(), even if its world is abandoned before ticking.
            theWorld->detachEntityForWorldChange(thePlayer);
            retiredLocalPlayers.push_back(thePlayer);
            playersToDelete.push_back(thePlayer);
        }
    }

    renderViewEntity = nullptr;
    thePlayer = (EntityPlayerSP *)playerController->createPlayer(theWorld);
    if (copyPlayerState && oldPlayer != nullptr)
        thePlayer->copyPlayer(oldPlayer);
    else if (oldPlayer != nullptr && theWorld != nullptr &&
             theWorld->getGameRules().getGameRuleBooleanValue("keepInventory"))
    {
        if (thePlayer->inventory != nullptr && oldPlayer->inventory != nullptr)
            thePlayer->inventory->copyInventory(oldPlayer->inventory);
        thePlayer->experienceLevel = oldPlayer->experienceLevel;
        thePlayer->experienceTotal = oldPlayer->experienceTotal;
        thePlayer->experience = oldPlayer->experience;
        thePlayer->score = oldPlayer->score;
        if (oldPlayer->theInventoryEnderChest != nullptr && thePlayer->theInventoryEnderChest != nullptr)
        {
            NBTTagList *enderList = oldPlayer->theInventoryEnderChest->saveInventoryToNBT();
            thePlayer->theInventoryEnderChest->loadInventoryFromNBT(enderList);
            delete enderList;
        }
    }
    else if (isDebugKeepInventoryEnabled() && oldPlayer != nullptr &&
             thePlayer->inventory != nullptr && oldPlayer->inventory != nullptr)
        thePlayer->inventory->copyInventory(oldPlayer->inventory);
    thePlayer->dimension = i;
    renderViewEntity     = thePlayer;
    {
        XBOX_WATCHDOG_SUBPHASE("worldTick", "respawn:prepare");
        thePlayer->preparePlayerToSpawn();
    }

    if (flag1)
    {
        thePlayer->setSpawnChunk(chunkcoordinates, oldSpawnForced);
        thePlayer->setLocationAndAngles(
            (float)chunkcoordinates1->x + 0.5f,
            (float)chunkcoordinates1->y + 0.1f,
            (float)chunkcoordinates1->z + 0.5f,
            0.0f, 0.0f);
    }

    if (ownsBedSpawn)
        delete chunkcoordinates1;

    playerController->flipPlayer(thePlayer);
    theWorld->spawnPlayerWithLoadedChunks(thePlayer);
    thePlayer->movementInput = new MovementInputFromOptions(gameSettings);
    thePlayer->entityId      = j;
    thePlayer->handleItemUseFinish();
    playerController->initializePlayer(thePlayer);
    if (!theWorld->multiplayerWorld && theWorld->getWorldInfo() != nullptr)
    {
        int_t effectiveGameType = oldPlayerGameType != EnumGameType::NOT_SET
            ? oldPlayerGameType
            : theWorld->getWorldInfo()->getGameType();
        setPlayerGameType(thePlayer, effectiveGameType);
    }
    thePlayerOne = thePlayer;
    if (isPlayerScreenActive(0))
        closePlayerScreen(0);
    // Multiplayer worlds stream chunks asynchronously from the server (ChunkProviderClient
    // never generates terrain locally). Calling preloadWorld() here matched neither
    // changeWorld() (which already checks !world->multiplayerWorld) nor vanilla Java 1.5.2,
    // and on Xbox (PLATFORM_PRELOAD_LIGHTING_STEPS == 0) its unbounded updatingLighting()
    // drain hung worldTick for 15s in xemu / 25-56s on real Xbox (7,100+ light iterations
    // on 1.13+ servers whose chunks arrive with flat sky/block light).
    if (!theWorld->multiplayerWorld)
    {
        XBOX_WATCHDOG_SUBPHASE("worldTick", "respawn:preload");
#if PLATFORM_XBOX
        // Only the 3x3 columns around the respawn point on the loading screen;
        // the rest streams in through the incremental generator as on foot.
        preloadWorld("Respawning", 16);
#else
        preloadWorld("Respawning");
#endif
    }

    if (dynamic_cast<GuiGameOver *>(currentScreen) != nullptr)
        displayGuiScreen(nullptr);
}

// ─── convertMapFormat / preloadWorld ──────────────────────────────────────────

void Minecraft::convertMapFormat(const std::string &s, const std::string &s1)
{
    loadingScreen->printText("Converting World to " + saveLoader->getSaveFormatName());
    loadingScreen->displayLoadingString("This may take a while :)");
    saveLoader->convertMapFormat(s, loadingScreen);
    startWorld(s, s1, static_cast<long_t>(0));
}

void Minecraft::preloadWorld(const std::string &s, int_t radiusBlocks)
{
    loadingScreen->printText(s);
    loadingScreen->displayLoadingString("Building terrain");
    platformMemoryCheckpoint("preloadWorld begin");

    // Preload radius in blocks. The loop below steps 16 at a time over [-c, c] on
    // both axes, so this is ((2c/16)+1)^2 chunk columns generated SYNCHRONOUSLY
    // on the loading screen, at ~80 KB each:
    //
    //     c = 128  ->  17 x 17 = 289 columns  (~23 MB)   <- the desktop value
    //     c =  64  ->   9 x  9 =  81 columns  (~6.5 MB)
    //     c =  32  ->   5 x  5 =  25 columns  (~2 MB)
    //
    // This used to be platform-gated, so other targets took the
    // hardcoded 128 whether or not it had 23 MB to spare -- the Wii did not, and
    // this was its largest single allocation. It is a memory budget, so it is
    // PLATFORM_BOUNDED_WORLD's to decide.
    //
    // Note the cost does not come back on its own: the unloadAllChunks() at the
    // end of this function cannot free any of it, because eviction needs a chunk
    // to be outside the unload radius AND untouched for
    // PLATFORM_MIN_UNUSED_TICKS_BEFORE_UNLOAD ticks, and these were all touched
    // moments ago. The first pass frees nothing, returns false, and the drain
    // loop exits. Whatever is preloaded here is resident for the session.
#if PLATFORM_BOUNDED_WORLD || PLATFORM_PC_LEGACY
    int_t c  = PLATFORM_PRELOAD_RADIUS_BLOCKS;
#else
    int_t c  = 128;
#endif
    if (radiusBlocks >= 0)
        c = radiusBlocks;
    int_t i  = 0;
    int_t j  = (c * 2) / 16 + 1;
    j *= j;

    IChunkProvider   *ichunkprovider = theWorld->getIChunkProvider();
    ChunkCoordinates chunkcoordinates = theWorld->getSpawnPoint();
    if (thePlayer != nullptr)
    {
        chunkcoordinates.x = (int_t)thePlayer->posX;
        chunkcoordinates.z = (int_t)thePlayer->posZ;
    }

    configureChunkProviderCache(ichunkprovider, chunkcoordinates.x >> 4, chunkcoordinates.z >> 4, gameSettings->renderDistance);

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX || PLATFORM_PC_LEGACY
    // Gameplay generation can be deferred on low-end profiles, but this loading
    // screen is intentionally synchronous. Reuse the spawn-generation bypass so
    // console requests cannot return temporary blank chunks and Legacy PC keeps
    // initial decoration out of the gameplay populate queue.
    const bool previousFindingSpawnPoint = theWorld->findingSpawnPoint;
    theWorld->findingSpawnPoint = true;
#endif

    // Touching a column generates (and, on this screen, populates) its chunk.
    auto preloadColumn = [&](int_t x, int_t z)
    {
        theWorld->getBlockId(x, 64, z);
        XBOX_WATCHDOG_SUBPHASE("worldTick", "preload:light");
#if PLATFORM_PRELOAD_LIGHTING_STEPS > 0
        for (int_t lightStep = 0;
             lightStep < PLATFORM_PRELOAD_LIGHTING_STEPS && theWorld->updatingLighting();
             ++lightStep) {}
#else
        while (theWorld->updatingLighting()) {}
#endif
    };

    for (int_t k = -c; k <= c; k += 16)
    {
        for (int_t l = -c; l <= c; l += 16)
        {
            loadingScreen->setLoadingProgress((i++ * 100) / j);
            preloadColumn(chunkcoordinates.x + k, chunkcoordinates.z + l);
        }
    }

    // A dimension with a resident region (the End on consoles) gets the whole
    // region generated here, once, instead of streaming it under the dragon.
    // The chunk cache never evicts these (World::isChunkResident).
    const int_t residentRadius = theWorld->worldProvider != nullptr
        ? theWorld->worldProvider->getResidentChunkRadius() : -1;
    if (residentRadius >= 0)
    {
        platformMemoryCheckpoint("preloadWorld resident region begin");
        const int_t residentSide = residentRadius * 2 + 1;
        const int_t residentTotal = residentSide * residentSide;
        int_t residentDone = 0;
        for (int_t chunkX = -residentRadius; chunkX <= residentRadius; ++chunkX)
        {
            for (int_t chunkZ = -residentRadius; chunkZ <= residentRadius; ++chunkZ)
            {
                loadingScreen->setLoadingProgress((residentDone++ * 100) / residentTotal);
                preloadColumn(chunkX * 16 + 8, chunkZ * 16 + 8);
            }
        }
        platformMemoryCheckpoint("preloadWorld resident region end");
    }

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX || PLATFORM_PC_LEGACY
    theWorld->findingSpawnPoint = previousFindingSpawnPoint;
#endif

    loadingScreen->displayLoadingString("Simulating world for a bit");
#if PLATFORM_UNLOAD_AFTER_PRELOAD
    theWorld->unloadAllChunks();
#endif

    // The other end of the "preloadWorld begin" line above. The delta between the
    // two is what the preload radius actually cost, which is the number to look
    // at before touching PLATFORM_PRELOAD_RADIUS_BLOCKS again.
    platformMemoryCheckpoint("preloadWorld end");
}

// ─── installResource ─────────────────────────────────────────────────────────

void Minecraft::installResource(const std::string &s, const std::string &file)
{
    size_t idx = s.find('/');
    if (idx == std::string::npos) return;
    std::string s1 = s.substr(0, idx);
    std::string s2 = s.substr(idx + 1);

    // sound3 holds the 1.5 sound set (bat, zombie villager, anvil...).
    if (s1 == "sound" || s1 == "newsound" || s1 == "sound3")
        sndManager->addSound(s2, file);
    // sound1165 holds the Mojang 1.16.5 files of the NewFeatures sound events.
    else if (s1 == "sound1165")
        sndManager->addSound1165(s2, file);
    else if (s1 == "legacy")
        sndManager->addSound("random/" + s2, file);
    else if (s1 == "streaming")
        sndManager->addStreaming(s2, file);
    else if (s1 == "music" || s1 == "newmusic")
        sndManager->addMusic(s2, file);
}

// ─── Accessors ────────────────────────────────────────────────────────────────

ISaveFormat *Minecraft::getSaveLoader()
{
    return saveLoader;
}

// From erluza e363820a: switch active save directory (e.g. PS2 mc0: -> mass:)
// without restarting so imported worlds on USB appear immediately in Play Game.
bool Minecraft::switchSaveStorage(const std::string &directory)
{
    if (directory.empty())
        return false;

    File *newDir = File::open(directory);
    if (newDir == nullptr)
        return false;
    newDir->mkdirs();

    std::string savesRoot = directory;
    if (ClientPlatformPolicy::saveConverterUsesSavesSubdirectory())
    {
        std::unique_ptr<File> savesDirectory(File::open(*newDir, "saves"));
        savesRoot = savesDirectory->toString();
    }

    ISaveFormat *newSaveLoader = new AnvilSaveConverter(savesRoot);
    delete saveLoader;
    saveLoader = newSaveLoader;

    File *oldDir = minecraftDir;
    minecraftDir = newDir;
    mcDataDir = newDir;
    delete oldDir;

    WorldPackReader::ensureImportDirectories(directory);
    MC_LOG_INFO("save", "Save storage switched to '%s'\n", directory.c_str());
    return true;
}

std::string Minecraft::getDebugLine1() // func_6241_m
{
    return renderGlobal->getDebugInfoRenders();
}

std::string Minecraft::getDebugLine2() // func_6262_n
{
    return renderGlobal->getDebugInfoEntities();
}

std::string Minecraft::getDebugLine3() // func_21002_o
{
    return theWorld->getChunkProviderStats();
}

std::string Minecraft::getDebugLine4() // func_6245_o
{
    return "P: " + effectRenderer->getStatistics() + ". T: " + theWorld->getLoadedEntityStats();
}

// ─── Static helpers ──────────────────────────────────────────────────────────

bool Minecraft::isGuiEnabled()
{
    return theMinecraft == nullptr || !theMinecraft->gameSettings->hideGUI;
}

bool Minecraft::isFancyGraphicsEnabled()
{
    return theMinecraft != nullptr && theMinecraft->gameSettings->fancyGraphics;
}

bool Minecraft::isAmbientOcclusionEnabled()
{
#if PLATFORM_FORCE_FULLBRIGHT_TERRAIN || PLATFORM_ENABLE_GREEDY_MESH
    // Ambient occlusion cannot change a pixel on a profile that forces
    // fullbright terrain, so the honest answer here is "no" regardless of the
    // option.
    //
    // Under PLATFORM_FORCE_FULLBRIGHT_TERRAIN, ChunkCache::getBrightness()
    // returns 1.0f before it looks anything up. The AO path
    // (RenderBlocks::renderStandardBlockWithAmbientOcclusion) then spends twenty
    // to forty aoBrightnessAt() queries and a per-vertex, per-face interpolation
    // to blend a set of values that are all the same constant -- producing
    // exactly the uniform shade the far cheaper
    // renderStandardBlockWithColorMultiplier path produces directly.
    //
    // Greedy faces also require one colour per quad: RenderBlocks AO shades the
    // four corners independently, which cannot be represented by its merge key.
    // Gated here, in the one accessor, rather than at the four RenderBlocks call
    // sites plus TileEntityRendererPiston: they all ask the same question and
    // must not be able to disagree.
    //
    // It also unblocks merging. Greedy meshing keys faces on their shade, so AO's
    // per-corner values split faces that are in fact identically lit; with AO off
    // those faces merge (see PS2_ENABLE_GREEDY_MESH).
    return false;
#else
    return theMinecraft != nullptr && theMinecraft->gameSettings->ambientOcclusion;
#endif
}

bool Minecraft::isDebugInfoEnabled()
{
    return theMinecraft != nullptr && theMinecraft->gameSettings->showDebugInfo;
}

bool Minecraft::lineIsCommand(const std::string &s)
{
    if (theWorld == nullptr || theWorld->multiplayerWorld)
        return false;
    std::string trimmed = String::trimJava(s);
    if (trimmed.empty() || trimmed[0] != '/')
        return false;

    PlayerCommandSender sender(this, thePlayer);
    ServerCommandManager::getInstance().executeCommand(&sender, trimmed);
    return true;
}

void Minecraft::setPlayerGameType(EntityPlayer *player, int_t gameType)
{
    if (player == nullptr)
        return;
    const int_t normalized = EnumGameType::getByID(gameType);
    player->setPlayerGameTypeField(normalized);
    EnumGameType::configurePlayerCapabilities(normalized, player->capabilities);

    const bool isPrimaryPlayer = (player == thePlayerOne) || (thePlayerOne == nullptr && player == thePlayer);
    if (isPrimaryPlayer && (theWorld == nullptr || !theWorld->multiplayerWorld))
    {
        const bool wantCreative = EnumGameType::isCreative(normalized);
        const bool currentlyCreative = (playerController != nullptr && playerController->isInCreativeMode());
        if (playerController == nullptr || wantCreative != currentlyCreative)
        {
            PlayerController *oldCtrl = playerController;
            playerController = wantCreative
                ? static_cast<PlayerController *>(new PlayerControllerCreative(this))
                : static_cast<PlayerController *>(new PlayerControllerSP(this));
            delete oldCtrl;
            if (theWorld != nullptr)
                playerController->onWorldChanged(theWorld);
        }
    }
}

NetClientHandler *Minecraft::getSendQueue()
{
    EntityClientPlayerMP *mp = (thePlayer->getEntityClassID() == EntityClientPlayerMP::CLASS_ID) ? static_cast<EntityClientPlayerMP*>(thePlayer) : nullptr;
    if (mp != nullptr)
        return mp->sendQueue;
    return nullptr;
}

NetClientHandler *Minecraft::getJava17Connection()
{
    return Packet::isJava17() && thePlayer != nullptr && isMultiplayerWorld() ? getSendQueue() : nullptr;
}

StatFileWriter *Minecraft::getShownStatistics()
{
    NetClientHandler *net = getJava17Connection();
    return net != nullptr ? net->getServerStatistics() : statFileWriter;
}

bool Minecraft::isScreenOwnedByPlayer2() const
{
#if PLATFORM_PS2
    return screenOwnedByPlayer2 || platformMenuPad() == 1;
#else
    return screenOwnedByPlayer2;
#endif
}

void Minecraft::setScreenOwnedByPlayer2(bool val)
{
    screenOwnedByPlayer2 = val;
#if PLATFORM_PS2
    ps2SetMenuOwnerPad(val ? 1 : 0);
    ps2SetMenuPad(val ? 1 : 0);
#elif PLATFORM_XBOX
    XboxPad::setMenuPlayer(val ? 1 : 0);
#endif
}

void Minecraft::guiScreenResolution(int_t &width, int_t &height)
{
#if PLATFORM_XBOX
    const int_t h = (splitScreenActive && thePlayer2 != nullptr) ? displayHeight / 2 : displayHeight;
    ScaledResolution scaledresolution(gameSettings, displayWidth, h);
#else
    ScaledResolution scaledresolution(gameSettings, displayWidth, displayHeight);
#endif
    width = scaledresolution.getScaledWidth();
    height = scaledresolution.getScaledHeight();
}

bool Minecraft::isSplitScreenActive() const
{
    return splitScreenActive;
}

void Minecraft::setSplitScreenActive(bool val)
{
    splitScreenActive = val;
}

void Minecraft::enterPlayer2Context()
{
    if (screenPlayer == 1 || thePlayer2 == nullptr)
        return;
    screenPlayer = 1;
    std::swap(currentScreen, otherPlayerScreen);
    std::swap(ownedGuiScreens, otherOwnedGuiScreens);
    contextSavedPlayer = thePlayer;
    thePlayer = thePlayer2;
    std::swap(objectMouseOver, objectMouseOver2);
    std::swap(leftClickCounter, otherLeftClickCounter);
    std::swap(rightClickDelayTimer, otherRightClickDelayTimer);
#if PLATFORM_XBOX
    XboxPad::setMenuPlayer(1);
#endif
}

void Minecraft::leavePlayer2Context()
{
    if (screenPlayer != 1)
        return;
    screenPlayer = 0;
    std::swap(currentScreen, otherPlayerScreen);
    std::swap(ownedGuiScreens, otherOwnedGuiScreens);
    thePlayer = contextSavedPlayer != nullptr ? contextSavedPlayer : thePlayerOne;
    contextSavedPlayer = nullptr;
    std::swap(objectMouseOver, objectMouseOver2);
    std::swap(leftClickCounter, otherLeftClickCounter);
    std::swap(rightClickDelayTimer, otherRightClickDelayTimer);
#if PLATFORM_XBOX
    XboxPad::setMenuPlayer(0);
#endif
}

void Minecraft::tickClickCounters()
{
    if (leftClickCounter > 0)
        --leftClickCounter;
    if (rightClickDelayTimer > 0)
        --rightClickDelayTimer;
}

void Minecraft::discardPlayer2Screen()
{
    if (thePlayer2 == nullptr)
    {
        // Nobody to run the close hooks for: just drop the screens.
        for (GuiScreen *s : otherOwnedGuiScreens)
            guiScreensToDelete.push_back(s);
        otherOwnedGuiScreens.clear();
        otherPlayerScreen = nullptr;
        return;
    }
    const bool wasInContext = inPlayer2Context();
    enterPlayer2Context();
    if (currentScreen != nullptr)
        currentScreen->onGuiClosed();
    currentScreen = nullptr;
    for (GuiScreen *s : ownedGuiScreens)
        guiScreensToDelete.push_back(s);
    ownedGuiScreens.clear();
    if (!wasInContext)
        leavePlayer2Context();
}

void Minecraft::refreshScreenResolutions()
{
    int_t w = 0, h = 0;
    guiScreenResolution(w, h);
    if (GuiScreen *s1 = player1Screen())
    {
        const bool wasInContext = inPlayer2Context();
        leavePlayer2Context();
        s1->setWorldAndResolution(this, w, h);
        if (wasInContext)
            enterPlayer2Context();
    }
    if (player2Screen() != nullptr)
    {
        const bool wasInContext = inPlayer2Context();
        enterPlayer2Context();
        currentScreen->setWorldAndResolution(this, w, h);
        if (!wasInContext)
            leavePlayer2Context();
    }
}
