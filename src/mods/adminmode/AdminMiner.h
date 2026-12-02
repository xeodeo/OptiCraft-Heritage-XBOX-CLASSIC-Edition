#pragma once

#include <cstdint>
#include <memory>
#include <vector>

class Block;
class EntityPlayerSP;
class Minecraft;
class MovementInput;
class World;

// Autonomous ore-mining bot for AdminModeMod ("Minero" / "Miner").
// Scans loaded chunks incrementally up to radius 32, plans bounded A* paths
// (walk, jump 1, fall <= 3, 1-block staircase down, never vertical shafts,
// avoiding lava/water), aims/walks/mines via simulated controller inputs,
// switches to the best inventory tool, collects drops, and stops safely.
class AdminMiner
{
public:
    AdminMiner();
    ~AdminMiner();

    void reset(Minecraft *mc);
    void onWorldChanged(Minecraft *mc);

    // Called from AdminModeMod::tickPrimary() when Miner is active.
    // Returns false if Miner stopped itself (sets *stopReasonEs/*stopReasonEn).
    bool tick(Minecraft *mc, EntityPlayerSP *p, int targetOreId,
              const char *&stopReasonEs, const char *&stopReasonEn);

    // Called from EntityPlayerSP::onLivingUpdate() right after MovementInput::updatePlayerMoveState.
    void applyMovement(EntityPlayerSP *p, MovementInput *input) const;

    bool isActiveFor(const EntityPlayerSP *p) const;

    // World overlay debug/visual path preview (lightweight line strip, optional).
    void renderOverlay(Minecraft *mc, float partialTicks) const;

    int minedCount() const { return m_minedCount; }

private:
    enum Action : std::uint8_t
    {
        ACT_START = 0,
        ACT_WALK,
        ACT_ASCEND,
        ACT_DESCEND
    };

    struct BlockPos
    {
        int x, y, z;
        bool operator==(const BlockPos &o) const { return x == o.x && y == o.y && z == o.z; }
    };

    struct PathStep
    {
        int x, y, z;
        Action action;
    };

    struct BlacklistEntry
    {
        int x, y, z;
        int expireTick;
    };

    struct AStarNode
    {
        int x, y, z;
        float g;
        float f;
        int16_t parent;
        uint8_t action;
        uint8_t state; // 0 = unused, 1 = open, 2 = closed
    };

    // Fixed-size scratch buffer (~60 KB) allocated only while Miner is active.
    struct SearchScratch
    {
        static constexpr int MAX_NODES = 2048;
        static constexpr int HASH_SIZE = 4096; // power of 2
        AStarNode nodes[MAX_NODES];
        uint16_t heap[MAX_NODES];
        int16_t hashTable[HASH_SIZE];
        int nodeCount = 0;
        int heapSize = 0;
        int closedCount = 0;
        int bestNode = -1;
        float bestH = 1e30f;
        int startX = 0, startY = 0, startZ = 0;
        int goalX = 0, goalY = 0, goalZ = 0;
        bool goalIsOre = false;
        bool active = false;
    };

    // Scanner & target selection
    void stepScan(World *w, EntityPlayerSP *p, int targetOreId);
    bool pickNextTarget(World *w, EntityPlayerSP *p, int targetOreId);
    bool isBlacklisted(int x, int y, int z) const;
    void addBlacklist(int x, int y, int z, int durationTicks);

    // Block / world queries (loaded chunks only, zero chunk generation)
    static int blockIdLoaded(World *w, int x, int y, int z);
    static bool isLiquidId(int id);
    static bool touchesLiquid(World *w, int x, int y, int z);
    static bool canWalkThrough(World *w, int x, int y, int z);
    static bool canStandOn(World *w, int x, int y, int z);
    float blockPassCost(World *w, EntityPlayerSP *p, int x, int y, int z, bool canBreak) const;

    // Tool & inventory checks
    int findBestToolSlot(EntityPlayerSP *p, Block *b, bool &hasAnyValid) const;
    bool ensureToolForBlock(Minecraft *mc, EntityPlayerSP *p, int bx, int by, int bz);
    bool hasSuitablePickaxeForTarget(EntityPlayerSP *p, int targetOreId) const;
    static bool isInventoryFull(EntityPlayerSP *p, int targetOreId);

    // Safety / user-input checks
    bool detectManualInput(Minecraft *mc);

    // A* search (time-sliced)
    void beginSearch(World *w, EntityPlayerSP *p, int gx, int gy, int gz, bool goalIsOre);
    int stepSearch(World *w, EntityPlayerSP *p, int budgetNodes);
    void extractPath(int endNode);
    static int hashCoord(int x, int y, int z);
    int findOrAddNode(int x, int y, int z);
    void heapPush(int nodeIdx);
    int heapPop();
    void heapFixUp(int heapIdx);
    void heapFixDown(int heapIdx);

    // Execution helpers
    void releaseInputs(Minecraft *mc);
    void setAttackPressed(Minecraft *mc, bool pressed);
    bool aimAt(EntityPlayerSP *p, double tx, double ty, double tz, float maxYawStep, float maxPitchStep);
    bool findBlockingStepBlock(World *w, const PathStep &prev, const PathStep &cur,
                               int &outX, int &outY, int &outZ) const;
    bool checkStepLiquidSafe(World *w, const PathStep &prev, const PathStep &cur) const;
    // Filler blocks: cover lava/water next to a block before breaking it (like Baritone's throwaway blocks).
    int findFillerSlot(EntityPlayerSP *p) const;
    bool coverLiquidAround(Minecraft *mc, World *w, EntityPlayerSP *p, int x, int y, int z);
    bool tryPickupNearbyDrops(World *w, EntityPlayerSP *p);

    std::unique_ptr<SearchScratch> m_scratch;

    // Incremental radius-32 scan
    std::vector<BlockPos> m_oreHits;
    std::vector<BlockPos> m_oreScan;
    int m_scanStep;
    int m_scanCX, m_scanCY, m_scanCZ;
    int m_scanTargetId;
    bool m_scanCompleted;

    // Path & target state
    std::vector<PathStep> m_path;
    int m_stepIdx;
    bool m_hasGoal;
    int m_goalX, m_goalY, m_goalZ;
    bool m_goalIsOre;
    int m_exploreDir;
    int m_exploreDist;

    // Pickup & mining state
    bool m_collectingDrop;
    int m_collectTicks;
    double m_dropX, m_dropY, m_dropZ;

    // Stuck & arming state
    int m_tick;
    int m_eatTicks = 0;      // > 0 while eating (use-item held)
    bool m_canCover = false; // a filler block (dirt/cobble/stone/netherrack) is in the hotbar this tick
    int m_coverRestoreSlot = -1;
    float m_lastPickScore = 0.0f; // score of the ore pickNextTarget chose
    int m_coverAim = 0, m_coverWait = 0;
    int m_coverLastX = 0, m_coverLastY = -1, m_coverLastZ = 0, m_coverSameCount = 0;
    int m_coverTries = 0;    // filler blocks placed for the current search/goal
    int m_eatPrevSlot = -1;  // hotbar slot to go back to after eating
    int m_stepStuckTicks;
    int m_lastStepIdx;
    int m_minedCount;
    bool m_forcingAttack;
    bool m_padArmed;
    int m_armDelay;
    long m_startFreeKb;

    // Simulated movement for EntityPlayerSP::onLivingUpdate
    const EntityPlayerSP *m_activePlayer;
    float m_simForward;
    float m_simStrafe;
    bool m_simJump;
    bool m_simSneak;

    std::vector<BlacklistEntry> m_blacklist;
};
