// XboxAutotest243.cpp — unattended test of the menus over the world and of saving
// (autotest builds only, XBOX_AUTOPILOT; buzon 243).
//
// D:\menu243.txt holds one word:
//   menus  fresh world "opt243" at a fixed seed, place and time of day. Every screen that
//          opens over the world is held for 12 s with the Legacy interface and again with
//          the Java one, then a straight flight over new terrain (chunk publishing), then
//          the save tests: edits spread over many chunks with a pause that closes early,
//          Save & Quit, load the same world and compare a hash of every chunk near the
//          player; last, more edits and a pause that stays open until everything is
//          written, so the emulator can be killed there (power cut).
//   reload loads that same world and logs the same hashes, to compare with the last ones.
//   scan x0 x1 z0 z1
//          loads that world and then those saved chunks: the "genpub" lines say which ones
//          were written without decoration, whatever the UDP log lost while playing.
// Each phase logs "menu243 begin/end <name>" with its frame times; the capture script
// takes a picture when it sees "begin".
#include "platform/PlatformConfig.h"

#if XBOX_AUTOPILOT

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>

#include "Minecraft.h"
#include "java/System.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GameRules.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiChest.h"
#include "net/minecraft/src/GuiContainerCreative.h"
#include "net/minecraft/src/GuiInventory.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/ISaveFormat.h"
#include "net/minecraft/src/InventoryBasic.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/PlayerControllerCreative.h"
#include "net/minecraft/src/StatFileWriter.h"
#include "net/minecraft/src/StatList.h"
#include "net/minecraft/src/TileEntityChest.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldInfo.h"
#include "net/minecraft/src/WorldSettings.h"
#include "net/minecraft/src/WorldType.h"
#include "net/minecraft/src/legacy/XboxCraftingScreen.h"

namespace
{
constexpr const char *kFolder = "opt243";
constexpr int kHashRadius = 4;

enum class Mode { Unread, Off, Menus, Reload, Scan };
Mode s_mode = Mode::Unread;
int s_scan[4] = {};

struct Phase { const char *name; int seconds; };
// The names say what is open; "x-" phases are the save tests.
const Phase kPhases[] = {
    {"settle", 75},
    {"L-none", 12}, {"L-pause", 12}, {"gap", 3}, {"L-creative", 12}, {"gap", 3}, {"L-chest", 12},
    {"gap", 3}, {"L-inventory", 12}, {"gap", 3}, {"L-crafting", 12}, {"gap", 3}, {"L-chest2", 6}, {"gap", 3},
    {"J-none", 12}, {"J-pause", 12}, {"gap", 3}, {"J-creative", 12}, {"gap", 3}, {"J-chest", 12},
    {"gap", 3}, {"J-inventory", 12}, {"gap", 3},
    {"fly", 60}, {"land", 10},
    {"x-edit1", 2}, {"x-pauseshort", 1}, {"x-edit2", 70}, {"x-quit", 1000},
    // After the reload:
    {"x-back", 10}, {"x-edit3", 2}, {"x-pausefull", 30}, {"x-done", 100000},
};
int s_phase = -1;
long_t s_phaseStart = 0;
bool s_quitDone = false;
bool s_lateEditDone = false;

// Frame times of the running phase.
long_t s_lastFrameNs = 0;
int s_frames = 0, s_over25 = 0, s_over45 = 0;
double s_sumMs = 0.0, s_maxMs = 0.0;

bool isPhase(const char *name) { return s_phase >= 0 && std::strcmp(kPhases[s_phase].name, name) == 0; }

std::uint32_t mix(std::uint32_t hash, std::uint32_t value) { return (hash ^ value) * 16777619u; }

// Blocks, metadata and chest contents of each chunk near a fixed point, plus the player.
// "missing" is a chunk that was not in memory (only while still playing).
void logHashes(Minecraft *mc, const char *tag, int_t centreX, int_t centreZ, bool load)
{
    World *world = mc->theWorld;
    std::uint32_t all = 2166136261u;
    int count = 0;
    for (int_t cx = centreX - kHashRadius; cx <= centreX + kHashRadius; ++cx)
        for (int_t cz = centreZ - kHashRadius; cz <= centreZ + kHashRadius; ++cz)
        {
            if (!load && !world->chunkExists(cx, cz))
            {
                MC_LOG_INFO("hash243", "%s %d %d missing\n", tag, (int)cx, (int)cz);
                continue;
            }
            Chunk *chunk = world->getChunkFromChunkCoords(cx, cz);
            std::uint32_t blocks = 2166136261u;
            for (int_t y = 0; y < 128; ++y)
                for (int_t z = 0; z < 16; ++z)
                    for (int_t x = 0; x < 16; ++x)
                        blocks = mix(mix(blocks, (std::uint32_t)chunk->getBlockID(x, y, z)),
                                     (std::uint32_t)chunk->getBlockMetadata(x, y, z));
            std::uint32_t chests = 0;
            for (const auto &entry : chunk->chunkTileEntityMap)
                if (TileEntityChest *chest = dynamic_cast<TileEntityChest *>(entry.second))
                    for (int_t slot = 0; slot < chest->getSizeInventory(); ++slot)
                        if (ItemStack *stack = chest->getStackInSlot(slot))
                            chests += (std::uint32_t)(stack->itemID * 1000003 + stack->stackSize * 97 + slot);
            MC_LOG_INFO("hash243", "%s %d %d %08x %08x populated=%d\n", tag, (int)cx, (int)cz,
                        (unsigned)blocks, (unsigned)chests, chunk->isTerrainPopulated ? 1 : 0);
            all = mix(mix(all, blocks), chests);
            ++count;
        }
    std::uint32_t items = 2166136261u;
    for (int slot = 0; slot < 36; ++slot)
        if (ItemStack *stack = mc->thePlayer->inventory->mainInventory[slot])
            items = mix(mix(items, (std::uint32_t)stack->itemID), (std::uint32_t)(stack->stackSize * 64 + slot));
    MC_LOG_INFO("hash243", "%s total chunks=%d all=%08x items=%08x pos=%.2f %.2f %.2f time=%d seed=%lld\n", tag, count,
                (unsigned)all, (unsigned)items, mc->thePlayer->posX, mc->thePlayer->posY, mc->thePlayer->posZ,
                (int)world->getWorldInfo()->getWorldTotalTime(), (long long)world->getRandomSeed());
}

int_t s_centreX = 0, s_centreZ = 0;

// A block pattern and a chest with its own contents in each chunk within the hash radius.
void editChunks(Minecraft *mc, int round)
{
    World *world = mc->theWorld;
    s_centreX = MathHelper::floor_double(mc->thePlayer->posX) >> 4;
    s_centreZ = MathHelper::floor_double(mc->thePlayer->posZ) >> 4;
    int edited = 0;
    for (int_t cx = s_centreX - 3; cx <= s_centreX + 3; ++cx)
        for (int_t cz = s_centreZ - 3; cz <= s_centreZ + 3; ++cz)
        {
            if (!world->chunkExists(cx, cz))
                continue;
            const int_t x = cx * 16 + 3 + round * 2, z = cz * 16 + 5;
            const int_t y = 100 + round * 4;   // above the ground: no liquid or plant touches it
            for (int_t n = 0; n < 6; ++n)
                world->setBlockAndMetadataWithNotify(x, y, z + n, Block::cloth->blockID, (n + round + cx + cz) & 15);
            world->setBlockWithNotify(x, y + 1, z, Block::chest->blockID);
            if (TileEntityChest *chest = dynamic_cast<TileEntityChest *>(world->getBlockTileEntity(x, y + 1, z)))
                chest->setInventorySlotContents((round * 5) % 27,
                    new ItemStack(Block::cobblestone->blockID, 1 + ((cx * 7 + cz * 13 + round) & 31), 0));
            ++edited;
        }
    mc->thePlayer->inventory->mainInventory[20 + round] = new ItemStack(Block::planks->blockID, 10 + round, 0);
    MC_LOG_INFO("menu243", "edit round=%d chunks=%d\n", round, edited);
}

int_t testBlock(int index)
{
    const int_t blocks[] = {Block::stone->blockID, Block::cobblestone->blockID, Block::planks->blockID,
                            Block::cloth->blockID, Block::chest->blockID, Block::sand->blockID,
                            Block::glass->blockID, Block::wood->blockID, Block::dirt->blockID};
    return blocks[index % 9];
}

// A new one each time: GuiChest frees an InventoryBasic with its container.
InventoryBasic *makeChest()
{
    InventoryBasic *chest = new InventoryBasic("Chest", 27);
    for (int slot = 0; slot < 27; ++slot)
        chest->setInventorySlotContents(slot, new ItemStack(testBlock(slot * 5), 1 + slot, 0));
    return chest;
}

void setupScene(Minecraft *mc)
{
    World *world = mc->theWorld;
    // Same light and no new mobs, so two builds draw the same picture.
    world->getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
    world->getGameRules().setOrCreateGameRule("doMobSpawning", "false");
    world->setWorldTime(6000);
    InventoryPlayer *inventory = mc->thePlayer->inventory;
    for (int slot = 0; slot < 36; ++slot)
        if (slot < 20)
            inventory->mainInventory[slot] = new ItemStack(testBlock(slot), 1 + slot * 3, 0);
    inventory->currentItem = 0;
}

void beginPhase(Minecraft *mc)
{
    const char *name = kPhases[s_phase].name;
    s_phaseStart = System::currentTimeMillis();
    s_lastFrameNs = 0;
    s_frames = s_over25 = s_over45 = 0;
    s_sumMs = s_maxMs = 0.0;
    MC_LOG_INFO("menu243", "begin %s legacyUI=%d free=%ldKB\n", name, mc->gameSettings->legacyUI ? 1 : 0,
                platformHeapFreeKb());

    if (isPhase("settle"))
        setupScene(mc);
    else if (isPhase("L-none") || isPhase("J-none"))
    {
        mc->gameSettings->legacyUI = name[0] == 'L';
        mc->thePlayer->rotationYaw = mc->thePlayer->prevRotationYaw = 0.0f;
        mc->thePlayer->rotationPitch = mc->thePlayer->prevRotationPitch = 10.0f;
    }
    else if (isPhase("L-pause") || isPhase("J-pause") || isPhase("x-pauseshort") || isPhase("x-pausefull"))
        mc->displayInGameMenu();
    else if (isPhase("L-creative") || isPhase("J-creative"))
        mc->displayGuiScreen(new GuiContainerCreative(mc->thePlayer));
    else if (isPhase("L-chest") || isPhase("L-chest2") || isPhase("J-chest"))
        mc->displayGuiScreen(new GuiChest(mc->thePlayer->inventory, makeChest(), mc->thePlayer));
    else if (isPhase("L-inventory") || isPhase("J-inventory"))
        mc->displayGuiScreen(new GuiInventory(mc->thePlayer));
    else if (isPhase("L-crafting"))
        mc->displayGuiScreen(new XboxCraftingScreen(mc->thePlayer));
    else if (isPhase("x-edit1"))
        editChunks(mc, 1);
    else if (isPhase("x-edit2"))
        editChunks(mc, 2);   // 70 s: at least one autosave (1200 ticks) lands in here
    else if (isPhase("x-edit3"))
        editChunks(mc, 3);
}

void endPhase(Minecraft *mc)
{
    MC_LOG_INFO("menu243", "end %s frames=%d avg=%.2fms max=%.1fms over25=%d over45=%d free=%ldKB\n",
                kPhases[s_phase].name, s_frames, s_frames > 0 ? s_sumMs / s_frames : 0.0, s_maxMs, s_over25,
                s_over45, platformHeapFreeKb());
    // To compare the generated terrain of two builds.
    if (isPhase("settle") || isPhase("land"))
        logHashes(mc, kPhases[s_phase].name, MathHelper::floor_double(mc->thePlayer->posX) >> 4,
                  MathHelper::floor_double(mc->thePlayer->posZ) >> 4, false);
    if (isPhase("x-pausefull"))
    {
        // Still paused, everything should be on disk by now: these are the hashes the
        // "reload" run has to match after the emulator is killed.
        logHashes(mc, "ondisk", s_centreX, s_centreZ, false);
        return;
    }
    if (mc->currentScreen != nullptr)
        mc->displayGuiScreen(nullptr);
}
}

// GuiMainMenu::updateScreen, before anything else. True: the menu was left.
bool autotest243Menu(Minecraft *mc)
{
    if (s_mode == Mode::Unread)
    {
        s_mode = Mode::Off;
        if (FILE *f = std::fopen("D:\\menu243.txt", "r"))
        {
            char word[16] = {};
            if (std::fscanf(f, "%15s", word) == 1)
                s_mode = std::strcmp(word, "reload") == 0 ? Mode::Reload : Mode::Menus;
            if (std::strcmp(word, "scan") == 0 &&
                std::fscanf(f, "%d %d %d %d", &s_scan[0], &s_scan[1], &s_scan[2], &s_scan[3]) == 4)
                s_mode = Mode::Scan;
            std::fclose(f);
        }
    }
    static int s_menuTicks = 0;
    if (s_mode == Mode::Off || mc == nullptr || ++s_menuTicks < 60)
        return false;
    s_menuTicks = 0;

    const bool load = s_mode == Mode::Reload || s_mode == Mode::Scan || s_quitDone;
    if (!load)
        mc->getSaveLoader()->deleteWorldDirectory(kFolder);
    delete mc->playerController;
    mc->playerController = new PlayerControllerCreative(mc);
    WorldSettings settings(20261008LL, 1, true, false, WorldType::DEFAULT, 0);
    mc->startWorld(kFolder, kFolder, load ? nullptr : &settings);
    mc->displayGuiScreen(nullptr);
    if (s_mode == Mode::Scan)
    {
        MC_LOG_INFO("menu243", "scan begins\n");
        // Otherwise chunks far from the player are not loaded on request.
        mc->theWorld->findingSpawnPoint = true;
        for (int cx = s_scan[0]; cx <= s_scan[1]; ++cx)
            for (int cz = s_scan[2]; cz <= s_scan[3]; ++cz)
                mc->theWorld->getChunkFromChunkCoords(cx, cz);
        mc->theWorld->findingSpawnPoint = false;
        MC_LOG_INFO("menu243", "reload done\n");
        s_mode = Mode::Off;
        return true;
    }
    if (load)
    {
        // Before any world tick: nothing but the load can have changed the chunks.
        const int_t cx = s_quitDone ? s_centreX : (int_t)(MathHelper::floor_double(mc->thePlayer->posX) >> 4);
        const int_t cz = s_quitDone ? s_centreZ : (int_t)(MathHelper::floor_double(mc->thePlayer->posZ) >> 4);
        logHashes(mc, s_quitDone ? "loaded" : "reload", cx, cz, true);
        if (s_mode == Mode::Reload)
        {
            MC_LOG_INFO("menu243", "reload done\n");
            s_mode = Mode::Off;
        }
    }
    return true;
}

// Minecraft::runTick, first thing (also called while the game is paused). True: the world
// was left, the tick must stop.
bool autotest243Tick(Minecraft *mc)
{
    if (s_mode != Mode::Menus || mc->theWorld == nullptr || mc->thePlayer == nullptr)
        return false;
    if (s_phase < 0 || isPhase("x-quit"))
    {
        ++s_phase;
        beginPhase(mc);
        return false;
    }
    if (isPhase("fly"))
    {
        // Straight and level at 10 blocks/s over terrain that does not exist yet.
        mc->thePlayer->capabilities.isFlying = true;
        mc->thePlayer->motionX = mc->thePlayer->motionY = mc->thePlayer->motionZ = 0.0;
        mc->thePlayer->setPosition(mc->thePlayer->posX, 100.0, mc->thePlayer->posZ + 0.5);
    }
    if (isPhase("x-pausefull") && !s_lateEditDone && System::currentTimeMillis() - s_phaseStart > 20000)
    {
        // The save is over by now. A chunk decorated by the worker's delivery can
        // still change one already written; do the same by hand so that every run
        // checks the pause notices it (the "ondisk" and "reload" hashes differ if not).
        s_lateEditDone = true;
        mc->theWorld->setBlockWithNotify(s_centreX * 16 + 12, 110, s_centreZ * 16 + 12, Block::planks->blockID);
        MC_LOG_INFO("menu243", "late edit in chunk %d %d\n", (int)s_centreX, (int)s_centreZ);
    }
    if (System::currentTimeMillis() - s_phaseStart < kPhases[s_phase].seconds * 1000LL)
        return false;
    endPhase(mc);
    ++s_phase;
    beginPhase(mc);
    if (isPhase("x-quit"))
    {
        // The same steps as "Save & Quit" in GuiIngameMenu.
        logHashes(mc, "quit", s_centreX, s_centreZ, false);
        s_quitDone = true;
        mc->statFileWriter->readStat(StatList::leaveGameStat, 1);
        mc->changeWorld1(nullptr);
        mc->displayGuiScreen(new GuiMainMenu());
        return true;
    }
    return false;
}

// EntityRenderer::updateCameraAndRender, once per frame.
void autotest243Frame()
{
    if (s_mode != Mode::Menus || s_phase < 0)
        return;
    const long_t now = System::nanoTime();
    if (s_lastFrameNs != 0)
    {
        const double ms = (double)(now - s_lastFrameNs) / 1.0e6;
        ++s_frames;
        s_sumMs += ms;
        s_maxMs = std::max(s_maxMs, ms);
        s_over25 += ms > 25.0 ? 1 : 0;
        s_over45 += ms > 45.0 ? 1 : 0;
    }
    s_lastFrameNs = now;
}

#endif // XBOX_AUTOPILOT
