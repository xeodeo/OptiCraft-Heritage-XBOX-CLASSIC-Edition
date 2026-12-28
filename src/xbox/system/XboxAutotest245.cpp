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
// "again": as "orders", and after being kicked it goes back to the title and joins again.
// "orders": it obeys the chat lines that start with '#' (buzon-xbox/245-datos/paso7), the same
// ones the real Java 1.7.10 client gets there, so what both send can be compared.
#include "platform/PlatformConfig.h"

#if XBOX_AUTOPILOT

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "Minecraft.h"
#include "java/Random.h"
#include "java/System.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/EntityItem.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiAchievements.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/GuiChat.h"
#include "net/minecraft/src/GuiConnectFailed.h"
#include "net/minecraft/src/GuiConnecting.h"
#include "net/minecraft/src/GuiContainer.h"
#include "net/minecraft/src/GuiGameOver.h"
#include "net/minecraft/src/GuiMainMenu.h"
#include "net/minecraft/src/GuiMultiplayer.h"
#include "net/minecraft/src/GuiStats.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/KeyBinding.h"
#include "net/minecraft/src/NBTTagCompound.h"
#include "net/minecraft/src/NetClientHandler.h"
#include "net/minecraft/src/Packet102WindowClick.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/ServerNBTStorage.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/World.h"

namespace
{
enum class Ending { Unread, Off, Leave, Book, Orders, Done };
std::vector<std::string> s_orders;
Ending s_ending = Ending::Unread;
int s_x = 0, s_y = 0, s_z = 0;
int s_ticks = 0;     // since the world appeared
int s_step = 0;
long_t s_startMs = 0;
int s_deadTicks = 0;
int s_dimension = 0;
bool s_again = false; // "again": orders, and after a kick back to the title and in again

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
KeyBinding *keyNamed(Minecraft *mc, const std::string &name)
{
    GameSettings *g = mc->gameSettings;
    return name == "forward" ? g->keyBindForward : name == "back" ? g->keyBindBack : name == "jump" ? g->keyBindJump
         : name == "sneak" ? g->keyBindSneak : name == "attack" ? g->keyBindAttack : name == "use" ? g->keyBindUseItem
         : name == "drop" ? g->keyBindDrop : g->keyBindInventory;
}

struct AnyScreen : GuiScreen // to reach the protected members of whatever screen is open
{
    static void press(GuiScreen *screen, int id)
    {
        for (GuiButton *button : screen->*(&AnyScreen::controlList))
            if (button->id == id)
            {
                (screen->*(&AnyScreen::actionPerformed))(button);
                return;
            }
    }
};

// Held item and dropped items near the player, each time they change: for the drop with lag.
void watchHand(Minecraft *mc)
{
    static int s_last = -1;
    int items = 0;
    std::string list;
    for (Entity *entity : mc->theWorld->loadedEntityList)
        if (EntityItem *item = dynamic_cast<EntityItem *>(entity))
        {
            ItemStack *stack = item->getEntityItem();
            items += stack != nullptr ? stack->stackSize : 0;
            char text[64];
            std::snprintf(text, sizeof(text), " %d:%dx%d@%.0f,%.0f,%.0f", static_cast<int>(item->entityId), stack != nullptr ? static_cast<int>(stack->itemID) : 0,
                          stack != nullptr ? static_cast<int>(stack->stackSize) : 0, item->posX, item->posY, item->posZ);
            if (list.size() < 160)
                list += text;
        }
    ItemStack *held = mc->thePlayer->inventory->getCurrentItem();
    const int now = (held != nullptr ? held->stackSize : 0) * 1000 + items;
    if (now != s_last)
        MC_LOG_INFO("sesion245", "hand=%d ground=%d%s\n", now / 1000, items, list.c_str());
    s_last = now;
}

// True: the world was left.
bool obey(Minecraft *mc, const std::string &order)
{
    std::istringstream in(order);
    std::string verb, a, b;
    in >> verb >> a >> b;
    const std::string rest = order.find(' ') != std::string::npos ? order.substr(order.find(' ') + 1) : std::string();
    EntityPlayerSP *player = mc->thePlayer;
    if (verb == "key")
    {
        KeyBinding *key = keyNamed(mc, a);
        key->pressed = b == "1";
        key->pressTime += key->pressed ? 1 : 0;
    }
    else if (verb == "tap")
        keyNamed(mc, a)->pressTime++;
    else if (verb == "look")
    {
        player->rotationYaw = static_cast<float>(std::atof(a.c_str()));
        player->rotationPitch = static_cast<float>(std::atof(b.c_str()));
    }
    else if (verb == "slot")
        player->inventory->currentItem = std::atoi(a.c_str());
    else if (verb == "chat")
        mc->displayGuiScreen(new GuiChat(rest));
    else if (verb == "keys" && mc->currentScreen != nullptr)
        for (char c : rest)
            mc->currentScreen->injectKeyTyped(static_cast<char_t>(c), 0);
    else if (verb == "set") // the text changes without a key, as from the history
    {
        if (GuiChat *chat = dynamic_cast<GuiChat *>(mc->currentScreen))
            chat->setMessage(rest);
    }
    else if (verb == "kc" && mc->currentScreen != nullptr)
        mc->currentScreen->injectKeyTyped(0, std::atoi(a.c_str()));
    else if (verb == "btn" && mc->currentScreen != nullptr)
        AnyScreen::press(mc->currentScreen, std::atoi(a.c_str()));
    else if (verb == "text")
    {
        GuiChat *chat = dynamic_cast<GuiChat *>(mc->currentScreen);
        MC_LOG_INFO("sesion245", "text=%s\n", chat != nullptr ? chat->getMessage().c_str() : "(no chat)");
    }
    else if (verb == "close") // as the B button does: a container tells the server
    {
        if (dynamic_cast<GuiContainer *>(mc->currentScreen) != nullptr)
            player->closeScreen();
        else
            mc->displayGuiScreen(nullptr);
    }
    else if (verb == "screen")
        mc->displayGuiScreen(a == "stats" ? static_cast<GuiScreen *>(new GuiStats(nullptr, mc->getShownStatistics()))
                                          : new GuiAchievements(mc->getShownStatistics()));
    else if (verb == "opts")
    {
        mc->gameSettings->ofRenderDistanceFine = std::atoi(a.c_str()) * 16;
        StringTranslate::getInstance()->setLanguage(b);
        mc->gameSettings->saveOptions();
    }
    else if (verb == "mount")
    {
        Entity *nearest = nullptr;
        for (Entity *entity : mc->theWorld->loadedEntityList)
            if (entity != player && entity->canBeCollidedWith() &&
                (nearest == nullptr || entity->getDistanceSqToEntity(player) < nearest->getDistanceSqToEntity(player)))
                nearest = entity;
        if (nearest != nullptr)
            mc->playerController->interactWithEntity(player, nearest);
    }
    MC_LOG_INFO("sesion245", "did %s pos=%.3f,%.3f,%.3f ride=%d screen=%s free=%ldKB\n", order.c_str(), player->posX, player->posY,
                player->posZ, player->ridingEntity != nullptr ? 1 : 0, mc->currentScreen != nullptr ? "yes" : "-", platformHeapFreeKb());
    if (verb != "quit")
        return false;
    mc->theWorld->sendQuittingDisconnectingPacket();
    mc->changeWorld1(nullptr);
    mc->displayGuiScreen(new GuiMainMenu());
    return true;
}

void type(GuiScreen *screen, const std::string &text)
{
    for (char c : text)
        screen->injectKeyTyped(static_cast<char_t>(c), 0);
}

// D:\\guardado.txt "address era version": a server added with the buttons of the Add screen
// (that many presses of each), read back from servers.dat by a new list, deleted from it (the
// file may hold the servers of whoever uses this xemu) and joined with what was read.
void savedServerTick(Minecraft *mc)
{
    static int s_wait = 0;
    static char s_address[128] = {};
    static int s_era = 0, s_version = 0;
    static GuiMultiplayer *s_list = nullptr;
    if (++s_wait == 1)
    {
        FILE *f = std::fopen("D:\\guardado.txt", "r");
        if (f == nullptr || std::fscanf(f, "%127s %d %d", s_address, &s_era, &s_version) != 3)
            s_address[0] = 0;
        if (f != nullptr)
            std::fclose(f);
    }
    if (s_address[0] == 0)
        return;
    if (s_wait == 100)
        mc->displayGuiScreen(s_list = new GuiMultiplayer(new GuiMainMenu()));
    else if (s_wait == 120)
        AnyScreen::press(s_list, 3);
    else if (s_wait == 140)
    {
        GuiScreen *add = mc->currentScreen;
        type(add, "prueba245");
        type(add, "\r");
        type(add, s_address);
        for (int n = 0; n < s_era; ++n)
            AnyScreen::press(add, 13);
        for (int n = 0; n < s_version; ++n)
            AnyScreen::press(add, 12);
    }
    else if (s_wait == 200)
        AnyScreen::press(mc->currentScreen, 0);
    else if (s_wait == 220)
        mc->displayGuiScreen(s_list = new GuiMultiplayer(new GuiMainMenu()));
    else if (s_wait == 240)
    {
        const auto &servers = s_list->getServerList();
        const int last = static_cast<int>(servers.size()) - 1;
        if (last < 0 || servers[last]->name.find("prueba245") == std::string::npos)
        {
            note("saved-missing", last);
            return;
        }
        const std::shared_ptr<ServerNBTStorage> server = servers[last];
        note("saved-version", server->version);
        s_list->setSelectedServer(last);
        AnyScreen::press(s_list, 2);
        s_list->confirmClicked(true, last);
        note("saved-left", static_cast<int>(s_list->getServerList().size()));
        s_list->joinServer(server);
    }
}

void joinAgainTick(Minecraft *mc)
{
    static int s_wait = 0;
    if (dynamic_cast<GuiConnectFailed *>(mc->currentScreen) == nullptr && dynamic_cast<GuiMainMenu *>(mc->currentScreen) == nullptr)
        return;
    if (++s_wait == 160)
    {
        note("back-to-title", 0);
        AnyScreen::press(mc->currentScreen, 0);
    }
    else if (s_wait == 260)
    {
        note("again", dynamic_cast<GuiMainMenu *>(mc->currentScreen) != nullptr ? 1 : 0);
        char host[128] = {};
        int port = 0, version = 0;
        if (FILE *f = std::fopen("D:\\autoconnect.txt", "r"))
        {
            if (std::fscanf(f, "%127s %d %d", host, &port, &version) == 3)
                mc->displayGuiScreen(new GuiConnecting(mc, host, port, version));
            std::fclose(f);
        }
    }
}
} // namespace

// NetClientHandler::handleChat. True: the line was an order and is not shown.
bool autotest245Chat(const std::string &line)
{
    if (s_ending != Ending::Orders || line.empty() || line[0] != '#')
        return false;
    s_orders.push_back(line.substr(1));
    return true;
}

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
                s_ending = std::strcmp(word, "book") == 0 ? Ending::Book
                         : std::strcmp(word, "orders") == 0 || std::strcmp(word, "again") == 0 ? Ending::Orders : Ending::Leave;
            s_again = std::strcmp(word, "again") == 0;
            std::fclose(f);
        }
    }
    if (mc->theWorld == nullptr && s_ticks == 0)
        savedServerTick(mc);
    if (s_ending == Ending::Off)
        return false;
    if (mc->theWorld == nullptr || mc->thePlayer == nullptr)
    {
        // After the end: which screen is left and what memory came back.
        static int s_afterTicks = 0;
        if (s_ticks > 0 && ++s_afterTicks % 200 == 0 && s_afterTicks <= 600)
            note(dynamic_cast<GuiConnectFailed *>(mc->currentScreen) != nullptr ? "after-lost" : "after-menu",
                 s_afterTicks / 20);
        if (s_ticks > 0 && s_again)
            joinAgainTick(mc);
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

    if (s_ending == Ending::Orders)
    {
        std::vector<std::string> orders;
        orders.swap(s_orders);
        watchHand(mc);
        for (const std::string &order : orders)
            if (obey(mc, order))
            {
                s_ending = Ending::Done;
                return true;
            }
        return false;
    }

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
