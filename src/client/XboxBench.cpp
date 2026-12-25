// XboxBench.cpp -- unattended render benchmark for xemu test builds.
//
// Test builds only (XBOX_AUTOPILOT, never deployed). With D:\bench.txt
// ("<world> <pushKB> <kickoffKB>", the last two read by Display_xbox.cpp) the
// title screen starts a Limited creative world with a fixed seed, and this
// drives the same scene in every run so push-buffer sizes
// can be compared from the UDP log alone (xbox.perf / xbox.fpu lines):
//   * ticks 200-1399: 64 animals around the player (entity + GUI draws that
//     go through DrawVerticesUP, i.e. through the push buffer);
//   * ticks 1400-2599: the same with player 2 joined (split screen draws the
//     world twice); "bench done" at tick 2600.
// A world name per run keeps runs independent: the same seed generates the
// same terrain, and mobs from an earlier run are not in it.
#if XBOX_AUTOPILOT

#include "client/XboxBench.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "client/Minecraft.h"
#include "client/XboxSplitScreen.h"
#include "net/minecraft/src/EntityChicken.h"
#include "net/minecraft/src/EntityCow.h"
#include "net/minecraft/src/EntityPig.h"
#include "net/minecraft/src/EntitySheep.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"

namespace
{
int s_wanted = -1;
char s_world[64] = {0};

}

namespace XboxBench
{
bool wanted()
{
    if (s_wanted < 0)
    {
        s_wanted = 0;
        if (FILE *f = std::fopen("D:\\bench.txt", "r"))
        {
            if (std::fscanf(f, "%63s", s_world) == 1)
                s_wanted = 1;
            std::fclose(f);
        }
    }
    return s_wanted == 1;
}

bool startFromTitle(Minecraft *mc)
{
    if (!wanted() || mc == nullptr)
        return false;
    delete mc->playerController;
    mc->playerController = new PlayerControllerCreative(mc);
    // Limited (256x256) so player 2 may join; default terrain so the scene
    // looks like a real game rather than a superflat.
    WorldSettings settings(20261225LL, 1, true, false, WorldType::DEFAULT, 1);
    mc->startWorld(s_world, s_world, &settings);
    mc->displayGuiScreen(nullptr);
    MC_LOG_INFO("bench", "start world %s freeKB=%ld\n", s_world, platformHeapFreeKb());
    return true;
}

void tick(Minecraft *mc)
{
    if (!wanted() || mc == nullptr || mc->theWorld == nullptr || mc->thePlayer == nullptr)
        return;
    static World *s_worldPtr = nullptr;
    static int s_tick = 0;
    if (s_worldPtr != mc->theWorld)
    {
        s_worldPtr = mc->theWorld;
        s_tick = 0;
    }
    ++s_tick;
    World *world = mc->theWorld;
    EntityPlayerSP *player = mc->thePlayer;
    if (s_tick == 200)
    {
        // 64 animals on a ring 4-11 blocks out, dropped from above the player
        // so they land on whatever the terrain is.
        int spawned = 0;
        for (int i = 0; i < 64; ++i)
        {
            const double angle = i * 0.39269908;   // 16 per turn
            const double radius = 4.0 + (i / 16) * 2.3;
            const double x = player->posX + radius * std::cos(angle);
            const double z = player->posZ + radius * std::sin(angle);
            Entity *mob = nullptr;
            switch (i & 3)
            {
            case 0: mob = new EntityPig(world); break;
            case 1: mob = new EntityCow(world); break;
            case 2: mob = new EntityChicken(world); break;
            default: mob = new EntitySheep(world); break;
            }
            mob->setLocationAndAngles(x, player->posY + 2.0, z, static_cast<float>(i * 22.5), 0.0f);
            if (world->spawnEntityInWorld(mob))
                ++spawned;
            else
                delete mob;
        }
        MC_LOG_INFO("bench", "phase=solo mobs=%d freeKB=%ld\n", spawned, platformHeapFreeKb());
    }
    else if (s_tick == 1400)
    {
        XboxSplitScreen::joinPlayer2(mc);
        MC_LOG_INFO("bench", "phase=split p2=%d freeKB=%ld\n", mc->thePlayer2 != nullptr ? 1 : 0,
                    platformHeapFreeKb());
    }
    else if (s_tick == 2600)
    {
        MC_LOG_INFO("bench", "done freeKB=%ld\n", platformHeapFreeKb());
    }
}
} // namespace XboxBench

#endif
