// XboxAutotest259.cpp - TEST ONLY, never committed (buzon 259).
#include "platform/PlatformConfig.h"
#if XBOX_AUTOPILOT
#include <cstdio>
#include <cmath>
#include <cstring>
#include <string>
#include "Minecraft.h"
#include "java/System.h"
#include "java/Random.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockPortal.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/ChunkProvider.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GameRules.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/ISaveFormat.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/StatFileWriter.h"
#include "net/minecraft/src/StatList.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldProvider.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"

struct R259 { bool found; int_t x, y, z; double d; };
bool g_259old = false;      // travel with the old search
int g_259compare = 0;       // positions to compare at the next arrival
R259 new259(World *w, double px, double py, double pz); // Teleporter.cpp
static double ms(long_t a, long_t b) { return (double)(b - a) / 1.0e6; }

// The search as it was, with the time of each kind of chunk.
R259 old259(World *world, double px, double py, double pz, bool log)
{
    const int_t c = 128, l = MathHelper::floor_double(px), i1 = MathHelper::floor_double(pz);
    ChunkProvider *cp = dynamic_cast<ChunkProvider *>(world->getIChunkProvider());
    static unsigned char kind[20][20], seen[20][20];
    std::memset(seen, 0, sizeof seen);
    int chunks[4] = {}, first[4] = {};
    double t[4] = {}, tf[4] = {};
    const int_t bx = (l - c) >> 4, bz = (i1 - c) >> 4;
    for (int_t x = 0; bx + x <= (l + c) >> 4; ++x)
        for (int_t z = 0; bz + z <= (i1 + c) >> 4; ++z)
        {
            SavedChunkBlocks b;
            int k = 0; // 0 out of reach, 1 loaded, 2 saved, 3 never made
            if (cp != nullptr && !cp->canChunkExist(bx + x, bz + z)) k = 0;
            else if (world->getChunkIfExists(bx + x, bz + z) != nullptr) k = 1;
            else k = world->getIChunkProvider()->readSavedBlocks(bx + x, bz + z, b) == SavedBlocksStatus::Read ? 2 : 3;
            kind[x][z] = (unsigned char)k;
            ++chunks[k];
        }
    const long_t start = System::nanoTime();
    double d = -1.0;
    int_t i = 0, j = 0, k = 0;
    long_t last = start;
    for (int_t j1 = l - c; j1 <= l + c; j1++)
    {
        double d1 = ((double)j1 + 0.5) - px;
        for (int_t j2 = i1 - c; j2 <= i1 + c; j2++)
        {
            double d3 = ((double)j2 + 0.5) - pz;
            for (int_t k2 = 127; k2 >= 0; k2--)
            {
                if (world->getBlockId(j1, k2, j2) != Block::portal->blockID)
                    continue;
                for (; world->getBlockId(j1, k2 - 1, j2) == Block::portal->blockID; k2--) {}
                double d5 = ((double)k2 + 0.5) - py;
                double d7 = d1 * d1 + d5 * d5 + d3 * d3;
                if (d < 0.0 || d7 < d) { d = d7; i = j1; j = k2; k = j2; }
            }
            const int_t cx = (j1 >> 4) - bx, cz = (j2 >> 4) - bz;
            const long_t now = System::nanoTime();
            const int kd = kind[cx][cz];
            if (!seen[cx][cz]) { seen[cx][cz] = 1; tf[kd] += ms(last, now); ++first[kd]; }
            else t[kd] += ms(last, now);
            last = now;
        }
    }
    if (log)
        MC_LOG_INFO("p259", "old total=%.0fms chunks out=%d loaded=%d saved=%d never=%d | first out=%.0f loaded=%.0f saved=%.0f never=%.0f | rest out=%.0f loaded=%.0f saved=%.0f never=%.0f | entities=%d free=%ldKB\n",
            ms(start, System::nanoTime()), chunks[0], chunks[1], chunks[2], chunks[3], tf[0], tf[1], tf[2], tf[3], t[0], t[1], t[2], t[3],
            (int)world->loadedEntityList.size(), platformHeapFreeKb());
    return R259{d >= 0.0, i, j, k, d};
}

void compare259(World *w, double px, double py, double pz)
{
    if (g_259compare <= 0) return;
    const int n = g_259compare;
    g_259compare = 0;
    static const double off[][3] = {{0, 0, 0}, {20, 5, -12}, {-33.3, 10, 41.7}, {48, -20, 48}, {-60, 0, -8}, {0.5, 0.5, 0.5}, {64, 30, 0}, {0, 0, -70}};
    R259 a[8];
    const long f0 = platformHeapFreeKb();
    const int c0 = w->getIChunkProvider()->getLoadedChunkCount();
    long low = f0;
    for (int i = 0; i < n; ++i)
    {
        const long_t s = System::nanoTime();
        a[i] = new259(w, px + off[i][0], py + off[i][1], pz + off[i][2]);
        MC_LOG_INFO("p259", "new #%d %.1fms found=%d %d %d %d\n", i, ms(s, System::nanoTime()), a[i].found, (int)a[i].x, (int)a[i].y, (int)a[i].z);
        const long f = platformHeapFreeKb();
        if (f < low) low = f;
    }
    MC_LOG_INFO("p259", "new ram before=%ldKB lowest=%ldKB chunks %d->%d\n", f0, low, c0, (int)w->getIChunkProvider()->getLoadedChunkCount());
    for (int i = 0; i < n; ++i)
    {
        const R259 o = old259(w, px + off[i][0], py + off[i][1], pz + off[i][2], true);
        const bool same = o.found == a[i].found && (!o.found || (o.x == a[i].x && o.y == a[i].y && o.z == a[i].z && o.d == a[i].d));
        MC_LOG_INFO("p259", "cmp #%d %s dim=%d at %.2f %.2f %.2f old=%d %d %d %d d=%.3f new=%d %d %d %d d=%.3f\n", i, same ? "SAME" : "DIFFERENT",
            (int)w->worldProvider->worldType, px + off[i][0], py + off[i][1], pz + off[i][2], o.found, (int)o.x, (int)o.y, (int)o.z, o.d, a[i].found, (int)a[i].x, (int)a[i].y, (int)a[i].z, a[i].d);
    }
}

namespace
{
int s_on = -1, s_run = 1, s_phase = -1, s_there = 0, s_world = 0;
long_t s_start = 0;
double TX = 0, TY = 60.5, TZ = 0; // Nether arrival point, at the centre of a block: exact ties are possible
struct Phase { const char *name; int seconds; };
// Run 1: which portal is chosen. Run 2: the same world four times, old/new/old/new, chunk hashes.
const Phase kRun1[] = {{"load", 10}, {"nether-none", 35}, {"over-1", 6}, {"nether-loaded", 35}, {"over-2", 3}, {"nether-disk", 40}, {"over-3", 3},
    {"nether-ties", 40}, {"over-4", 3}, {"nether-many", 40}, {"over-5", 3}, {"done", 100000}};
const Phase kRun2[] = {{"load", 60}, {"nether-h", 60}, {"over-h", 60}, {"nether-h2", 40}, {"quit", 1000}, {"done", 100000}};
const Phase *P = kRun1;
bool is(const char *n) { return s_phase >= 0 && std::strcmp(P[s_phase].name, n) == 0; }
bool starts(const char *n) { return s_phase >= 0 && std::strncmp(P[s_phase].name, n, std::strlen(n)) == 0; }

void setPortal(World *w, int_t x, int_t y, int_t z)
{
    if (w->getChunkIfExists(x >> 4, z >> 4) == nullptr) { MC_LOG_INFO("p259", "no chunk for portal %d %d\n", (int)x, (int)z); return; }
    for (int_t k = 0; k < 3; ++k)
        w->setBlock(x, y + k, z, Block::portal->blockID);
    MC_LOG_INFO("p259", "portal %d %d %d (from target %d %d)\n", (int)x, (int)y, (int)z, (int)(x - std::floor(TX)), (int)(z - std::floor(TZ)));
}

void clearPortals(World *w)
{
    int n = 0;
    for (int_t cx = ((int_t)std::floor(TX) >> 4) - 9; cx <= ((int_t)std::floor(TX) >> 4) + 9; ++cx)
        for (int_t cz = ((int_t)std::floor(TZ) >> 4) - 9; cz <= ((int_t)std::floor(TZ) >> 4) + 9; ++cz)
            if (Chunk *c = w->getChunkIfExists(cx, cz))
                for (int i = 0; i < 65536; ++i)
                    if (c->getBlockID(i & 15, i >> 8, (i >> 4) & 15) == Block::portal->blockID)
                        { w->setBlock(cx * 16 + (i & 15), i >> 8, cz * 16 + ((i >> 4) & 15), 0); ++n; }
    MC_LOG_INFO("p259", "cleared %d portal blocks\n", n);
}

void hashes(World *w, EntityPlayerSP *p)
{
    const int_t pcx = MathHelper::floor_double(p->posX) >> 4, pcz = MathHelper::floor_double(p->posZ) >> 4;
    for (int_t cx = pcx - 6; cx <= pcx + 6; ++cx)
        for (int_t cz = pcz - 6; cz <= pcz + 6; ++cz)
        {
            Chunk *c = w->getChunkIfExists(cx, cz);
            if (c == nullptr || c->isEmptyChunk()) continue;
            bool full = true; // every chunk whose decoration can reach this one is decorated
            for (int_t a = -1; a <= 0; ++a)
                for (int_t b = -1; b <= 0; ++b)
                {
                    Chunk *n = w->getChunkIfExists(cx + a, cz + b);
                    full = full && n != nullptr && !n->isEmptyChunk() && n->isTerrainPopulated;
                }
            unsigned h = 2166136261u, solid = 2166136261u;
            for (int_t y = 0; y < 128; ++y)
                for (int_t z = 0; z < 16; ++z)
                    for (int_t x = 0; x < 16; ++x)
                    {
                        int_t id = c->getBlockID(x, y, z);
                        const int_t meta = c->getBlockMetadata(x, y, z);
                        h = (h ^ (unsigned)(id << 4 | meta)) * 16777619u;
                        // What moves or grows by itself: fluids, fire, grass, the meta of leaves.
                        if ((id >= 8 && id <= 11) || id == 51) id = 0;
                        if (id == 2) id = 3;
                        solid = (solid ^ (unsigned)(id << 4 | (id == 18 || id == 161 || id == 0 ? 0 : meta))) * 16777619u;
                    }
            MC_LOG_INFO("p259", "hash %s w%d %s dim=%d %d %d full=%d %08x %08x\n", P[s_phase].name, s_world, g_259old ? "old" : "new",
                (int)p->dimension, (int)cx, (int)cz, full ? 1 : 0, h, solid);
        }
}

void go(Minecraft *mc, int_t dim)
{
    EntityPlayerSP *p = mc->thePlayer;
    p->motionX = p->motionY = p->motionZ = 0.0;
    p->capabilities.isFlying = true;
    if (dim == -1) p->setPosition(TX * 8.0, TY, TZ * 8.0);
    else p->setPosition(TX, TY, TZ);
    p->posY = TY; // exactly, whatever setPosition() makes of the eye height
    mc->usePortal(dim);
}

void begin(Minecraft *mc)
{
    s_there = 0;
    World *w = mc->theWorld;
    EntityPlayerSP *p = mc->thePlayer;
    MC_LOG_INFO("p259", "begin %s w%d mode=%s dim=%d pos=%.2f %.2f %.2f free=%ldKB\n", P[s_phase].name, s_world, g_259old ? "old" : "new",
        (int)p->dimension, p->posX, p->posY, p->posZ, platformHeapFreeKb());
    if (is("load"))
    {
        w->getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
        w->getGameRules().setOrCreateGameRule("doMobSpawning", "false");
        w->getGameRules().setOrCreateGameRule("doFireTick", "false");
        w->setWorldTime(6000);
        TX = std::floor(p->posX / 8.0) + 0.5;
        TZ = std::floor(p->posZ / 8.0) + 0.5;
    }
    if (starts("nether"))
    {
        g_259compare = s_run != 1 ? 0 : is("nether-many") ? 8 : is("nether-ties") ? 3 : 1;
        go(mc, -1);
    }
    if (starts("over"))
    {
        g_259compare = is("over-1") ? 1 : 0;
        go(mc, 0);
    }
    s_start = System::currentTimeMillis();
}

void end(Minecraft *mc)
{
    World *w = mc->theWorld;
    EntityPlayerSP *p = mc->thePlayer;
    const int_t x = (int_t)std::floor(TX), y = (int_t)std::floor(TY), z = (int_t)std::floor(TZ);
    MC_LOG_INFO("p259", "end %s w%d dim=%d pos=%.2f %.2f %.2f free=%ldKB chunks=%d\n", P[s_phase].name, s_world, (int)p->dimension, p->posX, p->posY, p->posZ,
        platformHeapFreeKb(), (int)w->getIChunkProvider()->getLoadedChunkCount());
    if (s_run == 2)
    {
        hashes(w, p);
        return;
    }
    if (is("nether-loaded")) // next arrival: a portal far away, in a chunk that is only on disk
    {
        clearPortals(w);
        setPortal(w, x + 60, 40, z + 45);
    }
    if (is("nether-disk"))
    {
        clearPortals(w);
        // The same distance: only the order of the old loops tells them apart.
        setPortal(w, x + 48, y, z); setPortal(w, x - 48, y, z); setPortal(w, x, y, z + 48); setPortal(w, x, y, z - 48);
        setPortal(w, x + 48, y + 8, z); setPortal(w, x + 48, y - 8, z);
    }
    if (is("nether-ties"))
    {
        clearPortals(w);
        Random r(259);
        for (int i = 0; i < 40; ++i)
            { const int_t a = r.nextInt(141) - 70, b = r.nextInt(120) + 1, c = r.nextInt(141) - 70; setPortal(w, x + a, b, z + c); }
        setPortal(w, x + 10, 126, z + 50); // crosses y 128
        setPortal(w, x - 9, 130, z - 9);   // above: the old search never saw it
        setPortal(w, x - 40, 15, z - 41);  // crosses a section border
    }
}

bool enabled()
{
    if (s_on < 0)
    {
        FILE *f = std::fopen("D:\\p259.txt", "r");
        s_on = f != nullptr ? 1 : 0;
        if (f != nullptr)
        {
            if (std::fscanf(f, "%d", &s_run) == 1 && s_run == 2) P = kRun2;
            std::fclose(f);
        }
    }
    return s_on == 1;
}
}

bool autotest259Menu(Minecraft *mc)
{
    static int t = 0;
    if (!enabled() || mc == nullptr || s_world >= (s_run == 1 ? 1 : 2) || ++t < 80) return false;
    t = 0;
    ++s_world;
    s_phase = -1;
    g_259old = s_run == 2 && (s_world & 1) != 0;
    const std::string folder = std::string("p259") + (char)('a' + s_world);
    mc->getSaveLoader()->deleteWorldDirectory(folder);
    delete mc->playerController;
    mc->playerController = new PlayerControllerCreative(mc);
    WorldSettings settings(20261008LL, 1, true, false, WorldType::DEFAULT, 0);
    mc->startWorld(folder, folder, &settings);
    mc->displayGuiScreen(nullptr);
    return true;
}

bool autotest259Tick(Minecraft *mc)
{
    if (!enabled() || mc->theWorld == nullptr || mc->thePlayer == nullptr) return false;
    if (s_phase < 0) { s_phase = 0; begin(mc); return false; }
    const int_t want = starts("nether") ? -1 : 0;
    if (mc->thePlayer->dimension != want) { s_start = System::currentTimeMillis(); return false; }
    if (++s_there < 20) s_start = System::currentTimeMillis();
    EntityPlayerSP *p = mc->thePlayer;
    p->capabilities.isFlying = true;
    p->motionX = p->motionY = p->motionZ = 0.0;
    // Stay over the arrival point, so that the chunks around it are the ones that load.
    if (s_there > 10 && starts("nether")) p->setPosition(TX, TY, TZ);
    if (s_there > 10 && starts("over")) p->setPosition(TX * 8.0, 90.0, TZ * 8.0);
    if (System::currentTimeMillis() - s_start < P[s_phase].seconds * 1000LL) return false;
    end(mc);
    ++s_phase;
    if (is("quit"))
    {
        if (s_world >= 2) { ++s_phase; begin(mc); return false; }
        MC_LOG_INFO("p259", "quit w%d\n", s_world);
        mc->statFileWriter->readStat(StatList::leaveGameStat, 1);
        mc->changeWorld1(nullptr);
        mc->displayGuiScreen(new GuiMainMenu());
        return true;
    }
    begin(mc);
    return false;
}
#endif
