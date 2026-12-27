// XboxAutotest245.cpp: unattended session on a real server (autotest builds only,
// XBOX_AUTOPILOT; buzon 245).
//
// D:\sesion245.txt: "x y z ending". With D:\autoconnect.txt joining the server, the player
// places a block on top of (x, y, z), breaks it by hand, opens the chest standing at
// (x-1, y+1, z), takes its first stack, and from then on answers every death screen. The
// server side (buzon-xbox/245-datos/sesion17.py) sets the scene, checks each step with its
// own commands, kills the player and sends it through a portal.
// ending: "leave" quits after 75 s of the console clock (xemu runs it slower than real time); "book" sends then a stack whose NBT cannot fit in a
// packet, which has to end in the "connection lost" screen and not in a closed game.
#include "platform/PlatformConfig.h"

#if XBOX_AUTOPILOT

#include <cstdio>
#include <cstring>
#include <vector>

#include "Minecraft.h"
#include "java/Random.h"
#include "java/System.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GuiConnectFailed.h"
#include "net/minecraft/src/GuiContainer.h"
#include "net/minecraft/src/GuiGameOver.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/NBTTagCompound.h"
#include "net/minecraft/src/NetClientHandler.h"
#include "net/minecraft/src/Packet102WindowClick.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/World.h"

namespace
{
enum class Ending { Unread, Off, Leave, Book, Done };
Ending s_ending = Ending::Unread;
int s_x = 0, s_y = 0, s_z = 0;
int s_ticks = 0;     // since the world appeared
int s_step = 0;
long_t s_startMs = 0;
int s_deadTicks = 0;
int s_dimension = 0;

void note(const char *step, int value)
{
    MC_LOG_INFO("sesion245", "%s %d free=%ldKB\n", step, value, platformHeapFreeKb());
}

void sendHugeBook(Minecraft *mc)
{
    // Random bytes, so gzip cannot bring them under the 32767 of the length field.
    ItemStack *book = new ItemStack(Item::writableBook, 1, 0);
    Random random(245);
    std::vector<byte_t> bytes(60000);
    for (byte_t &b : bytes)
        b = static_cast<byte_t>(random.nextInt());
    NBTTagCompound *tag = new NBTTagCompound();
    tag->setByteArray("pages", bytes);
    book->setTagCompound(tag);
    note("book", static_cast<int>(bytes.size()));
    mc->getSendQueue()->addToSendQueue(new Packet102WindowClick(0, 36, 0, false, book, 1));
    delete book;
}
} // namespace

// Minecraft::runTick. True: the world was left, the tick must stop.
bool autotest245Tick(Minecraft *mc)
{
    if (s_ending == Ending::Unread)
    {
        s_ending = Ending::Off;
        if (FILE *f = std::fopen("D:\\sesion245.txt", "r"))
        {
            char word[16] = {};
            if (std::fscanf(f, "%d %d %d %15s", &s_x, &s_y, &s_z, word) == 4)
                s_ending = std::strcmp(word, "book") == 0 ? Ending::Book : Ending::Leave;
            std::fclose(f);
        }
    }
    if (s_ending == Ending::Off)
        return false;
    if (mc->theWorld == nullptr || mc->thePlayer == nullptr)
    {
        // After the end: which screen is left and what memory came back.
        static int s_afterTicks = 0;
        if (s_ticks > 0 && ++s_afterTicks % 200 == 0 && s_afterTicks <= 600)
            note(dynamic_cast<GuiConnectFailed *>(mc->currentScreen) != nullptr ? "after-lost" : "after-menu",
                 s_afterTicks / 20);
        return false;
    }
    if (s_ending == Ending::Done)
        return false;

    World *world = mc->theWorld;
    EntityPlayerSP *player = mc->thePlayer;
    PlayerController *controller = mc->playerController;
    if (s_ticks++ == 0)
        s_startMs = System::currentTimeMillis();
    if (s_ticks == 1 || player->dimension != s_dimension)
    {
        s_dimension = player->dimension;
        note("dimension", s_dimension);
    }

    if (dynamic_cast<GuiGameOver *>(mc->currentScreen) != nullptr)
    {
        // What its Respawn button does, once it is enabled.
        if (++s_deadTicks == 40)
        {
            note("respawn", s_ticks);
            player->respawnPlayer();
            mc->displayGuiScreen(nullptr);
        }
        return false;
    }
    s_deadTicks = 0;

    // By the clock and not by ticks: xemu does not reach 20 a second while chunks arrive.
    static const int kStepSeconds[] = {25, 28, 31, 34, 37, 39, 75};
    const int elapsed = static_cast<int>((System::currentTimeMillis() - s_startMs) / 1000);
    if (s_step >= static_cast<int>(sizeof(kStepSeconds) / sizeof(kStepSeconds[0])) || elapsed < kStepSeconds[s_step])
        return false;
    switch (s_step++)
    {
    case 0:
    {
        ItemStack *stack = player->inventory->getCurrentItem();
        note("place-item", stack != nullptr ? stack->itemID : -1);
        controller->sendPlaceBlock(player, world, stack, s_x, s_y, s_z, 1);
        player->swingItem();
        break;
    }
    case 1:
        note("placed", world->getBlockId(s_x, s_y + 1, s_z));
        controller->clickBlock(s_x, s_y + 1, s_z, 1);
        break;
    case 2:
        // Three seconds after the start of the digging, its end. All in one tick because
        // Minecraft::runTick resets the controller while the attack button is not held.
        for (int n = 0; n < 100 && world->getBlockId(s_x, s_y + 1, s_z) != 0; ++n)
            controller->sendBlockRemoving(s_x, s_y + 1, s_z, 1);
        player->swingItem();
        note("broken", world->getBlockId(s_x, s_y + 1, s_z));
        break;
    case 3:
        note("still-air", world->getBlockId(s_x, s_y + 1, s_z));
        controller->sendPlaceBlock(player, world, player->inventory->getCurrentItem(), s_x - 1, s_y + 1, s_z, 1);
        break;
    case 4:
    {
        GuiContainer *chest = dynamic_cast<GuiContainer *>(mc->currentScreen);
        note("chest-open", chest != nullptr ? 1 : 0);
        if (chest != nullptr && player->craftingInventory != nullptr)
            controller->handleWindowClick(player->craftingInventory->windowId, 0, 0, true, player);
        break;
    }
    case 5:
        player->closeScreen();
        note("chest-closed", mc->currentScreen != nullptr ? 1 : 0);
        break;
    default:
        if (s_ending == Ending::Book)
        {
            sendHugeBook(mc);
            s_ending = Ending::Done;
            return false;
        }
        note("leave", s_ticks);
        s_ending = Ending::Done;
        world->sendQuittingDisconnectingPacket();
        mc->changeWorld1(nullptr);
        mc->displayGuiScreen(new GuiMainMenu());
        return true;
    }
    return false;
}

#endif // XBOX_AUTOPILOT
