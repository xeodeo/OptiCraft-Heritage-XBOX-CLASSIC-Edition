// XboxAutotest263.cpp - TEST ONLY, never committed (buzon 263).
#include "platform/PlatformConfig.h"
#if XBOX_AUTOPILOT
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Minecraft.h"
#include "java/System.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "platform/PlatformCompat.h"
#include "net/minecraft/src/BiomeGenBase.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockGrass.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/EnumOptions.h"
#include "net/minecraft/src/GameRules.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiConnecting.h"
#include "net/minecraft/src/GuiVideoSettings.h"
#include "net/minecraft/src/ISaveFormat.h"
#include "net/minecraft/src/Material.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/RenderGlobal.h"
#include "net/minecraft/src/TexturePackList.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldChunkManager.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"
#include "net/minecraft/src/legacy/LegacyVideoOptions.h"

namespace
{
enum Place { START, OCEAN, DESERT, SNOW, MESA };
enum Act { STILL, HIGH, WALK, TURN, CAVE, MENU_JAVA, MENU_LEGACY, PACK, NIGHT, DAY, HASH, LOWRAM };
struct Phase { const char *name; int seconds, blocks, far; Place place; Act act; };
const Phase kScenes[] = {
    {"load", 25, 32, 0, START, STILL}, {"cap-menu-java", 5, 32, 0, START, MENU_JAVA}, {"cap-menu-legacy", 5, 32, 0, START, MENU_LEGACY},
    {"set-lejos", 15, 32, 4, START, STILL}, {"cap-lejos", 4, 32, 4, START, STILL}, {"cap-lejos-alto", 4, 32, 4, START, HIGH},
    {"cave-in", 12, 32, 4, START, CAVE}, {"cap-cave", 4, 32, 4, START, CAVE}, {"cave-out", 6, 32, 4, START, STILL},
    {"night", 6, 32, 4, START, NIGHT}, {"cap-night", 4, 32, 4, START, HIGH}, {"day", 3, 32, 4, START, DAY},
    {"ocean-4", 40, 64, 0, OCEAN, HIGH}, {"cap-ocean-4", 4, 64, 0, OCEAN, HIGH}, {"ocean-lejos", 12, 32, 4, OCEAN, HIGH}, {"cap-ocean-lejos", 4, 32, 4, OCEAN, HIGH},
    {"desert-4", 40, 64, 0, DESERT, HIGH}, {"cap-desert-4", 4, 64, 0, DESERT, HIGH}, {"desert-lejos", 12, 32, 4, DESERT, HIGH}, {"cap-desert-lejos", 4, 32, 4, DESERT, HIGH},
    {"snow-4", 40, 64, 0, SNOW, HIGH}, {"cap-snow-4", 4, 64, 0, SNOW, HIGH}, {"snow-lejos", 12, 32, 4, SNOW, HIGH}, {"cap-snow-lejos", 4, 32, 4, SNOW, HIGH},
    {"back", 25, 32, 4, START, HIGH}, {"pack", 15, 32, 4, START, PACK}, {"cap-pack", 4, 32, 4, START, HIGH},
    {"done", 100000, 32, 0, START, STILL},
};
const Phase kRest[] = {
    {"load", 15, 32, 0, START, STILL}, {"ocean-lejos", 30, 32, 4, OCEAN, HIGH}, {"cap-ocean-lejos", 4, 32, 4, OCEAN, HIGH},
    {"snow-4", 35, 64, 0, SNOW, HIGH}, {"cap-snow-4", 4, 64, 0, SNOW, HIGH}, {"snow-lejos", 12, 32, 4, SNOW, HIGH}, {"cap-snow-lejos", 4, 32, 4, SNOW, HIGH},
    {"back", 25, 32, 4, START, HIGH}, {"pack", 15, 32, 4, START, PACK}, {"cap-pack", 4, 32, 4, START, HIGH},
    {"done", 100000, 32, 0, START, STILL},
};
const Phase kAtlas[] = {
    {"load", 15, 32, 0, START, STILL}, {"mesa-4", 35, 64, 0, MESA, HIGH}, {"cap-mesa-4", 4, 64, 0, MESA, HIGH},
    {"mesa-lejos", 12, 32, 4, MESA, HIGH}, {"cap-mesa-lejos", 4, 32, 4, MESA, HIGH},
    {"snow-lejos", 40, 32, 4, SNOW, HIGH}, {"cap-snow-lejos", 4, 32, 4, SNOW, HIGH},
    {"done", 100000, 32, 0, START, STILL},
};
const Phase kLow[] = {
    {"load", 25, 32, 0, START, STILL}, {"lastre", 8, 32, 0, START, LOWRAM}, {"walk-2", 25, 32, 0, START, WALK},
    {"set-lejos", 30, 32, 4, START, STILL}, {"cap-low", 4, 32, 4, START, HIGH}, {"turn", 12, 32, 4, START, TURN},
    {"walk-lejos", 45, 32, 4, START, WALK}, {"done", 100000, 32, 0, START, STILL},
};
Phase g_walkSeed[] = {
    {"load", 25, 32, 0, START, STILL}, {"walk", 60, 32, 0, START, WALK}, {"hash", 3, 32, 0, START, HASH},
    {"done", 100000, 32, 0, START, STILL},
};
const Phase kServer[] = {
    {"load", 25, 32, 0, START, STILL}, {"sv-4", 25, 64, 0, START, HIGH}, {"cap-sv-4", 4, 64, 0, START, HIGH},
    {"sv-lejos", 20, 32, 4, START, HIGH}, {"cap-sv-lejos", 4, 32, 4, START, HIGH}, {"sv-walk", 25, 32, 4, START, WALK},
    {"done", 100000, 32, 0, START, STILL},
};
const Phase *s_phases = kScenes;
int s_part = -1, s_phase = -1, s_tick = 0;
long_t s_start = 0;
double s_x0 = 0, s_z0 = 0, s_px[5] = {}, s_pz[5] = {};

bool enabled()
{
    if (s_part < 0)
    {
        s_part = 0;
        if (FILE *f = std::fopen("D:\\t263.txt", "r"))
        {
            if (std::fscanf(f, "%d", &s_part) != 1)
                s_part = 0;
            std::fclose(f);
        }
        if (s_part == 4)
            for (Phase &p : g_walkSeed)
                p.far = 4;
        if (s_part == 8)
            for (Phase &p : g_walkSeed)
                p.blocks = 64;
        s_phases = s_part == 2 ? kLow : s_part == 3 || s_part == 4 || s_part == 8 ? g_walkSeed : s_part == 6 ? kServer : s_part == 5 ? kRest : s_part == 7 ? kAtlas : kScenes;
    }
    return s_part > 0;
}
void find(World *w, Place place, bool (*ok)(int))
{
    s_px[place] = s_x0;
    s_pz[place] = s_z0;
    for (int r = 6; r < 110; ++r)
        for (int dz = -r; dz <= r; ++dz)
            for (int dx = -r; dx <= r; dx += (std::abs(dz) == r ? 1 : 2 * r))
            {
                const int x = (int)s_x0 + dx * 64, z = (int)s_z0 + dz * 64;
                bool all = true;
                for (int i = 0; i < 9 && all; ++i)
                {
                    BiomeGenBase *b = w->getWorldChunkManager()->getBiomeGenAt(x + (i % 3 - 1) * 48, z + (i / 3 - 1) * 48);
                    all = b != nullptr && ok(b->biomeID);
                }
                if (all)
                {
                    s_px[place] = x + 0.5;
                    s_pz[place] = z + 0.5;
                    MC_LOG_INFO("t263", "place %d at %d %d\n", (int)place, x, z);
                    return;
                }
            }
    MC_LOG_INFO("t263", "place %d NOT FOUND\n", (int)place);
}
double ground(World *w, double x, double z)
{
    return (double)w->getHeightValue(MathHelper::floor_double(x), MathHelper::floor_double(z)) + 1.63;
}
// Fully decorated chunks only. Grass spread, falling leaves state and flowing liquids go on with the clock.
void hashAll(World *w)
{
    const int cx = MathHelper::floor_double(s_x0) >> 4, cz = MathHelper::floor_double(s_z0) >> 4;
    for (int z = cz - 8; z <= cz + 24; ++z)
        for (int x = cx - 8; x <= cx + 8; ++x)
        {
            bool ok = true;
            for (int i = 0; i < 4 && ok; ++i)
                ok = w->chunkExists(x - (i & 1), z - (i >> 1)) && w->getChunkFromChunkCoords(x - (i & 1), z - (i >> 1))->isTerrainPopulated;
            if (!ok)
                continue;
            Chunk *c = w->getChunkFromChunkCoords(x, z);
            std::uint32_t h = 2166136261u;
            for (int y = 0; y < 128; ++y)
                for (int i = 0; i < 256; ++i)
                {
                    int id = c->getBlockID(i & 15, y, i >> 4);
                    if (id == Block::grass->blockID) id = Block::dirt->blockID;
                    if (id == 8 || id == 10) ++id;
                    h = (h ^ (std::uint32_t)id) * 16777619u;
                }
            MC_LOG_INFO("t263h", "deco %d %d %08x\n", x, z, h);
        }
}
void begin(Minecraft *mc)
{
    const Phase &ph = s_phases[s_phase];
    World *w = mc->theWorld;
    s_tick = 0;
    s_start = System::currentTimeMillis();
    if (s_phase == 0)
    {
        if (s_part != 6)
        {
            w->getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
            w->getGameRules().setOrCreateGameRule("doMobSpawning", "false");
            w->setWorldTime(6000);
        }
        mc->gameSettings->ofClouds = 3;
        s_px[0] = s_x0 = mc->thePlayer->posX;
        s_pz[0] = s_z0 = mc->thePlayer->posZ;
        if (s_part == 1 || s_part == 5)
        {
            find(w, OCEAN, [](int id) { return id == 0 || id == 24; });
            find(w, DESERT, [](int id) { return id == 2 || id == 17; });
            find(w, SNOW, [](int id) { return id == 12 || id == 13 || id == 30 || id == 31; });
        }
    }
    if (s_part == 7 && s_phase == 0)
    {
        find(w, SNOW, [](int id) { return id == 12 || id == 13 || id == 30 || id == 31; });
        find(w, MESA, [](int id) { return id >= 37 && id <= 39; });
    }
    if (mc->gameSettings->ofRenderDistanceFine != ph.blocks || s_phase == 0)
    {
        mc->gameSettings->ofRenderDistanceFine = ph.blocks;
        mc->renderGlobal->loadRenderers();
    }
    // Through the option itself, as the button does.
    for (int i = 0; i < 4 && mc->gameSettings->farTerrain != ph.far; ++i)
        mc->gameSettings->setOptionValue(EnumOptions::FAR_TERRAIN, 1);
    if (ph.act == MENU_JAVA)
        mc->displayGuiScreen(new GuiVideoSettings(nullptr, mc->gameSettings));
    else if (ph.act == MENU_LEGACY)
        mc->displayGuiScreen(new LegacyVideoOptions(nullptr, mc->gameSettings, LegacyOptionsBackgroundMode()));
    else if (mc->currentScreen != nullptr)
        mc->displayGuiScreen(nullptr);
    if (ph.act == PACK)
    {
        const auto &packs = mc->texturePackList->getAvailableTexturePacks();
        MC_LOG_INFO("t263", "packs %d\n", (int)packs.size());
        if (packs.size() > 1)
        {
            mc->texturePackList->setTexturePack(packs[1]);
            mc->renderEngine->refreshTextures();
            mc->renderGlobal->loadRenderers();
        }
    }
    if (ph.act == NIGHT || ph.act == DAY)
        w->setWorldTime(ph.act == NIGHT ? 18000 : 6000);
    if (ph.act == HASH)
        hashAll(w);
    if (ph.act == LOWRAM)
        for (long freeKb = platformHeapFreeKb(); freeKb > 5864; freeKb = platformHeapFreeKb())
        {
            void *m = std::malloc(64 * 1024 - 64);
            if (m == nullptr)
                break;
            std::memset(m, 1, 64 * 1024 - 64);
        }
    MC_LOG_INFO("t262", "begin %s mode blocks=%d far=%d free=%ldKB text='%s'\n", ph.name, ph.blocks, mc->gameSettings->farTerrain,
                platformHeapFreeKb(), mc->gameSettings->getKeyBinding(EnumOptions::FAR_TERRAIN).c_str());
}
}

// Raw terrain of a chunk before any decoration touches it (called from publishPreparedChunk).
void autotest263Raw(Chunk *c, int x, int z)
{
    if (s_part != 3 && s_part != 4 && s_part != 8)
        return;
    std::uint32_t h = 2166136261u;
    for (int y = 0; y < 128; ++y)
        for (int i = 0; i < 256; ++i)
        {
            h = (h ^ (std::uint32_t)c->getBlockID(i & 15, y, i >> 4)) * 16777619u;
            h = (h ^ (std::uint32_t)c->getBlockMetadata(i & 15, y, i >> 4)) * 16777619u;
        }
    MC_LOG_INFO("t263h", "raw %d %d %08x populated=%d\n", x, z, h, c->isTerrainPopulated ? 1 : 0);
}

// How often this machine loses more than 4 ms by itself: the same 0.5 ms of arithmetic every frame.
void autotest263Control()
{
    if (s_part <= 0)
        return;
    static std::uint64_t s_logUs = 0, s_max = 0, s_sum = 0;
    static long s_n = 0, s_slow = 0;
    const std::uint64_t t0 = PlatformCompat::getMonotonicMicros();
    volatile std::uint32_t v = 1;
    for (int i = 0; i < 60000; ++i)
        v = v * 1664525u + 1013904223u;
    const std::uint64_t t1 = PlatformCompat::getMonotonicMicros(), us = t1 - t0;
    s_max = std::max(s_max, us);
    s_sum += us;
    ++s_n;
    s_slow += us > 4000u ? 1 : 0;
    if (t1 - s_logUs > 5000000u)
    {
        MC_LOG_INFO("t263", "control n=%ld avg=%.2fms max=%.2fms over4=%ld\n", s_n, (double)s_sum / 1000.0 / (double)s_n, (double)s_max / 1000.0, s_slow);
        s_logUs = t1;
        s_max = s_sum = 0;
        s_n = s_slow = 0;
    }
}

bool autotest263Menu(Minecraft *mc)
{
    static int s_menuTicks = 0;
    if (!enabled() || mc == nullptr || s_phase >= 0 || ++s_menuTicks < 80)
        return false;
    s_menuTicks = -100000;
    // The pack of an earlier run stays selected in the emulated disk.
    const auto &packs = mc->texturePackList->getAvailableTexturePacks();
    if (!packs.empty() && mc->texturePackList->getSelectedTexturePack() != packs[0])
    {
        mc->texturePackList->setTexturePack(packs[0]);
        mc->renderEngine->refreshTextures();
    }
    if (s_part == 9)
    {
        // Leaves the emulated disk without the test worlds.
        mc->getSaveLoader()->deleteWorldDirectory("t262");
        mc->getSaveLoader()->deleteWorldDirectory("t263");
        mc->gameSettings->farTerrain = 0;
        mc->gameSettings->saveOptions();
        MC_LOG_INFO("t262", "begin done mode cleaned\n");
        return true;
    }
    if (s_part == 6)
    {
        mc->displayGuiScreen(new GuiConnecting(mc, "10.0.2.2", 25671, 5));
        return true;
    }
    mc->getSaveLoader()->deleteWorldDirectory("t263");
    delete mc->playerController;
    mc->playerController = new PlayerControllerCreative(mc);
    WorldSettings settings(20261008LL, 1, true, false, WorldType::DEFAULT, 0);
    mc->startWorld("t263", "t263", &settings);
    mc->displayGuiScreen(nullptr);
    return true;
}

void autotest263Tick(Minecraft *mc)
{
    if (!enabled() || mc->theWorld == nullptr || mc->thePlayer == nullptr)
        return;
    if (s_phase < 0)
    {
        if (s_part == 6 && ++s_tick < 60)
            return;
        s_phase = 0;
        begin(mc);
    }
    if (System::currentTimeMillis() - s_start >= s_phases[s_phase].seconds * 1000LL)
    {
        MC_LOG_INFO("t262", "end %s free=%ldKB\n", s_phases[s_phase].name, platformHeapFreeKb());
        ++s_phase;
        begin(mc);
    }
    World *w = mc->theWorld;
    EntityPlayerSP *p = mc->thePlayer;
    const Phase &ph = s_phases[s_phase];
    const double d = ph.act == WALK || (ph.act == HASH) ? (ph.act == HASH ? 0 : s_tick * 0.216) : 0.0;
    ++s_tick;
    const double x = s_px[ph.place], z = s_pz[ph.place] + d;
    double y = ground(w, x, z) + (ph.act == HIGH || ph.act == PACK || ph.act == NIGHT || ph.act == DAY ? 25.0 : 0.0);
    if (ph.act == CAVE)
    {
        const int bx = MathHelper::floor_double(x), bz = MathHelper::floor_double(z);
        if (s_tick == 1)
            for (int i = 0; i < 125; ++i)
                w->setBlockWithNotify(bx + i % 5 - 2, 20 + i / 25, bz + i / 5 % 5 - 2, i == 62 + 25 ? Block::glowStone->blockID : 0);
        y = 21.63;
    }
    p->capabilities.isFlying = true;
    p->motionX = p->motionY = p->motionZ = 0.0;
    p->setPosition(x, y, z);
    p->rotationYaw = p->prevRotationYaw = ph.act == TURN ? s_tick * 4.5f : 0.0f;
    p->rotationPitch = p->prevRotationPitch = ph.act == HIGH || ph.act == PACK || ph.act == NIGHT || ph.act == DAY ? 20.0f : 10.0f;
}
#endif
