#include "mods/adminmode/AdminModeMod.h"
#include "mods/adminmode/GuiAdminMenu.h"
#include "mods/ModManager.h"

#include "Minecraft.h"
#include "platform/Log.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/ContainerEnchantment.h"
#include "net/minecraft/src/EntityFish.h"
#include "net/minecraft/src/EntityLivingBase.h"
#include "net/minecraft/src/IHorse.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/EntityRenderer.h"
#include "net/minecraft/src/EnumMovingObjectType.h"
#include "net/minecraft/src/FoodStats.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/GuiEditSign.h"
#include "net/minecraft/src/GuiEnchantment.h"
#include "net/minecraft/src/GuiIngame.h"
#include "net/minecraft/src/IInventory.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/ItemArmor.h"
#include "net/minecraft/src/ItemBlock.h"
#include "net/minecraft/src/KeyBinding.h"
#include "net/minecraft/src/Material.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/MovementInput.h"
#include "net/minecraft/src/MovingObjectPosition.h"
#include "net/minecraft/src/NetClientHandler.h"
#include "net/minecraft/src/Packet101CloseWindow.h"
#include "net/minecraft/src/Packet14BlockDig.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/Tessellator.h"
#include "net/minecraft/src/TileEntity.h"
#include "net/minecraft/src/TileEntityChest.h"
#include "net/minecraft/src/EntityMinecart.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#if __has_include("net/minecraft/src/TileEntityEnderChest.h")
#include "net/minecraft/src/TileEntityEnderChest.h"
#define ADMIN_HAS_ENDER_CHEST 1
#else
#define ADMIN_HAS_ENDER_CHEST 0
#endif
#include "net/minecraft/src/TileEntitySign.h"
#include "net/minecraft/src/Timer.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldInfo.h"
#include "net/minecraft/src/XRayMode.h"
#include "java/File.h"
#include "platform/RenderAPI.h"
#include "platform/Storage.h"

#if __has_include("net/minecraft/src/ProtocolTranslator340.h")
#include "net/minecraft/src/ProtocolTranslator340.h"
#define ADMIN_HAS_OP_LEVEL 1
#else
#define ADMIN_HAS_OP_LEVEL 0
#endif

#if PLATFORM_XBOX
#include "xbox/input/XboxInput.h"
#elif PLATFORM_PS2
#include "ps2/input/Ps2PadState.h"
#endif
#if !PLATFORM_PS2 && !PLATFORM_WII && !PLATFORM_XBOX
#include "lwjgl/Keyboard.h"
#endif
#include "pc/lwjgl/Mouse.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "platform/NetCodeSection.h"
#include <cstdlib>
#include <cstring>

using namespace AdminHooks;

namespace AdminHooks
{
bool g_on[COUNT] = {};
bool g_any = false;
Entity *g_local[2] = {nullptr, nullptr};
Entity *g_collidingEntity = nullptr;

float highJumpFactor()
{
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr ? m->highJumpFactor() : 1.0f;
}

int criticalsMode()
{
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr ? m->moduleOption(Criticals) : 0;
}

bool fastBreakInstant()
{
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr && m->fastBreakInstant();
}

bool noRenderItems()
{
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr && m->noRenderItems();
}

void onBlockPlaced(int x, int y, int z, int side)
{
    if (!g_on[Build])
        return;
    if (AdminModeMod *m = AdminModeMod::getInstance())
        m->onBlockPlaced(x, y, z, side);
}

void renderWorldOverlay(float partialTicks)
{
    if (!(g_on[ESP] || g_on[Tracers] || g_on[ChestFinder] || g_on[BlockESP] || g_on[Miner]))
        return;
    if (AdminModeMod *m = AdminModeMod::getInstance())
        m->renderWorldOverlay(partialTicks);
}

void applyMinerMovement(EntityPlayerSP *p, MovementInput *input)
{
    if (!g_on[Miner])
        return;
    if (AdminModeMod *m = AdminModeMod::getInstance())
        m->applyMinerMovement(p, input);
}

bool g_placeHitSet = false;
float g_placeHit[3] = {0.5f, 0.5f, 0.5f};

bool fakeRotation(const Entity *p, float &yaw, float &pitch)
{
    if (!g_any || !isLocal(p))
        return false;
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr && m->fakeRotation(p, yaw, pitch);
}

void postMotion(EntityPlayerSP *p)
{
    if (!g_any || !isLocal(p))
        return;
    if (AdminModeMod *m = AdminModeMod::getInstance())
        m->postMotion(p);
}

bool noFallStatusPacket(EntityPlayerSP *p)
{
    if (!(g_on[NoFall] || g_on[Fly]) || !isLocal(p))
        return false;
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr && m->noFallStatusPacket(p);
}

double antiKickPacketY(EntityPlayerSP *p, bool &forcePosition)
{
    if (!g_on[Fly] || !g_on[AntiKick] || !isLocal(p))
        return 0.0;
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr ? m->antiKickPacketY(p, forcePosition) : 0.0;
}

float reachDistance()
{
    if (!g_on[Reach])
        return 0.0f;
    AdminModeMod *m = AdminModeMod::getInstance();
    return m != nullptr ? m->reachDistance() : 0.0f;
}
} // namespace AdminHooks

namespace
{
AdminModeMod *s_instance = nullptr;

bool adminIsSpanish()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

struct ModuleDef
{
    const char *key;
    const char *nameEs;
    const char *nameEn;
    const char *descEs;
    const char *descEn;
    int optCount;
    int optDefault;
    const char *const *optEs;
    const char *const *optEn;
    bool localOnly;
};

const char *const kTargetEs[] = {"Jugadores", "Criaturas", "Todos"};
const char *const kTargetEn[] = {"Players", "Mobs", "All"};
bool isServerHorse(const Entity *e)
{
    // 1.6.4 has real horses/donkeys/mules (EntityHorse); before this only the
    // modern-server ones (drawn as cows by the 1.5.2 translators) counted.
    if (e != nullptr && IHorse::from(const_cast<Entity *>(e)) != nullptr)
        return true;
#if ADMIN_HAS_OP_LEVEL
    // horseKindOf is in the OCPROTO section: only ask while a server
    // connection keeps it loaded; in single player there are no server horses.
    if (e == nullptr || !NetCodeSection::tryAddRef())
        return false;
    const bool horse = translator340::horseKindOf(e->entityId) != 0;
    NetCodeSection::release();
    return horse;
#else
    return false;
#endif
}
const char *const kEspEs[] = {"Jugadores", "Criaturas", "Todos", "Burros/caballos"};
const char *const kEspEn[] = {"Players", "Mobs", "All", "Donkeys/horses"};
const char *const kEggN[] = {"x2", "x3", "x5", "x8"};
const int kEggCount[] = {2, 3, 5, 8};
const char *const kEnchEs[] = {"Maximo", "5", "10", "15", "20", "25", "30"};
const char *const kEnchEn[] = {"Max", "5", "10", "15", "20", "25", "30"};
const int kEnchLevel[] = {0, 5, 10, 15, 20, 25, 30};
const char *const kSignEs[] = {"OptiCraft", "Coordenadas", "Nombre"};
const char *const kSignEn[] = {"OptiCraft", "Coordinates", "Name"};
const char *const kOreEs[] = {"Diamante", "Oro", "Hierro", "Carbon", "Redstone", "Lapislazuli", "Esmeralda", "Generador", "Lava"};
const char *const kOreEn[] = {"Diamond", "Gold", "Iron", "Coal", "Redstone", "Lapis", "Emerald", "Spawner", "Lava"};
const int kOreId[] = {56, 14, 15, 16, 73, 21, 129, 52, 11};
// BlockESP: the ore and its storage block count as the same search
// (diamond ore + diamond block, iron ore + iron block...), plus lit redstone ore and flowing lava.
bool espMatches(int target, int id)
{
    if (id == target)
        return true;
    switch (target)
    {
    case 56: return id == 57;               // diamond
    case 14: return id == 41;               // gold
    case 15: return id == 42;               // iron
    case 21: return id == 22;               // lapis
    case 129: return id == 133;             // emerald
    case 73: return id == 74 || id == 152;  // redstone (lit ore, block)
    case 11: return id == 10;               // lava
    default: return false;
    }
}
const char *const kBuildEs[] = {"Poste", "Pared", "Suelo"};
const char *const kCritEs[] = {"Paquete", "Salto"};
const char *const kCritEn[] = {"Packet", "Jump"};
const char *const kNoFallEs[] = {"Paquete", "Cubo de agua"};
const char *const kNoFallEn[] = {"Packet", "Water bucket"};
// Fly: "Creative" sets the abilities (the client then reports flying=true, easy to catch);
// "Wurst" (FlightHack) never touches the abilities and moves the player itself.
// "Seguro" stays under sprinting speed: the 3DS server's anti-cheat flagged Wurst's
// 0.6 blocks/tick as Speed (user 17-12), Killaura passed.
// 0.26 was still kicked for Speed (17-12): the slower steps let the user find what the
// server tolerates. Index 1.. map to kFlySpeed.
const char *const kFlyEs[] = {"Creativo", "Wurst 0.6", "Wurst 0.26", "Wurst 0.2", "Wurst 0.15", "Wurst 0.1"};
const char *const kFlyEn[] = {"Creative", "Wurst 0.6", "Wurst 0.26", "Wurst 0.2", "Wurst 0.15", "Wurst 0.1"};
const double kFlySpeed[] = {0.0, 0.6, 0.26, 0.2, 0.15, 0.1};
// Speed: Wurst SpeedHack, or Meteor's Strafe made for NoCheatPlus-style speed checks.
// AntiKick: every anti-kick of Wurst 7.58 and Meteor 26.1.2. The vanilla server kicks
// ("Flying is not enabled") after 80 packets in the air without dropping > 0.03125.
const char *const kAntiKickEs[] = {"Meteor paquete", "Meteor normal", "Wurst", "Wurst creativo"};
const char *const kAntiKickEn[] = {"Meteor packet", "Meteor normal", "Wurst", "Wurst creative"};
const char *const kSpeedEs[] = {"Wurst", "Strafe (Meteor NCP)"};
const char *const kSpeedEn[] = {"Wurst", "Strafe (Meteor NCP)"};
const char *const kReachN[] = {"4.5", "5", "6"};
const float kReachF[] = {4.5f, 5.0f, 6.0f};
const char *const kBuildEn[] = {"Pole", "Wall", "Floor"};
const char *const kDupeEs[] = {"Mano", "Llenar pila", "Inventario"};
const char *const kDupeEn[] = {"Hand", "Fill stack", "Inventory"};
const char *const kDupeCmd[] = {"mano", "llenar", "inv"};
const char *const kDerpEs[] = {"Aleatorio", "Girar"};
const char *const kDerpEn[] = {"Random", "Spin"};
const char *const kFastEs[] = {"Rapido", "Instantaneo"};
const char *const kFastEn[] = {"Fast", "Instant"};
const char *const kFloodN[] = {"2 s", "5 s", "10 s"};
const int kFloodTicks[] = {40, 100, 200};
const char *const kHealthEs[] = {"2 corazones", "3 corazones", "4 corazones", "6 corazones"};
const char *const kHealthEn[] = {"2 hearts", "3 hearts", "4 hearts", "6 hearts"};
const int kHealthHp[] = {4, 6, 8, 12};
const char *const kJumpN[] = {"x1.5", "x2", "x3", "x5"};
const float kJumpF[] = {1.5f, 2.0f, 3.0f, 5.0f};
const char *const kNoRenderEs[] = {"Particulas y clima", "+ objetos tirados"};
const char *const kNoRenderEn[] = {"Particles & weather", "+ dropped items"};
const char *const kNukerEs[] = {"Bloque elegido", "Rompibles al toque", "Todo", "Al picar (3x3x3)"};
const char *const kNukerEn[] = {"Chosen block", "Instant-break", "Everything", "On hit (3x3x3)"};
const char *const kStepN[] = {"1", "1.5", "2", "3"};
const float kStepH[] = {1.0f, 1.5f, 2.0f, 3.0f};
const char *const kTimerN[] = {"x0.5", "x1.5", "x2", "x3"};
const float kTimerF[] = {0.5f, 1.5f, 2.0f, 3.0f};

// Same order as AdminHooks::Module (Nodus "Enabled Mods" list, alphabetical).
const ModuleDef kModules[COUNT] = {
    {"aimbot", "Aimbot", "Aimbot", "Mira al objetivo mas cercano (8 bloques) y le pega", "Faces the nearest target (8 blocks) and hits it", 3, 1, kTargetEs, kTargetEn, false},
    {"autoegg", "AutoEgg", "AutoEgg", "Huevos y bolas de nieve: varios por pulsacion", "Eggs & snowballs: several per press", 4, 1, kEggN, kEggN, false},
    {"autoenchant", "AutoEnchant", "AutoEnchant", "En la mesa: encanta al nivel elegido (rebaraja)", "Enchanting table: picks the chosen level (rerolls)", 7, 0, kEnchEs, kEnchEn, false},
    {"autofish", "AutoFish", "AutoFish", "Recoge la cana al picar y la vuelve a lanzar", "Reels in on a bite and casts again", 0, 0, nullptr, nullptr, false},
    {"automine", "AutoMine", "AutoMine", "Pica solo el bloque al que miras", "Mines the block you look at by itself", 0, 0, nullptr, nullptr, false},
    {"autosign", "AutoSign", "AutoSign", "Escribe el cartel solo al ponerlo", "Fills a sign as soon as it is placed", 3, 0, kSignEs, kSignEn, false},
    {"autotool", "AutoTool", "AutoTool", "Coge la mejor herramienta/arma de la barra", "Picks the best hotbar tool/weapon", 0, 0, nullptr, nullptr, false},
    {"autowalk", "AutoWalk", "AutoWalk", "Anda hacia delante solo", "Walks forward by itself", 0, 0, nullptr, nullptr, false},
    {"blockesp", "BlockESP", "BlockESP", "Marca un mineral a 16 bloques a traves de las paredes", "Outlines an ore within 16 blocks through walls", 9, 0, kOreEs, kOreEn, false},
    {"bowaimbot", "BowAimbot", "BowAimbot", "Con el arco tensado apunta al objetivo (con caida)", "While drawing a bow, aims at the target (with drop)", 3, 1, kTargetEs, kTargetEn, false},
    {"build", "Build", "Build", "Al poner un bloque construye mas (en servidor gasta los bloques de la mano)", "Placing a block builds more (on a server it uses the blocks in your hand)", 3, 0, kBuildEs, kBuildEn, false},
    {"cavefinder", "CaveFinder", "CaveFinder", "Solo dibuja piedra: las cuevas se ven", "Draws only stone so caves stand out", 0, 0, nullptr, nullptr, false},
    {"chestfinder", "ChestFinder", "ChestFinder", "Marca los cofres cercanos a traves de las paredes", "Outlines nearby chests through walls", 0, 0, nullptr, nullptr, false},
    {"clickaimbot", "ClickAimbot", "ClickAimbot", "Al pegar al aire, gira y pega al mas cercano (6)", "Hitting the air turns and hits the nearest (6)", 0, 0, nullptr, nullptr, false},
    {"criticals", "Criticals", "Criticals", "Cada golpe es critico (Paquete: 4 paquetes como Wurst; Salto: salta de verdad)", "Every hit is a critical (Packet: Wurst's 4 packets; Jump: real jump)", 2, 0, kCritEs, kCritEn, false},
    {"day", "Day", "Day", "Siempre de dia", "Always daytime", 0, 0, nullptr, nullptr, false},
    {"derp", "Derp", "Derp", "La cabeza gira sola (se ve en 3a persona)", "Head spins on its own (seen in 3rd person)", 2, 0, kDerpEs, kDerpEn, false},
    {"nametags", "Disable Nametags", "Disable Nametags", "Oculta los nombres sobre los jugadores", "Hides the names above players", 0, 0, nullptr, nullptr, false},
    {"dupe", "Dupe", "Dupe", "Duplica (A = hacerlo). En servidor: dupe sin plugin (experimental)", "Duplicates (A = do it). On a server: dupe without plugin (experimental)", 3, 0, kDupeEs, kDupeEn, false},
    {"esp", "ESP", "ESP", "Cajas alrededor de jugadores/criaturas (burros, mulas, caballos y llamas en dorado)", "Boxes around players/mobs (donkeys, mules, horses and llamas in gold)", 4, 1, kEspEs, kEspEn, false},
    {"fastbreak", "FastBreak", "FastBreak", "Rompe bloques mas rapido y sin espera", "Breaks blocks faster with no delay", 2, 0, kFastEs, kFastEn, false},
    {"fastplace", "FastPlace", "FastPlace", "Pone bloques sin espera", "Places blocks with no delay", 0, 0, nullptr, nullptr, false},
    {"flood", "Flood", "Flood", "Repite un mensaje en el chat", "Repeats a chat message", 3, 1, kFloodN, kFloodN, false},
    {"fly", "Fly", "Fly", "Volar (Creativo: A dos veces; Wurst: A sube, agachar baja). Anti-kick en servidor", "Flight (Creative: double A; Wurst: A up, sneak down). Anti-kick on servers", 6, 3, kFlyEs, kFlyEn, false},
    {"forcefield", "Killaura", "Killaura", "Como Wurst: un objetivo cada vez, ritmo al azar, mirada solo en el paquete, para con menus", "Like Wurst: one target at a time, random rhythm, look only in the packet, pauses in menus", 3, 1, kTargetEs, kTargetEn, false},
    {"freecam", "Freecam", "Freecam", "Camara libre que atraviesa bloques; al apagar vuelves", "Free camera through blocks; switch off to return", 0, 0, nullptr, nullptr, false},
    {"fullbright", "FullBright", "FullBright", "Todo iluminado", "Everything lit", 0, 0, nullptr, nullptr, false},
    {"health", "Health", "Health", "Aviso con poca vida", "Low health warning", 4, 1, kHealthEs, kHealthEn, false},
    {"highjump", "HighJump", "HighJump", "Salta mas alto", "Jumps higher", 4, 1, kJumpN, kJumpN, false},
    {"miner", "Minero", "Miner", "Baja y mina solo el mineral elegido (camino A*, escalera, cambia herramienta)", "Stair-mines down and mines the chosen ore automatically (A*)", 9, 0, kOreEs, kOreEn, false},
    {"nofall", "NoFall", "NoFall", "Sin dano por caida (Paquete: aviso de suelo aparte como Wurst; Cubo: agua antes de tocar el suelo)", "No fall damage (Packet: separate on-ground status like Wurst; Bucket: water before landing)", 2, 0, kNoFallEs, kNoFallEn, false},
    {"noflinch", "NoFlinch", "NoFlinch", "Los golpes no te empujan ni mueven la camara", "Hits do not push you or shake the camera", 0, 0, nullptr, nullptr, false},
    {"norender", "NoRender", "NoRender", "Sin particulas ni lluvia (mas fps)", "No particles or rain (more fps)", 2, 0, kNoRenderEs, kNoRenderEn, false},
    {"noswing", "NoSwing", "NoSwing", "Sin animacion de brazo", "No arm swing", 0, 0, nullptr, nullptr, false},
    {"notifications", "Notifications", "Notifications", "Avisa cuando un jugador entra o sale de vista", "Says when a player enters or leaves view", 0, 0, nullptr, nullptr, false},
    {"nuker", "Nuker", "Nuker", "Rompe bloques alrededor (en servidor y supervivencia, solo lo que el servidor deja romper al toque)", "Breaks blocks around you (on a survival server, only what it lets you break instantly)", 4, 0, kNukerEs, kNukerEn, false},
    {"noslowdown", "NoSlowDown", "NoSlowDown", "Comer/arco/telarana no frenan", "Eating, bows and webs do not slow you", 0, 0, nullptr, nullptr, false},
    {"sneak", "Sneak", "Sneak", "Siempre agachado (no caes por bordes)", "Always sneaking (no falling off edges)", 0, 0, nullptr, nullptr, false},
    {"spider", "Spider", "Spider", "Trepa paredes", "Climbs walls", 0, 0, nullptr, nullptr, false},
    {"sprint", "Sprint", "Sprint", "Corre siempre al andar hacia delante", "Always sprints when walking forward", 0, 0, nullptr, nullptr, false},
    {"step", "Step", "Step", "Sube bloques enteros sin saltar", "Steps up full blocks without jumping", 4, 0, kStepN, kStepN, false},
    {"timer", "Timer", "Timer", "Cambia la velocidad del juego", "Changes the game speed", 4, 2, kTimerN, kTimerN, false},
    {"tracers", "Tracers", "Tracers", "Lineas hacia jugadores/criaturas", "Lines to players/mobs", 3, 1, kTargetEs, kTargetEn, false},
    {"wallhack", "WallHack", "WallHack", "Criaturas visibles a traves de las paredes", "Mobs visible through walls", 0, 0, nullptr, nullptr, false},
    {"water", "Water", "Water", "Nadas el doble de rapido y la corriente no te empuja (NO sales a la superficie, usa Jesus)", "Swim twice as fast and currents do not push you (does NOT lift you out, use Jesus)", 0, 0, nullptr, nullptr, false},
    {"jesus", "Jesus", "Jesus", "Anda sobre el agua: te sube a la superficie y la pisa como si fuera solida (agachate para hundirte)", "Walk on water: lifts you to the surface and stands on it like solid (sneak to sink)", 0, 0, nullptr, nullptr, false},
    {"weather", "Weather", "Weather", "Quita la lluvia y las tormentas", "Clears rain and storms", 0, 0, nullptr, nullptr, false},
    {"multiaura", "MultiAura", "MultiAura", "El Forcefield viejo: pega a todos a 4 bloques a la vez (se detecta facil)", "The old Forcefield: hits everyone within 4 blocks at once (easy to detect)", 3, 1, kTargetEs, kTargetEn, false},
    {"reach", "Reach", "Reach", "Mas alcance para pegar y picar (Killaura lo usa tambien)", "Longer reach to hit and mine (Killaura uses it too)", 3, 1, kReachN, kReachN, false},
    {"speed", "Speed", "Speed", "Corre a saltos (BunnyHop de Wurst)", "Runs in hops (Wurst: x1.8 boost; Strafe: Meteor's anti-cheat hop, max 0.44)", 2, 1, kSpeedEs, kSpeedEn, false},
    {"safewalk", "SafeWalk", "SafeWalk", "No caes por los bordes sin ir agachado", "Do not fall off edges without sneaking", 0, 0, nullptr, nullptr, false},
    {"scaffold", "Scaffold", "Scaffold", "Pone bloques de la barra bajo los pies al andar", "Places hotbar blocks under your feet as you walk", 0, 0, nullptr, nullptr, false},
    {"triggerbot", "TriggerBot", "TriggerBot", "Pega solo cuando apuntas a alguien (mas disimulado que Killaura)", "Hits only when you aim at someone (stealthier than Killaura)", 3, 2, kTargetEs, kTargetEn, false},
    {"antikick", "AntiKick", "AntiKick", "Para Fly: que el servidor no te eche por volar (Meteor paquete: baja 0.0313 solo en el paquete cada 20 ticks; Meteor normal: deja caer 1 tick; Wurst: baja 0.035 y sube cada 70; Wurst creativo: baja, sube y se para). Apagado = Wurst", "For Fly: keeps the server from kicking you for flying (Meteor packet: drops 0.0313 only in the packet every 20 ticks; Meteor normal: lets you fall 1 tick; Wurst: down 0.035 and up every 70; Wurst creative: down, up, stop). Off = Wurst", 4, 0, kAntiKickEs, kAntiKickEn, false},
    {"autoarmor", "AutoArmor", "AutoArmor", "Se pone la mejor armadura del inventario", "Wears the best armor in the inventory", 0, 0, nullptr, nullptr, false},
};
static_assert(sizeof(kModules) / sizeof(kModules[0]) == COUNT, "one ModuleDef per AdminHooks::Module");

const char *const kColorAdmin = "\xc2\xa7" "6[Admin] ";

double interp(double last, double now, float pt)
{
    return last + (now - last) * (double)pt;
}

void addBoxLines(Tessellator *t, double x0, double y0, double z0, double x1, double y1, double z1)
{
    // 12 edges, GL_LINES.
    t->addVertex(x0, y0, z0); t->addVertex(x1, y0, z0);
    t->addVertex(x1, y0, z0); t->addVertex(x1, y0, z1);
    t->addVertex(x1, y0, z1); t->addVertex(x0, y0, z1);
    t->addVertex(x0, y0, z1); t->addVertex(x0, y0, z0);
    t->addVertex(x0, y1, z0); t->addVertex(x1, y1, z0);
    t->addVertex(x1, y1, z0); t->addVertex(x1, y1, z1);
    t->addVertex(x1, y1, z1); t->addVertex(x0, y1, z1);
    t->addVertex(x0, y1, z1); t->addVertex(x0, y1, z0);
    t->addVertex(x0, y0, z0); t->addVertex(x0, y1, z0);
    t->addVertex(x1, y0, z0); t->addVertex(x1, y1, z0);
    t->addVertex(x1, y0, z1); t->addVertex(x1, y1, z1);
    t->addVertex(x0, y0, z1); t->addVertex(x0, y1, z1);
}

bool attackKeyDown(Minecraft *mc)
{
    return mc->gameSettings != nullptr && mc->gameSettings->keyBindAttack != nullptr &&
           mc->gameSettings->keyBindAttack->pressed;
}

bool useKeyDown(Minecraft *mc)
{
    return mc->gameSettings != nullptr && mc->gameSettings->keyBindUseItem != nullptr &&
           mc->gameSettings->keyBindUseItem->pressed;
}
} // namespace

AdminModeMod::AdminModeMod()
    : m_mc(nullptr)
    , m_enabled(false)
    , m_allowed(false)
    , m_lastWorld(nullptr)
    , m_blockedWarned(false)
    , m_menuComboWasPressed(false)
    , m_tick(0)
    , m_freecamSaved(false)
    , m_fcX(0), m_fcY(0), m_fcZ(0)
    , m_fcYaw(0), m_fcPitch(0)
    , m_fcWasFlying(false), m_fcAllowFlying(false), m_fcNoDamage(false)
    , m_attackWasDown(false)
    , m_useWasDown(false)
    , m_autoMineForcing(false)
    , m_fishRecast(0)
    , m_nukerBlockId(0)
    , m_enchantCooldown(0)
    , m_floodTimer(0)
    , m_derpYaw(0.0f)
    , m_scanX(0), m_scanCX(0), m_scanCY(0), m_scanCZ(0), m_scanId(-1)
{
    s_instance = this;
    for (int i = 0; i < COUNT; ++i)
    {
        m_state[i] = false;
        m_option[i] = kModules[i].optDefault;
        m_prevOn[i] = false;
    }
    m_combatCooldown[0] = m_combatCooldown[1] = 0;
    m_healthWarned[0] = m_healthWarned[1] = false;
    m_enchantLast[0] = m_enchantLast[1] = m_enchantLast[2] = -1;
}

AdminModeMod *AdminModeMod::getInstance()
{
    return s_instance;
}

std::string AdminModeMod::getName() const
{
    return adminIsSpanish() ? "Modo admin (pruebas)" : "Admin mode (testing)";
}

std::string AdminModeMod::getDescription() const
{
    return adminIsSpanish()
        ? "Utilidades de Nodus 1.5.2 para probar: volar, sin caida, Freecam, ESP, Nuker... Funciona en cualquier mundo o servidor. Menu: Back+X."
        : "Nodus 1.5.2 testing tools: fly, no fall, Freecam, ESP, Nuker... Works in any world or server. Menu: Back+X.";
}

std::string AdminModeMod::moduleName(int m)
{
    if (m < 0 || m >= COUNT)
        return "";
    return adminIsSpanish() ? kModules[m].nameEs : kModules[m].nameEn;
}

std::string AdminModeMod::moduleDesc(int m)
{
    if (m < 0 || m >= COUNT)
        return "";
    return adminIsSpanish() ? kModules[m].descEs : kModules[m].descEn;
}

int AdminModeMod::optionCount(int m)
{
    return (m >= 0 && m < COUNT) ? kModules[m].optCount : 0;
}

std::string AdminModeMod::optionLabel(int m, int opt)
{
    if (m < 0 || m >= COUNT || opt < 0 || opt >= kModules[m].optCount)
        return "";
    return adminIsSpanish() ? kModules[m].optEs[opt] : kModules[m].optEn[opt];
}

bool AdminModeMod::localWorldOnly(int m)
{
    return m >= 0 && m < COUNT && kModules[m].localOnly;
}

GuiScreen *AdminModeMod::createConfigScreen(GuiScreen *parent)
{
    return new GuiAdminMenu(parent, 0);
}

void AdminModeMod::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled)
        refreshFlags();
}

void AdminModeMod::onInit(Minecraft *mc)
{
    m_mc = mc;
    loadConfig();
#if XBOX_AUTOPILOT
    // Test builds: D:\minero.txt also switches the mod itself on (see onTick).
    if (FILE *f = std::fopen("D:\\minero.txt", "r"))
    {
        std::fclose(f);
        ModManager::getInstance().setModEnabled("adminmode", true);
    }
#endif
}

bool AdminModeMod::inWorld() const
{
    return m_mc != nullptr && m_mc->theWorld != nullptr && m_mc->thePlayer != nullptr;
}

void AdminModeMod::setModuleState(int m, bool on)
{
    if (m < 0 || m >= COUNT)
        return;
    m_state[m] = on;
    if (m == Nuker)
        m_nukerBlockId = 0;
    refreshFlags();
}

void AdminModeMod::serverDupeNoPlugin(EntityPlayerSP *p, int mode)
{
    // Dupe por desync de transaccion sobre el inventario propio (windowId 0):
    // coger la pila al cursor, tirarla fuera (-999) y CERRAR la ventana antes
    // de que el server confirme la transaccion. Un server vulnerable reañade la
    // pila mientras el item tirado ya existe en el suelo -> copia. Paper moderno
    // lo parchea y resincroniza. Experimental, hay que probarlo en vivo.
    if (p == nullptr || p->inventory == nullptr || m_mc == nullptr)
        return;
    PlayerController *pc = m_mc->playerController;
    NetClientHandler *net = m_mc->getSendQueue();
    if (pc == nullptr || net == nullptr)
    {
        chat("Dupe: sin conexion al servidor", "Dupe: no server connection");
        return;
    }
    InventoryPlayer *inv = p->inventory;
    const int win = (p->craftingInventory != nullptr) ? p->craftingInventory->windowId : 0;

    // Slots del contenedor del inventario: main = 9..35, hotbar = 36..44.
    std::vector<int> slots;
    if (mode == 2) // Inventario entero
    {
        for (int s = 9; s <= 44; ++s)
        {
            int idx = (s >= 36) ? (s - 36) : s; // mainInventory[0..35]
            ItemStack *it = inv->mainInventory[idx];
            if (it != nullptr && it->stackSize > 0)
                slots.push_back(s);
        }
    }
    else // Mano / Llenar: la pila en la mano
    {
        int h = std::clamp(inv->currentItem, 0, 8);
        ItemStack *it = inv->mainInventory[h];
        if (it == nullptr || it->stackSize <= 0)
        {
            chat("Dupe: no tienes nada en la mano", "Dupe: nothing in your hand");
            return;
        }
        slots.push_back(36 + h);
    }

    for (int s : slots)
    {
        // Experimento cofre: coger la pila al cursor y CERRAR la ventana con el
        // item en el cursor (carrera close). En un server "acepta-todo" el item
        // puede quedar en el inventario Y soltarse. Sin tirar con -999.
        pc->windowClick(win, s, 0, false, p);               // coger pila al cursor
        net->addToSendQueue(new Packet101CloseWindow(win)); // cerrar con item en cursor
    }
    chat("Dupe (sin plugin): hecho. Recoge lo que caiga; si el server lo rechaza, se revierte.",
         "Dupe (no plugin): done. Pick up what drops; if the server rejects it, it reverts.");
}

void AdminModeMod::doDupe(EntityPlayerSP *p, int mode)
{
    if (p == nullptr || p->inventory == nullptr || m_mc == nullptr || m_mc->theWorld == nullptr)
        return;
    mode = std::clamp(mode, 0, 2);
    MC_LOG_WARN("dupe", "doDupe mode=%d mp=%d\n", mode, (int)m_mc->theWorld->multiplayerWorld);
    if (m_mc->theWorld->multiplayerWorld)
    {
        // "Sin plugin": intento de dupe por desync de ventana. EXPERIMENTAL --
        // Paper moderno suele parchearlo; si cuela aparece una copia en el
        // suelo, si no el server resincroniza el inventario.
        serverDupeNoPlugin(p, mode);
        return;
    }
    InventoryPlayer *inv = p->inventory;
    if (mode == 1)
    {
        ItemStack *s = inv->getCurrentItem();
        if (s == nullptr || s->stackSize <= 0)
        {
            chat("Dupe: no tienes nada en la mano", "Dupe: nothing in your hand");
            return;
        }
        if (s->stackSize < s->getMaxStackSize())
            s->stackSize = s->getMaxStackSize();
        chat("Dupe: pila llena", "Dupe: stack filled");
        return;
    }
    std::vector<ItemStack *> copies;
    if (mode == 0)
    {
        ItemStack *s = inv->getCurrentItem();
        if (s != nullptr && s->stackSize > 0)
            copies.push_back(s->copy());
    }
    else
    {
        for (int i = 0; i < 36; ++i)
        {
            ItemStack *s = inv->mainInventory[i];
            if (s != nullptr && s->stackSize > 0)
                copies.push_back(s->copy());
        }
    }
    if (copies.empty())
    {
        chat("Dupe: no tienes nada en la mano", "Dupe: nothing in your hand");
        return;
    }
    bool full = false;
    for (ItemStack *c : copies)
    {
        inv->addItemStackToInventory(c);
        full = full || c->stackSize > 0;
        delete c; // addItemStackToInventory copies what it keeps
    }
    if (full)
        chat("Dupe: hecho (inventario lleno, lo que no cabe se pierde)", "Dupe: done (inventory full, the rest is lost)");
    else
        chat("Dupe: hecho", "Dupe: done");
}

void AdminModeMod::setModuleOption(int m, int opt)
{
    if (m < 0 || m >= COUNT || kModules[m].optCount <= 0)
        return;
    const int n = kModules[m].optCount;
    m_option[m] = ((opt % n) + n) % n;
    if (m == BlockESP)
    {
        m_blockHits.clear();
        m_scanId = -1;
        m_miner.onWorldChanged(m_mc);
    }
    if (m == Nuker)
        m_nukerBlockId = 0;
}

void AdminModeMod::allOff()
{
    for (int i = 0; i < COUNT; ++i)
        m_state[i] = false;
    refreshFlags();
}

float AdminModeMod::highJumpFactor() const
{
    const int o = std::clamp(m_option[HighJump], 0, 3);
    return kJumpF[o];
}

// --- persistence ------------------------------------------------------------

std::string AdminModeMod::configPath() const
{
    File *dir = Minecraft::getMinecraftDir();
    if (dir != nullptr)
        return PlatformStorage::join(dir->toString(), "adminmode.txt");
    return "adminmode.txt";
}

void AdminModeMod::saveConfig()
{
    std::string out = "# Admin mode (Nodus 1.5.2 modules): key=on,option\n";
    for (int i = 0; i < COUNT; ++i)
    {
        char line[64];
        std::snprintf(line, sizeof(line), "%s=%d,%d\n", kModules[i].key, m_state[i] ? 1 : 0, m_option[i]);
        out += line;
    }
    PlatformStorage::writeFile(configPath(), out.data(), out.size());
}

void AdminModeMod::loadConfig()
{
    std::vector<unsigned char> bytes;
    if (!PlatformStorage::readFile(configPath(), bytes) || bytes.empty())
        return;
    std::string content(bytes.begin(), bytes.end());
    size_t start = 0;
    while (start < content.size())
    {
        size_t end = content.find('\n', start);
        std::string line = (end == std::string::npos) ? content.substr(start) : content.substr(start, end - start);
        start = (end == std::string::npos) ? content.size() : end + 1;
        if (line.empty() || line[0] == '#')
            continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq);
        int on = 0, opt = 0;
        if (std::sscanf(line.c_str() + eq + 1, "%d,%d", &on, &opt) < 1)
            continue;
        for (int i = 0; i < COUNT; ++i)
        {
            if (key == kModules[i].key)
            {
                m_state[i] = (on != 0);
                if (kModules[i].optCount > 0)
                    m_option[i] = std::clamp(opt, 0, kModules[i].optCount - 1);
                break;
            }
        }
    }
}

// --- flags & transitions ----------------------------------------------------

void AdminModeMod::refreshFlags()
{
    bool any = false;
    for (int i = 0; i < COUNT; ++i)
    {
        bool on = m_enabled && m_allowed && m_state[i] && inWorld();
        if (on && kModules[i].localOnly && m_mc->theWorld->multiplayerWorld)
            on = false;
        g_on[i] = on;
        any = any || on;
        if (on != m_prevOn[i])
        {
            m_prevOn[i] = on;
            onModuleChanged(i, on);
        }
    }
    g_any = any;
}

void AdminModeMod::onModuleChanged(int m, bool on)
{
    if (!on)
    {
        restoreModule(m);
        return;
    }
    EntityPlayerSP *p = nullptr;
    if (m_mc != nullptr)
        p = m_mc->inPlayer2Context() ? m_mc->thePlayerOne : m_mc->thePlayer;
    switch (m)
    {
    case Fly:
        m_flyKickTick[0] = m_flyKickTick[1] = 0;
        // Wurst mode never sets the abilities: flying=true in the abilities packet is the
        // first thing an anti-cheat looks at when the server does not allow flight.
        if (m_option[Fly] != 0)
            break;
        for (Entity *e : g_local)
        {
            if (EntityPlayerSP *fp = dynamic_cast<EntityPlayerSP *>(e))
            {
                fp->capabilities.allowFlying = true;
                fp->capabilities.isFlying = true;
            }
        }
        break;
    case Forcefield:
    case TriggerBot:
        resetAuraTimer(0);
        resetAuraTimer(1);
        break;
    case Freecam:
        if (p != nullptr)
        {
            m_freecamSaved = true;
            m_fcX = p->posX;
            m_fcY = p->posY;
            m_fcZ = p->posZ;
            m_fcYaw = p->rotationYaw;
            m_fcPitch = p->rotationPitch;
            m_fcWasFlying = p->capabilities.isFlying;
            m_fcAllowFlying = p->capabilities.allowFlying;
            m_fcNoDamage = p->capabilities.disableDamage;
            p->capabilities.allowFlying = true;
            p->capabilities.isFlying = true;
            p->capabilities.disableDamage = true;
            p->noClip = true;
        }
        break;
    case CaveFinder:
        XRayMode::setCaveMode(true);
        break;
    case Nuker:
        m_nukerBlockId = 0;
        break;
    case BlockESP:
        m_blockHits.clear();
        m_scanId = -1;
        m_miner.onWorldChanged(m_mc);
        break;
    case Miner:
        m_miner.reset(m_mc);
        break;
    case Notifications:
        m_seenPlayers.clear();
        break;
    case Dupe:
        // One-shot: do it once and switch itself off again.
        doDupe(p, m_option[Dupe]);
        m_state[Dupe] = false;
        saveConfig();
        break;
    default:
        break;
    }
}

void AdminModeMod::restoreModule(int m)
{
    Minecraft *mc = m_mc;
    EntityPlayerSP *players[2] = {nullptr, nullptr};
    if (mc != nullptr)
    {
        players[0] = mc->inPlayer2Context() ? mc->thePlayerOne : mc->thePlayer;
        players[1] = mc->thePlayer2;
    }
    switch (m)
    {
    case Fly:
        for (EntityPlayerSP *p : players)
        {
            if (p == nullptr || p->capabilities.isCreativeMode)
                continue;
            if (m == Fly && g_on[Freecam])
                continue;
            p->capabilities.allowFlying = false;
            p->capabilities.isFlying = false;
            p->fallDistance = 0.0f;
        }
        break;
    case Freecam:
        if (players[0] != nullptr && m_freecamSaved)
        {
            EntityPlayerSP *p = players[0];
            p->noClip = false;
            p->setPositionAndRotation(m_fcX, m_fcY, m_fcZ, m_fcYaw, m_fcPitch);
            p->motionX = p->motionY = p->motionZ = 0.0;
            p->fallDistance = 0.0f;
            p->capabilities.isFlying = m_fcWasFlying || (g_on[Fly] && !p->capabilities.isCreativeMode);
            p->capabilities.allowFlying = m_fcAllowFlying || g_on[Fly];
            p->capabilities.disableDamage = m_fcNoDamage;
        }
        m_freecamSaved = false;
        break;
    case Step:
        for (EntityPlayerSP *p : players)
            if (p != nullptr)
                p->stepHeight = 0.5f;
        break;
    case AdminHooks::Timer:
        if (mc != nullptr && mc->timer != nullptr)
            mc->timer->timerSpeed = 1.0f;
        break;
    case CaveFinder:
        XRayMode::setCaveMode(false);
        break;
    case AutoMine:
        if (m_autoMineForcing && mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindAttack != nullptr)
            mc->gameSettings->keyBindAttack->pressed = lwjgl::Mouse::isButtonDown(0);
        m_autoMineForcing = false;
        break;
    case BlockESP:
        m_blockHits.clear();
        m_blockScan.clear();
        m_scanId = -1;
        break;
    case Miner:
        m_miner.reset(mc);
        break;
    default:
        break;
    }
}

// --- menu combo -------------------------------------------------------------

void AdminModeMod::openMenu(int playerIndex)
{
    Minecraft *mc = m_mc;
    if (mc == nullptr || mc->theWorld == nullptr)
        return;
    if (playerIndex == 1 && mc->isSplitScreenActive() && mc->thePlayer2 != nullptr)
    {
        if (mc->player2Screen() == nullptr)
            mc->displayPlayerScreen(1, new GuiAdminMenu(nullptr, 1));
        return;
    }
    if (mc->currentScreen == nullptr)
        mc->displayGuiScreen(new GuiAdminMenu(nullptr, 0));
}

void AdminModeMod::handleMenuCombo()
{
#if PLATFORM_XBOX
    for (int i = 0; i < 2; ++i)
        if (XboxInput::consumeAdminMenuRequest(i))
            openMenu(i);
#elif PLATFORM_PS2
    const unsigned short adminMask = PS2_PAD_SELECT | PS2_PAD_SQUARE;
    const Ps2PadSnapshot &pad0 = ps2PadGetSnapshot(0);
    const bool combo0 = pad0.connected && (pad0.held & adminMask) == adminMask;
    bool combo1 = false;
    if (m_mc->isSplitScreenActive() && m_mc->thePlayer2 != nullptr)
    {
        const Ps2PadSnapshot &pad1 = ps2PadGetSnapshot(1);
        combo1 = pad1.connected && (pad1.held & adminMask) == adminMask;
    }
    const bool down = combo0 || combo1;
    if (down && !m_menuComboWasPressed && m_mc->currentScreen == nullptr)
        openMenu(combo1 && !combo0 ? 1 : 0);
    m_menuComboWasPressed = down;
#elif !PLATFORM_WII
    const bool down = lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F9);
    if (down && !m_menuComboWasPressed && m_mc->currentScreen == nullptr)
        openMenu(0);
    m_menuComboWasPressed = down;
#endif
}

void AdminModeMod::chat(const std::string &es, const std::string &en)
{
    if (m_mc != nullptr && m_mc->ingameGUI != nullptr)
        m_mc->ingameGUI->addChatMessage(std::string(kColorAdmin) + (adminIsSpanish() ? es : en));
}

// --- tick ----------------------------------------------------------------------

void AdminModeMod::onTick()
{
    Minecraft *mc = m_mc;
    if (mc == nullptr)
        return;

#if XBOX_AUTOPILOT
    // Test builds: D:\minero.txt turns admin mode and the Miner (iron) on by itself, so
    // xemu can test the bot without driving the menus.
    static int s_minerTest = -1;
    static bool s_minerTestApplied = false;
    if (s_minerTest < 0)
    {
        FILE *f = std::fopen("D:\\minero.txt", "r");
        s_minerTest = f != nullptr ? 1 : 0;
        if (f != nullptr)
            std::fclose(f);
    }
    if (s_minerTest == 1)
        m_enabled = true;
#endif

    if (!m_enabled || mc->theWorld == nullptr || mc->thePlayer == nullptr)
    {
        m_allowed = false;
        g_local[0] = g_local[1] = nullptr;
        refreshFlags();
        m_lastWorld = mc->theWorld;
        return;
    }

    if (mc->theWorld != m_lastWorld)
    {
        m_lastWorld = mc->theWorld;
        m_blockedWarned = false;
        m_freecamSaved = false;
        m_seenPlayers.clear();
        m_blockHits.clear();
        m_scanId = -1;
        m_miner.onWorldChanged(m_mc);
        for (int i = 0; i < COUNT; ++i)
            m_prevOn[i] = false; // a new world: re-apply every module's start
    }
#if XBOX_AUTOPILOT
    // Re-armed every 30 s while it is off and the player is healthy (tests die and respawn).
    if (s_minerTest == 1 && !m_state[Miner] && (m_tick % 600) == 0 && mc->thePlayer->getHealth() >= 16 &&
        !mc->thePlayer->isDead)
    {
        s_minerTestApplied = true;
        m_option[Miner] = 2; // iron
        m_state[Miner] = true;
        MC_LOG_INFO("admin", "miner test: Miner on (iron)\n");
    }
#endif

    // Any world or server, no op needed (decided by the user 23-11).
    m_allowed = true;

    EntityPlayerSP *p1 = mc->inPlayer2Context() ? mc->thePlayerOne : mc->thePlayer;
    EntityPlayerSP *p2 = (mc->isSplitScreenActive() && mc->thePlayer2 != p1) ? mc->thePlayer2 : nullptr;
    g_local[0] = p1;
    g_local[1] = p2;

    handleMenuCombo();
    refreshFlags();

    if (!m_allowed)
        return;

    if (!g_any)
        return;

    ++m_tick;
    if (p1 != nullptr)
    {
        tickPlayer(p1, true);
        tickPrimary(p1);
    }
    if (p2 != nullptr)
        tickPlayer(p2, false);

    if (g_on[AdminHooks::Timer] && mc->timer != nullptr)
        mc->timer->timerSpeed = kTimerF[std::clamp(m_option[AdminHooks::Timer], 0, 3)];

    World *w = mc->theWorld;
    if (g_on[Day] && (m_tick % 10) == 0)
    {
        const long_t t = w->getWorldTime();
        const long_t dayTime = t % 24000;
        if (dayTime < 0 || dayTime > 11500)
            w->setWorldTime(t - dayTime + 24000 + 1000);
    }
    if (g_on[Weather])
    {
        if (WorldInfo *info = w->getWorldInfo())
        {
            if (!w->multiplayerWorld && (info->isRaining() || info->isThundering()))
            {
                info->setRaining(false);
                info->setThundering(false);
                info->setRainTime(12000);
                info->setThunderTime(12000);
            }
        }
        w->setRainStrength(0.0f); // thunder strength is scaled by rain, so it goes too
    }
    if (g_on[FastPlace])
    {
        mc->rightClickDelayTimer = 0;
        mc->otherRightClickDelayTimer = 0;
    }
}

void AdminModeMod::tickPlayer(EntityPlayerSP *p, bool primary)
{
    const int idx = primary ? 0 : 1;

    if (g_on[NoFall] || g_on[Fly] || (primary && g_on[Freecam]))
        p->fallDistance = 0.0f;
    if (primary && g_on[NoFall] && m_option[NoFall] == 1)
        tickNoFallBucket(p);
    // Jesus: after diving in, float up to the surface (sneak to stay under). The solid
    // collision box on the water block is created by BlockFluid::getCollisionBoundingBoxFromPool
    // so the player then walks on top. Water keeps only swim speed and no current push.
    if (primary && g_on[Jesus] && p->isInWater() && !p->isSneaking() && p->motionY < 0.2)
        p->motionY += 0.06;

    if (g_on[Fly])
        tickFly(p, idx);
    if (g_on[Speed])
        tickSpeed(p);
    if (primary && g_on[Scaffold])
        tickScaffold(p, idx);
    if (primary && g_on[AutoArmor])
        tickAutoArmor(p);

    if (primary && g_on[Freecam])
    {
        p->noClip = true;
        p->capabilities.allowFlying = true;
        p->capabilities.isFlying = true;
        p->capabilities.disableDamage = true;
    }

    if (g_on[Step])
        p->stepHeight = kStepH[std::clamp(m_option[Step], 0, 3)];

    if (g_on[Spider] && p->isCollidedHorizontally && !p->capabilities.isFlying)
        p->motionY = 0.2;

    if (g_on[Sprint] && p->movementInput != nullptr && p->movementInput->moveForward > 0.0f &&
        !p->isSneaking() && !p->isUsingItem() && !p->isCollidedHorizontally &&
        p->getFoodStats() != nullptr && p->getFoodStats()->getFoodLevel() > 6)
        p->setSprinting(true);

    if (g_on[Derp])
    {
        if (m_option[Derp] == 0)
            p->rotationYawHead = (float)(std::rand() % 360) - 180.0f;
        else
        {
            m_derpYaw += 40.0f;
            if (m_derpYaw > 360.0f)
                m_derpYaw -= 360.0f;
            p->rotationYawHead = p->rotationYaw + m_derpYaw;
        }
    }

    if (g_on[Health])
    {
        const int hp = p->getHealth();
        const int limit = kHealthHp[std::clamp(m_option[Health], 0, 3)];
        if (hp > 0 && hp <= limit && !m_healthWarned[idx])
        {
            m_healthWarned[idx] = true;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%s%d", primary ? "" : "J2 ", hp);
            chat(std::string("\xc2\xa7" "cPoca vida: ") + buf + "/20",
                 std::string("\xc2\xa7" "cLow health: ") + buf + "/20");
            if (m_mc->sndManager != nullptr)
                m_mc->sndManager->playSoundFX("random.orb", 1.0f, 0.5f);
        }
        else if (hp > limit)
        {
            m_healthWarned[idx] = false;
        }
    }

    tickCombat(p);
}

bool AdminModeMod::isTarget(EntityPlayerSP *p, Entity *e, int mode) const
{
    if (e == nullptr || e == p || isLocal(e) || e->isDead || !e->isLiving())
        return false;
    EntityLivingBase *l = static_cast<EntityLivingBase *>(e);
    if (l->getHealth() <= 0)
        return false;
    const bool isPlayer = e->isPlayer();
    if (mode == 0)
        return isPlayer;
    if (mode == 1)
        return !isPlayer;
    return true;
}

EntityLivingBase *AdminModeMod::nearestTarget(EntityPlayerSP *p, double range, int mode, bool needVisible) const
{
    World *w = m_mc->theWorld;
    EntityLivingBase *best = nullptr;
    double bestD = range * range;
    for (Entity *e : w->loadedEntityList)
    {
        if (!isTarget(p, e, mode))
            continue;
        const double d = p->getDistanceSqToEntity(e);
        if (d > bestD)
            continue;
        EntityLivingBase *l = static_cast<EntityLivingBase *>(e);
        if (needVisible && !p->canEntityBeSeen(l))
            continue;
        bestD = d;
        best = l;
    }
    return best;
}

void AdminModeMod::faceEntity(EntityPlayerSP *p, Entity *t, double extraY) const
{
    const double dx = t->posX - p->posX;
    const double dz = t->posZ - p->posZ;
    const double eyeY = p->boundingBox->minY + 1.62;
    const double ty = t->boundingBox->minY + (t->boundingBox->maxY - t->boundingBox->minY) * 0.75 + extraY;
    const double dy = ty - eyeY;
    const double horiz = std::sqrt(dx * dx + dz * dz);
    p->rotationYaw = (float)(std::atan2(dz, dx) * 180.0 / 3.141592653589793) - 90.0f;
    p->rotationPitch = (float)(-std::atan2(dy, horiz) * 180.0 / 3.141592653589793);
}

void AdminModeMod::attack(EntityPlayerSP *p, Entity *t)
{
    if (m_mc->playerController == nullptr)
        return;
    // AutoTool also for Forcefield/Aimbot hits (user 26-11: they hit with the pickaxe):
    // the hotbar item that does the most damage to this target, before the hit.
    if (g_on[AutoTool] && p->inventory != nullptr && t != nullptr)
    {
        int best = -1;
        float bestV = 1.0f;
        for (int i = 0; i < 9; ++i)
        {
            ItemStack *s = p->inventory->mainInventory[i];
            if (s == nullptr)
                continue;
            const float v = (float)s->getDamageVsEntity(t);
            if (v > bestV)
            {
                bestV = v;
                best = i;
            }
        }
        if (best >= 0)
            p->inventory->currentItem = best; // attackEntity syncs the held item before the hit
    }
    if (!g_on[NoSwing])
        p->swingItem();
    m_mc->playerController->attackEntity(p, t);
}

void AdminModeMod::tickCombat(EntityPlayerSP *p)
{
    const int idx = (p == g_local[1]) ? 1 : 0;
    if (m_combatCooldown[idx] > 0)
        --m_combatCooldown[idx];

    if (g_on[Forcefield])
        tickKillaura(p, idx);
    else if (g_on[TriggerBot])
        tickTriggerBot(p, idx);

    if (g_on[MultiAura] && m_combatCooldown[idx] == 0)
    {
        // Nodus Forcefield: every 5 ticks, everything within 4 blocks that can be seen.
        const int mode = m_option[MultiAura];
        bool hit = false;
        for (Entity *e : m_mc->theWorld->loadedEntityList)
        {
            if (!isTarget(p, e, mode) || p->getDistanceSqToEntity(e) > 16.0)
                continue;
            if (!p->canEntityBeSeen(static_cast<EntityLivingBase *>(e)))
                continue;
            faceEntity(p, e, 0.0);
            attack(p, e);
            hit = true;
        }
        if (hit)
            m_combatCooldown[idx] = 5;
    }

    if (g_on[Aimbot])
    {
        if (EntityLivingBase *t = nearestTarget(p, 8.0, m_option[Aimbot], true))
        {
            faceEntity(p, t, 0.0);
            if (m_combatCooldown[idx] == 0 && p->getDistanceSqToEntity(t) < 4.5 * 4.5)
            {
                attack(p, t);
                m_combatCooldown[idx] = 7; // 350 ms like Nodus
            }
        }
    }

    if (g_on[BowAimbot] && p->isUsingItem())
    {
        ItemStack *s = p->getItemInUse();
        if (s != nullptr && s->itemID == 261)
        {
            if (EntityLivingBase *t = nearestTarget(p, 80.0, m_option[BowAimbot], true))
            {
                const double dist = std::sqrt(p->getDistanceSqToEntity(t));
                faceEntity(p, t, 0.12 * dist);
            }
        }
    }
}

void AdminModeMod::tickPrimary(EntityPlayerSP *p)
{
    Minecraft *mc = m_mc;
    World *w = mc->theWorld;
    const bool inGame = mc->currentScreen == nullptr && !mc->isPlayerScreenActive(0);
    const bool attackDown = attackKeyDown(mc);
    const bool useDown = useKeyDown(mc);
    const bool attackEdge = attackDown && !m_attackWasDown;
    const bool useEdge = useDown && !m_useWasDown;
    m_attackWasDown = attackDown;
    m_useWasDown = useDown;
    MovingObjectPosition *mop = mc->objectMouseOver;
    const bool lookTile = mop != nullptr && mop->typeOfHit == EnumMovingObjectType::TILE;
    const bool lookEntity = mop != nullptr && mop->typeOfHit == EnumMovingObjectType::ENTITY && mop->entityHit != nullptr;
    InventoryPlayer *inv = p->inventory;

    // AutoMine: hold the attack key while looking at a block.
    if (g_on[AutoMine] && !g_on[Miner] && mc->gameSettings->keyBindAttack != nullptr)
    {
        const bool want = inGame && lookTile;
        if (want)
        {
            mc->gameSettings->keyBindAttack->pressed = true;
            m_autoMineForcing = true;
        }
        else if (m_autoMineForcing)
        {
            mc->gameSettings->keyBindAttack->pressed = lwjgl::Mouse::isButtonDown(0);
            m_autoMineForcing = false;
        }
    }

    // AutoTool: best hotbar tool for the block, best weapon for the mob.
    if (g_on[AutoTool] && !g_on[Miner] && inGame && (attackDown || g_on[AutoMine]) && inv != nullptr)
    {
        int best = -1;
        float bestV = 1.0f;
        if (lookTile)
        {
            const int id = w->getBlockId(mop->blockX, mop->blockY, mop->blockZ);
            Block *b = (id > 0) ? Block::blocksList[id] : nullptr;
            if (b != nullptr)
            {
                for (int i = 0; i < 9; ++i)
                {
                    ItemStack *s = inv->mainInventory[i];
                    if (s == nullptr)
                        continue;
                    const float v = s->getStrVsBlock(b);
                    if (v > bestV)
                    {
                        bestV = v;
                        best = i;
                    }
                }
            }
        }
        else if (lookEntity)
        {
            for (int i = 0; i < 9; ++i)
            {
                ItemStack *s = inv->mainInventory[i];
                if (s == nullptr)
                    continue;
                const float v = (float)s->getDamageVsEntity(mop->entityHit);
                if (v > bestV)
                {
                    bestV = v;
                    best = i;
                }
            }
        }
        if (best >= 0)
            inv->currentItem = best;
    }

    // ClickAimbot: a hit at the air turns to the nearest target within 6 and hits it.
    if (g_on[ClickAimbot] && inGame && attackEdge && !lookEntity && !lookTile)
    {
        if (EntityLivingBase *t = nearestTarget(p, 6.0, 2, true))
        {
            faceEntity(p, t, 0.0);
            attack(p, t);
        }
    }

    // AutoEgg: extra throws for eggs (344) and snowballs (332).
    if (g_on[AutoEgg] && inGame && useEdge && inv != nullptr && mc->playerController != nullptr)
    {
        ItemStack *s = inv->getCurrentItem();
        if (s != nullptr && (s->itemID == 344 || s->itemID == 332))
        {
            const int extra = kEggCount[std::clamp(m_option[AutoEgg], 0, 3)] - 1;
            for (int i = 0; i < extra; ++i)
            {
                s = inv->getCurrentItem();
                if (s == nullptr || s->stackSize <= 0)
                    break;
                mc->playerController->sendUseItem(p, w, s);
                if (s->stackSize == 0)
                {
                    delete s;
                    inv->mainInventory[inv->currentItem] = nullptr;
                    break;
                }
            }
        }
    }

    // AutoFish: reel in on a bite, cast again a moment later.
    if (g_on[AutoFish] && inv != nullptr && mc->playerController != nullptr)
    {
        ItemStack *s = inv->getCurrentItem();
        const bool rod = s != nullptr && s->itemID == 346;
        if (rod && p->fishEntity != nullptr && p->fishEntity->getTicksCatchable() > 0)
        {
            mc->playerController->sendUseItem(p, w, s);
            m_fishRecast = 15;
        }
        else if (m_fishRecast > 0 && --m_fishRecast == 0 && rod && p->fishEntity == nullptr && inGame)
        {
            mc->playerController->sendUseItem(p, w, s);
        }
    }

    // AutoSign: fill the sign editor as soon as it opens and close it.
    if (g_on[AutoSign])
    {
        if (GuiEditSign *gs = dynamic_cast<GuiEditSign *>(mc->currentScreen))
        {
            if (TileEntitySign *sign = gs->getSign())
            {
                std::string lines[4];
                switch (m_option[AutoSign])
                {
                case 1:
                {
                    char buf[48];
                    lines[0] = "X Y Z";
                    std::snprintf(buf, sizeof(buf), "%d %d %d", sign->xCoord, sign->yCoord, sign->zCoord);
                    lines[1] = buf;
                    break;
                }
                case 2:
                    lines[1] = p->username;
                    break;
                default:
                    lines[1] = "OptiCraft";
                    lines[2] = "Heritage";
                    break;
                }
                for (int i = 0; i < 4; ++i)
                    sign->signText[i] = lines[i].substr(0, 15);
                sign->onInventoryChanged();
                mc->displayGuiScreen(nullptr);
            }
        }
    }

    if (g_on[AutoEnchant])
        tickAutoEnchant(p);

    if (g_on[Nuker])
        tickNuker(p, attackEdge && inGame && lookTile);

    if (g_on[BlockESP] && (m_tick & 1) == 0)
        tickBlockEsp(p);

    if (g_on[Miner])
    {
        const int targetOreId = kOreId[std::clamp(m_option[Miner], 0, 8)];
        const char *stopEs = nullptr;
        const char *stopEn = nullptr;
        if (!m_miner.tick(mc, p, targetOreId, stopEs, stopEn))
        {
            m_state[Miner] = false;
            refreshFlags();
            saveConfig();
            MC_LOG_INFO("miner", "stopped: %s\n", stopEn != nullptr ? stopEn : "(no reason)");
            if (stopEs != nullptr && stopEn != nullptr)
                chat(stopEs, stopEn);
        }
    }

    if (g_on[Notifications] && (m_tick % 10) == 0)
        tickNotifications(p);

    if (g_on[Flood])
    {
        if (++m_floodTimer >= kFloodTicks[std::clamp(m_option[Flood], 0, 2)])
        {
            m_floodTimer = 0;
            p->sendChatMessage("OptiCraft Heritage Edition");
        }
    }
}

void AdminModeMod::tickAutoEnchant(EntityPlayerSP *p)
{
    Minecraft *mc = m_mc;
    ContainerEnchantment *ce = dynamic_cast<ContainerEnchantment *>(p->craftingInventory);
    if (ce == nullptr || dynamic_cast<GuiEnchantment *>(mc->currentScreen) == nullptr || mc->playerController == nullptr)
    {
        m_enchantLast[0] = m_enchantLast[1] = m_enchantLast[2] = -1;
        return;
    }
    if (m_enchantCooldown > 0)
    {
        --m_enchantCooldown;
        return;
    }
    if (ce->tableInventory == nullptr || ce->tableInventory->getStackInSlot(0) == nullptr)
        return;
    if (ce->enchantLevels[0] == m_enchantLast[0] && ce->enchantLevels[1] == m_enchantLast[1] &&
        ce->enchantLevels[2] == m_enchantLast[2])
        return;
    m_enchantLast[0] = ce->enchantLevels[0];
    m_enchantLast[1] = ce->enchantLevels[1];
    m_enchantLast[2] = ce->enchantLevels[2];

    int want = kEnchLevel[std::clamp(m_option[AutoEnchant], 0, 6)];
    if (want == 0)
        want = std::min(p->experienceLevel, 30);
    for (int i = 0; i < 3; ++i)
    {
        if (ce->enchantLevels[i] > 0 && ce->enchantLevels[i] == want &&
            (p->experienceLevel >= want || p->capabilities.isCreativeMode))
        {
            if (ce->enchantItem(p, i))
                mc->playerController->sendEnchantPacket(ce->windowId, i);
            m_enchantCooldown = 10;
            return;
        }
    }
    // None matches: take the item out and put it back for new levels (Nodus does the same).
    mc->playerController->windowClick(ce->windowId, 0, 0, false, p);
    mc->playerController->windowClick(ce->windowId, 0, 0, false, p);
    m_enchantCooldown = 2;
}

void AdminModeMod::tickNuker(EntityPlayerSP *p, bool hitEdge)
{
    Minecraft *mc = m_mc;
    World *w = mc->theWorld;
    PlayerController *pc = mc->playerController;
    if (pc == nullptr)
        return;
    const int mode = m_option[Nuker];
    // On a server, ask it to break the block (start + finish dig), then predict it locally.
    NetClientHandler *net = w->multiplayerWorld ? mc->getSendQueue() : nullptr;
    if (w->multiplayerWorld && net == nullptr)
        return;
    auto nuke = [&](int x, int y, int z) {
        if (net != nullptr)
        {
            net->addToSendQueue(new Packet14BlockDig(0, x, y, z, 1));
            net->addToSendQueue(new Packet14BlockDig(2, x, y, z, 1));
        }
        pc->sendBlockRemoved(x, y, z, 1);
    };
    MovingObjectPosition *mop = mc->objectMouseOver;

    auto breakable = [&](int id) -> bool {
        if (id <= 0 || id == 7 || (id >= 8 && id <= 11))
            return false;
        Block *b = Block::blocksList[id];
        return b != nullptr && b->blockHardness >= 0.0f;
    };

    if (mode == 3)
    {
        if (!hitEdge || mop == nullptr)
            return;
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dz = -1; dz <= 1; ++dz)
                {
                    const int x = mop->blockX + dx, y = mop->blockY + dy, z = mop->blockZ + dz;
                    if (y > 0 && breakable(w->getBlockId(x, y, z)))
                        nuke(x, y, z);
                }
        return;
    }

    if (mode == 0 && m_nukerBlockId == 0)
    {
        // The first block hit chooses what to break.
        if (hitEdge && mop != nullptr)
        {
            m_nukerBlockId = w->getBlockId(mop->blockX, mop->blockY, mop->blockZ);
            if (m_nukerBlockId > 0 && Block::blocksList[m_nukerBlockId] != nullptr)
                chat("Nuker: bloque elegido", "Nuker: block chosen");
        }
        return;
    }

    const int px = (int)std::floor(p->posX);
    const int pz = (int)std::floor(p->posZ);
    const int feetY = (int)std::floor(p->boundingBox->minY);
    const double eyeY = p->boundingBox->minY + 1.62;
    int broken = 0;
    // A few blocks per tick: every break relights and rebuilds a chunk section.
    for (int dy = 4; dy >= 0 && broken < 4; --dy)
        for (int dx = -4; dx <= 4 && broken < 4; ++dx)
            for (int dz = -4; dz <= 4 && broken < 4; ++dz)
            {
                const int x = px + dx, y = feetY + dy, z = pz + dz;
                if (y <= 0 || y > 255)
                    continue;
                const int id = w->getBlockId(x, y, z);
                if (!breakable(id))
                    continue;
                if (mode == 0 && id != m_nukerBlockId)
                    continue;
                if (mode == 1 && Block::blocksList[id]->blockHardness != 0.0f)
                    continue;
                const double ddx = x + 0.5 - p->posX, ddy = y + 0.5 - eyeY, ddz = z + 0.5 - p->posZ;
                if (ddx * ddx + ddy * ddy + ddz * ddz > 25.0)
                    continue;
                nuke(x, y, z);
                ++broken;
            }
}

void AdminModeMod::tickBlockEsp(EntityPlayerSP *p)
{
    World *w = m_mc->theWorld;
    const int target = kOreId[std::clamp(m_option[BlockESP], 0, 8)];
    const int R = 16;
    if (m_scanId != target || m_scanX > R)
    {
        if (m_scanId == target && m_scanX > R)
            m_blockHits.swap(m_blockScan);
        m_blockScan.clear();
        m_scanId = target;
        m_scanX = -R;
        m_scanCX = (int)std::floor(p->posX);
        m_scanCY = (int)std::floor(p->posY);
        m_scanCZ = (int)std::floor(p->posZ);
    }
    // Two x slices (33 x 33 blocks each) every other tick: a full sweep in ~1.7 s.
    for (int n = 0; n < 2 && m_scanX <= R; ++n, ++m_scanX)
    {
        const int x = m_scanCX + m_scanX;
        const int y0 = std::max(1, m_scanCY - R), y1 = std::min(255, m_scanCY + R);
        for (int y = y0; y <= y1; ++y)
            for (int z = m_scanCZ - R; z <= m_scanCZ + R; ++z)
            {
                const int id = w->getBlockId(x, y, z);
                const bool match = espMatches(target, id);
                if (match && m_blockScan.size() < 400)
                    m_blockScan.push_back({x, y, z});
            }
    }
}

void AdminModeMod::tickNotifications(EntityPlayerSP *p)
{
    World *w = m_mc->theWorld;
    std::vector<std::string> now;
    for (EntityPlayer *ep : w->playerEntities)
    {
        if (ep == nullptr || isLocal(ep) || ep == p)
            continue;
        now.push_back(ep->username);
    }
    for (const std::string &n : now)
        if (std::find(m_seenPlayers.begin(), m_seenPlayers.end(), n) == m_seenPlayers.end())
            chat(n + " ha entrado en tu rango de vision.", n + " has entered visual range.");
    for (const std::string &n : m_seenPlayers)
        if (std::find(now.begin(), now.end(), n) == now.end())
            chat(n + " ha salido de tu rango de vision.", n + " has left visual range.");
    m_seenPlayers.swap(now);
}

// --- hooks ------------------------------------------------------------------

void AdminModeMod::onBlockPlaced(int x, int y, int z, int side)
{
    Minecraft *mc = m_mc;
    if (mc == nullptr || mc->theWorld == nullptr)
        return;
    World *w = mc->theWorld;
    const bool mp = w->multiplayerWorld;
    static const int offs[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    int px = x, py = y, pz = z;
    if (side >= 0 && side < 6)
    {
        px += offs[side][0];
        py += offs[side][1];
        pz += offs[side][2];
    }
    int id = w->getBlockId(px, py, pz);
    if (id == 0)
    {
        px = x; py = y; pz = z; // replaced the clicked block (snow, grass)
        id = w->getBlockId(px, py, pz);
    }
    if (id <= 0)
        return;
    const int meta = w->getBlockMetadata(px, py, pz);
    EntityPlayerSP *p = mc->thePlayer;
    auto put = [&](int bx, int by, int bz) {
        if (by <= 0 || by >= 256 || w->getBlockId(bx, by, bz) != 0)
            return;
        if (!mp)
        {
            w->setBlockAndMetadataWithNotify(bx, by, bz, id, meta);
            return;
        }
        // Server: place it for real by clicking a solid neighbour with the block in hand.
        if (p == nullptr || p->inventory == nullptr || mc->playerController == nullptr)
            return;
        ItemStack *hand = p->inventory->getCurrentItem();
        if (hand == nullptr || hand->stackSize <= 0)
            return;
        for (int f = 0; f < 6; ++f)
        {
            const int nx = bx + offs[f][0], ny = by + offs[f][1], nz = bz + offs[f][2];
            if (w->getBlockId(nx, ny, nz) == 0)
                continue;
            // An emptied stack is freed by Minecraft::clickMouse after this hook (same pointer).
            mc->playerController->sendPlaceBlock(p, w, hand, nx, ny, nz, f ^ 1);
            return;
        }
    };
    switch (m_option[Build])
    {
    case 0: // pole: 6 tall
        for (int i = 1; i < 6; ++i)
            put(px, py + i, pz);
        break;
    case 1: // wall 6x6, across the way the player looks
    {
        const bool alongX = p != nullptr && std::fabs(std::sin(p->rotationYaw * 3.14159265f / 180.0f)) < 0.7071f;
        for (int a = 0; a < 6; ++a)
            for (int b = 0; b < 6; ++b)
                put(px + (alongX ? b : 0), py + a, pz + (alongX ? 0 : b));
        break;
    }
    default: // floor 6x6 centred
        for (int a = -3; a < 3; ++a)
            for (int b = -3; b < 3; ++b)
                put(px + a, py, pz + b);
        break;
    }
}

void AdminModeMod::renderWorldOverlay(float pt)
{
    Minecraft *mc = m_mc;
    if (mc == nullptr || mc->theWorld == nullptr || mc->renderViewEntity == nullptr)
        return;
    World *w = mc->theWorld;
    EntityLivingBase *view = mc->renderViewEntity;
    const double vx = interp(view->lastTickPosX, view->posX, pt);
    const double vy = interp(view->lastTickPosY, view->posY, pt);
    const double vz = interp(view->lastTickPosZ, view->posZ, pt);
    Tessellator *t = &Tessellator::instance;

    if (mc->entityRenderer != nullptr)
        mc->entityRenderer->disableLightmap(pt);
    renderDisable(RenderCapability::Texture2D);
    renderDisable(RenderCapability::Lighting);
    renderDisable(RenderCapability::Fog);
    renderDisable(RenderCapability::DepthTest);
    renderDepthMask(false);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderLineWidth(2.0f);

    const int espMode = m_option[ESP];
    const int trMode = m_option[Tracers];
    if (g_on[ESP] || g_on[Tracers])
    {
        // Players blue, mobs red, server donkeys/horses gold (drawn as cows on 1.5.2).
        for (int pass = 0; pass < 3; ++pass)
        {
            const bool players = (pass == 0);
            const bool horses = (pass == 2);
            if (players)
                renderColor4f(0.3f, 0.6f, 1.0f, 0.9f);
            else if (horses)
                renderColor4f(1.0f, 0.8f, 0.1f, 0.95f);
            else
                renderColor4f(1.0f, 0.25f, 0.2f, 0.9f);
            int verts = 0;
            t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
            for (Entity *e : w->loadedEntityList)
            {
                if (e == nullptr || e == view || isLocal(e) || e->isDead || !e->isLiving() || e->isPlayer() != players)
                    continue;
                const bool horse = !players && isServerHorse(e);
                if (horse != horses)
                    continue;
                const bool esp = g_on[ESP] && (espMode == 3 ? horse : (horse || isTarget(nullptr, e, espMode)));
                const bool tr = g_on[Tracers] && isTarget(nullptr, e, trMode);
                if (!esp && !tr)
                    continue;
                const double ex = interp(e->lastTickPosX, e->posX, pt) - e->posX;
                const double ey = interp(e->lastTickPosY, e->posY, pt) - e->posY;
                const double ez = interp(e->lastTickPosZ, e->posZ, pt) - e->posZ;
                const AxisAlignedBB *bb = e->boundingBox;
                const double x0 = bb->minX + ex - vx, y0 = bb->minY + ey - vy, z0 = bb->minZ + ez - vz;
                const double x1 = bb->maxX + ex - vx, y1 = bb->maxY + ey - vy, z1 = bb->maxZ + ez - vz;
                if (x0 * x0 + z0 * z0 > 96.0 * 96.0)
                    continue;
                if (esp)
                {
                    addBoxLines(t, x0, y0, z0, x1, y1, z1);
                    verts += 24;
                }
                if (tr)
                {
                    t->addVertex(0.0, 0.0, 0.0);
                    t->addVertex((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5);
                    verts += 2;
                }
                if (verts > 1500)
                {
                    t->draw();
                    t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
                    verts = 0;
                }
            }
            t->draw();
        }
    }

    if (g_on[ChestFinder])
    {
        renderColor4f(1.0f, 0.75f, 0.1f, 0.9f);
        t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
        int verts = 0;
        for (TileEntity *te : w->loadedTileEntityList)
        {
            bool chest = te != nullptr && dynamic_cast<TileEntityChest *>(te) != nullptr;
#if ADMIN_HAS_ENDER_CHEST
            chest = chest || (te != nullptr && dynamic_cast<TileEntityEnderChest *>(te) != nullptr);
#endif
            if (!chest)
                continue;
            const double x0 = te->xCoord - vx, y0 = te->yCoord - vy, z0 = te->zCoord - vz;
            if (x0 * x0 + z0 * z0 > 64.0 * 64.0)
                continue;
            addBoxLines(t, x0 + 0.0625, y0, z0 + 0.0625, x0 + 0.9375, y0 + 0.875, z0 + 0.9375);
            verts += 24;
            if (verts > 1500)
            {
                t->draw();
                t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
                verts = 0;
            }
        }
        // Mineshaft loot lives in chest minecarts since Java 1.5 (audit 187 #15), which are
        // entities, not tile entities: mark any minecart that carries an inventory too.
        for (Entity *e : w->loadedEntityList)
        {
            EntityMinecart *cart = dynamic_cast<EntityMinecart *>(e);
            if (cart == nullptr || cart->isDead || cart->getSizeInventory() <= 0 || cart->boundingBox == nullptr)
                continue;
            const AxisAlignedBB *bb = cart->boundingBox;
            const double cx = cart->posX - vx, cz = cart->posZ - vz;
            if (cx * cx + cz * cz > 64.0 * 64.0)
                continue;
            addBoxLines(t, bb->minX - vx, bb->minY - vy, bb->minZ - vz, bb->maxX - vx, bb->maxY - vy, bb->maxZ - vz);
            verts += 24;
            if (verts > 1500)
            {
                t->draw();
                t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
                verts = 0;
            }
        }
        t->draw();
    }

    if (g_on[BlockESP] && !m_blockHits.empty())
    {
        renderColor4f(0.2f, 1.0f, 1.0f, 0.9f);
        t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
        int verts = 0;
        for (const BlockPos &b : m_blockHits)
        {
            const double x0 = b.x - vx, y0 = b.y - vy, z0 = b.z - vz;
            addBoxLines(t, x0, y0, z0, x0 + 1.0, y0 + 1.0, z0 + 1.0);
            verts += 24;
            if (verts > 1500)
            {
                t->draw();
                t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
                verts = 0;
            }
        }
        t->draw();
    }

    if (g_on[Miner])
        m_miner.renderOverlay(mc, pt);

    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Blend);
    renderDepthMask(true);
    renderEnable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Fog);
    renderEnable(RenderCapability::Texture2D);
    if (mc->entityRenderer != nullptr)
        mc->entityRenderer->enableLightmap(pt);
}

// --- HUD ----------------------------------------------------------------------

void AdminModeMod::applyMinerMovement(EntityPlayerSP *p, MovementInput *input)
{
    m_miner.applyMovement(p, input);
}

void AdminModeMod::onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick)
{
    (void)gui;
    (void)partialTick;
    Minecraft *mc = m_mc;
    if (mc == nullptr || mc->fontRenderer == nullptr || mc->theWorld == nullptr || Minecraft::isDebugInfoEnabled())
        return;
    if (!m_allowed)
        return;
    if (!g_any)
        return;
    // Nodus "Enabled Mods" list, right-aligned in the top right corner: on the
    // left it sat on top of the FPS counter and the coordinates (user
    // 02-12-2026). Consoles keep a TV-overscan margin like the rest of the HUD.
#if PLATFORM_PS2 || PLATFORM_XBOX || PLATFORM_WII
    const int marginX = std::max<int>(4, (int)screenWidth * 5 / 100);
    int y = std::max<int>(2, (int)screenHeight * 5 / 100);
#else
    const int marginX = 2;
    int y = 2;
#endif
    int shown = 0;
    for (int i = 0; i < COUNT && shown < 16; ++i)
    {
        if (!g_on[i])
            continue;
        const std::string name = moduleName(i);
        const int x = (int)screenWidth - marginX - mc->fontRenderer->getStringWidth(name);
        mc->fontRenderer->drawStringWithShadow(name, x, y, 0x55FF55);
        y += 9;
        ++shown;
    }
}



// NoFall "water bucket": the packet trick cannot beat a server that checks falls itself, so
// (like SalHack's Bucket mode) when falling fast with ground 1-4 blocks below, look down and
// use a water bucket from the hotbar; once on the ground, scoop the water back.
void AdminModeMod::tickNoFallBucket(EntityPlayerSP *p)
{
    Minecraft *mc = m_mc;
    if (mc == nullptr || p == nullptr || p->inventory == nullptr || mc->theWorld == nullptr ||
        mc->playerController == nullptr || p->capabilities.isCreativeMode)
        return;
    World *w = mc->theWorld;
    auto findItem = [&](int id) -> int {
        for (int i = 0; i < 9; ++i)
        {
            ItemStack *s = p->inventory->mainInventory[i];
            if (s != nullptr && s->stackSize > 0 && s->itemID == id)
                return i;
        }
        return -1;
    };
    if (m_bucketWait > 0)
        --m_bucketWait;
    switch (m_bucketStage)
    {
    case 0:
    {
        if (p->onGround || p->isInWater() || p->motionY > -0.6) // only real, fast falls
            return;
        const int bx = MathHelper::floor_double(p->posX);
        const int bz = MathHelper::floor_double(p->posZ);
        const int by = MathHelper::floor_double(p->boundingBox->minY);
        int groundDy = -1;
        for (int dy = 1; dy <= 4; ++dy)
        {
            const int id = w->getBlockId(bx, by - dy, bz);
            if (id == 8 || id == 9)
                return; // already falling into water
            if (id > 0 && Block::blocksList[id] != nullptr && Block::blocksList[id]->blockMaterial != nullptr &&
                Block::blocksList[id]->blockMaterial->isSolid())
            {
                groundDy = dy;
                break;
            }
        }
        if (groundDy < 0)
            return;
        m_bucketSlot = findItem(326); // water bucket
        if (m_bucketSlot < 0)
            return;
        m_bucketPrevSlot = p->inventory->currentItem;
        p->inventory->currentItem = m_bucketSlot;
        p->rotationPitch = 90.0f;     // the look reaches the server first, the use goes next tick
        m_bucketStage = 1;
        return;
    }
    case 1:
    {
        p->rotationPitch = 90.0f;
        ItemStack *s = p->inventory->mainInventory[m_bucketSlot];
        if (s != nullptr && s->itemID == 326)
        {
            mc->playerController->sendUseItem(p, w, s);
            MC_LOG_INFO("admin", "nofall bucket: water placed (motionY=%.2f)\n", p->motionY);
        }
        m_bucketStage = 2;
        m_bucketWait = 60;
        return;
    }
    case 2:
    {
        if (!p->onGround && !p->isInWater() && m_bucketWait > 0)
            return;
        // Landed (or gave up): scoop the water back with the now empty bucket, then restore.
        p->rotationPitch = 90.0f;
        ItemStack *s = p->inventory->mainInventory[m_bucketSlot];
        if (s != nullptr && s->itemID == 325)
            mc->playerController->sendUseItem(p, w, s);
        if (m_bucketPrevSlot >= 0)
            p->inventory->currentItem = m_bucketPrevSlot;
        m_bucketStage = 0;
        m_bucketSlot = m_bucketPrevSlot = -1;
        return;
    }
    default:
        m_bucketStage = 0;
        return;
    }
}

// --- Wurst 7.58 combat/movement (17-12) ----------------------------------------
// Ported from the decompiled Wurst (mcp-diff/wurst-758): the server's anti-cheat flagged
// the Nodus Forcefield (everyone hit in the same tick, every 5 ticks, camera snapped).

namespace
{
double gaussian()
{
    // Box-Muller: Wurst AttackSpeedSliderSetting uses Random.nextGaussian().
    double u1 = (std::rand() + 1.0) / (RAND_MAX + 2.0);
    double u2 = (std::rand() + 1.0) / (RAND_MAX + 2.0);
    return std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2);
}

double wrapDeg(double a)
{
    a = std::fmod(a, 360.0);
    if (a >= 180.0)
        a -= 360.0;
    if (a < -180.0)
        a += 360.0;
    return a;
}

void lookAngles(const EntityPlayerSP *p, double x, double y, double z, float &yaw, float &pitch)
{
    const double dx = x - p->posX, dz = z - p->posZ;
    const double dy = y - (p->boundingBox->minY + 1.62);
    yaw = (float)(std::atan2(dz, dx) * 180.0 / 3.141592653589793) - 90.0f;
    pitch = (float)(-std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 180.0 / 3.141592653589793);
}

bool replaceableAt(World *w, int x, int y, int z)
{
    const int id = w->getBlockId(x, y, z);
    if (id == 0)
        return true;
    Block *b = Block::blocksList[id];
    return b == nullptr || b->blockMaterial->isLiquid();
}
} // namespace

void AdminModeMod::resetAuraTimer(int idx)
{
    // 1.6.4 has no attack cooldown, so Wurst's "auto" speed has nothing to read: ~7 hits
    // a second (human clicking) with Wurst's default +-100 ms gaussian on every hit.
    int ms = 1000 / 7 + (int)(gaussian() * 100.0);
    m_auraTimerMs[idx] = std::max(ms, 50);
}

double AdminModeMod::auraRange() const
{
    // Wurst Killaura default range is 5; without Reach stay at what vanilla allows.
    return g_on[Reach] ? kReachF[std::clamp(m_option[Reach], 0, 2)] : 4.25;
}

float AdminModeMod::reachDistance() const
{
    return kReachF[std::clamp(m_option[Reach], 0, 2)];
}

void AdminModeMod::lookAt(int idx, EntityPlayerSP *p, double x, double y, double z)
{
    lookAngles(p, x, y, z, m_fakeYaw[idx], m_fakePitch[idx]);
    // Keep the yaw close to the real one so the packet does not show a 360 spin.
    m_fakeYaw[idx] = p->rotationYaw + (float)wrapDeg(m_fakeYaw[idx] - p->rotationYaw);
    m_fakeRot[idx] = true;
}

bool AdminModeMod::fakeRotation(const Entity *p, float &yaw, float &pitch)
{
    const int idx = (p == g_local[1]) ? 1 : 0;
    if (!m_fakeRot[idx])
        return false;
    // One packet only: the next one sends the real look back (Wurst PostMotion).
    m_fakeRot[idx] = false;
    yaw = m_fakeYaw[idx];
    pitch = m_fakePitch[idx];
    return true;
}

void AdminModeMod::postMotion(EntityPlayerSP *p)
{
    const int idx = (p == g_local[1]) ? 1 : 0;
    if (m_pendingHitId[idx] >= 0)
    {
        Entity *t = m_mc->theWorld != nullptr ? m_mc->theWorld->getEntityByID(m_pendingHitId[idx]) : nullptr;
        m_pendingHitId[idx] = -1;
        const double r = auraRange() + 0.5;
        if (t != nullptr && !t->isDead && p->getDistanceSqToEntity(t) <= r * r)
            attack(p, t);
    }
    if (m_pendingPlace[idx])
    {
        m_pendingPlace[idx] = false;
        InventoryPlayer *inv = p->inventory;
        if (inv != nullptr && m_mc->playerController != nullptr && m_placeSlot[idx] >= 0)
        {
            inv->currentItem = m_placeSlot[idx];
            ItemStack *s = inv->mainInventory[m_placeSlot[idx]];
            if (s != nullptr)
            {
                AdminHooks::g_placeHitSet = true;
                AdminHooks::g_placeHit[0] = m_placeHit[idx][0];
                AdminHooks::g_placeHit[1] = m_placeHit[idx][1];
                AdminHooks::g_placeHit[2] = m_placeHit[idx][2];
                if (m_mc->playerController->sendPlaceBlock(p, m_mc->theWorld, s, m_placeX[idx], m_placeY[idx],
                                                           m_placeZ[idx], m_placeSide[idx]))
                {
                    if (!g_on[NoSwing])
                        p->swingItem();
                }
                AdminHooks::g_placeHitSet = false;
                if (s->stackSize <= 0)
                {
                    delete inv->mainInventory[m_placeSlot[idx]];
                    inv->mainInventory[m_placeSlot[idx]] = nullptr;
                }
            }
            // Wurst ScaffoldWalk puts the old slot back right after.
            inv->currentItem = m_placePrevSlot[idx];
        }
    }
}

bool AdminModeMod::noFallStatusPacket(EntityPlayerSP *p)
{
    const int idx = (p == g_local[1]) ? 1 : 0;
    // The client fallDistance is zeroed every tick by tickPlayer (NoFall/Fly), so measure
    // the drop here. Bucket mode handles the landing itself.
    if (p->onGround || p->isInWater() || p->capabilities.disableDamage ||
        (g_on[NoFall] && m_option[NoFall] == 1 && !g_on[Fly]))
    {
        m_fallAcc[idx] = 0.0;
        m_fallLastY[idx] = p->posY;
        return false;
    }
    if (p->posY < m_fallLastY[idx])
        m_fallAcc[idx] += m_fallLastY[idx] - p->posY;
    m_fallLastY[idx] = p->posY;
    // Wurst NoFall: only once the fall would hurt, not on every packet. The server calls
    // fall(distance) on this status, which hurts from 3 blocks: send it before the drop
    // since the last one plus the next tick's could reach that (only beyond ~80-block
    // falls does a single tick drop more than 3 and still cost a little).
    if (m_fallAcc[idx] + std::max(0.0, -p->motionY) > 2.5)
    {
        m_fallAcc[idx] = 0.0;
        return true;
    }
    return false;
}

void AdminModeMod::tickKillaura(EntityPlayerSP *p, int idx)
{
    // Wurst pauses while a screen is open: hitting with a chest open is a dead giveaway.
    GuiScreen *screen = idx == 0 ? m_mc->player1Screen() : m_mc->player2Screen();
    if (screen != nullptr)
        return;
    if (m_auraTimerMs[idx] > 0)
        m_auraTimerMs[idx] -= 50;
    if (m_auraTimerMs[idx] > 0)
        return;

    // One target per hit: the one closest to the crosshair (Wurst priority by angle).
    const double range = auraRange();
    EntityLivingBase *best = nullptr;
    double bestAngle = 1e9;
    for (Entity *e : m_mc->theWorld->loadedEntityList)
    {
        if (!isTarget(p, e, m_option[Forcefield]) || p->getDistanceSqToEntity(e) > range * range)
            continue;
        EntityLivingBase *l = static_cast<EntityLivingBase *>(e);
        if (!p->canEntityBeSeen(l))
            continue;
        float y, pi;
        lookAngles(p, e->posX, e->boundingBox->minY + (e->boundingBox->maxY - e->boundingBox->minY) * 0.5, e->posZ, y, pi);
        const double a = std::fabs(wrapDeg(y - p->rotationYaw)) + std::fabs(pi - p->rotationPitch);
        if (a < bestAngle)
        {
            bestAngle = a;
            best = l;
        }
    }
    if (best == nullptr)
        return;
    lookAt(idx, p, best->posX, best->boundingBox->minY + (best->boundingBox->maxY - best->boundingBox->minY) * 0.5,
           best->posZ);
    m_pendingHitId[idx] = best->entityId;
    resetAuraTimer(idx);
}

void AdminModeMod::tickTriggerBot(EntityPlayerSP *p, int idx)
{
    // The mouse-over of player 2 is only swapped in inside its context: player 1 only.
    if (idx != 0 || m_mc->inPlayer2Context() || m_mc->player1Screen() != nullptr)
        return;
    if (m_auraTimerMs[idx] > 0)
        m_auraTimerMs[idx] -= 50;
    if (m_auraTimerMs[idx] > 0)
        return;
    MovingObjectPosition *mop = m_mc->objectMouseOver;
    if (mop == nullptr || mop->typeOfHit != EnumMovingObjectType::ENTITY || mop->entityHit == nullptr)
        return;
    if (!isTarget(p, mop->entityHit, m_option[TriggerBot]))
        return;
    // Real look already on the target: hit after the movement packet like Killaura.
    m_pendingHitId[idx] = mop->entityHit->entityId;
    resetAuraTimer(idx);
}

void AdminModeMod::tickFly(EntityPlayerSP *p, int idx)
{
    if (m_option[Fly] == 0)
        p->capabilities.allowFlying = true;
    else
    {
        // Wurst FlightHack: no abilities, the hack moves the player itself.
        p->capabilities.isFlying = false;
        const MovementInput *in = p->movementInput;
        const float fwd = in != nullptr ? in->moveForward : 0.0f;
        const float str = in != nullptr ? in->moveStrafe : 0.0f;
        // Sprinting on the ground is ~0.28 blocks/tick; a server speed check allows a bit
        // more for jumps, so the safe mode flies at 0.26 and climbs slower than a jump.
        const double hSpeed = kFlySpeed[std::clamp(m_option[Fly], 1, 5)];
        const double vSpeed = std::min(0.4, hSpeed * 0.75);
        double mx = 0.0, mz = 0.0;
        const double len = std::sqrt((double)fwd * fwd + (double)str * str);
        if (len > 0.01)
        {
            const double f = fwd / len * hSpeed, s = str / len * hSpeed;
            const double yaw = p->rotationYaw * 3.141592653589793 / 180.0;
            mx = s * std::cos(yaw) - f * std::sin(yaw);
            mz = f * std::cos(yaw) + s * std::sin(yaw);
        }
        p->motionX = mx;
        p->motionZ = mz;
        p->motionY = 0.0;
        if (in != nullptr && in->jump)
            p->motionY += vSpeed;
        if (in != nullptr && in->sneak)
            p->motionY -= vSpeed;
    }

    if (!m_mc->theWorld->multiplayerWorld)
        return;
    if (g_on[AntiKick] && m_option[AntiKick] != 2)
    {
        tickAntiKick(p, idx);
        return;
    }
    // Wurst anti-kick (default, and AntiKick "Wurst"): the vanilla server kicks after 80
    // ticks floating unless it sees a fall. Every 70 ticks drop 0.035, back up after.
    int &tc = m_flyKickTick[idx];
    if (tc > 71)
        tc = 0;
    if (tc == 0)
    {
        if (p->motionY <= -0.035)
            tc = 2;
        else
            p->motionY = -0.035;
    }
    else if (tc == 1)
        p->motionY = 0.035;
    ++tc;
}

void AdminModeMod::tickSpeed(EntityPlayerSP *p)
{
    if (m_option[Speed] == 1)
    {
        tickStrafe(p);
        return;
    }
    // Wurst SpeedHack: a boosted hop every time the feet touch the ground.
    const MovementInput *in = p->movementInput;
    if (in == nullptr || p->isSneaking() || (in->moveForward == 0.0f && in->moveStrafe == 0.0f))
        return;
    if (in->moveForward > 0.0f && !p->isCollidedHorizontally)
        p->setSprinting(true);
    if (!p->onGround)
        return;
    p->motionX *= 1.8;
    p->motionY += 0.1;
    p->motionZ *= 1.8;
    const double v = std::sqrt(p->motionX * p->motionX + p->motionZ * p->motionZ);
    if (v > 0.66)
    {
        p->motionX = p->motionX / v * 0.66;
        p->motionZ = p->motionZ / v * 0.66;
    }
}

void AdminModeMod::tickScaffold(EntityPlayerSP *p, int idx)
{
    if (m_pendingPlace[idx] || m_mc->player1Screen() != nullptr || p->inventory == nullptr)
        return;
    World *w = m_mc->theWorld;
    const int x = (int)std::floor(p->posX), y = (int)std::floor(p->boundingBox->minY) - 1, z = (int)std::floor(p->posZ);
    if (!replaceableAt(w, x, y, z))
        return;
    int slot = -1;
    for (int i = 0; i < 9; ++i)
    {
        ItemStack *s = p->inventory->mainInventory[i];
        if (s != nullptr && s->stackSize > 0 && dynamic_cast<ItemBlock *>(s->getItem()) != nullptr)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return;
    // Neighbour to click against and the face of it that points at the empty block.
    static const int kN[5][4] = {{0, -1, 0, 1}, {0, 0, -1, 3}, {0, 0, 1, 2}, {-1, 0, 0, 5}, {1, 0, 0, 4}};
    static const float kHit[6][3] = {{0.5f, 0.0f, 0.5f}, {0.5f, 1.0f, 0.5f}, {0.5f, 0.5f, 0.0f},
                                     {0.5f, 0.5f, 1.0f}, {0.0f, 0.5f, 0.5f}, {1.0f, 0.5f, 0.5f}};
    for (const auto &n : kN)
    {
        const int nx = x + n[0], ny = y + n[1], nz = z + n[2];
        if (replaceableAt(w, nx, ny, nz))
            continue;
        const int side = n[3];
        m_placeX[idx] = nx;
        m_placeY[idx] = ny;
        m_placeZ[idx] = nz;
        m_placeSide[idx] = side;
        for (int k = 0; k < 3; ++k)
            m_placeHit[idx][k] = kHit[side][k];
        m_placeSlot[idx] = slot;
        m_placePrevSlot[idx] = p->inventory->currentItem;
        lookAt(idx, p, nx + kHit[side][0], ny + kHit[side][1], nz + kHit[side][2]);
        m_pendingPlace[idx] = true;
        return;
    }
}

void AdminModeMod::tickAutoArmor(EntityPlayerSP *p)
{
    // Wurst AutoArmor: 2-tick delay between swaps, never with a container open (the
    // inventory window 0 is only valid then).
    if (m_armorCooldown > 0)
    {
        --m_armorCooldown;
        return;
    }
    if (m_mc->player1Screen() != nullptr || p->inventory == nullptr || p->inventorySlots == nullptr ||
        m_mc->playerController == nullptr)
        return;
    InventoryPlayer *inv = p->inventory;
    const int win = p->inventorySlots->windowId;
    for (int type = 0; type < 4; ++type)
    {
        // armorInventory[3] is the helmet (armorType 0); window slots 5..8 helmet..boots.
        ItemStack *worn = inv->armorInventory[3 - type];
        int wornValue = -1;
        if (worn != nullptr)
            if (ItemArmor *a = dynamic_cast<ItemArmor *>(worn->getItem()))
                wornValue = a->damageReduceAmount;
        int best = -1, bestValue = wornValue;
        for (int i = 0; i < 36; ++i)
        {
            ItemStack *s = inv->mainInventory[i];
            ItemArmor *a = s != nullptr ? dynamic_cast<ItemArmor *>(s->getItem()) : nullptr;
            if (a != nullptr && a->armorType == type && a->damageReduceAmount > bestValue)
            {
                bestValue = a->damageReduceAmount;
                best = i;
            }
        }
        if (best < 0)
            continue;
        const int from = best < 9 ? 36 + best : best;
        const int armorSlot = 5 + type;
        if (worn == nullptr)
            m_mc->playerController->windowClick(win, from, 0, true, p);
        else
        {
            // Pick up, swap with the worn piece, drop the old one where the new one was.
            m_mc->playerController->windowClick(win, from, 0, false, p);
            m_mc->playerController->windowClick(win, armorSlot, 0, false, p);
            m_mc->playerController->windowClick(win, from, 0, false, p);
        }
        m_armorCooldown = 2;
        return;
    }
}

void AdminModeMod::tickStrafe(EntityPlayerSP *p)
{
    // Meteor Speed "Strafe": NoCheatPlus predicts air speed decaying from the take-off
    // speed, so every hop starts at ~1.6x walk speed and then loses speed like vanilla air
    // friction (distance/159 per tick), capped at 0.43/0.44 ("speed-limit" on).
    const int idx = (p == g_local[1]) ? 1 : 0;
    const MovementInput *in = p->movementInput;
    const bool moving = in != nullptr && (in->moveForward != 0.0f || in->moveStrafe != 0.0f);
    int &stage = m_strafeStage[idx];
    double &speed = m_strafeSpeed[idx];
    const double base = 0.2873;
    const double dx = p->posX - p->prevPosX, dz = p->posZ - p->prevPosZ;
    const double distance = std::sqrt(dx * dx + dz * dz);
    if (!moving || p->isSneaking() || p->isInWater() || p->handleLavaMovement())
    {
        stage = 0;
        speed = base;
        return;
    }
    switch (stage)
    {
    case 0:
        stage = 1;
        speed = 1.18 * base - 0.01;
        break;
    case 1:
        if (p->onGround)
        {
            p->motionY = 0.40123128;
            speed *= 1.6;
            stage = 2;
        }
        break;
    case 2:
        speed = distance - 0.76 * (distance - base);
        stage = 3;
        break;
    default:
        if (p->isCollidedVertically || p->onGround)
            stage = 0;
        speed = distance - distance / 159.0;
        break;
    }
    speed = std::max(speed, base);
    speed = std::min(speed, (m_tick % 50) > 25 ? 0.44 : 0.43);

    // Direction from the stick like Meteor transformStrafe: 8 directions relative to yaw.
    const float fwd = in->moveForward > 0.0f ? 1.0f : (in->moveForward < 0.0f ? -1.0f : 0.0f);
    const float side = in->moveStrafe > 0.0f ? 1.0f : (in->moveStrafe < 0.0f ? -1.0f : 0.0f);
    float yaw = p->rotationYaw;
    float strafe = 90.0f * side;
    if (fwd != 0.0f)
        strafe *= fwd * 0.5f;
    yaw -= strafe;
    if (fwd < 0.0f)
        yaw -= 180.0f;
    const double r = yaw * 3.141592653589793 / 180.0;
    p->motionX = -std::sin(r) * speed;
    p->motionZ = std::cos(r) * speed;
}

double AdminModeMod::antiKickPacketY(EntityPlayerSP *p, bool &forcePosition)
{
    // Meteor Flight AntiKickMode.Packet: every 20 ticks the movement packet reports the
    // player 0.0313 lower (just over the server's 0.03125 floating threshold) without
    // moving them; the next packet goes back to the real height.
    if (m_option[AntiKick] != 0 || p->onGround || m_mc->theWorld == nullptr || !m_mc->theWorld->multiplayerWorld)
        return 0.0;
    const int idx = (p == g_local[1]) ? 1 : 0;
    if (m_akPacketStep[idx] == 1)
    {
        m_akPacketStep[idx] = 0;
        forcePosition = true;
        return 0.0;
    }
    if (--m_akDelay[idx] > 0)
        return 0.0;
    m_akDelay[idx] = 20;
    if (p->motionY <= -0.0313)
        return 0.0; // already dropping enough for the server
    m_akPacketStep[idx] = 1;
    forcePosition = true;
    return -0.0313;
}

void AdminModeMod::tickAntiKick(EntityPlayerSP *p, int idx)
{
    const int mode = m_option[AntiKick];
    if (m_akRestoreFlying[idx])
    {
        p->capabilities.isFlying = true;
        m_akRestoreFlying[idx] = false;
    }

    if (mode == 3)
    {
        // Wurst CreativeFlight: down, up, then stop, every 70 ticks.
        int &tc = m_flyKickTick[idx];
        if (tc > 72)
            tc = 0;
        if (tc == 0)
        {
            if (p->motionY <= -0.035)
                tc = 3;
            else
                p->motionY = -0.035;
        }
        else if (tc == 1)
            p->motionY = 0.035;
        else if (tc == 2)
            p->motionY = 0.0;
        ++tc;
        return;
    }

    // Meteor Flight.onPreTick: hovering perfectly still with the same look sends nothing
    // the server can count as activity; nudge the look by 1 degree in the packet only.
    const double v = std::sqrt(p->motionX * p->motionX + p->motionY * p->motionY + p->motionZ * p->motionZ);
    if (!p->onGround && v < 0.003 && p->rotationYaw == m_akLastYaw[idx] && !m_fakeRot[idx])
    {
        m_fakeYaw[idx] = p->rotationYaw + (m_akFlip[idx] ? 1.0f : -1.0f);
        m_fakePitch[idx] = p->rotationPitch;
        m_fakeRot[idx] = true;
        m_akFlip[idx] = !m_akFlip[idx];
    }
    m_akLastYaw[idx] = p->rotationYaw;

    if (mode == 1 && --m_akDelay[idx] <= 0)
    {
        // Meteor AntiKickMode.Normal: drop out of flight for one tick every 20.
        m_akDelay[idx] = 20;
        if (p->capabilities.isFlying)
        {
            p->capabilities.isFlying = false;
            m_akRestoreFlying[idx] = true;
        }
        else
            p->motionY = -0.08; // Wurst fly modes: one tick of vanilla gravity
    }
    // mode 0 (packet) runs from EntityClientPlayerMP through antiKickPacketY.
}
