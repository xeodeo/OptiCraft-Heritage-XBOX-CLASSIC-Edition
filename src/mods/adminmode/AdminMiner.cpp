#include "mods/adminmode/AdminMiner.h"

#include "Minecraft.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/EntityItem.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/EnumMovingObjectType.h"
#include "net/minecraft/src/ExtendedBlockStorage.h"
#include "net/minecraft/src/FoodStats.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/ItemFood.h"
#include "net/minecraft/src/KeyBinding.h"
#include "net/minecraft/src/Material.h"
#include "net/minecraft/src/MovementInput.h"
#include "net/minecraft/src/MovingObjectPosition.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/Tessellator.h"
#include "net/minecraft/src/World.h"

#if PLATFORM_XBOX
#include "xbox/input/XboxPad.h"
#elif PLATFORM_PS2
#include "ps2/input/Ps2PadState.h"
#elif !PLATFORM_WII
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
constexpr int kScanRadius = 32;
constexpr int kScanTotalSlices = kScanRadius * 2 + 1; // 65
constexpr int kNodesPerTick = 180;
constexpr double kPi = 3.14159265358979323846;

bool minerMatchesTarget(int target, int id)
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

int idealYForOre(int target)
{
    switch (target)
    {
    case 56:  return 11; // diamond
    case 73:  return 11; // redstone
    case 14:  return 16; // gold
    case 21:  return 16; // lapis
    case 129: return 16; // emerald
    case 15:  return 34; // iron
    case 16:  return 48; // coal
    case 52:  return 28; // spawner
    default:  return 32;
    }
}

float wrapDeg180(float a)
{
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

// Center-out slice order: 0, 1, -1, 2, -2, ..., R, -R
int sliceOffsetFromStep(int step)
{
    if (step == 0)
        return 0;
    const int k = (step + 1) / 2;
    return (step & 1) ? k : -k;
}

float heuristicCost(int x, int y, int z, int gx, int gy, int gz)
{
    const int dx = std::abs(gx - x);
    const int dz = std::abs(gz - z);
    const int dy = std::abs(gy - y);
    // Staircase descent/ascent costs more per vertical block than flat walking.
    return (float)(dx + dz) * 1.15f + (float)dy * 2.1f;
}
} // namespace

AdminMiner::AdminMiner()
    : m_scanStep(0)
    , m_scanCX(0), m_scanCY(0), m_scanCZ(0)
    , m_scanTargetId(-1)
    , m_scanCompleted(false)
    , m_stepIdx(0)
    , m_hasGoal(false)
    , m_goalX(0), m_goalY(0), m_goalZ(0)
    , m_goalIsOre(false)
    , m_exploreDir(0)
    , m_exploreDist(0)
    , m_collectingDrop(false)
    , m_collectTicks(0)
    , m_dropX(0.0), m_dropY(0.0), m_dropZ(0.0)
    , m_tick(0)
    , m_stepStuckTicks(0)
    , m_lastStepIdx(-1)
    , m_minedCount(0)
    , m_forcingAttack(false)
    , m_padArmed(false)
    , m_armDelay(0)
    , m_startFreeKb(-1)
    , m_activePlayer(nullptr)
    , m_simForward(0.0f)
    , m_simStrafe(0.0f)
    , m_simJump(false)
    , m_simSneak(false)
{
}

AdminMiner::~AdminMiner() = default;

void AdminMiner::reset(Minecraft *mc)
{
    if (m_activePlayer != nullptr)
    {
        MC_LOG_INFO("miner", "stop mined=%d freeKB=%ld (start=%ld)\n",
                    m_minedCount, platformHeapFreeKb(), m_startFreeKb);
    }
    releaseInputs(mc);
    m_activePlayer = nullptr;
    m_scratch.reset();
    std::vector<BlockPos>().swap(m_oreHits);
    std::vector<BlockPos>().swap(m_oreScan);
    std::vector<PathStep>().swap(m_path);
    std::vector<BlacklistEntry>().swap(m_blacklist);
    m_scanStep = 0;
    m_scanTargetId = -1;
    m_scanCompleted = false;
    m_stepIdx = 0;
    m_hasGoal = false;
    m_goalIsOre = false;
    m_collectingDrop = false;
    m_collectTicks = 0;
    m_stepStuckTicks = 0;
    m_lastStepIdx = -1;
    m_minedCount = 0;
    m_padArmed = false;
    m_armDelay = 12;
    m_startFreeKb = -1;
}

void AdminMiner::onWorldChanged(Minecraft *mc)
{
    reset(mc);
}

void AdminMiner::releaseInputs(Minecraft *mc)
{
    m_simForward = 0.0f;
    m_simStrafe = 0.0f;
    m_simJump = false;
    m_simSneak = false;
    setAttackPressed(mc, false);
}

void AdminMiner::setAttackPressed(Minecraft *mc, bool pressed)
{
    if (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->keyBindAttack == nullptr)
    {
        m_forcingAttack = false;
        return;
    }
    if (pressed)
    {
        mc->gameSettings->keyBindAttack->pressed = true;
        m_forcingAttack = true;
    }
    else if (m_forcingAttack)
    {
        mc->gameSettings->keyBindAttack->pressed = false;
        m_forcingAttack = false;
    }
}

bool AdminMiner::isActiveFor(const EntityPlayerSP *p) const
{
    return p != nullptr && p == m_activePlayer;
}

void AdminMiner::applyMovement(EntityPlayerSP *p, MovementInput *input) const
{
    if (p == nullptr || input == nullptr || p != m_activePlayer)
        return;
    input->moveForward = m_simForward;
    input->moveStrafe = m_simStrafe;
    input->jump = m_simJump;
    input->sneak = m_simSneak;
}

int AdminMiner::blockIdLoaded(World *w, int x, int y, int z)
{
    if (w == nullptr || y < 0 || y >= 256 ||
        x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
        return 0;
    Chunk *c = w->getChunkIfExists(x >> 4, z >> 4);
    if (c == nullptr)
        return 0;
    return c->getBlockID(x & 15, y, z & 15);
}

bool AdminMiner::isLiquidId(int id)
{
    return id == 8 || id == 9 || id == 10 || id == 11;
}

bool AdminMiner::touchesLiquid(World *w, int x, int y, int z)
{
    static const int offs[6][3] = {
        {1, 0, 0}, {-1, 0, 0},
        {0, 1, 0}, {0, -1, 0},
        {0, 0, 1}, {0, 0, -1}
    };
    for (int i = 0; i < 6; ++i)
    {
        const int id = blockIdLoaded(w, x + offs[i][0], y + offs[i][1], z + offs[i][2]);
        if (isLiquidId(id))
            return true;
    }
    return false;
}

bool AdminMiner::canWalkThrough(World *w, int x, int y, int z)
{
    if (y <= 0 || y >= 255)
        return false;
    const int id = blockIdLoaded(w, x, y, z);
    if (id == 0 || id == 8 || id == 9) // air or water (swimming); lava never
        return true;
    if (isLiquidId(id) || id == 51 || id == 30 || id == 81 || id == 90 || id == 119 || id == 120)
        return false;
    Block *b = (id > 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
    if (b == nullptr || b->blockMaterial == nullptr)
        return true;
    return !b->blockMaterial->blocksMovement();
}

bool AdminMiner::canStandOn(World *w, int x, int y, int z)
{
    if (y <= 1 || y >= 255)
        return false;
    const int id = blockIdLoaded(w, x, y - 1, z);
    // Swimming: a water cell is a valid place to be, so a plan can start from it.
    const int here = blockIdLoaded(w, x, y, z);
    if (here == 8 || here == 9)
        return true;
    if (id <= 0 || isLiquidId(id))
        return false;
    // Avoid standing on fences, walls, cactus, fire, ladders, vines.
    if (id == 51 || id == 81 || id == 85 || id == 113 || id == 139 || id == 65 || id == 106)
        return false;
    Block *b = (id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
    if (b == nullptr || b->blockMaterial == nullptr)
        return false;
    return b->blockMaterial->blocksMovement();
}

int AdminMiner::findBestToolSlot(EntityPlayerSP *p, Block *b, bool &hasAnyValid) const
{
    hasAnyValid = false;
    if (p == nullptr || p->inventory == nullptr || b == nullptr)
        return -1;

    InventoryPlayer *inv = p->inventory;
    const bool harvestableByHand = (b->blockMaterial != nullptr && b->blockMaterial->getIsHarvestable());
    if (p->capabilities.isCreativeMode || harvestableByHand)
        hasAnyValid = true;

    int bestHotbar = -1;
    float bestHotbarSpeed = 1.0f;
    int bestBackpack = -1;
    float bestBackpackSpeed = 1.0f;

    for (int i = 0; i < 36; ++i)
    {
        ItemStack *s = inv->mainInventory[i];
        if (s == nullptr || !s->isValid())
            continue;
        const bool canHarvest = harvestableByHand || s->canHarvestBlock(b);
        if (!canHarvest)
            continue;
        // itemSaver: keep a nearly broken tool (< 8 uses) out unless nothing else is left.
        if (s->isItemStackDamageable() && s->getMaxDamage() - s->getItemDamage() < 8)
        {
            hasAnyValid = true;
            continue;
        }
        hasAnyValid = true;
        // Cheapest tool that does the job first (user 26-11): among the effective tools
        // (speed > 1) the SLOWEST one, so wood/stone wear out before iron, and diamond is
        // only used when nothing lower can harvest the block.
        const float spd = s->getStrVsBlock(b);
        if (spd <= 1.0f)
            continue;
        if (i < 9)
        {
            if (bestHotbar < 0 || spd < bestHotbarSpeed)
            {
                bestHotbarSpeed = spd;
                bestHotbar = i;
            }
        }
        else
        {
            if (bestBackpack < 0 || spd < bestBackpackSpeed)
            {
                bestBackpackSpeed = spd;
                bestBackpack = i;
            }
        }
    }

    if (bestHotbar >= 0)
        return bestHotbar;
    if (bestBackpack >= 0 && (bestHotbar < 0 || bestBackpackSpeed > bestHotbarSpeed))
        return bestBackpack;
    if (bestHotbar >= 0)
        return bestHotbar;

    // For dirt/sand/gravel when we have no specialized tool (speed <= 1.0f),
    // prefer an empty hotbar slot so we do not waste pickaxe durability.
    if (harvestableByHand)
    {
        for (int i = 0; i < 9; ++i)
        {
            if (inv->mainInventory[i] == nullptr)
                return i;
        }
        return inv->currentItem;
    }

    return -1;
}

bool AdminMiner::ensureToolForBlock(Minecraft *mc, EntityPlayerSP *p, int bx, int by, int bz)
{
    if (mc == nullptr || mc->theWorld == nullptr || p == nullptr || p->inventory == nullptr)
        return false;
    const int id = blockIdLoaded(mc->theWorld, bx, by, bz);
    if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE)
        return true;
    Block *b = Block::blocksList[id];
    if (b == nullptr)
        return true;

    bool hasValid = false;
    const int slot = findBestToolSlot(p, b, hasValid);
    if (!hasValid)
        return false;
    if (slot < 0)
        return p->capabilities.isCreativeMode;

    InventoryPlayer *inv = p->inventory;
    if (slot < 9)
    {
        inv->currentItem = slot;
        return true;
    }

    // Tool is in backpack (9..35): swap into hotbar using container slot clicks
    // if player's own inventory container is active.
    if (p->craftingInventory == p->inventorySlots && mc->playerController != nullptr)
    {
        int dstHotbar = -1;
        for (int i = 0; i < 9; ++i)
        {
            if (inv->mainInventory[i] == nullptr)
            {
                dstHotbar = i;
                break;
            }
        }
        if (dstHotbar < 0)
            dstHotbar = std::clamp(inv->currentItem, 0, 8);
        const int dstContainer = 36 + dstHotbar;
        mc->playerController->windowClick(0, slot, 0, false, p);
        mc->playerController->windowClick(0, dstContainer, 0, false, p);
        if (inv->getItemStack() != nullptr)
            mc->playerController->windowClick(0, slot, 0, false, p);
        inv->currentItem = dstHotbar;
        return true;
    }
    return false;
}

bool AdminMiner::hasSuitablePickaxeForTarget(EntityPlayerSP *p, int targetOreId) const
{
    if (p == nullptr || p->inventory == nullptr)
        return false;
    if (p->capabilities.isCreativeMode)
        return true;
    if (targetOreId <= 0 || targetOreId >= Block::BLOCK_REGISTRY_SIZE)
        return false;
    Block *targetBlock = Block::blocksList[targetOreId];
    if (targetBlock == nullptr)
        return false;
    bool hasValid = false;
    (void)findBestToolSlot(p, targetBlock, hasValid);
    return hasValid;
}

bool AdminMiner::isInventoryFull(EntityPlayerSP *p, int targetOreId)
{
    if (p == nullptr || p->inventory == nullptr)
        return false;
    if (p->capabilities.isCreativeMode)
        return false;
    if (p->inventory->getFirstEmptyStack() >= 0)
        return false;
    // No empty slot, but a stack of what this ore drops with room left still takes it
    // (user 26-11: stopped "inventory full" holding 37 iron ore).
    int dropId = targetOreId; // iron/gold ore drop themselves
    switch (targetOreId)
    {
    case 16: dropId = 263; break;            // coal
    case 56: dropId = 264; break;            // diamond
    case 73: case 74: dropId = 331; break;   // redstone
    case 21: dropId = 351; break;            // lapis (dye)
    case 129: dropId = 388; break;           // emerald
    case 153: dropId = 406; break;           // nether quartz
    default: break;
    }
    for (int i = 0; i < 36; ++i)
    {
        ItemStack *s = p->inventory->mainInventory[i];
        if (s != nullptr && s->itemID == dropId && s->stackSize < s->getMaxStackSize())
            return false;
    }
    return true;
}

float AdminMiner::blockPassCost(World *w, EntityPlayerSP *p, int x, int y, int z, bool canBreak) const
{
    if (y <= 0 || y >= 255)
        return -1.0f;
    if (w->getChunkIfExists(x >> 4, z >> 4) == nullptr)
        return -1.0f;
    const int id = blockIdLoaded(w, x, y, z);
    if (id == 0)
        return 0.0f;
    if (id == 8 || id == 9)
        return 1.5f; // swimming: currents do not push the miner, only a little slower than walking
    if (isLiquidId(id) || id == 51 || id == 7 || id == 49 || id == 90 || id == 119 || id == 120)
        return -1.0f;
    Block *b = (id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
    if (b == nullptr)
        return 0.0f;
    if (b->blockMaterial != nullptr && !b->blockMaterial->blocksMovement() && id != 30 && id != 81)
        return 0.0f;
    if (!canBreak)
        return -1.0f;
    if (b->blockHardness < 0.0f || id == 52 || id == 54 || id == 130 || id == 146 || id == 30 || id == 81)
        return -1.0f;
    float coverCost = 0.0f;
    if (touchesLiquid(w, x, y, z))
    {
        if (!m_canCover)
            return -1.0f;
        coverCost = 20.0f; // like Baritone's blockPlacementPenalty: only when no dry way
    }

    bool hasValid = false;
    const int slot = findBestToolSlot(p, b, hasValid);
    if (!hasValid)
        return -1.0f;

    float speed = 1.0f;
    if (p->capabilities.isCreativeMode)
    {
        return 0.5f;
    }
    if (slot >= 0 && p->inventory->mainInventory[slot] != nullptr)
        speed = p->inventory->mainInventory[slot]->getStrVsBlock(b);
    const float hardness = std::max(0.05f, b->blockHardness);
    const float breakTime = (hardness * 1.5f) / std::max(1.0f, speed);
    float cost = 1.2f + breakTime * 3.0f;

    // Penalize digging under sand/gravel slightly so A* avoids cave-ins when possible.
    const int aboveId = blockIdLoaded(w, x, y + 1, z);
    if (aboveId == 12 || aboveId == 13)
        cost += 4.0f;
    return cost + coverCost;
}

int AdminMiner::findFillerSlot(EntityPlayerSP *p) const
{
    if (p == nullptr || p->inventory == nullptr)
        return -1;
    // Cobblestone first: the bot always has plenty from digging (user 26-11).
    static const int kFiller[] = {4, 3, 87, 1}; // cobblestone, dirt, netherrack, stone
    for (int want : kFiller)
        for (int i = 0; i < 9; ++i)
        {
            ItemStack *s = p->inventory->mainInventory[i];
            if (s != nullptr && s->stackSize > 0 && s->itemID == want)
                return i;
        }
    return -1;
}

// Before breaking (x,y,z): each lava/water neighbour (above and sides; not below) gets a
// filler block, placed by clicking the face of (x,y,z) that looks at it. One block per
// call; returns true while it placed something this tick (the caller waits).
bool AdminMiner::coverLiquidAround(Minecraft *mc, World *w, EntityPlayerSP *p, int x, int y, int z)
{
    if (mc == nullptr || w == nullptr || p == nullptr || mc->playerController == nullptr)
        return false;
    static const int offs[5][4] = {
        {0, 1, 0, 1}, {0, 0, -1, 2}, {0, 0, 1, 3}, {-1, 0, 0, 4}, {1, 0, 0, 5},
    };
    for (const auto &o : offs)
    {
        const int nx = x + o[0], ny = y + o[1], nz = z + o[2];
        if (!isLiquidId(blockIdLoaded(w, nx, ny, nz)))
            continue;
        const int slot = findFillerSlot(p);
        if (slot < 0 || ++m_coverTries > 30) // ~10 placements (3 aiming ticks each)
            return false;
        setAttackPressed(mc, false);
        if (m_coverRestoreSlot < 0)
            m_coverRestoreSlot = p->inventory->currentItem;
        p->inventory->currentItem = slot;
        // Look at the face first: servers with anti-cheat (NoCheatPlus) cancel a placement
        // against a face the player is not looking at, and the client had already drawn the
        // block, so the bot mined into the lava (user 26-11, log: same cell covered 12 times).
        // Same cell again = the server undid the last one: switch to LiquidInteract (SalHack):
        // click the liquid itself; a 1.12 server places straight into a replaceable cell.
        const bool again = nx == m_coverLastX && ny == m_coverLastY && nz == m_coverLastZ;
        const bool liquidClick = again && (m_coverSameCount & 1) == 1;
        if (liquidClick)
            aimAt(p, nx + 0.5, ny + 0.5, nz + 0.5, 90.0f, 90.0f);
        else
            aimAt(p, x + 0.5 + o[0] * 0.5, y + 0.5 + o[1] * 0.5, z + 0.5 + o[2] * 0.5, 90.0f, 90.0f);
        if (++m_coverAim < 3)
            return true;
        m_coverAim = 0;
        ItemStack *stack = p->inventory->mainInventory[slot];
        if (liquidClick)
            mc->playerController->sendPlaceBlock(p, w, stack, nx, ny, nz, 1);
        else
            mc->playerController->sendPlaceBlock(p, w, stack, x, y, z, o[3]);
        m_coverSameCount = again ? m_coverSameCount + 1 : 1;
        m_coverLastX = nx;
        m_coverLastY = ny;
        m_coverLastZ = nz;
        m_coverWait = 10; // let the server confirm (or undo) the block before breaking anything
        if (stack != nullptr && stack->stackSize <= 0)
            p->inventory->mainInventory[slot] = nullptr;
        MC_LOG_INFO("miner", "covered liquid at (%d,%d,%d) with slot %d%s\n", nx, ny, nz, slot,
                    liquidClick ? " (clicking the liquid)" : "");
        return true;
    }
    if (m_coverRestoreSlot >= 0)
    {
        p->inventory->currentItem = m_coverRestoreSlot;
        m_coverRestoreSlot = -1;
    }
    return false;
}

bool AdminMiner::isBlacklisted(int x, int y, int z) const
{
    for (const BlacklistEntry &e : m_blacklist)
    {
        if (e.x == x && e.y == y && e.z == z && e.expireTick > m_tick)
            return true;
    }
    return false;
}

void AdminMiner::addBlacklist(int x, int y, int z, int durationTicks)
{
    for (BlacklistEntry &e : m_blacklist)
    {
        if (e.x == x && e.y == y && e.z == z)
        {
            e.expireTick = m_tick + durationTicks;
            return;
        }
    }
    if (m_blacklist.size() >= 64)
        m_blacklist.erase(m_blacklist.begin());
    m_blacklist.push_back({x, y, z, m_tick + durationTicks});
}

void AdminMiner::stepScan(World *w, EntityPlayerSP *p, int targetOreId)
{
    const int px = (int)std::floor(p->posX);
    const int py = (int)std::floor(p->boundingBox->minY + 0.1);
    const int pz = (int)std::floor(p->posZ);

    if (m_scanTargetId != targetOreId || m_scanStep >= kScanTotalSlices ||
        std::abs(px - m_scanCX) > 12 || std::abs(pz - m_scanCZ) > 12)
    {
        if (m_scanTargetId == targetOreId && m_scanStep >= kScanTotalSlices)
        {
            m_oreHits.swap(m_oreScan);
            m_scanCompleted = true;
        }
        m_oreScan.clear();
        m_scanTargetId = targetOreId;
        m_scanStep = 0;
        m_scanCX = px;
        m_scanCY = py;
        m_scanCZ = pz;
    }

    // One center-out X slice per tick: fast direct Chunk/ExtendedBlockStorage reads,
    // scanning y = 1 .. min(255, py + 32) so deep ores like diamond are found when within R=32.
    const int dx = sliceOffsetFromStep(m_scanStep++);
    const int x = m_scanCX + dx;
    const int y0 = 1;
    const int y1 = std::min(255, m_scanCY + kScanRadius);
    const int z0 = m_scanCZ - kScanRadius;
    const int z1 = m_scanCZ + kScanRadius;

    Chunk *cachedChunk = nullptr;
    int cachedCZ = 0x7fffffff;
    const int cx = x >> 4;
    const int lx = x & 15;

    for (int z = z0; z <= z1; ++z)
    {
        const int cz = z >> 4;
        if (cz != cachedCZ)
        {
            cachedCZ = cz;
            cachedChunk = w->getChunkIfExists(cx, cz);
        }
        if (cachedChunk == nullptr)
            continue;

        const int lz = z & 15;
        for (int secY = (y0 >> 4); secY <= (y1 >> 4); ++secY)
        {
            ExtendedBlockStorage *sec = cachedChunk->getBlockStorage(secY);
            if (sec == nullptr || sec->getIsEmpty())
                continue;
            const int syMin = std::max(y0, secY << 4);
            const int syMax = std::min(y1, (secY << 4) + 15);
            for (int y = syMin; y <= syMax; ++y)
            {
                const int id = sec->getExtBlockID(lx, y & 15, lz);
                if (minerMatchesTarget(targetOreId, id))
                {
                    if (m_oreScan.size() < 256)
                        m_oreScan.push_back({x, y, z});
                }
            }
        }
    }

    if (m_scanStep >= kScanTotalSlices)
    {
        m_oreHits.swap(m_oreScan);
        m_oreScan.clear();
        m_scanCompleted = true;
    }
}

static bool lavaNear(World *w, int x, int y, int z, int r)
{
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            for (int dz = -r; dz <= r; ++dz)
            {
                if (w->getChunkIfExists((x + dx) >> 4, (z + dz) >> 4) == nullptr)
                    continue;
                const int id = w->getBlockId(x + dx, y + dy, z + dz);
                if (id == 10 || id == 11)
                    return true;
            }
    return false;
}

bool AdminMiner::pickNextTarget(World *w, EntityPlayerSP *p, int targetOreId)
{
    const int px = (int)std::floor(p->posX);
    const int py = (int)std::floor(p->boundingBox->minY + 0.1);
    const int pz = (int)std::floor(p->posZ);

    auto findBestIn = [&](const std::vector<BlockPos> &list, BlockPos &outPos, float &bestScore) -> bool {
        bool found = false;
        for (const BlockPos &b : list)
        {
            if (isBlacklisted(b.x, b.y, b.z))
                continue;
            const int id = blockIdLoaded(w, b.x, b.y, b.z);
            if (!minerMatchesTarget(targetOreId, id))
                continue;
            if (!m_canCover && touchesLiquid(w, b.x, b.y, b.z))
                continue;
            // Lava within 2 blocks: opening the ore would expose it and the bot then stood
            // staring at it (user 26-11). Baritone skips those too.
            if (!m_canCover && lavaNear(w, b.x, b.y, b.z, 2))
                continue;
            const float dx = (float)(b.x - px);
            const float dy = (float)(b.y - py);
            const float dz = (float)(b.z - pz);
            // Weight vertical difference slightly higher because stair-mining takes ~2 steps per Y.
            float score = std::abs(dx) + std::abs(dz) + std::abs(dy) * 2.0f;
            // An ore already in the open (cave wall, the one the player is looking at) needs no
            // digging to reach: prefer it over a buried one at a similar distance (user 26-11).
            if (blockIdLoaded(w, b.x + 1, b.y, b.z) == 0 || blockIdLoaded(w, b.x - 1, b.y, b.z) == 0 ||
                blockIdLoaded(w, b.x, b.y + 1, b.z) == 0 || blockIdLoaded(w, b.x, b.y - 1, b.z) == 0 ||
                blockIdLoaded(w, b.x, b.y, b.z + 1) == 0 || blockIdLoaded(w, b.x, b.y, b.z - 1) == 0)
                score -= 4.0f;
            if (!found || score < bestScore)
            {
                bestScore = score;
                outPos = b;
                found = true;
            }
        }
        return found;
    };

    BlockPos best{};
    float bestScore = 1e30f;
    bool found = findBestIn(m_oreHits, best, bestScore);
    // Also check current partial scan so newly discovered close ores are used right away.
    found = findBestIn(m_oreScan, best, bestScore) || found;

    if (found)
    {
        m_lastPickScore = bestScore;
        m_hasGoal = true;
        m_goalX = best.x;
        m_goalY = best.y;
        m_goalZ = best.z;
        m_goalIsOre = true;
        return true;
    }

    if (!m_scanCompleted)
        return false;

    // No ore visible within radius 32: stair-mine down toward ideal ore depth,
    // or branch-tunnel at ideal depth until the incremental scan spots ore.
    static const int dirs[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const int dir = m_exploreDir & 3;
    const int targetY = idealYForOre(targetOreId);
    const int stepLen = 12;
    const int gx = px + dirs[dir][0] * stepLen;
    const int gz = pz + dirs[dir][1] * stepLen;
    int gy = py;
    if (py > targetY + 4)
        gy = std::max(targetY, py - stepLen);
    else if (py < targetY - 4)
        gy = std::min(targetY, py + 6);

    m_hasGoal = true;
    m_goalX = gx;
    m_goalY = gy;
    m_goalZ = gz;
    m_goalIsOre = false;
    return true;
}

int AdminMiner::hashCoord(int x, int y, int z)
{
    uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663) ^ (uint32_t)(z * 83492791);
    h ^= h >> 16;
    return (int)(h & (SearchScratch::HASH_SIZE - 1));
}

int AdminMiner::findOrAddNode(int x, int y, int z)
{
    int slot = hashCoord(x, y, z);
    for (int probe = 0; probe < SearchScratch::HASH_SIZE; ++probe)
    {
        const int16_t idx = m_scratch->hashTable[slot];
        if (idx < 0)
        {
            if (m_scratch->nodeCount >= SearchScratch::MAX_NODES)
                return -1;
            const int newIdx = m_scratch->nodeCount++;
            AStarNode &n = m_scratch->nodes[newIdx];
            n.x = x;
            n.y = y;
            n.z = z;
            n.g = 1e30f;
            n.f = 1e30f;
            n.parent = -1;
            n.action = ACT_START;
            n.state = 0;
            m_scratch->hashTable[slot] = (int16_t)newIdx;
            return newIdx;
        }
        const AStarNode &existing = m_scratch->nodes[idx];
        if (existing.x == x && existing.y == y && existing.z == z)
            return idx;
        slot = (slot + 1) & (SearchScratch::HASH_SIZE - 1);
    }
    return -1;
}

void AdminMiner::heapPush(int nodeIdx)
{
    const int pos = m_scratch->heapSize++;
    m_scratch->heap[pos] = (uint16_t)nodeIdx;
    heapFixUp(pos);
}

int AdminMiner::heapPop()
{
    const int top = m_scratch->heap[0];
    m_scratch->heap[0] = m_scratch->heap[--m_scratch->heapSize];
    if (m_scratch->heapSize > 0)
        heapFixDown(0);
    return top;
}

void AdminMiner::heapFixUp(int idx)
{
    while (idx > 0)
    {
        const int parent = (idx - 1) >> 1;
        const uint16_t a = m_scratch->heap[idx];
        const uint16_t b = m_scratch->heap[parent];
        if (m_scratch->nodes[a].f >= m_scratch->nodes[b].f)
            break;
        m_scratch->heap[idx] = b;
        m_scratch->heap[parent] = a;
        idx = parent;
    }
}

void AdminMiner::heapFixDown(int idx)
{
    const int n = m_scratch->heapSize;
    while (true)
    {
        int best = idx;
        const int left = idx * 2 + 1;
        const int right = left + 1;
        if (left < n && m_scratch->nodes[m_scratch->heap[left]].f < m_scratch->nodes[m_scratch->heap[best]].f)
            best = left;
        if (right < n && m_scratch->nodes[m_scratch->heap[right]].f < m_scratch->nodes[m_scratch->heap[best]].f)
            best = right;
        if (best == idx)
            break;
        std::swap(m_scratch->heap[idx], m_scratch->heap[best]);
        idx = best;
    }
}

void AdminMiner::beginSearch(World *w, EntityPlayerSP *p, int gx, int gy, int gz, bool goalIsOre)
{
    if (!m_scratch)
        m_scratch = std::make_unique<SearchScratch>();

    int sx = (int)std::floor(p->posX);
    int sy = (int)std::floor(p->boundingBox->minY + 0.1);
    int sz = (int)std::floor(p->posZ);
    // If airborne by 1-3 blocks (e.g. mid-step), snap down to ground for path start.
    for (int d = 0; d < 3 && !canStandOn(w, sx, sy, sz) && canWalkThrough(w, sx, sy - 1, sz); ++d)
        --sy;

    std::memset(m_scratch->hashTable, 0xff, sizeof(m_scratch->hashTable));
    m_scratch->nodeCount = 0;
    m_scratch->heapSize = 0;
    m_scratch->closedCount = 0;
    m_scratch->startX = sx;
    m_scratch->startY = sy;
    m_scratch->startZ = sz;
    m_scratch->goalX = gx;
    m_scratch->goalY = gy;
    m_scratch->goalZ = gz;
    m_scratch->goalIsOre = goalIsOre;
    m_scratch->bestNode = -1;
    m_scratch->bestH = heuristicCost(sx, sy, sz, gx, gy, gz);
    m_scratch->active = true;
    m_coverTries = 0;

    const int startIdx = findOrAddNode(sx, sy, sz);
    if (startIdx >= 0)
    {
        AStarNode &n = m_scratch->nodes[startIdx];
        n.g = 0.0f;
        n.f = m_scratch->bestH * 1.2f;
        n.state = 1;
        m_scratch->bestNode = startIdx;
        heapPush(startIdx);
    }
}

int AdminMiner::stepSearch(World *w, EntityPlayerSP *p, int budgetNodes)
{
    if (!m_scratch || !m_scratch->active)
        return -1;

    const int gx = m_scratch->goalX;
    const int gy = m_scratch->goalY;
    const int gz = m_scratch->goalZ;
    const bool goalIsOre = m_scratch->goalIsOre;

    auto isGoal = [&](int x, int y, int z) -> bool {
        if (goalIsOre)
        {
            // Adjacent to the target ore (without standing directly on top of it!).
            const int dx = std::abs(x - gx);
            const int dz = std::abs(z - gz);
            if (dx <= 1 && dz <= 1 && (dx + dz) >= 1 && gy >= y - 1 && gy <= y + 2)
                return true;
            if (x == gx && z == gz && gy == y + 2)
                return true;
            return false;
        }
        return std::abs(x - gx) <= 1 && std::abs(z - gz) <= 1 && std::abs(y - gy) <= 1;
    };

    auto relaxNeighbor = [&](int parentIdx, int nx, int ny, int nz, float stepCost, uint8_t action) {
        if (std::abs(nx - m_scratch->startX) > 36 || std::abs(nz - m_scratch->startZ) > 36)
            return;
        if (ny <= 1 || ny >= 253)
            return;
        const int nIdx = findOrAddNode(nx, ny, nz);
        if (nIdx < 0)
            return;
        AStarNode &nb = m_scratch->nodes[nIdx];
        if (nb.state == 2)
            return;
        const float candG = m_scratch->nodes[parentIdx].g + stepCost;
        if (candG < nb.g)
        {
            nb.g = candG;
            const float h = heuristicCost(nx, ny, nz, gx, gy, gz);
            nb.f = candG + h * 1.25f;
            nb.parent = (int16_t)parentIdx;
            nb.action = action;
            if (nb.state == 0)
            {
                nb.state = 1;
                heapPush(nIdx);
            }
            else
            {
                // Re-heapify by pushing (duplicates skipped via state == 2 on pop)
                heapPush(nIdx);
            }
        }
    };

    static const int card[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    static const int diag[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

    int processed = 0;
    while (m_scratch->heapSize > 0 && processed < budgetNodes && m_scratch->nodeCount < SearchScratch::MAX_NODES - 16)
    {
        const int curIdx = heapPop();
        AStarNode &cur = m_scratch->nodes[curIdx];
        if (cur.state == 2)
            continue;
        cur.state = 2;
        ++m_scratch->closedCount;
        ++processed;

        const int x = cur.x;
        const int y = cur.y;
        const int z = cur.z;

        const float curH = heuristicCost(x, y, z, gx, gy, gz);
        if (curH < m_scratch->bestH &&
            (std::abs(x - m_scratch->startX) + std::abs(y - m_scratch->startY) + std::abs(z - m_scratch->startZ) >= 2))
        {
            m_scratch->bestH = curH;
            m_scratch->bestNode = curIdx;
        }

        if (isGoal(x, y, z))
        {
            extractPath(curIdx);
            m_scratch->active = false;
            return 1; // found exact goal
        }

        // 1. Cardinal walk, ascend (+1), descend (-1..-3 staircase/drop)
        for (int d = 0; d < 4; ++d)
        {
            const int nx = x + card[d][0];
            const int nz = z + card[d][1];
            if (w->getChunkIfExists(nx >> 4, nz >> 4) == nullptr)
                continue;

            const float cHead = blockPassCost(w, p, nx, y + 1, nz, true);
            const float cFeet = blockPassCost(w, p, nx, y, nz, true);

            // Walk same Y
            if (cHead >= 0.0f && cFeet >= 0.0f && canStandOn(w, nx, y, nz))
            {
                relaxNeighbor(curIdx, nx, y, nz, 1.0f + cHead + cFeet, ACT_WALK);
            }

            // Ascend +1
            if (y + 2 < 254)
            {
                const float cCurUp = blockPassCost(w, p, x, y + 2, z, true);
                const float cNextHead = blockPassCost(w, p, nx, y + 2, nz, true);
                if (cCurUp >= 0.0f && cNextHead >= 0.0f && cHead >= 0.0f && canStandOn(w, nx, y + 1, nz))
                {
                    relaxNeighbor(curIdx, nx, y + 1, nz, 2.2f + cCurUp + cNextHead + cHead, ACT_ASCEND);
                }
            }

            // Descend -1 (staircase step: never digs directly under player's feet!)
            if (cHead >= 0.0f && cFeet >= 0.0f && y - 1 >= 2)
            {
                const float cStepFloor = blockPassCost(w, p, nx, y - 1, nz, true);
                if (cStepFloor >= 0.0f && canStandOn(w, nx, y - 1, nz))
                {
                    relaxNeighbor(curIdx, nx, y - 1, nz, 1.8f + cHead + cFeet + cStepFloor, ACT_DESCEND);
                }
                else if (cStepFloor == 0.0f)
                {
                    // Existing drop of 2 or 3 blocks into open air (safe fall <= 3)
                    for (int drop = 2; drop <= 3 && y - drop >= 2; ++drop)
                    {
                        const float cDrop = blockPassCost(w, p, nx, y - drop, nz, false);
                        if (cDrop < 0.0f)
                            break;
                        if (canStandOn(w, nx, y - drop, nz))
                        {
                            relaxNeighbor(curIdx, nx, y - drop, nz,
                                          1.8f + drop * 0.6f + cHead + cFeet, ACT_DESCEND);
                            break;
                        }
                    }
                }
            }
        }

        // 2. Diagonal walk (only in open air to prevent corner clipping)
        for (int d = 0; d < 4; ++d)
        {
            const int dx = diag[d][0];
            const int dz = diag[d][1];
            const int nx = x + dx;
            const int nz = z + dz;
            if (blockPassCost(w, p, nx, y, nz, false) == 0.0f &&
                blockPassCost(w, p, nx, y + 1, nz, false) == 0.0f &&
                blockPassCost(w, p, x + dx, y, z, false) == 0.0f &&
                blockPassCost(w, p, x + dx, y + 1, z, false) == 0.0f &&
                blockPassCost(w, p, x, y, z + dz, false) == 0.0f &&
                blockPassCost(w, p, x, y + 1, z + dz, false) == 0.0f &&
                canStandOn(w, nx, y, nz))
            {
                relaxNeighbor(curIdx, nx, y, nz, 1.414f, ACT_WALK);
            }
        }
    }

    if (m_scratch->heapSize == 0 || m_scratch->nodeCount >= SearchScratch::MAX_NODES - 16 ||
        m_scratch->closedCount >= 1800)
    {
        // Exhausted or hit node cap: use best partial path if it makes progress.
        const int best = m_scratch->bestNode;
        m_scratch->active = false;
        if (best > 0)
        {
            extractPath(best);
            return 2; // partial path
        }
        return -1; // unreachable
    }
    return 0; // still searching next tick
}

void AdminMiner::extractPath(int endNode)
{
    m_path.clear();
    int cur = endNode;
    int guard = 0;
    while (cur >= 0 && guard < SearchScratch::MAX_NODES)
    {
        const AStarNode &n = m_scratch->nodes[cur];
        m_path.push_back({n.x, n.y, n.z, (Action)n.action});
        cur = n.parent;
        ++guard;
    }
    std::reverse(m_path.begin(), m_path.end());
    m_stepIdx = 1;
    m_lastStepIdx = -1;
    m_stepStuckTicks = 0;
}

bool AdminMiner::aimAt(EntityPlayerSP *p, double tx, double ty, double tz, float maxYawStep, float maxPitchStep)
{
    const double dx = tx - p->posX;
    const double dy = ty - p->posY;
    const double dz = tz - p->posZ;
    const double horiz = std::sqrt(dx * dx + dz * dz);
    float targetYaw = p->rotationYaw;
    if (horiz > 1e-5)
        targetYaw = (float)(std::atan2(dz, dx) * 180.0 / kPi) - 90.0f;
    float targetPitch = (float)(-std::atan2(dy, std::max(1e-5, horiz)) * 180.0 / kPi);
    targetPitch = std::clamp(targetPitch, -89.0f, 89.0f);

    const float dYaw = wrapDeg180(targetYaw - p->rotationYaw);
    const float dPitch = targetPitch - p->rotationPitch;
    p->rotationYaw += std::clamp(dYaw, -maxYawStep, maxYawStep);
    p->rotationPitch = std::clamp(p->rotationPitch + std::clamp(dPitch, -maxPitchStep, maxPitchStep), -89.0f, 89.0f);

    return std::fabs(dYaw) < 6.0f && std::fabs(dPitch) < 6.0f;
}

bool AdminMiner::findBlockingStepBlock(World *w, const PathStep &prev, const PathStep &cur,
                                       int &outX, int &outY, int &outZ) const
{
    auto check = [&](int x, int y, int z) -> bool {
        if (!canWalkThrough(w, x, y, z))
        {
            outX = x; outY = y; outZ = z;
            return true;
        }
        return false;
    };

    if (cur.action == ACT_ASCEND)
    {
        if (check(prev.x, prev.y + 2, prev.z)) return true;
        if (check(cur.x, cur.y + 1, cur.z)) return true;
        if (check(cur.x, cur.y, cur.z)) return true;
    }
    else if (cur.action == ACT_DESCEND)
    {
        if (check(cur.x, prev.y + 1, cur.z)) return true;
        if (check(cur.x, prev.y, cur.z)) return true;
        for (int y = prev.y - 1; y >= cur.y; --y)
        {
            if (check(cur.x, y, cur.z)) return true;
        }
    }
    else
    {
        if (check(cur.x, cur.y + 1, cur.z)) return true;
        if (check(cur.x, cur.y, cur.z)) return true;
    }
    return false;
}

bool AdminMiner::checkStepLiquidSafe(World *w, const PathStep &prev, const PathStep &cur) const
{
    if (isLiquidId(blockIdLoaded(w, cur.x, cur.y, cur.z)) ||
        isLiquidId(blockIdLoaded(w, cur.x, cur.y + 1, cur.z)) ||
        isLiquidId(blockIdLoaded(w, cur.x, cur.y - 1, cur.z)))
        return false;

    int bx, by, bz;
    if (findBlockingStepBlock(w, prev, cur, bx, by, bz))
    {
        if (touchesLiquid(w, bx, by, bz) && !m_canCover)
            return false;
    }
    return true;
}

bool AdminMiner::tryPickupNearbyDrops(World *w, EntityPlayerSP *p)
{
    double bestD2 = 36.0; // 6 blocks
    EntityItem *best = nullptr;
    for (Entity *e : w->loadedEntityList)
    {
        if (e == nullptr || e->isDead || e->getEntityClassID() != EntityItem::CLASS_ID)
            continue;
        EntityItem *ei = static_cast<EntityItem *>(e);
        if (std::abs(ei->posY - p->boundingBox->minY) > 2.2)
            continue;
        const int ex = (int)std::floor(ei->posX);
        const int ey = (int)std::floor(ei->posY + 0.1);
        const int ez = (int)std::floor(ei->posZ);
        if (isLiquidId(blockIdLoaded(w, ex, ey, ez)) || isLiquidId(blockIdLoaded(w, ex, ey - 1, ez)))
            continue;
        const double dx = ei->posX - p->posX;
        const double dz = ei->posZ - p->posZ;
        const double d2 = dx * dx + dz * dz;
        if (d2 < bestD2 && d2 > 0.25)
        {
            bestD2 = d2;
            best = ei;
        }
    }
    if (best != nullptr)
    {
        m_collectingDrop = true;
        m_collectTicks = 35;
        m_dropX = best->posX;
        m_dropY = best->posY;
        m_dropZ = best->posZ;
        return true;
    }
    return false;
}

bool AdminMiner::detectManualInput(Minecraft *mc)
{
    if (mc != nullptr && mc->currentScreen != nullptr)
        return false;

    if (!m_padArmed && m_armDelay > 0)
        --m_armDelay;

#if PLATFORM_XBOX
    const XboxPadSnapshot &pad = XboxPad::snapshot();
    if (!pad.connected)
    {
        if (!m_padArmed && m_armDelay == 0)
            m_padArmed = true;
        return false;
    }
    const unsigned short actionMask =
        XBOX_PAD_A | XBOX_PAD_B | XBOX_PAD_X | XBOX_PAD_Y |
        XBOX_PAD_LT | XBOX_PAD_RT |
        XBOX_PAD_DPAD_UP | XBOX_PAD_DPAD_DOWN | XBOX_PAD_DPAD_LEFT | XBOX_PAD_DPAD_RIGHT;
    const bool backHeld = (pad.held & XBOX_PAD_BACK) != 0;
    const bool stickMoved = std::fabs(pad.leftX) > 0.30f || std::fabs(pad.leftY) > 0.30f ||
                            std::fabs(pad.rightX) > 0.30f || std::fabs(pad.rightY) > 0.30f;
    const bool btnHeld = !backHeld && ((pad.held & actionMask) != 0);

    if (!m_padArmed)
    {
        if (m_armDelay == 0 && !stickMoved && !btnHeld)
            m_padArmed = true;
        return false;
    }
    if (stickMoved || btnHeld)
        MC_LOG_INFO("miner", "manual input seen: held=%04x sticks=%.2f %.2f %.2f %.2f\n", pad.held, pad.leftX,
                    pad.leftY, pad.rightX, pad.rightY);
    return stickMoved || btnHeld;
#elif PLATFORM_PS2
    // Same rule as the Xbox pad: any action button or stick takes control back
    // from the bot. SELECT is left out because it opens the admin combo, the
    // way BACK is on Xbox.
    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(0);
    if (!pad.connected)
    {
        if (!m_padArmed && m_armDelay == 0)
            m_padArmed = true;
        return false;
    }
    const unsigned short actionMask =
        PS2_PAD_CROSS | PS2_PAD_CIRCLE | PS2_PAD_SQUARE | PS2_PAD_TRIANGLE |
        PS2_PAD_L2 | PS2_PAD_R2 |
        PS2_PAD_UP | PS2_PAD_DOWN | PS2_PAD_LEFT | PS2_PAD_RIGHT;
    const bool selectHeld = (pad.held & PS2_PAD_SELECT) != 0;
    const bool stickMoved = std::fabs(pad.leftX) > 0.30f || std::fabs(pad.leftY) > 0.30f ||
                            std::fabs(pad.rightX) > 0.30f || std::fabs(pad.rightY) > 0.30f;
    const bool btnHeld = !selectHeld && ((pad.held & actionMask) != 0);

    if (!m_padArmed)
    {
        if (m_armDelay == 0 && !stickMoved && !btnHeld)
            m_padArmed = true;
        return false;
    }
    return stickMoved || btnHeld;
#elif !PLATFORM_WII
    const bool keyHeld =
        lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_W) ||
        lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_A) ||
        lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_S) ||
        lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_D) ||
        lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_SPACE);
    if (!m_padArmed)
    {
        if (m_armDelay == 0 && !keyHeld)
            m_padArmed = true;
        return false;
    }
    return keyHeld;
#else
    if (!m_padArmed && m_armDelay == 0)
        m_padArmed = true;
    return false;
#endif
}

bool AdminMiner::tick(Minecraft *mc, EntityPlayerSP *p, int targetOreId,
                      const char *&stopReasonEs, const char *&stopReasonEn)
{
    stopReasonEs = nullptr;
    stopReasonEn = nullptr;
    if (mc == nullptr || mc->theWorld == nullptr || p == nullptr)
        return false;

    World *w = mc->theWorld;
    m_activePlayer = p;
    ++m_tick;
    m_canCover = findFillerSlot(p) >= 0;

    if (m_startFreeKb < 0)
    {
        m_startFreeKb = platformHeapFreeKb();
        MC_LOG_INFO("miner", "start target=%d pos=(%.1f,%.1f,%.1f) freeKB=%ld\n",
                    targetOreId, p->posX, p->boundingBox->minY, p->posZ, m_startFreeKb);
    }

    if ((m_tick % 100) == 0)
    {
        MC_LOG_INFO("miner", "status tick=%d pos=(%.1f,%.1f,%.1f) mined=%d hasGoal=%d step=%d/%d freeKB=%ld\n",
                    m_tick, p->posX, p->boundingBox->minY, p->posZ,
                    m_minedCount, m_hasGoal ? 1 : 0, m_stepIdx, (int)m_path.size(),
                    platformHeapFreeKb());
    }

    // 1. Auto-stop checks (safety, inventory, tool, manual input).
    if (p->isDead || p->getHealth() <= 0 || (!p->capabilities.disableDamage && p->getHealth() < 6))
    {
        stopReasonEs = "Minero: vida baja (< 3 corazones)";
        stopReasonEn = "Miner: low health (< 3 hearts)";
        return false;
    }
    // Eats by itself (user 26-11): below 7 drumsticks, the first food of the hotbar is
    // selected and use-item held until it is eaten; then back to the previous slot.
    if (m_eatTicks > 0)
    {
        --m_eatTicks;
        setAttackPressed(mc, false);
        if (mc->gameSettings != nullptr && mc->gameSettings->keyBindUseItem != nullptr)
            mc->gameSettings->keyBindUseItem->pressed = m_eatTicks > 0;
        if (m_eatTicks == 0)
        {
            if (m_eatPrevSlot >= 0 && p->inventory != nullptr)
                p->inventory->currentItem = m_eatPrevSlot;
            m_eatPrevSlot = -1;
            MC_LOG_INFO("miner", "ate: food=%d\n", p->getFoodStats() ? p->getFoodStats()->getFoodLevel() : -1);
        }
        return true;
    }
    if (!p->capabilities.isCreativeMode && p->getFoodStats() != nullptr && p->getFoodStats()->getFoodLevel() < 14 &&
        p->inventory != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindUseItem != nullptr)
    {
        int foodSlot = -1;
        for (int i = 0; i < 9 && foodSlot < 0; ++i)
        {
            ItemStack *s = p->inventory->mainInventory[i];
            if (s != nullptr && dynamic_cast<ItemFood *>(s->getItem()) != nullptr)
                foodSlot = i;
        }
        if (foodSlot >= 0)
        {
            setAttackPressed(mc, false);
            m_eatPrevSlot = p->inventory->currentItem;
            p->inventory->currentItem = foodSlot;
            m_eatTicks = 45; // eating takes 32 ticks
            mc->gameSettings->keyBindUseItem->pressed = true;
            MC_LOG_INFO("miner", "eating slot=%d food=%d\n", foodSlot, p->getFoodStats()->getFoodLevel());
            return true;
        }
    }
    if (!p->capabilities.isCreativeMode && p->getFoodStats() != nullptr && p->getFoodStats()->getFoodLevel() <= 6)
    {
        stopReasonEs = "Minero: hambre baja y sin comida";
        stopReasonEn = "Miner: low hunger and no food";
        return false;
    }
    if (isInventoryFull(p, targetOreId))
    {
        stopReasonEs = "Minero: inventario lleno";
        stopReasonEn = "Miner: inventory full";
        return false;
    }
    if (targetOreId == 11)
    {
        stopReasonEs = "Minero: no se puede minar lava";
        stopReasonEn = "Miner: cannot mine lava";
        return false;
    }
    if (!hasSuitablePickaxeForTarget(p, targetOreId))
    {
        stopReasonEs = "Minero: sin herramienta adecuada";
        stopReasonEn = "Miner: no suitable tool";
        return false;
    }
    if (detectManualInput(mc))
    {
        stopReasonEs = "Minero: detenido por el jugador";
        stopReasonEn = "Miner: stopped by player";
        return false;
    }

    // Pause cleanly while a GUI screen is open (e.g. menu/inventory) without cancelling state.
    if (mc->currentScreen != nullptr || mc->isPlayerScreenActive(0))
    {
        releaseInputs(mc);
        return true;
    }

    // Wait one tick until leftClickCounter drains from menu closure.
    if (!m_padArmed && m_armDelay > 8)
    {
        releaseInputs(mc);
        return true;
    }

    // 2. Always advance incremental radius-32 ore scan.
    stepScan(w, p, targetOreId);

    // 3. Collect dropped items right after mining an ore block.
    if (m_collectingDrop)
    {
        if (--m_collectTicks <= 0)
        {
            m_collectingDrop = false;
        }
        else
        {
            const double dx = m_dropX - p->posX;
            const double dz = m_dropZ - p->posZ;
            const double d2 = dx * dx + dz * dz;
            if (d2 < 0.36)
            {
                m_collectingDrop = false;
            }
            else
            {
                const int cx = (int)std::floor(m_dropX);
                const int cy = (int)std::floor(m_dropY + 0.1);
                const int cz = (int)std::floor(m_dropZ);
                if (isLiquidId(blockIdLoaded(w, cx, cy, cz)) || isLiquidId(blockIdLoaded(w, cx, cy - 1, cz)))
                {
                    m_collectingDrop = false;
                }
                else
                {
                    setAttackPressed(mc, false);
                    aimAt(p, m_dropX, p->posY, m_dropZ, 28.0f, 18.0f);
                    m_simForward = 0.85f;
                    m_simStrafe = 0.0f;
                    m_simJump = p->isCollidedHorizontally;
                    m_simSneak = false;
                    return true;
                }
            }
        }
    }

    // 4. Advance ongoing time-sliced A* search if active.
    if (m_scratch && m_scratch->active)
    {
        releaseInputs(mc);
        const int res = stepSearch(w, p, kNodesPerTick);
        if (res == 0)
            return true; // continue A* next tick
        if (res < 0)
        {
            if (m_hasGoal)
                addBlacklist(m_goalX, m_goalY, m_goalZ, 1200);
            if (!m_goalIsOre)
                m_exploreDir = (m_exploreDir + 1) & 3;
            m_hasGoal = false;
            m_path.clear();
            return true;
        }
    }

    // 5. Pick target & start A* if we have no path (or if we were exploring and an ore appeared!).
    if (m_hasGoal && !m_goalIsOre && (!m_oreHits.empty() || !m_oreScan.empty()))
    {
        // Interrupt exploration immediately once real ore is spotted.
        m_hasGoal = false;
        m_path.clear();
    }

    if (m_hasGoal && m_goalIsOre)
    {
        const int gid = blockIdLoaded(w, m_goalX, m_goalY, m_goalZ);
        // With filler blocks an ore next to liquid is a valid goal (it gets covered on arrival);
        // dropping it here made pick -> drop -> pick the same ore forever (bot frozen, 26-11).
        if (!minerMatchesTarget(targetOreId, gid) || (!m_canCover && touchesLiquid(w, m_goalX, m_goalY, m_goalZ)))
        {
            m_hasGoal = false;
            m_path.clear();
        }
    }

    // Every 2 s on the way to an ore: if the scan found one clearly closer (e.g. the one the
    // player sees right there), switch to it instead of walking to the far one (user 26-11).
    if (m_hasGoal && m_goalIsOre && (m_tick % 40) == 0 && !(m_scratch && m_scratch->active))
    {
        const int gx = m_goalX, gy = m_goalY, gz = m_goalZ;
        const float curScore = std::abs((float)(gx - (int)std::floor(p->posX))) +
                               std::abs((float)(gz - (int)std::floor(p->posZ))) +
                               std::abs((float)(gy - (int)std::floor(p->boundingBox->minY + 0.1))) * 2.0f;
        if (pickNextTarget(w, p, targetOreId) && m_goalIsOre && (m_goalX != gx || m_goalY != gy || m_goalZ != gz) &&
            m_lastPickScore + 6.0f < curScore)
        {
            MC_LOG_INFO("miner", "closer ore (%d,%d,%d) score %.0f < %.0f: switching\n", m_goalX, m_goalY, m_goalZ,
                        m_lastPickScore, curScore);
            m_path.clear();
            releaseInputs(mc);
            beginSearch(w, p, m_goalX, m_goalY, m_goalZ, true);
            return true;
        }
        m_hasGoal = true;
        m_goalIsOre = true;
        m_goalX = gx;
        m_goalY = gy;
        m_goalZ = gz;
    }

    if (!m_hasGoal)
    {
        releaseInputs(mc);
        if (pickNextTarget(w, p, targetOreId))
            beginSearch(w, p, m_goalX, m_goalY, m_goalZ, m_goalIsOre);
        return true;
    }

    if (m_path.empty())
    {
        beginSearch(w, p, m_goalX, m_goalY, m_goalZ, m_goalIsOre);
        return true;
    }

    const int px = (int)std::floor(p->posX);
    const int py = (int)std::floor(p->boundingBox->minY + 0.1);
    const int pz = (int)std::floor(p->posZ);

    // After placing a filler block, wait for the server: if it undid the placement the
    // liquid is back in the world by then and gets seen (and covered again or avoided).
    if (m_coverWait > 0)
    {
        --m_coverWait;
        setAttackPressed(mc, false);
        m_simForward = m_simStrafe = 0.0f;
        m_simJump = m_simSneak = false;
        return true;
    }

    // 6. Execute current path step or mine goal ore at end of path.
    if (m_stepIdx >= (int)m_path.size())
    {
        if (!m_goalIsOre)
        {
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
            return true;
        }

        // Mine the target ore block at (m_goalX, m_goalY, m_goalZ).
        const int gid = blockIdLoaded(w, m_goalX, m_goalY, m_goalZ);
        if (!minerMatchesTarget(targetOreId, gid))
        {
            // Target mined! Scan immediate 3x3x3 vein neighbors, collect drops, pick next ore.
            ++m_minedCount;
            MC_LOG_INFO("miner", "mined ore #%d at (%d,%d,%d)\n", m_minedCount, m_goalX, m_goalY, m_goalZ);
            for (int vx = -2; vx <= 2; ++vx)
                for (int vy = -2; vy <= 2; ++vy)
                    for (int vz = -2; vz <= 2; ++vz)
                    {
                        const int nx = m_goalX + vx, ny = m_goalY + vy, nz = m_goalZ + vz;
                        if (ny > 0 && ny < 255 && minerMatchesTarget(targetOreId, blockIdLoaded(w, nx, ny, nz)))
                        {
                            if (m_oreHits.size() < 256)
                                m_oreHits.push_back({nx, ny, nz});
                        }
                    }
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
            tryPickupNearbyDrops(w, p);
            return true;
        }

        if (touchesLiquid(w, m_goalX, m_goalY, m_goalZ) && coverLiquidAround(mc, w, p, m_goalX, m_goalY, m_goalZ))
            return true; // placed a filler block this tick
        if (touchesLiquid(w, m_goalX, m_goalY, m_goalZ))
        {
            addBlacklist(m_goalX, m_goalY, m_goalZ, 2400);
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
            return true;
        }

        const double dx = (m_goalX + 0.5) - p->posX;
        const double dy = (m_goalY + 0.5) - p->posY;
        const double dz = (m_goalZ + 0.5) - p->posZ;
        if (dx * dx + dy * dy + dz * dz > 12.25)
        {
            // Too far away (partial path ended before reach); re-plan from here.
            beginSearch(w, p, m_goalX, m_goalY, m_goalZ, true);
            releaseInputs(mc);
            return true;
        }

        m_simForward = 0.0f;
        m_simStrafe = 0.0f;
        m_simJump = false;
        m_simSneak = false;

        int mineX = m_goalX, mineY = m_goalY, mineZ = m_goalZ;
        // Aim at target ore center (or slightly high if below us to avoid floor clipping).
        const double aimY = (m_goalY < py) ? (m_goalY + 0.78) : (m_goalY + 0.5);
        const bool aimed = aimAt(p, m_goalX + 0.5, aimY, m_goalZ + 0.5, 30.0f, 24.0f);

        MovingObjectPosition *mop = mc->objectMouseOver;
        if (mop != nullptr && mop->typeOfHit == EnumMovingObjectType::TILE)
        {
            if (mop->blockX != m_goalX || mop->blockY != m_goalY || mop->blockZ != m_goalZ)
            {
                const bool underFeet = (mop->blockX == px && mop->blockZ == pz && mop->blockY < py);
                if (!underFeet && !touchesLiquid(w, mop->blockX, mop->blockY, mop->blockZ))
                {
                    mineX = mop->blockX;
                    mineY = mop->blockY;
                    mineZ = mop->blockZ;
                }
            }
        }

        if (!ensureToolForBlock(mc, p, mineX, mineY, mineZ))
        {
            stopReasonEs = "Minero: sin herramienta adecuada";
            stopReasonEn = "Miner: no suitable tool";
            return false;
        }
        setAttackPressed(mc, aimed);

        if (++m_stepStuckTicks > 120)
        {
            addBlacklist(m_goalX, m_goalY, m_goalZ, 1200);
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
        }
        return true;
    }

    // Follow path step m_stepIdx.
    const PathStep &cur = m_path[m_stepIdx];
    const PathStep &prev = (m_stepIdx > 0) ? m_path[m_stepIdx - 1] : cur;

    if (m_stepIdx != m_lastStepIdx)
    {
        m_lastStepIdx = m_stepIdx;
        m_stepStuckTicks = 0;
    }

    // Verify no water/lava appeared near the step.
    if (!checkStepLiquidSafe(w, prev, cur))
    {
        if (m_hasGoal)
            addBlacklist(m_goalX, m_goalY, m_goalZ, 1200);
        if (!m_goalIsOre)
            m_exploreDir = (m_exploreDir + 1) & 3;
        m_hasGoal = false;
        m_path.clear();
        releaseInputs(mc);
        return true;
    }

    // Check if drifted off path.
    const double offX = p->posX - (prev.x + 0.5);
    const double offZ = p->posZ - (prev.z + 0.5);
    if (offX * offX + offZ * offZ > 9.0 || std::abs((int)std::floor(p->boundingBox->minY + 0.1) - prev.y) > 3)
    {
        beginSearch(w, p, m_goalX, m_goalY, m_goalZ, m_goalIsOre);
        releaseInputs(mc);
        return true;
    }

    // Sub-phase A: break any blocking block in the step (top-to-bottom).
    int blkX = 0, blkY = 0, blkZ = 0;
    if (findBlockingStepBlock(w, prev, cur, blkX, blkY, blkZ))
    {
        // Keep centered on prev block while digging so raycast doesn't clip corners.
        const double cx = prev.x + 0.5;
        const double cz = prev.z + 0.5;
        const double cdx = cx - p->posX;
        const double cdz = cz - p->posZ;
        const double cdist2 = cdx * cdx + cdz * cdz;

        const double aimY = (blkY < py) ? (blkY + 0.80) : (blkY + 0.5);
        const bool aimed = aimAt(p, blkX + 0.5, aimY, blkZ + 0.5, 30.0f, 24.0f);

        if (touchesLiquid(w, blkX, blkY, blkZ))
        {
            if (coverLiquidAround(mc, w, p, blkX, blkY, blkZ))
                return true; // placed a filler block this tick
            MC_LOG_INFO("miner", "could not cover liquid next to (%d,%d,%d): dropping goal\n", blkX, blkY, blkZ);
            if (m_hasGoal)
                addBlacklist(m_goalX, m_goalY, m_goalZ, 2400);
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
            return true;
        }

        int mineX = blkX, mineY = blkY, mineZ = blkZ;
        bool holdAttack = aimed;
        MovingObjectPosition *mop = mc->objectMouseOver;
        if (mop != nullptr && mop->typeOfHit == EnumMovingObjectType::TILE &&
            (mop->blockX != blkX || mop->blockY != blkY || mop->blockZ != blkZ))
        {
            const bool underFeet = (mop->blockX == px && mop->blockZ == pz && mop->blockY < py);
            if (!underFeet && !touchesLiquid(w, mop->blockX, mop->blockY, mop->blockZ))
            {
                mineX = mop->blockX;
                mineY = mop->blockY;
                mineZ = mop->blockZ;
            }
            else if (underFeet)
            {
                // Step slightly forward toward edge of prev so we clear our own floor block.
                holdAttack = false;
            }
        }

        if (!ensureToolForBlock(mc, p, mineX, mineY, mineZ))
        {
            stopReasonEs = "Minero: sin herramienta adecuada";
            stopReasonEn = "Miner: no suitable tool";
            return false;
        }

        if (cdist2 > 0.10)
        {
            // Gentle local centering relative to current yaw.
            const float yawRad = p->rotationYaw * (float)(kPi / 180.0);
            const double fwdX = -std::sin(yawRad), fwdZ = std::cos(yawRad);
            const double rightX = -fwdZ, rightZ = fwdX;
            const double invD = 1.0 / std::sqrt(cdist2);
            const double nx = cdx * invD, nz = cdz * invD;
            m_simForward = (float)(nx * fwdX + nz * fwdZ) * 0.45f;
            m_simStrafe = (float)-(nx * rightX + nz * rightZ) * 0.45f;
        }
        else if (!holdAttack && blkY < py)
        {
            // Nudge slightly toward the step block so ray clears current floor edge.
            m_simForward = 0.35f;
            m_simStrafe = 0.0f;
        }
        else
        {
            m_simForward = 0.0f;
            m_simStrafe = 0.0f;
        }
        m_simJump = false;
        m_simSneak = false;
        setAttackPressed(mc, holdAttack);

        if (++m_stepStuckTicks > 160)
        {
            if (m_hasGoal)
                addBlacklist(m_goalX, m_goalY, m_goalZ, 1200);
            m_hasGoal = false;
            m_path.clear();
            releaseInputs(mc);
        }
        return true;
    }

    // Sub-phase B: step blocks are clear -> walk/jump to cur.
    setAttackPressed(mc, false);
    const double tx = cur.x + 0.5;
    const double tz = cur.z + 0.5;
    const double dx = tx - p->posX;
    const double dz = tz - p->posZ;
    const double distXZ = std::sqrt(dx * dx + dz * dz);
    const double dyFoot = std::abs(p->boundingBox->minY - (double)cur.y);

    if (distXZ < 0.30 && dyFoot < 0.35)
    {
        ++m_stepIdx;
        m_simForward = 0.0f;
        m_simStrafe = 0.0f;
        m_simJump = false;
        return true;
    }

    const double lookPitchTarget = (cur.action == ACT_DESCEND) ? (p->posY - 0.5) : p->posY;
    aimAt(p, tx, lookPitchTarget, tz, 32.0f, 18.0f);

    // Compute forward/strafe relative to actual facing yaw so we move cleanly even while turning.
    const float yawRad = p->rotationYaw * (float)(kPi / 180.0);
    const double fwdX = -std::sin(yawRad), fwdZ = std::cos(yawRad);
    const double rightX = -fwdZ, rightZ = fwdX;
    const double invD = (distXZ > 1e-5) ? (1.0 / distXZ) : 0.0;
    const double ux = dx * invD, uz = dz * invD;
    const float speedScale = (distXZ < 0.40) ? 0.55f : 0.78f;
    m_simForward = (float)(ux * fwdX + uz * fwdZ) * speedScale;
    m_simStrafe = (float)-(ux * rightX + uz * rightZ) * speedScale;
    m_simJump = (cur.action == ACT_ASCEND && distXZ < 1.25 && p->boundingBox->minY < (double)cur.y - 0.05) ||
                p->isInWater() ||
                (p->isCollidedHorizontally && m_stepStuckTicks > 15);
    m_simSneak = false;
    // A water current pinning the bot against a block (user 26-11): keep swimming up and
    // side-step one way, then the other, to get out of the flow.
    if (p->isInWater() && m_stepStuckTicks > 30)
    {
        m_simJump = true;
        m_simStrafe = ((m_stepStuckTicks / 20) & 1) ? 0.8f : -0.8f;
        if (m_stepStuckTicks == 31)
            MC_LOG_INFO("miner", "stuck in water at (%.1f,%.1f,%.1f): swimming out\n", p->posX, p->posY, p->posZ);
    }

    if (++m_stepStuckTicks > 80)
    {
        if (m_hasGoal)
            addBlacklist(m_goalX, m_goalY, m_goalZ, 1200);
        if (!m_goalIsOre)
            m_exploreDir = (m_exploreDir + 1) & 3;
        m_hasGoal = false;
        m_path.clear();
        releaseInputs(mc);
    }
    return true;
}

void AdminMiner::renderOverlay(Minecraft *mc, float pt) const
{
    if (mc == nullptr || mc->renderViewEntity == nullptr || m_path.size() < 2)
        return;
    EntityLivingBase *view = mc->renderViewEntity;
    const double vx = view->lastTickPosX + (view->posX - view->lastTickPosX) * (double)pt;
    const double vy = view->lastTickPosY + (view->posY - view->lastTickPosY) * (double)pt;
    const double vz = view->lastTickPosZ + (view->posZ - view->lastTickPosZ) * (double)pt;

    renderColor4f(0.2f, 1.0f, 0.4f, 0.9f);
    Tessellator *t = &Tessellator::instance;
    t->startDrawing(renderPrimitiveValue(RenderPrimitive::Lines));
    const size_t start = (size_t)std::max(0, m_stepIdx - 1);
    for (size_t i = start; i + 1 < m_path.size(); ++i)
    {
        t->addVertex(m_path[i].x + 0.5 - vx, m_path[i].y + 0.1 - vy, m_path[i].z + 0.5 - vz);
        t->addVertex(m_path[i + 1].x + 0.5 - vx, m_path[i + 1].y + 0.1 - vy, m_path[i + 1].z + 0.5 - vz);
    }
    t->draw();
}
