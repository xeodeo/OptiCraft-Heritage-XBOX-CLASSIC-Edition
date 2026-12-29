// XboxAutotest255.cpp - TEST ONLY, never committed (buzon 255).
// D:\vis255.txt: runs a fixed list of phases over two worlds and logs, per phase,
// how often the section flood had to run, how often its result really changed and
// whether the reused result ever differed from a full flood done right after it.
#include "platform/PlatformConfig.h"
#if XBOX_AUTOPILOT
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include "Minecraft.h"
#include "java/System.h"
#include "client/XboxSplitScreen.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockDoor.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GameRules.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/ISaveFormat.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/RenderGlobal.h"
#include "net/minecraft/src/StatFileWriter.h"
#include "net/minecraft/src/StatList.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldProvider.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"

// RenderGlobalPcLegacyVisibility.cpp
extern int g_263Mod, g_263Fix;
extern int g_vis255Mode; // 0 reuse, 1 full flood every frame, 2 reuse and compare
struct Vis255Stats
{
    long calls, floods, byCamera, byRevision, byOther, changed, badFrames, badSections, visible, total;
    unsigned long long cycles;
};
extern Vis255Stats g_vis255;

namespace
{
enum { REUSE = 0, FULL = 1, CHECK = 2 };
struct Phase { const char *name; int seconds; int mode; };
const Phase kRun1[] = {
    {"load", 60, CHECK}, {"still", 20, CHECK},
    {"t-still-full", 20, FULL}, {"t-still-reuse", 20, REUSE},
    {"cap-full", 8, FULL}, {"cap-reuse", 8, REUSE}, {"cap-reuse2", 8, REUSE},
    {"walk", 40, CHECK}, {"t-walk-full", 25, FULL}, {"t-walk-reuse", 25, REUSE},
    {"fly", 45, CHECK}, {"flyupdown", 40, CHECK},
    {"tunnel", 60, CHECK}, {"walls", 40, CHECK}, {"doors", 20, CHECK},
    {"dist-far", 25, CHECK}, {"dist-back", 20, CHECK},
    {"nether", 60, CHECK}, {"overworld", 40, CHECK}, {"quit", 1000, CHECK},
    {"w2-load", 40, CHECK}, {"w2-fly", 25, CHECK},
    {"split", 40, CHECK}, {"split-same", 15, CHECK}, {"split-end", 10, CHECK}, {"done", 100000, CHECK},
};
// Second run: what the first one was too short for.
const Phase kRun2[] = {
    {"load", 25, CHECK}, {"nether", 40, CHECK}, {"overworld", 45, CHECK}, {"quit", 1000, CHECK},
    {"w2-load", 30, CHECK}, {"split", 45, CHECK}, {"split-same", 15, CHECK}, {"split-end", 10, CHECK},
    {"done", 100000, CHECK},
};
// Third run: the way back from the Nether, whose slow load used up its whole phase before.
const Phase kRun3[] = {{"load", 50, REUSE}, {"t-still-full", 12, FULL}, {"t-still-reuse", 12, REUSE}, {"cap-full", 8, FULL}, {"cap-reuse", 8, REUSE}, {"cap-reuse2", 8, REUSE}, {"t-walk-full", 25, FULL}, {"t-walk-reuse", 25, REUSE}, {"done", 100000, REUSE}};
const Phase kRun4[] = {{"load", 60, REUSE}, {"still", 15, REUSE}, {"cap-a", 8, REUSE}, {"t-walk-full", 30, REUSE}, {"after", 15, REUSE}, {"done", 100000, REUSE}};
const Phase kRun5[] = {{"load", 60, FULL}, {"still", 15, FULL}, {"cap-a", 8, FULL}, {"t-walk-full", 30, FULL}, {"after", 15, FULL}, {"done", 100000, FULL}};
const Phase k263[] = {{"load", 50, REUSE}, {"still", 15, REUSE}, {"cap-a", 8, REUSE}, {"giro", 24, REUSE}, {"t-walk-full", 30, REUSE}, {"after", 10, REUSE}, {"cap-z", 8, REUSE}, {"done", 100000, REUSE}};
const Phase *kPhases = kRun1;
int s_on = -1;
int s_phase = -1;
int s_tick = 0;
int s_there = 0; // ticks spent in the dimension the phase waits for
int s_world = 0;
long_t s_start = 0;
double s_x0 = 0, s_z0 = 0;
int_t s_ex = 0, s_ey = 0, s_ez = 0;

bool is(const char *n) { return s_phase >= 0 && std::strcmp(kPhases[s_phase].name, n) == 0; }

double ground(World *w, double x, double z)
{
    return (double)w->getHeightValue(MathHelper::floor_double(x), MathHelper::floor_double(z)) + 1.63;
}

void put(EntityPlayerSP *p, double x, double y, double z)
{
    p->capabilities.isFlying = true;
    p->motionX = p->motionY = p->motionZ = 0.0;
    p->setPosition(x, y, z);
}

void begin(Minecraft *mc)
{
    s_start = System::currentTimeMillis();
    s_tick = 0;
    // usePortal() runs later in this same tick: without this the count of the Nether
    // phase went on and the long load used up the whole phase.
    s_there = 0;
    g_vis255 = Vis255Stats{};
    g_vis255Mode = kPhases[s_phase].mode;
    World *w = mc->theWorld;
    EntityPlayerSP *p = mc->thePlayer;
    MC_LOG_INFO("vis255", "options fine=%d clouds=%d\n", (int)mc->gameSettings->ofRenderDistanceFine,
                (int)mc->gameSettings->ofClouds);
    MC_LOG_INFO("vis255", "begin %s mode=%d dim=%d pos=%.1f %.1f %.1f free=%ldKB\n", kPhases[s_phase].name,
                g_vis255Mode, (int)p->dimension, p->posX, p->posY, p->posZ, platformHeapFreeKb());
    if (is("load") || is("w2-load"))
    {
        w->getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
        w->getGameRules().setOrCreateGameRule("doMobSpawning", "false");
        w->setWorldTime(6000);
        mc->gameSettings->ofClouds = 3;
        if (kPhases == k263)
        {
            mc->gameSettings->ofRenderDistanceFine = 48;
            mc->renderGlobal->loadRenderers();
            for (int i = 0; i < 256; ++i)
                if (void *b = std::malloc(64 * 1024))
                    std::memset(b, 1, 64 * 1024);
            MC_LOG_INFO("vis255", "ballast 16 MB, free=%ldKB\n", platformHeapFreeKb());
        }
        s_x0 = p->posX;
        s_z0 = p->posZ;
    }
    if (is("still") || is("cap-a") || is("cap-full"))
    {
        p->rotationYaw = p->prevRotationYaw = 0.0f;
        p->rotationPitch = p->prevRotationPitch = 10.0f;
    }
    if (is("tunnel"))
    {
        s_ex = MathHelper::floor_double(p->posX);
        s_ey = 30;
        s_ez = MathHelper::floor_double(p->posZ);
        // Solid rock around, so that the tunnel is the only way through the sections.
        for (int_t z = -2; z <= 50; ++z)
            for (int_t y = -1; y <= 2; ++y)
                for (int_t x = -1; x <= 1; ++x)
                    w->setBlockWithNotify(s_ex + x, s_ey + y, s_ez + z,
                                          (x == 0 && z < 1 && z > -2 && y >= 0 && y < 2) ? 0 : Block::stone->blockID);
    }
    if (is("walls") || is("doors"))
    {
        s_ex = MathHelper::floor_double(s_x0) & ~15;
        s_ey = 112;
        s_ez = MathHelper::floor_double(s_z0) & ~15;
    }
    if (is("doors"))
        for (int_t x = 0; x < 16; ++x)
            for (int_t y = 0; y < 16; ++y)
                w->setBlockWithNotify(s_ex + x, s_ey + y, s_ez + 8, Block::stone->blockID);
    if (is("dist-far") || is("dist-back"))
    {
        mc->gameSettings->ofRenderDistanceFine = is("dist-far") ? 96 : 64;
        mc->renderGlobal->loadRenderers();
    }
    if (is("nether"))
        mc->usePortal(-1);
    if (is("overworld"))
        mc->usePortal(0);
    // Changing dimension blocks for a long time: that must not count.
    s_start = System::currentTimeMillis();
    if (is("split"))
    {
        XboxSplitScreen::joinPlayer2(mc);
        MC_LOG_INFO("vis255", "player2=%d\n", mc->thePlayer2 != nullptr ? 1 : 0);
    }
    if (is("split-end") && mc->thePlayer2 != nullptr)
        XboxSplitScreen::leavePlayer2(mc);
}

void run(Minecraft *mc)
{
    World *w = mc->theWorld;
    EntityPlayerSP *p = mc->thePlayer;
    const double t = s_tick++;
    if (is("still") || is("cap-a") || is("t-still-full") || is("t-still-reuse") || is("cap-full") || is("cap-reuse") || is("cap-reuse2"))
        put(p, s_x0, ground(w, s_x0, s_z0), s_z0);
    else if (is("giro"))
        p->rotationYaw = p->prevRotationYaw = (float)(s_tick % 480) * 1.5f;
    else if (is("walk") || is("t-walk-full") || is("t-walk-reuse"))
        put(p, s_x0, ground(w, s_x0, s_z0 + t * 0.216), s_z0 + t * 0.216);
    else if (is("fly") || is("w2-fly"))
        put(p, p->posX, 90.0, p->posZ + (is("fly") ? 0.55 : -0.55));
    else if (is("flyupdown"))
        put(p, p->posX + 0.2, 62.0 + 58.0 * std::cos(t * 0.02), p->posZ);
    else if (is("tunnel"))
    {
        // Digs 48 blocks at 2 per second-ish pace, then fills them again behind the player.
        put(p, s_ex + 0.5, s_ey + 1.62, s_ez + 0.5);
        const int_t step = s_tick / 10;
        if (s_tick % 10 == 0 && step >= 1 && step <= 96)
        {
            const int_t z = step <= 48 ? step : 97 - step;
            const int_t id = step <= 48 ? 0 : Block::stone->blockID;
            w->setBlockWithNotify(s_ex, s_ey, s_ez + z, id);
            w->setBlockWithNotify(s_ex, s_ey + 1, s_ez + z, id);
        }
    }
    else if (is("walls"))
    {
        // A slab across a whole section: its faces stop seeing each other.
        put(p, s_ex + 8.5, s_ey + 6.0, s_ez + 2.5);
        if (s_tick % 60 == 0)
            for (int_t x = 0; x < 16; ++x)
                for (int_t y = 0; y < 16; ++y)
                    w->setBlockWithNotify(s_ex + x, s_ey + y, s_ez + 8, (s_tick / 60) & 1 ? Block::stone->blockID : 0);
    }
    else if (is("doors"))
    {
        put(p, s_ex + 8.5, s_ey + 2.0, s_ez + 4.5);
        if (s_tick == 20)
        {
            w->setBlockAndMetadataWithNotify(s_ex + 8, s_ey + 1, s_ez + 8, Block::doorWood->blockID, 1);
            w->setBlockAndMetadataWithNotify(s_ex + 8, s_ey + 2, s_ez + 8, Block::doorWood->blockID, 8);
        }
        if (s_tick > 40 && s_tick % 20 == 0)
            static_cast<BlockDoor *>(Block::doorWood)
                ->blockActivated(w, s_ex + 8, s_ey + 1, s_ez + 8, p);
    }
    else if (is("nether") && p->dimension == -1 && s_tick > 200)
        put(p, p->posX + 0.3, 60.0, p->posZ);
    else if (is("overworld") && p->dimension == 0 && s_tick > 200)
        put(p, p->posX + 0.3, 90.0, p->posZ);
    else if (is("split") && mc->thePlayer2 != nullptr)
    {
        put(p, p->posX + 0.1, 80.0, p->posZ);
        put(mc->thePlayer2, p->posX - 40.0, 80.0 + 20.0 * std::sin(t * 0.03), p->posZ + 30.0);
    }
    else if (is("split-same") && mc->thePlayer2 != nullptr)
        put(mc->thePlayer2, p->posX, p->posY, p->posZ);
}

void end(Minecraft *mc)
{
    const Vis255Stats &s = g_vis255;
    const double calls = s.calls > 0 ? (double)s.calls : 1.0;
    MC_LOG_INFO("vis255",
                "end %s frames=%ld floods=%ld (camera=%ld sections=%ld other=%ld) changed=%ld BAD=%ld badSections=%ld "
                "visible=%.0f/%.0f own=%.3fms dim=%d free=%ldKB\n",
                kPhases[s_phase].name, s.calls, s.floods, s.byCamera, s.byRevision, s.byOther, s.changed, s.badFrames,
                s.badSections, s.visible / calls, s.total / calls, (double)s.cycles / 733333.0 / calls,
                (int)mc->thePlayer->dimension, platformHeapFreeKb());
}

bool enabled()
{
    if (s_on < 0)
    {
        FILE *f = std::fopen("D:\\vis255.txt", "r");
        s_on = f != nullptr ? 1 : 0;
        if (f != nullptr)
        {
            int run = 1;
            if (std::fscanf(f, "%d", &run) == 1 && run >= 2)
                kPhases = run == 2 ? kRun2 : run == 4 ? kRun4 : run == 5 ? kRun5 : kRun3;
            if (run >= 4)
            {
                // 4 fixes + mod, 5 nothing, 6 fixes only; 3 chunks and as short of memory as the console.
                kPhases = k263;
                g_263Mod = run == 4;
                g_263Fix = run != 5;
            }
            std::fclose(f);
        }
    }
    return s_on == 1;
}
}

bool autotest255Menu(Minecraft *mc)
{
    static int s_menuTicks = 0;
    if (!enabled() || mc == nullptr || s_world >= 2 || ++s_menuTicks < 80)
        return false;
    s_menuTicks = 0;
    ++s_world;
    const char *folder = s_world == 1 ? "vis255a" : "vis255b";
    mc->getSaveLoader()->deleteWorldDirectory(folder);
    delete mc->playerController;
    mc->playerController = new PlayerControllerCreative(mc);
    // The second one is Limited: split screen needs it.
    WorldSettings settings(s_world == 1 ? 20261008LL : 12345LL, 1, true, false, WorldType::DEFAULT, s_world == 1 ? 0 : 1);
    mc->startWorld(folder, folder, &settings);
    mc->displayGuiScreen(nullptr);
    return true;
}

bool autotest255Tick(Minecraft *mc)
{
    if (!enabled() || mc->theWorld == nullptr || mc->thePlayer == nullptr)
        return false;
    if (s_phase < 0 || is("quit"))
    {
        ++s_phase;
        begin(mc);
        return false;
    }
    // The clock of a dimension phase starts once the player is there.
    if ((is("nether") && mc->thePlayer->dimension == -1) || (is("overworld") && mc->thePlayer->dimension == 0))
        ++s_there;
    else
        s_there = 0;
    if ((is("nether") || is("overworld")) && s_there < 40)
        s_start = System::currentTimeMillis();
    if (System::currentTimeMillis() - s_start < kPhases[s_phase].seconds * 1000LL)
    {
        run(mc);
        return false;
    }
    end(mc);
    ++s_phase;
    begin(mc);
    if (is("quit"))
    {
        mc->statFileWriter->readStat(StatList::leaveGameStat, 1);
        mc->changeWorld1(nullptr);
        mc->displayGuiScreen(new GuiMainMenu());
        return true;
    }
    return false;
}
#endif
