#include "Brain1165.h"
#include "World.h"
#include "GameRules.h"
#include "mods/adminmode/AdminHooks.h"
#include "DynamicLights.h"
#include "EntityList.h"
#include "NBTTagCompound.h"
#include "PortalTransferQueue.h"
#include "Teleporter.h"
#include "mods/ModManager.h"
#include "EntitySheep.h"
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
#include "EntityVillager.h"
#endif
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <typeinfo>
#include "platform/Log.h"
#include "platform/WorldLoadTrace.h"
#include "platform/Diagnostics.h"
#include "platform/PlatformTuning.h"
#include "PocketOptimizations.h"
#if PLATFORM_PS2
#include "ps2/diagnostics/Ps2OptimizationValidation.h"
#endif
#if PLATFORM_PC_LEGACY || PLATFORM_XBOX
#include "pc/world/PcLegacyTickScheduler.h"
#endif
#if (PLATFORM_PC_LEGACY && PC_LEGACY_TICK_SCHEDULER) || (PLATFORM_XBOX && XBOX_CHUNK_TICK_SCHEDULER)
#define WORLD_CHUNK_TICK_SCHEDULER 1
#else
#define WORLD_CHUNK_TICK_SCHEDULER 0
#endif
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
// Defined in client/Minecraft.cpp; see the matching comment in ChunkProvider.cpp
// for the sibling counters this timer family belongs to. TickUpdates() is the last
// unmeasured piece of World::tick() -- populate/lighting/unloadSave together cannot
// account for the observed 1.7-1.9s "world" spikes, and this is the one call in
// tick() with no time bound at all: it drains up to 1000 scheduled updates per
// call (see World::TickUpdates below), each of which can run an arbitrary
// Block::updateTick() and schedule more.
// scheduledTickTreeSet.size() sampled right before TickUpdates() drains it --
// confirms whether a tickUpdates spike is the 1000-per-call cap saturating.
// Around SpawnerAnimals::performSpawning() below -- the next untimed candidate
// once populate/lighting/unloadSave/tickUpdates all measured near-zero during
// the observed "world" spikes.
// mobSpawn also measured near-zero, which exonerates every named sub-phase of
// World::tick() -- yet the "world" bucket itself still showed 1.7-1.9s spikes
// (2026-08-12 log). The one call left inside tick() with no timer at all is
// saveWorld() -> saveLevel(), gated behind autosavePeriod rather than firing
// every tick, which is exactly why it evaded the earlier per-tick suspects.
// Split into its two halves (World.cpp's saveLevel(), below) since it's not
// yet known which one is actually expensive on console storage.
#endif

#include <limits>
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>
#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
#include <cstdio> // the randomBlocks per-branch breakdown
#endif

#include "java/System.h"
#include "IMob.h"

// Xbox log builds only: the Nether shows 100-220 ms "randomBlocks" and
// 100-130 ms "blockUpdates" ticks, and the phase timer cannot say which block
// costs it. This blames every updateTick on its block id (plus the per-chunk
// light work for random ticks) and, when one call goes over the threshold,
// logs the three worst ids. Compiled out of the normal builds.
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
#define WORLD_TICK_BLAME 1
#include "platform/Log.h"
namespace
{
// Synchronous light floods (updateLightByType) since the last finish(): time,
// count and cells written, so a slow tick can be told apart as light or not.
long long s_floodNs = 0;
int s_floodCount = 0;
long long s_floodCells = 0;
// One flowing-lava or falling-gravel tick cost 40-100 ms on the console with no
// light flood (07-12-2026): split the block write itself (chunk set), the
// render notification (mark) and the neighbour notifications (neigh). Nested
// calls count in both, so read them as "where", not as a sum.
long long s_chunkSetNs = 0;
long long s_markNs = 0;
long long s_neighNs = 0;
struct BlameTimer
{
    long long &sink;
    long long start;
    explicit BlameTimer(long long &target) : sink(target), start(System::nanoTime()) {}
    ~BlameTimer() { sink += System::nanoTime() - start; }
};
struct TickBlame
{
    long long ns[4096];
    int count[4096];
    long long maxNs[4096];
    int touched[512];
    int touchedCount = 0;
    long long extraNs = 0;
    long long probeNs = 0;

    void add(int id, long long dt)
    {
        if (id <= 0 || id >= 4096)
            return;
        if (count[id] == 0 && touchedCount < 512)
            touched[touchedCount++] = id;
        ns[id] += dt;
        if (dt > maxNs[id])
            maxNs[id] = dt;
        ++count[id];
    }

    void finish(const char *phase, long long totalNs)
    {
        if (totalNs >= 40LL * 1000000LL)
        {
            int best[3] = {0, 0, 0};
            for (int i = 0; i < touchedCount; ++i)
            {
                const int id = touched[i];
                for (int r = 0; r < 3; ++r)
                {
                    if (best[r] == 0 || ns[id] > ns[best[r]])
                    {
                        for (int k = 2; k > r; --k)
                            best[k] = best[k - 1];
                        best[r] = id;
                        break;
                    }
                }
            }
            MC_LOG_INFO("world", "%s %.1fms flood=%.1fms/%d cells=%ld set=%.1f mark=%.1f neigh=%.1f light=%.1fms probe=%.1fms ids=%d | %d:%.1fms/%d(max %.1f) %d:%.1fms/%d %d:%.1fms/%d\n",
                        phase, (double)totalNs / 1e6, (double)s_floodNs / 1e6, s_floodCount, (long)s_floodCells,
                        (double)s_chunkSetNs / 1e6, (double)s_markNs / 1e6, (double)s_neighNs / 1e6,
                        (double)extraNs / 1e6, (double)probeNs / 1e6, touchedCount,
                        best[0], best[0] ? (double)ns[best[0]] / 1e6 : 0.0, best[0] ? count[best[0]] : 0,
                        best[0] ? (double)maxNs[best[0]] / 1e6 : 0.0,
                        best[1], best[1] ? (double)ns[best[1]] / 1e6 : 0.0, best[1] ? count[best[1]] : 0,
                        best[2], best[2] ? (double)ns[best[2]] / 1e6 : 0.0, best[2] ? count[best[2]] : 0);
        }
        for (int i = 0; i < touchedCount; ++i)
        {
            ns[touched[i]] = 0;
            maxNs[touched[i]] = 0;
            count[touched[i]] = 0;
        }
        touchedCount = 0;
        extraNs = 0;
        probeNs = 0;
        s_floodNs = 0;
        s_floodCount = 0;
        s_floodCells = 0;
        s_chunkSetNs = 0;
        s_markNs = 0;
        s_neighNs = 0;
    }
};
TickBlame s_randomBlame = {};
TickBlame s_scheduledBlame = {};
}
#endif
#include "java/Arithmetic.h"
#include "IBlockAccess.h"
#include "WorldProvider.h"
#include "Direction.h"
#include "WorldType.h"
#include "WorldHeight.h"
#include "WorldInfo.h"
#include "WorldSettings.h"
#include "MapStorage.h"
#include "ISaveHandler.h"
#include "SaveHandler.h"
#include "ChunkProvider.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "ChunkProviderLoadOrGenerate.h"
#include "MathHelper.h"
#include "IChunkProvider.h"
#include "SpawnListEntry.h"
#include "IProgressUpdate.h"
#include "Chunk.h"
#include "Decorate1710.h"
#include "BlockHalfSlab.h"
#include "BlockHopper.h"
#include "BlockSnow.h"
#include "BlockStairs.h"
#include "WorldGeneratorBonusChest.h"
#include "WeightedRandomChestContent.h"
#include "Item.h"
#include "ChunkPosition.h"
#include "ExtendedBlockStorage.h"
#include "Material.h"
#include "Block.h"
#include "BlockGrass.h"
#include "BlockTallGrass.h"
#include "BlockVine.h"
#include "IWorldAccess.h"
#include "EnumSkyBlock.h"
#include "Vec3D.h"
#include "VillageCollection.h"
#include "VillageSiege.h"
#include "scoreboard/Scoreboard.h"
#include "scoreboard/ScoreboardSaveData.h"
#include "Entity.h"
#include "AxisAlignedBB.h"
#include "WorldChunkManager.h"
#include "BiomeGenBase.h"
#include "NextTickListEntry.h"
#include "TileEntity.h"
#include "TileEntityPiston.h"
#include "ThreadedFileIOBase.h"
#include "BlockFire.h"
#include "BlockFluid.h"
#include "Explosion.h"
#include "MetadataChunkBlock.h"
#include "SpawnerAnimals.h"
#include "EntityMob.h"
#include "EntityCreature.h"
#include "EntityAnimal.h"
#include "EntityWaterMob.h"
#include "ChunkCoordIntPair.h"
#include "EntityLightningBolt.h"
#include "ChunkCache.h"
#include "PathFinder.h"
#include "ChunkCoordinates.h"
#include "MovingObjectPosition.h"
#include "PathEntity.h"
#include "MapDataBase.h"
#include "NBTTagCompound.h"
#include "EnumCreatureType.h"
#include "Container.h"
#include "IInventory.h"
#include "ItemStack.h"
#include "EnumStatus.h"
#include "IChunkLoader.h"
#include "BlockLeaves.h"
#include "client/Minecraft.h"
#include "platform/PlatformCompat.h"
#include "platform/Profiler.h"
#include "platform/WorkProfiler.h"
#include "platform/ExtendedProfiler.h"
#include "xbox/system/XboxWatchdog.h"
#if PLATFORM_FAST_BLOCK_COLLISIONS || PLATFORM_EARLY_COLLISION_EXIT || PLATFORM_FLOAT_COLLISION_SWEEP
#include "platform/world/PlatformBlockCollisionSweeper.h"
#endif
#include "platform/world/StreamingFrameBudget.h"

#if PLATFORM_BOUNDED_WORLD
static int_t platformFindTopSpawnBlockY(World *world, int_t x, int_t z)
{
    // Find the highest solid block at the chosen spawn column. Vanilla Beta
    // keeps SpawnY around 64 and lets the player fall/resolve collision, but a
    // bounded chunk cache can delay player ticking. A resolved surface Y
    // prevents the player from appearing far above the terrain while the world
    // finishes loading.
    WorldInfo *wi = world != nullptr ? world->getWorldInfo() : nullptr;
    const bool isFlatWorld = (wi != nullptr && wi->getTerrainType() == WorldType::FLAT);
    for (int_t y = WorldHeight::MAX_Y; y >= 0; --y)
    {
        int_t id = world->getBlockId(x, y, z);
        if (id <= 0)
            continue;

        Block *block = Block::blocksList[id];
        if (block != nullptr && block->blockMaterial != nullptr &&
            (block->blockMaterial->getIsSolid() || (isFlatWorld && block->blockMaterial->getIsLiquid())))
            return isFlatWorld ? (y + 1) : y;
    }

    return 64;
}
#endif

// Static initialization
int World::lightingUpdatesScheduled = 0;
long_t World::lastAutosaveMillis = 0;
static constexpr int_t UPDATE_LCG_INCREMENT = 1013904223;

static std::uint64_t packChunkCoordKey(int_t x, int_t z)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32)
         | static_cast<std::uint32_t>(z);
}

static int_t unpackChunkCoordX(std::uint64_t key)
{
    return JavaArithmetic::intFromBits(static_cast<uint_t>(key >> 32));
}

static int_t unpackChunkCoordZ(std::uint64_t key)
{
    return JavaArithmetic::intFromBits(static_cast<uint_t>(key));
}

// Java's World only drops references to removed entities and lets the GC decide when
// to destroy them.  Minecraft keeps independent strong references to the local player
// and camera, so the C++ World must not delete either object while those references are
// still active.
static bool isActiveClientEntity(Entity *entity)
{
    Minecraft *mc = Minecraft::getMinecraft();
    return mc != nullptr &&
           (static_cast<void *>(mc->thePlayer) == static_cast<void *>(entity) ||
            static_cast<void *>(mc->thePlayerOne) == static_cast<void *>(entity) ||
            static_cast<void *>(mc->thePlayer2) == static_cast<void *>(entity) ||
            static_cast<void *>(mc->renderViewEntity) == static_cast<void *>(entity));
}

static void deleteWorldOwnedEntity(Entity *entity)
{
    if (!isActiveClientEntity(entity))
        delete entity;
}

static void pushUniqueTileEntity(std::vector<TileEntity *> &list, TileEntity *tileEntity)
{
    if (tileEntity != nullptr && std::find(list.begin(), list.end(), tileEntity) == list.end())
        list.push_back(tileEntity);
}

void World::notifyTileEntityRenderersRemoved(TileEntity *tileEntity)
{
    if (tileEntity == nullptr)
        return;
    for (IWorldAccess *access : worldAccesses)
        access->doNothingWithTileEntity(tileEntity->xCoord, tileEntity->yCoord, tileEntity->zCoord, tileEntity);
}

void World::detachTileEntityForChunkUnload(TileEntity *tileEntity)
{
    if (tileEntity == nullptr)
        return;
    notifyTileEntityRenderersRemoved(tileEntity);
    loadedTileEntityList.erase(std::remove(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity), loadedTileEntityList.end());
    tileEntitiesToAdd.erase(std::remove(tileEntitiesToAdd.begin(), tileEntitiesToAdd.end(), tileEntity), tileEntitiesToAdd.end());
}

// Java kept a removed TileEntity alive for as long as an open GuiFurnace/
// GuiChest referenced it: the container went on writing into an object the
// world no longer owned, and the player was eventually kicked out by the
// isUsableByPlayer() check in EntityPlayer::onUpdate. Here the same removal
// frees the object -- along with the ItemStacks it owns -- so every path that
// deletes a TileEntity has to close the screens pointing at it FIRST, while the
// pointer is still dereferenceable. Otherwise the next isUsableByPlayer() runs
// through a freed vtable (the Wii ISI / PS2 unaligned-PC crashes) and, when it
// happens to survive, Chunk::getChunkBlockTileEntity quietly manufactures an
// empty replacement -- which is what looked like "the furnace ate my items".
void World::closeContainersUsing(TileEntity *tileEntity)
{
    IInventory *iinventory = dynamic_cast<IInventory *>(tileEntity);
    if (iinventory == nullptr)
        return;
    for (EntityPlayer *player : playerEntities)
    {
        if (player == nullptr || player->craftingInventory == nullptr)
            continue;
        if (player->craftingInventory == player->inventorySlots)
            continue;
        if (player->craftingInventory->usesInventory(iinventory))
            player->closeScreen();
    }
}


WorldChunkManager* World::getWorldChunkManager()
{
    return worldProvider->worldChunkMgr;
}

World::~World()
{
    releaseOwnedResources();
}

void World::releaseOwnedResources()
{
    // The same object can appear in the world list, a chunk list and an unload
    // queue.  Destroy each allocation once, after providers no longer use it.
    std::unordered_set<Entity *> entities;
    entities.insert(loadedEntityList.begin(), loadedEntityList.end());
    entities.insert(unloadedEntityList.begin(), unloadedEntityList.end());
    entities.insert(weatherEffects.begin(), weatherEffects.end());
    entities.insert(playerEntities.begin(), playerEntities.end());

    std::unordered_set<TileEntity *> tileEntities;
    tileEntities.insert(loadedTileEntityList.begin(), loadedTileEntityList.end());
    tileEntities.insert(tileEntitiesToAdd.begin(), tileEntitiesToAdd.end());

    // Brain1165 memories cache id -> pointer per World; drop this world's
    // table before its entities are freed below.
    B1165::Refs::clear(this);

    delete pathfinderCache;
    pathfinderCache = nullptr;

    delete chunkProvider;
    chunkProvider = nullptr;

    for (Entity *entity : entities)
        deleteWorldOwnedEntity(entity);
    for (TileEntity *tileEntity : tileEntities)
        delete tileEntity;
    // lightingToUpdate now holds MetadataChunkBlock by value; nothing to free.
    for (NextTickListEntry *entry : field_94579_S)
        delete entry;
    field_94579_S.clear();
    for (NextTickListEntry *entry : scheduledTickTreeSet)
        delete entry;
#if PLATFORM_PC_LEGACY || PLATFORM_XBOX
    delete pcLegacyTickScheduler;
    pcLegacyTickScheduler = nullptr;
#endif

    delete villageSiegeObj;
    villageSiegeObj = nullptr;
    delete villageCollectionObj;
    villageCollectionObj = nullptr;
    if (worldScoreboard != nullptr)
        worldScoreboard->setSaveData(nullptr);
    delete worldProvider;
    worldProvider = nullptr;
    delete worldInfo;
    worldInfo = nullptr;
    if (ownsMapStorage)
        delete mapStorage;
    mapStorage = nullptr;
    delete worldScoreboard;
    worldScoreboard = nullptr;
    if (ownsSaveHandler)
        delete saveHandler;
    saveHandler = nullptr;
}

void World::initScoreboard()
{
    if (worldScoreboard == nullptr)
        worldScoreboard = new Scoreboard();
    if (mapStorage == nullptr)
        return;

    auto factory = [](const std::string &name) -> MapDataBase * {
        return new ScoreboardSaveData(name);
    };
    ScoreboardSaveData *data = dynamic_cast<ScoreboardSaveData *>(mapStorage->loadData("scoreboard", factory));
    if (data == nullptr)
    {
        data = new ScoreboardSaveData("scoreboard");
        mapStorage->setData("scoreboard", data);
    }
    data->setScoreboard(worldScoreboard);
}

World::World(ISaveHandler* saveHandler, const jstring& name, WorldProvider* worldProvider, long_t seed)
{
    scheduledUpdatesAreImmediate = false;
    lightingToUpdate.clear();
    loadedEntityList.clear();
    entityCountsDirty = true;
    unloadedEntityList.clear();
    scheduledTickTreeSet.clear();
    scheduledTickSet.clear();
    scheduledTickOrder.clear();
    field_94579_S.clear();
    loadedTileEntityList.clear();
    tileEntitiesToAdd.clear();
    playerEntities.clear();
    weatherEffects.clear();
    field_1019_F = 0xffffffL;
    skylightSubtracted = 0;
    thunderTime = 0;
    field_27172_i = 0;
    editingBlocks = false;
    lockTimestamp = System::currentTimeMillis();
    autosavePeriod = PLATFORM_AUTOSAVE_PERIOD_TICKS;
    isNewWorld = false;
    worldAccesses.clear();
    collidingBoundingBoxes.clear();
    lightingUpdatesCounter = 0;
    spawnHostileMobs = true;
    spawnPeacefulMobs = true;
    positionsToUpdate.clear();
    soundCounter = rand.nextInt(12000);
    entitiesWithinAABBExcludingEntity.clear();
    multiplayerWorld = false;
    
    this->saveHandler = saveHandler;
    this->worldInfo = new WorldInfo(seed, name);
    this->worldProvider = worldProvider;
    this->mapStorage = new MapStorage(saveHandler);
    initScoreboard();
    this->villageCollectionObj = new VillageCollection(this);
    this->villageSiegeObj = new VillageSiege(this);
    
    worldProvider->registerWorld(this);
    chunkProvider = getChunkProvider();
    calculateInitialSkylight();
    initializeWeatherStrengths();
}

World::World(World* world, WorldProvider* worldProvider)
{
    scheduledUpdatesAreImmediate = false;
    lightingToUpdate.clear();
    loadedEntityList.clear();
    entityCountsDirty = true;
    unloadedEntityList.clear();
    scheduledTickTreeSet.clear();
    scheduledTickSet.clear();
    scheduledTickOrder.clear();
    field_94579_S.clear();
    loadedTileEntityList.clear();
    tileEntitiesToAdd.clear();
    playerEntities.clear();
    weatherEffects.clear();
    field_1019_F = 0xffffffL;
    skylightSubtracted = 0;
    thunderTime = 0;
    field_27172_i = 0;
    editingBlocks = false;
    lockTimestamp = System::currentTimeMillis();
    autosavePeriod = PLATFORM_AUTOSAVE_PERIOD_TICKS;
    isNewWorld = false;
    worldAccesses.clear();
    collidingBoundingBoxes.clear();
    lightingUpdatesCounter = 0;
    spawnHostileMobs = true;
    spawnPeacefulMobs = true;
    naturalMobSpawningEnabled = world->naturalMobSpawningEnabled;
    positionsToUpdate.clear();
    soundCounter = rand.nextInt(12000);
    entitiesWithinAABBExcludingEntity.clear();
    multiplayerWorld = false;
    
    this->lockTimestamp = world->lockTimestamp;
    this->saveHandler = world->saveHandler;
    this->ownsSaveHandler = world->ownsSaveHandler;
    world->ownsSaveHandler = false;
    this->worldInfo = new WorldInfo(world->worldInfo);
    this->mapStorage = new MapStorage(saveHandler);
    initScoreboard();
    world->transferPortalQueueTo(this);
    this->worldProvider = worldProvider;
    this->villageCollectionObj = new VillageCollection(this);
    this->villageSiegeObj = new VillageSiege(this);
    
    worldProvider->registerWorld(this);
    chunkProvider = getChunkProvider();
    calculateInitialSkylight();
    initializeWeatherStrengths();
}

void World::setMapStorage(MapStorage *storage)
{
    if (worldScoreboard != nullptr)
        worldScoreboard->setSaveData(nullptr);
    if (ownsMapStorage)
        delete mapStorage;
    mapStorage = storage;
    ownsMapStorage = false;
    initScoreboard();
}

World::World(ISaveHandler* saveHandler, const jstring& name, WorldSettings* settings)
    : World(saveHandler, name, settings, nullptr)
{
}

World::World(ISaveHandler* saveHandler, const jstring& name, WorldSettings* settings, WorldProvider* worldProvider)
{
    WORLD_LOAD_STAGE("World ctor");
    WorldLoadTrace::step("fields");
    scheduledUpdatesAreImmediate = false;
    lightingToUpdate.clear();
    loadedEntityList.clear();
    entityCountsDirty = true;
    unloadedEntityList.clear();
    scheduledTickTreeSet.clear();
    scheduledTickSet.clear();
    scheduledTickOrder.clear();
    field_94579_S.clear();
    loadedTileEntityList.clear();
    tileEntitiesToAdd.clear();
    playerEntities.clear();
    weatherEffects.clear();
    field_1019_F = 0xffffffL;
    skylightSubtracted = 0;
    thunderTime = 0;
    field_27172_i = 0;
    editingBlocks = false;
    lockTimestamp = System::currentTimeMillis();
    autosavePeriod = PLATFORM_AUTOSAVE_PERIOD_TICKS;
    isNewWorld = false;
    worldAccesses.clear();
    collidingBoundingBoxes.clear();
    lightingUpdatesCounter = 0;
    spawnHostileMobs = true;
    spawnPeacefulMobs = true;
    positionsToUpdate.clear();
    soundCounter = rand.nextInt(12000);
    entitiesWithinAABBExcludingEntity.clear();
    multiplayerWorld = false;

    this->saveHandler = saveHandler;
    // Running out of memory in here (the spawn search generates chunks and
    // the 1.7.10 structure searches) used to leak everything already made --
    // chunk provider, its chunks, world info, map storage, the save handler --
    // because a constructor that throws never runs its destructor. The 1.7.10
    // console then sat at ~200 KB free and every later world failed too
    // (buzon 239). Free what was made, then let the OOM path go on.
    try
    {
        WorldLoadTrace::step("mapStorage");
        this->mapStorage = new MapStorage(saveHandler);
        WorldLoadTrace::step("loadWorldInfo");
        this->worldInfo = saveHandler->loadWorldInfo();
        this->isNewWorld = (this->worldInfo == nullptr);

        WorldLoadTrace::step("worldProvider");
        if (worldProvider != nullptr)
        {
            this->worldProvider = worldProvider;
        }
        else if (this->worldInfo != nullptr && this->worldInfo->getDimension() != 0)
        {
            this->worldProvider = WorldProvider::getProviderForDimension(this->worldInfo->getDimension());
        }
        else
        {
            this->worldProvider = WorldProvider::getProviderForDimension(0);
        }

        WorldLoadTrace::step("worldInfo");
        bool newWorld = false;
        if (this->worldInfo == nullptr)
        {
            this->worldInfo = new WorldInfo(settings, name);
            newWorld = true;
        }
        else
        {
            this->worldInfo->setWorldName(name);
        }

        WorldLoadTrace::step("villages");
        initScoreboard();
        this->villageCollectionObj = new VillageCollection(this);
        this->villageSiegeObj = new VillageSiege(this);
        WorldLoadTrace::step("registerWorld");
        this->worldProvider->registerWorld(this);
        WorldLoadTrace::step("chunkProvider");
        this->chunkProvider = getChunkProvider();

        WorldLoadTrace::step("initialSpawn");
        if (newWorld)
            getInitialSpawnLocation();

        WorldLoadTrace::step("initialSkylight");
        calculateInitialSkylight();
        WorldLoadTrace::step("weather");
        initializeWeatherStrengths();
    }
    catch (...)
    {
        releaseOwnedResources();
        throw;
    }
}

World::World(ISaveHandler* saveHandler, const jstring& name, long_t seed)
    : World(saveHandler, name, seed, nullptr)
{
}

World::World(ISaveHandler* saveHandler, const jstring& name, long_t seed, WorldProvider* worldProvider)
{
    WORLD_LOAD_STAGE("World ctor");
    WorldLoadTrace::step("fields");
    scheduledUpdatesAreImmediate = false;
    lightingToUpdate.clear();
    loadedEntityList.clear();
    entityCountsDirty = true;
    unloadedEntityList.clear();
    scheduledTickTreeSet.clear();
    scheduledTickSet.clear();
    scheduledTickOrder.clear();
    field_94579_S.clear();
    loadedTileEntityList.clear();
    tileEntitiesToAdd.clear();
    playerEntities.clear();
    weatherEffects.clear();
    field_1019_F = 0xffffffL;
    skylightSubtracted = 0;
    thunderTime = 0;
    field_27172_i = 0;
    editingBlocks = false;
    lockTimestamp = System::currentTimeMillis();
    autosavePeriod = PLATFORM_AUTOSAVE_PERIOD_TICKS;
    isNewWorld = false;
    worldAccesses.clear();
    collidingBoundingBoxes.clear();
    lightingUpdatesCounter = 0;
    spawnHostileMobs = true;
    spawnPeacefulMobs = true;
    positionsToUpdate.clear();
    soundCounter = rand.nextInt(12000);
    entitiesWithinAABBExcludingEntity.clear();
    multiplayerWorld = false;
    
    this->saveHandler = saveHandler;
    WorldLoadTrace::step("mapStorage");
    this->mapStorage = new MapStorage(saveHandler);
    WorldLoadTrace::step("loadWorldInfo");
    this->worldInfo = saveHandler->loadWorldInfo();
    this->isNewWorld = (this->worldInfo == nullptr);

    WorldLoadTrace::step("worldProvider");
    if (worldProvider != nullptr)
    {
        this->worldProvider = worldProvider;
    }
    else if (this->worldInfo != nullptr && this->worldInfo->getDimension() != 0)
    {
        this->worldProvider = WorldProvider::getProviderForDimension(this->worldInfo->getDimension());
    }
    else
    {
        this->worldProvider = WorldProvider::getProviderForDimension(0);
    }
    
    WorldLoadTrace::step("worldInfo");
    bool flag = false;
    if (this->worldInfo == nullptr)
    {
        this->worldInfo = new WorldInfo(seed, name);
        flag = true;
    }
    else
    {
        this->worldInfo->setWorldName(name);
    }
    
    WorldLoadTrace::step("villages");
    initScoreboard();
    this->villageCollectionObj = new VillageCollection(this);
    this->villageSiegeObj = new VillageSiege(this);
    WorldLoadTrace::step("registerWorld");
    this->worldProvider->registerWorld(this);
    WorldLoadTrace::step("chunkProvider");
    this->chunkProvider = getChunkProvider();
    
    WorldLoadTrace::step("initialSpawn");
    if (flag)
    {
        getInitialSpawnLocation();
    }
    
    WorldLoadTrace::step("initialSkylight");
    calculateInitialSkylight();
    WorldLoadTrace::step("weather");
    initializeWeatherStrengths();
}

SpawnListEntry *World::getRandomMob(const EnumCreatureType &type, int_t x, int_t y, int_t z)
{
    if (chunkProvider == nullptr)
        return nullptr;

    std::vector<SpawnListEntry> *spawnList = chunkProvider->getPossibleCreatures(type, x, y, z);
    if (spawnList == nullptr || spawnList->empty())
        return nullptr;

    int_t totalWeight = 0;
    for (const SpawnListEntry &entry : *spawnList)
        totalWeight += entry.spawnRarityRate;
    if (totalWeight <= 0)
        return nullptr;

    int_t selection = rand.nextInt(totalWeight);
    for (SpawnListEntry &entry : *spawnList)
    {
        selection -= entry.spawnRarityRate;
        if (selection < 0)
            return &entry;
    }
    return nullptr;
}

ChunkPosition *World::findClosestStructure(const jstring &name, int_t x, int_t y, int_t z)
{
    if (chunkProvider == nullptr)
        return nullptr;
    return chunkProvider->findClosestStructure(this, name, x, y, z);
}

IChunkProvider* World::createChunkProvider()
{
    return getChunkProvider();
}

IChunkProvider* World::getChunkProvider()
{
    IChunkLoader* chunkLoader = saveHandler->getChunkLoader(worldProvider);
    return new ChunkProvider(this, chunkLoader, worldProvider->getChunkProvider());
}

#if XBOX_AUTOPILOT
bool g_autotestSpawnSet = false;
int_t g_autotestSpawnX = 0;
int_t g_autotestSpawnZ = 0;
#endif

void World::generateSpawnPoint()
{
    if (!worldProvider->canRespawnHere())
    {
        worldInfo->setSpawn(0, worldProvider->getAverageGroundLevel(), 0);
        return;
    }

    findingSpawnPoint = true;
    WORLD_LOAD_STAGE("generateSpawnPoint");

#if PLATFORM_BOUNDED_WORLD
    // Bounded console generators cannot afford vanilla's up-to-1000 synchronous
    // chunk probes.  Keep the 1.2.5 biome-guided initial position, but cap the
    // coordinate probes and resolve a safe local surface Y.
#endif
    WorldChunkManager *manager = worldProvider->worldChunkMgr;
    std::vector<BiomeGenBase *> &spawnBiomes = manager->getBiomesToSpawnIn();
    Random spawnRandom(getSeed());
    WorldLoadTrace::step("findBiomePosition");
#if defined(PS2_PLATFORM)
    ChunkPosition *position = manager->findBiomePosition(0, 0, 64, spawnBiomes, spawnRandom);
#else
    ChunkPosition *position = manager->findBiomePosition(0, 0, 256, spawnBiomes, spawnRandom);
#endif

    int_t spawnX = 0;
    int_t spawnY = worldProvider->getAverageGroundLevel();
    int_t spawnZ = 0;
    if (position != nullptr)
    {
        spawnX = position->x;
        spawnZ = position->z;
        delete position;
    }

    if (isLimitedWorld())
    {
        if (spawnX < -64) spawnX = -64;
        else if (spawnX > 64) spawnX = 64;
        if (spawnZ < -64) spawnZ = -64;
        else if (spawnZ > 64) spawnZ = 64;
    }

#if defined(PS2_PLATFORM)
    // Hardware PS2 cannot afford vanilla's synchronous spawn probing here.
    // Every canCoordinateBeSpawn() can force another complete chunk generation
    // before the loading screen is visible. Generate only the biome-guided
    // candidate chunk and find the best spawn column inside that same 16x16.
    WorldLoadTrace::step("spawnCandidateChunk");
    const int_t spawnChunkX = JavaArithmetic::intShr(spawnX, 4);
    const int_t spawnChunkZ = JavaArithmetic::intShr(spawnZ, 4);
    const int_t chunkWorldX = JavaArithmetic::intShl(spawnChunkX, 4);
    const int_t chunkWorldZ = JavaArithmetic::intShl(spawnChunkZ, 4);
    const int_t startLocalX = spawnX & 15;
    const int_t startLocalZ = spawnZ & 15;

    platformHardwareCheckpoint("before spawn candidate chunk");
    Chunk *spawnChunk = getChunkFromChunkCoords(spawnChunkX, spawnChunkZ);
    platformHardwareCheckpoint("after spawn candidate chunk");
    if (spawnChunk != nullptr)
    {
        bool foundGrass = false;
        int_t fallbackLocalX = startLocalX;
        int_t fallbackLocalZ = startLocalZ;
        int_t fallbackY = -1;

        WorldLoadTrace::step("scanSpawnChunk");
        for (int_t dz = 0; dz < 16 && !foundGrass; ++dz)
        {
            const int_t localZ = (startLocalZ + dz) & 15;
            for (int_t dx = 0; dx < 16; ++dx)
            {
                const int_t localX = (startLocalX + dx) & 15;
                const int_t surfaceY = spawnChunk->getHeightValue(localX, localZ) - 1;
                if (surfaceY < 0 || surfaceY >= WorldHeight::HEIGHT)
                    continue;

                const int_t blockId = spawnChunk->getBlockID(localX, surfaceY, localZ);
                if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE)
                    continue;

                Block *block = Block::blocksList[blockId];
                if (fallbackY < 0 && block != nullptr && block->blockMaterial != nullptr &&
                    block->blockMaterial->getIsSolid())
                {
                    fallbackLocalX = localX;
                    fallbackLocalZ = localZ;
                    fallbackY = surfaceY;
                }

                if (blockId == Block::grass->blockID)
                {
                    spawnX = JavaArithmetic::intAdd(chunkWorldX, localX);
                    spawnZ = JavaArithmetic::intAdd(chunkWorldZ, localZ);
                    spawnY = surfaceY;
                    foundGrass = true;
                    break;
                }
            }
        }

        if (!foundGrass && fallbackY >= 0)
        {
            spawnX = JavaArithmetic::intAdd(chunkWorldX, fallbackLocalX);
            spawnZ = JavaArithmetic::intAdd(chunkWorldZ, fallbackLocalZ);
            spawnY = fallbackY;
        }
    }
#elif PLATFORM_BOUNDED_WORLD
    WorldLoadTrace::step("canCoordinateBeSpawn");
    if (worldInfo != nullptr && worldInfo->getTerrainType() == WorldType::FLAT)
    {
        // Custom superflat worlds may not have grass at the surface (Desert, Redstone Ready,
        // Water World, Snowy Kingdom, etc.). Spawn directly on the surface without probing 32 chunks.
        const int_t cx = JavaArithmetic::intShr(spawnX, 4);
        const int_t cz = JavaArithmetic::intShr(spawnZ, 4);
        if (ChunkProviderLoadOrGenerate *p = dynamic_cast<ChunkProviderLoadOrGenerate *>(chunkProvider))
            p->setCurrentChunkOver(cx, cz);
        else if (ChunkProvider *p2 = dynamic_cast<ChunkProvider *>(chunkProvider))
            p2->setCurrentChunkOver(cx, cz);
    }
    else if (isLimitedWorld())
    {
        for (int_t attempts = 0; attempts < 8 && !worldProvider->canCoordinateBeSpawn(spawnX, spawnZ); ++attempts)
        {
            MC_LOG_DEBUG("world", "spawn probe %d at %d,%d\n", (int)attempts, (int)spawnX, (int)spawnZ);
            spawnX = JavaArithmetic::intAdd(spawnX, spawnRandom.nextIntDifference(64));
            spawnZ = JavaArithmetic::intAdd(spawnZ, spawnRandom.nextIntDifference(64));
        }
    }
    else
    {
        // Java's 1000-step walk, so a seed spawns where it does on Java (an ocean spawn biome
        // walks to land). Ocean probes can never be grass and are rejected from the biome map;
        // only land probes generate a chunk, and the provider is re-centred so it may exist.
        const int_t kMaxChunkProbes = 32;
        auto centreProvider = [this](int_t x, int_t z) {
            const int_t cx = JavaArithmetic::intShr(x, 4);
            const int_t cz = JavaArithmetic::intShr(z, 4);
            if (ChunkProviderLoadOrGenerate *p = dynamic_cast<ChunkProviderLoadOrGenerate *>(chunkProvider))
                p->setCurrentChunkOver(cx, cz);
            else if (ChunkProvider *p2 = dynamic_cast<ChunkProvider *>(chunkProvider))
                p2->setCurrentChunkOver(cx, cz);
        };
        const int_t startX = spawnX, startZ = spawnZ;
        int_t firstLandX = 0, firstLandZ = 0;
        bool haveLand = false, found = false;
        int_t chunkProbes = 0;
        for (int_t attempts = 0; attempts < 1000; ++attempts)
        {
            BiomeGenBase *biome = manager->getBiomeGenAt(spawnX, spawnZ);
            if (biome != BiomeGenBase::ocean && biome != BiomeGenBase::frozenOcean)
            {
                if (!haveLand) { haveLand = true; firstLandX = spawnX; firstLandZ = spawnZ; }
                centreProvider(spawnX, spawnZ);
                if (worldProvider->canCoordinateBeSpawn(spawnX, spawnZ)) { found = true; break; }
                if (++chunkProbes >= kMaxChunkProbes) break;
            }
            spawnX = JavaArithmetic::intAdd(spawnX, spawnRandom.nextIntDifference(64));
            spawnZ = JavaArithmetic::intAdd(spawnZ, spawnRandom.nextIntDifference(64));
        }
        if (!found)
        {
            spawnX = haveLand ? firstLandX : startX;
            spawnZ = haveLand ? firstLandZ : startZ;
        }
        MC_LOG_INFO("world", "spawn %d,%d found=%d chunkProbes=%d\n", (int)spawnX, (int)spawnZ, found ? 1 : 0, (int)chunkProbes);
        centreProvider(spawnX, spawnZ);
    }
    WorldLoadTrace::step("findTopSpawnBlockY");
    spawnY = platformFindTopSpawnBlockY(this, spawnX, spawnZ);
#else
    WorldLoadTrace::step("canCoordinateBeSpawn");
    for (int_t attempts = 0; attempts < 1000 && !worldProvider->canCoordinateBeSpawn(spawnX, spawnZ); ++attempts)
    {
		spawnX = JavaArithmetic::intAdd(spawnX, spawnRandom.nextIntDifference(64));
		spawnZ = JavaArithmetic::intAdd(spawnZ, spawnRandom.nextIntDifference(64));
    }
#endif

#if XBOX_AUTOPILOT
    // Autotest only: D:\autoworld.txt can name the spawn ("seed structures x z"), so the Java
    // replay can be pointed at a given biome (mesa, mega taiga...) instead of the vanilla spawn.
    if (g_autotestSpawnSet)
    {
        spawnX = g_autotestSpawnX;
        spawnZ = g_autotestSpawnZ;
        spawnY = getHeightValue(spawnX, spawnZ) + 1;
    }
#endif
    worldInfo->setSpawn(spawnX, spawnY, spawnZ);
    findingSpawnPoint = false;
    if (worldInfo->isBonusChestEnabled())
    {
        createBonusChest();
    }
}

#if XBOX_AUTOPILOT
void World::autotestGenRegions()
{
    ChunkProvider *provider = dynamic_cast<ChunkProvider *>(chunkProvider);
    if (provider == nullptr)
        return;
    findingSpawnPoint = true;
    provider->autotestGenRegions();
    findingSpawnPoint = false;
}
#endif

void World::getInitialSpawnLocation()
{
    generateSpawnPoint();
}

ChunkCoordinates *World::getEntrancePortalLocation()
{
    return worldProvider != nullptr ? worldProvider->getEntrancePortalLocation() : nullptr;
}

void World::setSpawnLocation()
{
    if (worldInfo != nullptr && worldInfo->getTerrainType() == WorldType::FLAT)
    {
        const int_t x = worldInfo->getSpawnX();
        const int_t z = worldInfo->getSpawnZ();
        const int_t y = platformFindTopSpawnBlockY(this, x, z);
        worldInfo->setSpawnPosition(x, y, z);
        return;
    }

    if (worldInfo->getSpawnY() <= 0)
    {
        worldInfo->setSpawnY(64);
    }
    
    int x = worldInfo->getSpawnX();
    int z = worldInfo->getSpawnZ();
    int_t attempts = 0;

    while (getFirstUncoveredBlock(x, z) == 0)
    {
        x = rand.nextIntOffset(x, 8);
        z = rand.nextIntOffset(z, 8);
        if (++attempts == 10000)
            break;
    }

#if PLATFORM_BOUNDED_WORLD
    worldInfo->setSpawnY(platformFindTopSpawnBlockY(this, x, z));
#endif
    
    worldInfo->setSpawnX(x);
    worldInfo->setSpawnZ(z);
}

int World::getFirstUncoveredBlock(int x, int z)
{
    int y = 63;
    while (!isAirBlock(x, y + 1, z))
    {
        y++;
    }
    return getBlockId(x, y, z);
}

void World::emptyMethod1()
{
}

void World::func_6464_c()
{
    emptyMethod1();
}

void World::spawnPlayerWithLoadedChunks(EntityPlayer* entityPlayer)
{
    try
    {
        NBTTagCompound* nbt = worldInfo->getPlayerNBTTagCompound();
        if (nbt != nullptr)
        {
            if (worldProvider != nullptr && nbt->hasKey("Dimension") && nbt->getInteger("Dimension") != worldProvider->worldType)
            {
                NBTTagList *nbttaglist = nbt->getTagList("Inventory");
                if (nbttaglist != nullptr && entityPlayer->inventory != nullptr)
                    entityPlayer->inventory->readFromNBT(nbttaglist);
                if (nbt->hasKey("XpP")) entityPlayer->experience = nbt->getFloat("XpP");
                if (nbt->hasKey("XpLevel")) entityPlayer->experienceLevel = nbt->getInteger("XpLevel");
                if (nbt->hasKey("XpTotal")) entityPlayer->experienceTotal = nbt->getInteger("XpTotal");
                entityPlayer->foodStats.readNBT(nbt);
                entityPlayer->capabilities.readCapabilitiesFromNBT(nbt);
            }
            else
            {
                entityPlayer->readFromNBT(nbt);
            }
            worldInfo->setPlayerNBTTagCompound(nullptr);
        }
        
        int chunkX = JavaArithmetic::intShr(MathHelper::floor_double(entityPlayer->posX), 4);
        int chunkZ = JavaArithmetic::intShr(MathHelper::floor_double(entityPlayer->posZ), 4);
        if (ChunkProviderLoadOrGenerate* chunkProviderLoadOrGenerate = dynamic_cast<ChunkProviderLoadOrGenerate*>(chunkProvider))
        {
            chunkProviderLoadOrGenerate->setCurrentChunkOver(chunkX, chunkZ);
        }
        else if (ChunkProvider* chunkProviderMap = dynamic_cast<ChunkProvider*>(chunkProvider))
        {
            chunkProviderMap->setCurrentChunkOver(chunkX, chunkZ);
        }
        
        entityJoinedWorld(entityPlayer);
    }
    catch (...)
    {
        // exception.printStackTrace();
    }
}

void World::saveWorld(bool flag, IProgressUpdate* progressUpdate)
{
    if (!chunkProvider->canSave())
    {
        return;
    }
    
    if (progressUpdate != nullptr)
    {
        progressUpdate->displaySavingString("Saving level");
    }
    
    MC_LOG_DEBUG("save", "[world save] saveLevel begin\n");
    saveLevel();
    MC_LOG_DEBUG("save", "[world save] saveLevel end\n");
    
    if (progressUpdate != nullptr)
    {
        progressUpdate->displayLoadingString("Saving chunks");
    }
    
    MC_LOG_DEBUG("save", "[world save] saveChunks begin full=%d\n", flag ? 1 : 0);
    const bool chunksDone = chunkProvider->saveChunks(flag, progressUpdate);
    MC_LOG_DEBUG("save", "[world save] saveChunks end full=%d done=%d\n",
                 flag ? 1 : 0, chunksDone ? 1 : 0);
}

void World::saveLevel()
{
    checkSessionLock();
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
    const long_t saveInfoStartNs = System::nanoTime();
#endif
    saveHandler->saveWorldInfoAndPlayer(worldInfo, playerEntities);
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
    platformProfileSaveWorldInfo(System::nanoTime() - saveInfoStartNs);
    const long_t mapStorageStartNs = System::nanoTime();
#endif
    mapStorage->saveAllData();
    // The World owns its VillageCollection, so MapStorage does not save it with the rest.
    if (villageCollectionObj != nullptr && villageCollectionObj->isDirty() &&
        worldProvider != nullptr && worldProvider->worldType == 0)
    {
        mapStorage->saveOwnedData(villageCollectionObj);
        villageCollectionObj->setDirty(false);
    }
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
    platformProfileMapStorage(System::nanoTime() - mapStorageStartNs);
#endif
}

bool World::saveAllChunks(int i)
{
    if (!chunkProvider->canSave())
    {
        return true;
    }
    
    if (i == 0)
    {
        saveLevel();
    }
    
    return chunkProvider->saveChunks(false, nullptr);
}

bool World::quickSaveWorld(int_t progressStage)
{
    return saveAllChunks(progressStage);
}


// While a populate runs, the 2x2 chunks it decorates answer their own lookups. The provider would
// return the same pointers after a load-radius test and usually a hash lookup, and a populate asks
// tens of thousands of times, jumping between the four. Nothing in a populate unloads a chunk or
// moves the load centre, so the answer cannot change halfway. This is only a lookup cache: unlike
// the population fast path it defers no light, height or mesh work.
inline Chunk *World::squareChunk(int_t chunkX, int_t chunkZ) const
{
    if (!populationSquare.bound)
        return nullptr;
    const std::uint32_t dx = static_cast<std::uint32_t>(chunkX) - static_cast<std::uint32_t>(populationSquare.baseX);
    const std::uint32_t dz = static_cast<std::uint32_t>(chunkZ) - static_cast<std::uint32_t>(populationSquare.baseZ);
    return dx < 2u && dz < 2u ? populationSquare.chunks[dz * 2 + dx] : nullptr;
}

World::PopulationSquare World::bindPopulationSquare(int_t chunkX, int_t chunkZ)
{
    const PopulationSquare previous = populationSquare;
    populationSquare.bound = false;
    PopulationSquare next;
    next.baseX = chunkX;
    next.baseZ = chunkZ;
    for (int_t index = 0; index < 4; ++index)
    {
        // A chunk outside the load radius reads as the blank one even when it is in the map: leave
        // the square unbound then, so every lookup keeps giving what it gives today.
        const int_t cx = chunkX + (index & 1);
        const int_t cz = chunkZ + (index >> 1);
        Chunk *chunk = chunkExists(cx, cz) ? getChunkFromChunkCoords(cx, cz) : nullptr;
        if (chunk == nullptr || chunk->isEmptyChunk())
            return previous;
        // provideChunk() stamps this on a map hit, which the lookups below no longer reach.
        chunk->lastAccessTick = getTotalWorldTime();
        next.chunks[index] = chunk;
    }
    next.bound = true;
    populationSquare = next;
    chunkTopologyChanged();
    return previous;
}

void World::restorePopulationSquare(const PopulationSquare &previous)
{
    populationSquare = previous;
    chunkTopologyChanged(); // a nested populate means a chunk was loaded since
}

const World::PopulationSquare *World::boundPopulationSquare() const
{
    return populationSquare.bound && !chunkLocalDecoration.isActive() && !populationFastPathActive ? &populationSquare : nullptr;
}

// doChunksNearChunkExist(x, 0, z, 16): the 3 x 3 chunks around the column's own. A tree asks it five
// times for every column it raises, so a populate keeps the answers until a chunk comes or goes.
bool World::skylightChunksLoaded(int_t x, int_t z)
{
    const std::uint32_t dx = static_cast<std::uint32_t>(JavaArithmetic::intShr(x, 4)) - static_cast<std::uint32_t>(populationSquare.baseX) + 1u;
    const std::uint32_t dz = static_cast<std::uint32_t>(JavaArithmetic::intShr(z, 4)) - static_cast<std::uint32_t>(populationSquare.baseZ) + 1u;
    if (!populationSquare.bound || dx >= 4u || dz >= 4u)
        return doChunksNearChunkExist(x, 0, z, 16);
    signed char &known = populationSquare.nearLoaded[dz * 4 + dx];
    if (known < 0)
        known = doChunksNearChunkExist(x, 0, z, 16) ? 1 : 0;
    return known != 0;
}

void World::chunkTopologyChanged()
{
    std::fill(populationSquare.nearLoaded, populationSquare.nearLoaded + 16, static_cast<signed char>(-1));
}

Chunk *World::getPopulationFastChunk(int_t x, int_t y, int_t z) const
{
    if (!populationFastPathActive)
        return nullptr;
    return populationRegionAccessor.getChunk(x, y, z);
}

int World::getBlockId(int x, int y, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return 0;
    }
    
    if (y < 0)
    {
        return 0;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return 0;
    }

    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.getBlockId(x, y, z);

#if PLATFORM_POPULATION_BLOCK_WRITER
    int_t populationBlockId = 0;
    if (populationRegionAccessor.tryGetBlockId(x, y, z, populationBlockId))
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockRead, true);
        return populationBlockId;
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockRead, false);

    Chunk *chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    return chunk != nullptr ? chunk->getBlockID(x & 0xf, y, z & 0xf) : 0;
}

int_t World::getBlockLightOpacity(int_t x, int_t y, int_t z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000 ||
        y < 0 || y >= WorldHeight::HEIGHT)
        return 0;

    Chunk *chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    return chunk != nullptr ? chunk->getBlockLightOpacity(x & 15, y, z & 15) : 0;
}


int_t World::func_48462_d(int_t x, int_t y, int_t z)
{
    return getBlockLightOpacity(x, y, z);
}

bool World::isAirBlock(int x, int y, int z)
{
    return getBlockId(x, y, z) == 0;
}

bool World::blockExists(int x, int y, int z)
{
    if (y < 0 || y >= WorldHeight::HEIGHT)
    {
        return false;
    }
    
    return chunkExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
}

bool World::doChunksNearChunkExist(int x, int y, int z, int range)
{
    return checkChunksExist(JavaArithmetic::intSub(x, range), JavaArithmetic::intSub(y, range), JavaArithmetic::intSub(z, range),
        JavaArithmetic::intAdd(x, range), JavaArithmetic::intAdd(y, range), JavaArithmetic::intAdd(z, range));
}

bool World::checkChunksExist(int minX, int minY, int minZ, int maxX, int maxY, int maxZ)
{
    if (maxY < 0 || minY >= WorldHeight::HEIGHT)
    {
        return false;
    }
    
    minX = JavaArithmetic::intShr(minX, 4);
    minZ = JavaArithmetic::intShr(minZ, 4);
    maxX = JavaArithmetic::intShr(maxX, 4);
    maxZ = JavaArithmetic::intShr(maxZ, 4);
    
    for (int cx = minX; cx <= maxX; cx++)
    {
        for (int cz = minZ; cz <= maxZ; cz++)
        {
            if (!chunkExists(cx, cz))
            {
                return false;
            }
        }
    }
    
    return true;
}

bool World::chunkExists(int chunkX, int chunkZ)
{
    if (squareChunk(chunkX, chunkZ) != nullptr)
        return true;
    if (isLimitedWorld() && (worldProvider == nullptr || worldProvider->worldType == 0))
    {
        const WorldInfo *info = getWorldInfo();
        const int_t minChunk = info != nullptr ? info->getLimitedWorldMinChunk() : -8;
        const int_t maxChunk = info != nullptr ? info->getLimitedWorldMaxChunk() : 7;
        if (chunkX < minChunk || chunkX > maxChunk || chunkZ < minChunk || chunkZ > maxChunk)
            return true;
    }
    return chunkProvider->chunkExists(chunkX, chunkZ);
}

Chunk *World::getChunkIfExists(int_t chunkX, int_t chunkZ)
{
    return chunkProvider != nullptr ? chunkProvider->getChunkIfExists(chunkX, chunkZ) : nullptr;
}

bool World::isChunkPopulationPendingForRendering(int_t chunkX, int_t chunkZ) const
{
#if PLATFORM_DEFER_MESH_DURING_POPULATE
    if (chunkProvider == nullptr)
        return false;

    // Population rooted at any of these four chunks can write into (chunkX, chunkZ).
    return chunkProvider->isChunkPopulationPending(chunkX, chunkZ) ||
           chunkProvider->isChunkPopulationPending(chunkX - 1, chunkZ) ||
           chunkProvider->isChunkPopulationPending(chunkX, chunkZ - 1) ||
           chunkProvider->isChunkPopulationPending(chunkX - 1, chunkZ - 1);
#else
    (void)chunkX;
    (void)chunkZ;
    return false;
#endif
}

bool World::isChunkInLoadRadius(int chunkX, int chunkZ)
{
#if PLATFORM_BOUNDED_WORLD
    // Only the bounded ServerChunkCache knows its load radius; for other providers
    // (PC, client, nether/sky) a missing chunk is never a deferred-generation case.
    if (ChunkProvider* cp = dynamic_cast<ChunkProvider*>(chunkProvider))
        return cp->canChunkExist(chunkX, chunkZ);
#else
    (void)chunkX; (void)chunkZ;
#endif
    return false;
}

bool World::isChunkResident(int_t chunkX, int_t chunkZ) const
{
    const int_t radius = worldProvider != nullptr ? worldProvider->getResidentChunkRadius() : -1;
    return radius >= 0 &&
           chunkX >= -radius && chunkX <= radius &&
           chunkZ >= -radius && chunkZ <= radius;
}

bool World::isChunkRetainedByEntity(int_t chunkX, int_t chunkZ) const
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    for (Entity *entity : loadedEntityList)
    {
        if (entity == nullptr || entity->isDead)
            continue;

        const int_t radius = entity->getChunkRetentionRadius();
        if (radius < 0)
            continue;

        const int_t entityChunkX = MathHelper::floor_double(entity->posX / 16.0);
        const int_t entityChunkZ = MathHelper::floor_double(entity->posZ / 16.0);
        const long_t dx = static_cast<long_t>(chunkX) - static_cast<long_t>(entityChunkX);
        const long_t dz = static_cast<long_t>(chunkZ) - static_cast<long_t>(entityChunkZ);
        if (dx >= -radius && dx <= radius && dz >= -radius && dz <= radius)
            return true;
    }
#else
    (void)chunkX;
    (void)chunkZ;
#endif
    return false;
}

bool World::isChunkRequiredByRetainedEntity(int_t chunkX, int_t chunkZ) const
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    for (Entity *entity : loadedEntityList)
    {
        if (entity == nullptr || entity->isDead || entity->getChunkRetentionRadius() < 0)
            continue;

        // The whole retention square, not just the entity's own chunk: an
        // entity only ticks when the chunks PLATFORM_PLAYER_UPDATE_CHUNK_RANGE_BLOCKS
        // around it exist, so the ender dragon froze whenever its neighbours
        // were missing.
        const int_t radius = entity->getChunkRetentionRadius();
        const long_t dx = static_cast<long_t>(chunkX) - static_cast<long_t>(MathHelper::floor_double(entity->posX / 16.0));
        const long_t dz = static_cast<long_t>(chunkZ) - static_cast<long_t>(MathHelper::floor_double(entity->posZ / 16.0));
        if (dx >= -radius && dx <= radius && dz >= -radius && dz <= radius)
            return true;
    }
#else
    (void)chunkX;
    (void)chunkZ;
#endif
    return false;
}

Chunk* World::getChunkFromBlockCoords(int x, int z)
{
    return getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
}

Chunk* World::getChunkFromChunkCoords(int chunkX, int chunkZ)
{
    if (Chunk *bound = squareChunk(chunkX, chunkZ))
        return bound;
    return chunkProvider->provideChunk(chunkX, chunkZ);
}

bool World::setBlockAndMetadata(int x, int y, int z, int blockId, int metadata)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return false;
    }
    
    if (y < 0)
    {
        return false;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return false;
    }

    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.setBlock(x, y, z, blockId, metadata);

#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockWrite, true);
        return populationChunk->setBlockIDWithMetadata(x & 0xf, y, z & 0xf, blockId, metadata);
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockWrite, false);

#if WORLD_TICK_BLAME
    BlameTimer setTimer(s_chunkSetNs);
#endif
    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    return chunk->setBlockIDWithMetadata(x & 0xf, y, z & 0xf, blockId, metadata);
}

bool World::setBlock(int x, int y, int z, int blockId)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return false;
    }

    if (y < 0)
    {
        return false;
    }

    if (y >= WorldHeight::HEIGHT)
    {
        return false;
    }

    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.setBlock(x, y, z, blockId, 0);

#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockWrite, true);
        return populationChunk->setBlockID(x & 0xf, y, z & 0xf, blockId);
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockWrite, false);

#if WORLD_TICK_BLAME
    BlameTimer setTimer(s_chunkSetNs);
#endif
    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    return chunk->setBlockID(x & 0xf, y, z & 0xf, blockId);
}

bool World::setBlockNotify152(int x, int y, int z, int blockId, int metadata, int flags)
{
    const int_t oldBlockId = (flags & 1) != 0 ? getBlockId(x, y, z) : 0;
    const bool changed = World::setBlockAndMetadata(x, y, z, blockId, metadata);
    if (!changed || chunkLocalDecoration.isActive())
        return changed;

    if ((flags & 2) != 0 && (!multiplayerWorld || (flags & 4) == 0))
        markBlockForUpdate(x, y, z);

    if (!multiplayerWorld && (flags & 1) != 0)
    {
        notifyBlocksOfNeighborChange(x, y, z, oldBlockId);
        if (blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE &&
            Block::blocksList[blockId] != nullptr &&
            Block::blocksList[blockId]->hasComparatorInputOverride())
            func_96440_m(x, y, z, blockId);
    }
    return true;
}

void World::beginPopulationFastPath(int_t chunkX, int_t chunkZ)
{
    endPopulationFastPath();
    populationFastBaseX = chunkX;
    populationFastBaseZ = chunkZ;

    for (int_t dz = 0; dz < 2; ++dz)
    {
        for (int_t dx = 0; dx < 2; ++dx)
        {
            const int_t cx = chunkX + dx;
            const int_t cz = chunkZ + dz;
            if (!chunkExists(cx, cz))
            {
                endPopulationFastPath();
                return;
            }

            Chunk *chunk = getChunkFromChunkCoords(cx, cz);
            if (chunk == nullptr || chunk->isEmptyChunk())
            {
                endPopulationFastPath();
                return;
            }
            populationFastChunks[dz * 2 + dx] = chunk;
        }
    }

    populationRegionAccessor.bind(populationFastBaseX, populationFastBaseZ, populationFastChunks);
    populationFastPathActive = true;
}

void World::beginChunkLocalDecoration(int_t chunkX, int_t chunkZ, byte_t *blocks, byte_t *metadata,
                                      const std::vector<StructureBoundingBox> *structureBounds)
{
    chunkLocalDecoration.bind(chunkX, chunkZ, blocks, metadata, structureBounds);
}

void World::endChunkLocalDecoration()
{
    // Leaves from trees of already generated neighbours that crossed into
    // this chunk; after its own decoration so they never change where this
    // chunk's trees grow (they only fill air).
    chunkLocalDecoration.applySpillsToBuffer();
    chunkLocalDecoration.reset();
}

void World::applyChunkLocalDecorationSpills(int_t chunkX, int_t chunkZ)
{
    // Runs inside the populate fast path of (chunkX, chunkZ): plain writes on
    // the four chunks, lit and remeshed together when the path ends, exactly
    // like vanilla populate's own cross-border tree writes. Every 2x2 square
    // holding a new chunk is populated after that chunk exists, so a spill
    // whose target already existed always reaches it this way.
    if (chunkLocalDecoration.isActive())
        return;
    std::vector<std::uint32_t> entries;
    for (int_t dz = 0; dz < 2; ++dz)
    {
        for (int_t dx = 0; dx < 2; ++dx)
        {
            const int_t cx = chunkX + dx;
            const int_t cz = chunkZ + dz;
            if (!chunkExists(cx, cz))
                continue;
            entries.clear();
            if (!chunkLocalDecoration.takeSpills(cx, cz, entries))
                continue;
            for (std::uint32_t entry : entries)
            {
                const int_t x = cx * 16 + static_cast<int_t>(entry & 0xf);
                const int_t z = cz * 16 + static_cast<int_t>((entry >> 4) & 0xf);
                const int_t y = static_cast<int_t>((entry >> 8) & 0xff);
                const int_t blockId = static_cast<int_t>((entry >> 16) & 0xff);
                if (!ChunkLocalDecorationTarget::spillMayReplace(getBlockId(x, y, z), blockId))
                    continue;
                setBlockAndMetadata(x, y, z, blockId, static_cast<int_t>((entry >> 24) & 0xf));
            }
        }
    }
}

void World::endPopulationFastPath()
{
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    const bool profileClose = populationFastPathActive;
    const std::uint32_t lightingStart = profileClose ? platformProfileRenderPhaseBegin() : 0;
#endif
    populationFastPathActive = false;
    populationRegionAccessor.reset();
    flushPopulationLightingBatches();
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    if (profileClose)
        platformProfilePopulationFastPathStage(lightingStart, PlatformPopulationFastPathStage::LightingFlush, 1);
    const std::uint32_t skylightStart = profileClose ? platformProfileRenderPhaseBegin() : 0;
    int skylightRegens = 0;
#endif
    for (int_t index = 0; index < 4; ++index)
    {
        Chunk *chunk = populationFastChunks[index];
        if (chunk != nullptr && chunk->skylightRegenPending)
        {
            const int_t dirtyColumns = chunk->flushPopulationSkylightColumns();
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
            if (dirtyColumns > 0)
                ++skylightRegens;
#else
            (void)dirtyColumns;
#endif
        }
        populationFastChunks[index] = nullptr;
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    if (profileClose)
        platformProfilePopulationFastPathStage(skylightStart, PlatformPopulationFastPathStage::SkylightRegen, skylightRegens);
#endif
}

bool World::isPopulationFastPathChunk(const Chunk *chunk) const
{
    if (!populationFastPathActive || chunk == nullptr)
        return false;
    for (int_t index = 0; index < 4; ++index)
    {
        if (populationFastChunks[index] == chunk)
            return true;
    }
    return false;
}

int_t World::getBlockIdForPopulation(int_t x, int_t y, int_t z)
{
    return getBlockId(x, y, z);
}


Chunk *World::getChunkForPopulation(int_t x, int_t y, int_t z)
{
    // No Chunk exists yet; WorldGenerator::setBlockAndMetadata then falls
    // through to setBlockAndMetadataForPopulation, which writes the buffer.
    if (chunkLocalDecoration.isActive())
        return nullptr;
#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
        return populationChunk;
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);

    if (!blockExists(x, y, z))
        return nullptr;
    return getChunkFromBlockCoords(x, z);
}


bool World::setBlockAndMetadataForPopulation(int_t x, int_t y, int_t z, int_t blockId, int_t metadata)
{
    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.setBlock(x, y, z, blockId, metadata);
    platformProfilePopulationBlockWrite();
#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr &&
        (blockId == Block::leaves->blockID || blockId == Block::wood->blockID ||
         blockId == Block::vine->blockID || blockId == Block::tallGrass->blockID))
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::BlockWrite, true);
        return populationChunk->setVegetationBlockIDWithMetadataForPopulation(
            x & 0xf, y, z & 0xf, blockId, metadata);
    }
#endif
    return setBlockAndMetadata(x, y, z, blockId, metadata);
}


bool World::batchPopulationLightingUpdate(EnumSkyBlock *type, int_t minX, int_t minY, int_t minZ,
                                          int_t maxX, int_t maxY, int_t maxZ)
{
#if PLATFORM_BATCH_POPULATION_LIGHTING
    if (!populationFastPathActive || type == nullptr || minX > maxX || minY > maxY || minZ > maxZ)
        return false;

    const int_t typeIndex = type == EnumSkyBlock::Sky ? 0 : (type == EnumSkyBlock::Block ? 1 : -1);
    if (typeIndex < 0)
        return false;

    if (maxY < WorldHeight::MIN_Y || minY >= WorldHeight::HEIGHT)
        return false;
    minY = std::max<int_t>(minY, WorldHeight::MIN_Y);
    maxY = std::min<int_t>(maxY, WorldHeight::MAX_Y);

    const int_t minChunkX = JavaArithmetic::intShr(minX, 4);
    const int_t maxChunkX = JavaArithmetic::intShr(maxX, 4);
    const int_t minChunkZ = JavaArithmetic::intShr(minZ, 4);
    const int_t maxChunkZ = JavaArithmetic::intShr(maxZ, 4);
    if (minChunkX < populationFastBaseX || maxChunkX > populationFastBaseX + 1 ||
        minChunkZ < populationFastBaseZ || maxChunkZ > populationFastBaseZ + 1)
        return false;

    const int_t minSection = minY >> 4;
    const int_t maxSection = maxY >> 4;
    for (int_t chunkZ = minChunkZ; chunkZ <= maxChunkZ; ++chunkZ)
    {
        for (int_t chunkX = minChunkX; chunkX <= maxChunkX; ++chunkX)
        {
            const int_t dx = chunkX - populationFastBaseX;
            const int_t dz = chunkZ - populationFastBaseZ;
            const int_t chunkIndex = dz * 2 + dx;
            const int_t chunkMinX = JavaArithmetic::intMul(chunkX, 16);
            const int_t chunkMinZ = JavaArithmetic::intMul(chunkZ, 16);
            const int_t clippedMinX = std::max<int_t>(minX, chunkMinX);
            const int_t clippedMaxX = std::min<int_t>(maxX, chunkMinX + 15);
            const int_t clippedMinZ = std::max<int_t>(minZ, chunkMinZ);
            const int_t clippedMaxZ = std::min<int_t>(maxZ, chunkMinZ + 15);

            for (int_t section = minSection; section <= maxSection; ++section)
            {
                const int_t sectionMinY = section << 4;
                const int_t clippedMinY = std::max<int_t>(minY, sectionMinY);
                const int_t clippedMaxY = std::min<int_t>(maxY, sectionMinY + 15);
                const int_t batchIndex =
                    (typeIndex * POPULATION_LIGHTING_CHUNK_COUNT + chunkIndex) *
                    WorldHeight::SECTION_COUNT + section;
                PopulationLightingBatch &batch = populationLightingBatches[batchIndex];
                if (!batch.valid)
                {
                    batch.valid = true;
                    batch.minX = clippedMinX;
                    batch.minY = clippedMinY;
                    batch.minZ = clippedMinZ;
                    batch.maxX = clippedMaxX;
                    batch.maxY = clippedMaxY;
                    batch.maxZ = clippedMaxZ;
                }
                else
                {
                    batch.minX = std::min(batch.minX, clippedMinX);
                    batch.minY = std::min(batch.minY, clippedMinY);
                    batch.minZ = std::min(batch.minZ, clippedMinZ);
                    batch.maxX = std::max(batch.maxX, clippedMaxX);
                    batch.maxY = std::max(batch.maxY, clippedMaxY);
                    batch.maxZ = std::max(batch.maxZ, clippedMaxZ);
                }
            }
        }
    }
    return true;
#else
    (void)type;
    (void)minX;
    (void)minY;
    (void)minZ;
    (void)maxX;
    (void)maxY;
    (void)maxZ;
    return false;
#endif
}

void World::flushPopulationLightingBatches()
{
#if PLATFORM_BATCH_POPULATION_LIGHTING
    constexpr int_t batchesPerType =
        POPULATION_LIGHTING_CHUNK_COUNT * WorldHeight::SECTION_COUNT;
    for (int_t typeIndex = 0; typeIndex < POPULATION_LIGHTING_TYPE_COUNT; ++typeIndex)
    {
        EnumSkyBlock *type = typeIndex == 0 ? EnumSkyBlock::Sky : EnumSkyBlock::Block;
        const int_t firstBatch = typeIndex * batchesPerType;
        const int_t lastBatch = firstBatch + batchesPerType;
        for (int_t batchIndex = firstBatch; batchIndex < lastBatch; ++batchIndex)
        {
            PopulationLightingBatch &batch = populationLightingBatches[batchIndex];
            if (!batch.valid)
                continue;

            const int_t minX = batch.minX;
            const int_t minY = batch.minY;
            const int_t minZ = batch.minZ;
            const int_t maxX = batch.maxX;
            const int_t maxY = batch.maxY;
            const int_t maxZ = batch.maxZ;
            batch.valid = false;

            // Each batch is clipped to one 16x16x16 chunk section, keeping the
            // flood-fill volume well below MetadataChunkBlock's 32768-cell cap.
            scheduleLightingUpdate_do(type, minX, minY, minZ, maxX, maxY, maxZ, true);
        }
    }
#else
    for (PopulationLightingBatch &batch : populationLightingBatches)
        batch.valid = false;
#endif
}

World::BulkBlockBreakScope::BulkBlockBreakScope(World *w)
    : world(w),
      ownsBulk(w != nullptr && !w->bulkBlockBreak.active),
      ownsDirtyBatch(w != nullptr && !w->lightingDirtyRegions.isActive()),
      flushed(false)
{
    if (ownsBulk)
    {
        world->bulkBlockBreak.active = true;
        world->bulkBlockBreak.columns.clear();
        world->bulkBlockBreak.sections.clear();
    }
    if (ownsDirtyBatch)
        world->lightingDirtyRegions.begin();
}

void World::BulkBlockBreakScope::flushLighting()
{
    if (flushed)
        return;
    flushed = true;
    if (ownsBulk && world != nullptr)
        world->flushBulkBlockBreakLighting();
}

World::BulkBlockBreakScope::~BulkBlockBreakScope()
{
    if (!flushed)
        flushLighting();
    if (ownsDirtyBatch && world != nullptr)
        world->lightingDirtyRegions.end(world);
}

void World::recordBulkBlockBreak(int_t x, int_t y, int_t z, bool opacityChanged)
{
    bulkBlockBreak.columns.push_back({x, z, y});

    const int_t sx = JavaArithmetic::intShr(x, 4);
    const int_t sy = y >> 4;
    const int_t sz = JavaArithmetic::intShr(z, 4);
    bool merged = false;
    for (BulkBlockBreakSection &sec : bulkBlockBreak.sections)
    {
        if (sec.sectionX == sx && sec.sectionY == sy && sec.sectionZ == sz)
        {
            if (x < sec.minX) sec.minX = x;
            if (x > sec.maxX) sec.maxX = x;
            if (y < sec.minY) sec.minY = y;
            if (y > sec.maxY) sec.maxY = y;
            if (z < sec.minZ) sec.minZ = z;
            if (z > sec.maxZ) sec.maxZ = z;
            if (opacityChanged) sec.skyDirty = true;
            merged = true;
            break;
        }
    }
    if (!merged)
        bulkBlockBreak.sections.push_back({sx, sy, sz, x, y, z, x, y, z, opacityChanged});

    if (lightingDirtyRegions.isActive())
        lightingDirtyRegions.add(this, x, y, z);
}

void World::flushBulkBlockBreakLighting()
{
    bulkBlockBreak.active = false;

    if (!bulkBlockBreak.columns.empty())
    {
        // Sort by (x, z) so each affected column runs relightBlock and
        // propagateSkylightOcclusion at most once, after all blocks in the
        // column are already air.
        std::sort(bulkBlockBreak.columns.begin(), bulkBlockBreak.columns.end(),
            [](const BulkBlockBreakColumn &a, const BulkBlockBreakColumn &b)
            {
                if (a.x != b.x) return a.x < b.x;
                if (a.z != b.z) return a.z < b.z;
                return a.maxY > b.maxY;
            });

        int_t cachedChunkX = 0x7fffffff;
        int_t cachedChunkZ = 0x7fffffff;
        Chunk *cachedChunk = nullptr;
        std::size_t i = 0;
        const std::size_t count = bulkBlockBreak.columns.size();
        while (i < count)
        {
            const int_t colX = bulkBlockBreak.columns[i].x;
            const int_t colZ = bulkBlockBreak.columns[i].z;
            const int_t maxY = bulkBlockBreak.columns[i].maxY;
            ++i;
            while (i < count && bulkBlockBreak.columns[i].x == colX && bulkBlockBreak.columns[i].z == colZ)
                ++i;

            const int_t cx = JavaArithmetic::intShr(colX, 4);
            const int_t cz = JavaArithmetic::intShr(colZ, 4);
            if (cx != cachedChunkX || cz != cachedChunkZ)
            {
                cachedChunkX = cx;
                cachedChunkZ = cz;
                cachedChunk = chunkExists(cx, cz) ? getChunkFromChunkCoords(cx, cz) : nullptr;
            }
            if (cachedChunk == nullptr || cachedChunk->isEmptyChunk())
                continue;

            const int_t lx = colX & 15;
            const int_t lz = colZ & 15;
            cachedChunk->relightClearedColumn(lx, maxY, lz);
        }
        bulkBlockBreak.columns.clear();
    }

    const bool hasSky = worldProvider != nullptr && !worldProvider->hasNoSky;
    for (const BulkBlockBreakSection &sec : bulkBlockBreak.sections)
    {
        scheduleLightingUpdate(EnumSkyBlock::Block, sec.minX, sec.minY, sec.minZ, sec.maxX, sec.maxY, sec.maxZ);
        if (hasSky && sec.skyDirty)
            scheduleLightingUpdate(EnumSkyBlock::Sky, sec.minX, sec.minY, sec.minZ, sec.maxX, sec.maxY, sec.maxZ);
    }
    bulkBlockBreak.sections.clear();
}

void World::notifyBulkBlockBreakNeighbors(const std::vector<BulkClearedBlock> &cleared, bool passOldId)
{
    if (editingBlocks || multiplayerWorld || chunkLocalDecoration.isActive() || cleared.empty())
        return;

    int_t minX = cleared[0].x, maxX = cleared[0].x;
    int_t minY = cleared[0].y, maxY = cleared[0].y;
    int_t minZ = cleared[0].z, maxZ = cleared[0].z;
    for (std::size_t i = 1; i < cleared.size(); ++i)
    {
        if (cleared[i].x < minX) minX = cleared[i].x;
        if (cleared[i].x > maxX) maxX = cleared[i].x;
        if (cleared[i].y < minY) minY = cleared[i].y;
        if (cleared[i].y > maxY) maxY = cleared[i].y;
        if (cleared[i].z < minZ) minZ = cleared[i].z;
        if (cleared[i].z > maxZ) maxZ = cleared[i].z;
    }

    const int64_t sizeX = static_cast<int64_t>(maxX) - minX + 1;
    const int64_t sizeY = static_cast<int64_t>(maxY) - minY + 1;
    const int64_t sizeZ = static_cast<int64_t>(maxZ) - minZ + 1;
    const int64_t volume = sizeX * sizeY * sizeZ;
    if (sizeX > 0 && sizeY > 0 && sizeZ > 0 && volume <= 16384)
    {
        // Skip interior-to-interior neighbor calls: cleared blocks are already air
        // so notifyBlockOfNeighborChange on them would only waste chunk lookups.
        std::vector<uint8_t> clearedMask(static_cast<std::size_t>((volume + 7) >> 3), 0);
        auto bitIndex = [&](int_t x, int_t y, int_t z) -> std::size_t
        {
            return static_cast<std::size_t>(((y - minY) * sizeZ + (z - minZ)) * sizeX + (x - minX));
        };
        for (const BulkClearedBlock &b : cleared)
        {
            const std::size_t idx = bitIndex(b.x, b.y, b.z);
            clearedMask[idx >> 3] |= static_cast<uint8_t>(1u << (idx & 7));
        }
        auto isCleared = [&](int_t x, int_t y, int_t z) -> bool
        {
            if (x < minX || x > maxX || y < minY || y > maxY || z < minZ || z > maxZ)
                return false;
            const std::size_t idx = bitIndex(x, y, z);
            return (clearedMask[idx >> 3] & static_cast<uint8_t>(1u << (idx & 7))) != 0;
        };

        static constexpr int_t kOffsets[6][3] = {
            {-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}
        };
        for (const BulkClearedBlock &b : cleared)
        {
            const int_t notifyId = passOldId ? b.oldId : 0;
            for (int_t side = 0; side < 6; ++side)
            {
                const int_t nx = b.x + kOffsets[side][0];
                const int_t ny = b.y + kOffsets[side][1];
                const int_t nz = b.z + kOffsets[side][2];
                if (!isCleared(nx, ny, nz))
                    notifyBlockOfNeighborChange(nx, ny, nz, notifyId);
            }
        }
        return;
    }

    for (const BulkClearedBlock &b : cleared)
        notifyBlocksOfNeighborChange(b.x, b.y, b.z, passOldId ? b.oldId : 0);
}

bool World::replaceBlockForPopulation(int_t x, int_t y, int_t z,
	                                  int_t expectedId, int_t newId)
{
    if (y < 0 || y >= WorldHeight::HEIGHT || expectedId < 0 || expectedId >= Block::BLOCK_REGISTRY_SIZE ||
        newId < 0 || newId >= Block::BLOCK_REGISTRY_SIZE || expectedId == newId)
        return false;

    if (chunkLocalDecoration.isActive())
    {
        if (chunkLocalDecoration.getBlockId(x, y, z) != expectedId)
            return false;
        return chunkLocalDecoration.setBlock(x, y, z, newId, 0);
    }

    // This shortcut is valid only when neither the light field nor tile-entity
    // ownership can change. All other cases retain vanilla setBlock semantics.
    const bool lightEquivalent =
        Block::lightOpacity[expectedId] == Block::lightOpacity[newId] &&
        Block::lightValue[expectedId] == Block::lightValue[newId];
    const bool simpleBlocks =
        !Block::isBlockContainer[expectedId] && !Block::isBlockContainer[newId];
	const bool callbackFreeReplacement =
		(expectedId == Block::stone->blockID &&
		 (newId == Block::dirt->blockID || newId == Block::oreCoal->blockID ||
		  newId == Block::oreIron->blockID || newId == Block::oreGold->blockID ||
		  newId == Block::oreRedstone->blockID || newId == Block::oreDiamond->blockID ||
		  newId == Block::oreLapis->blockID)) ||
		(expectedId == Block::sand->blockID && newId == Block::blockClay->blockID) ||
		(expectedId == Block::dirt->blockID && newId == Block::blockClay->blockID);
	const bool fallingBlockReplacement =
		(expectedId == Block::stone->blockID && newId == Block::gravel->blockID) ||
		((expectedId == Block::dirt->blockID || expectedId == Block::grass->blockID) &&
		 (newId == Block::sand->blockID || newId == Block::gravel->blockID));
	const bool directReplacement = callbackFreeReplacement || fallingBlockReplacement;

    if (populationFastPathActive && lightEquivalent && simpleBlocks && directReplacement)
    {
        const int_t cx = JavaArithmetic::intShr(x, 4);
        const int_t cz = JavaArithmetic::intShr(z, 4);
        const int_t dx = cx - populationFastBaseX;
        const int_t dz = cz - populationFastBaseZ;
        if (dx >= 0 && dx < 2 && dz >= 0 && dz < 2)
        {
            Chunk *chunk = populationFastChunks[dz * 2 + dx];
            if (chunk != nullptr)
            {
                const bool changed = chunk->replaceBlockIDForPopulation(
                    x & 0xf, y, z & 0xf, expectedId, newId);
                if (changed && fallingBlockReplacement && Block::blocksList[newId] != nullptr)
                    Block::blocksList[newId]->onBlockAdded(this, x, y, z);
                return changed;
            }
        }
    }

    if (getBlockId(x, y, z) != expectedId)
        return false;
    return setBlock(x, y, z, newId);
}

Material* World::getBlockMaterial(int x, int y, int z)
{
    int blockId = getBlockId(x, y, z);
    if (blockId == 0)
    {
        return Material::air;
    }
    
    return Block::blocksList[blockId]->blockMaterial;
}

int World::getBlockMetadata(int x, int y, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return 0;
    }
    
    if (y < 0)
    {
        return 0;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return 0;
    }

    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.getBlockMetadata(x, y, z);

    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    x &= 0xf;
    z &= 0xf;
    return chunk->getBlockMetadata(x, y, z);
}

void World::setBlockMetadataWithNotify(int x, int y, int z, int metadata)
{
    if (setBlockMetadata(x, y, z, metadata))
    {
        int blockId = getBlockId(x, y, z);
        if (blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE &&
            Block::requiresSelfNotify[blockId])
        {
            notifyBlockChange(x, y, z, blockId);
        }
        else
        {
            notifyBlocksOfNeighborChange(x, y, z, blockId);
        }
    }
}

bool World::setBlockMetadataWithNotify152(int x, int y, int z, int metadata, int flags)
{
    if (!World::setBlockMetadata(x, y, z, metadata))
        return false;
    if (chunkLocalDecoration.isActive())
        return true;

    const int_t blockId = getBlockId(x, y, z);
    if ((flags & 2) != 0 && (!multiplayerWorld || (flags & 4) == 0))
        markBlockForUpdate(x, y, z);
    if (!multiplayerWorld && (flags & 1) != 0)
    {
        notifyBlocksOfNeighborChange(x, y, z, blockId);
        if (blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE &&
            Block::blocksList[blockId] != nullptr &&
            Block::blocksList[blockId]->hasComparatorInputOverride())
            func_96440_m(x, y, z, blockId);
    }
    return true;
}

bool World::setBlockToAir152(int x, int y, int z)
{
    return setBlockNotify152(x, y, z, 0, 0, 3);
}

bool World::setBlockMetadata(int x, int y, int z, int metadata)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return false;
    }
    
    if (y < 0)
    {
        return false;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return false;
    }

    if (chunkLocalDecoration.isActive())
    {
        return chunkLocalDecoration.setBlock(x, y, z,
            chunkLocalDecoration.getBlockId(x, y, z), metadata);
    }

    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    x &= 0xf;
    z &= 0xf;
    chunk->setBlockMetadata(x, y, z, metadata);
    return true;
}

bool World::setBlockWithNotify(int x, int y, int z, int blockId)
{
    if (setBlock(x, y, z, blockId))
    {
        if (!chunkLocalDecoration.isActive())
            notifyBlockChange(x, y, z, blockId);
        return true;
    }
    
    return false;
}

bool World::setBlockAndMetadataWithNotify(int x, int y, int z, int blockId, int metadata)
{
    if (setBlockAndMetadata(x, y, z, blockId, metadata))
    {
        if (!chunkLocalDecoration.isActive())
            notifyBlockChange(x, y, z, blockId);
        return true;
    }
    
    return false;
}

#if PLATFORM_XBOX
// Diagnostics: what dirties terrain sections (Xbox profile report). Off by
// default: it costs a block lookup per change and log lines.
#ifndef XBOX_MESH_DIAGNOSTICS
#define XBOX_MESH_DIAGNOSTICS 0
#endif
#if !XBOX_MESH_DIAGNOSTICS
void xboxTakeWorldDirtyStats() {}
#else
namespace
{
long s_xboxDirtyBlocks = 0;
long s_xboxDirtyRanges = 0;
long s_xboxDirtyRangeBlocks = 0;
long s_xboxDirtySingles = 0;
long s_xboxDirtyIds[256] = {};
}

void xboxTakeWorldDirtyStats()
{
    int top[3] = {0, 0, 0};
    for (int t = 0; t < 3; ++t)
        for (int id = 0; id < 256; ++id)
            if ((t < 1 || id != top[0]) && (t < 2 || id != top[1]) &&
                s_xboxDirtyIds[id] > s_xboxDirtyIds[top[t]])
                top[t] = id;
    MC_LOG_INFO("xbox.dirty", "blockChanges=%ld (id %d x%ld, id %d x%ld, id %d x%ld) ranges=%ld (%ld blocks) single=%ld\n",
                s_xboxDirtyBlocks, top[0], s_xboxDirtyIds[top[0]], top[1], s_xboxDirtyIds[top[1]],
                top[2], s_xboxDirtyIds[top[2]], s_xboxDirtyRanges, s_xboxDirtyRangeBlocks, s_xboxDirtySingles);
    s_xboxDirtyBlocks = s_xboxDirtyRanges = s_xboxDirtyRangeBlocks = s_xboxDirtySingles = 0;
    for (long &count : s_xboxDirtyIds)
        count = 0;
}
#endif
#endif

void World::markBlockNeedsUpdate(int x, int y, int z)
{
#if WORLD_TICK_BLAME
    BlameTimer markTimer(s_markNs);
#endif
#if PLATFORM_XBOX && XBOX_MESH_DIAGNOSTICS
    ++s_xboxDirtyBlocks;
    ++s_xboxDirtyIds[getBlockId(x, y, z) & 255];
#endif
    if (lightingDirtyRegions.isActive())
    {
        lightingDirtyRegions.add(this, x, y, z);
        return;
    }
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->markBlockAndNeighborsNeedsUpdate(x, y, z);
    }
}

void World::markBlockForUpdate(int x, int y, int z)
{
    // 1.5.2's markBlockForUpdate is a single-position render notification.
    markBlockAsNeedsUpdate(x, y, z);
}

void World::notifyBlockChange(int x, int y, int z, int blockId)
{
    // A buffer under chunk-local decoration has no renderer and no live
    // neighbours to react; the chunk gets one light/mesh pass when published.
    if (chunkLocalDecoration.isActive())
        return;
    markBlockNeedsUpdate(x, y, z);
    notifyBlocksOfNeighborChange(x, y, z, blockId);
}

void World::markBlocksDirtyVertical(int x, int z, int y1, int y2)
{
    if (y1 > y2)
    {
        int temp = y1;
        y1 = y2;
        y2 = temp;
    }
    
    markBlocksDirty(x, y1, z, x, y2, z);
}

void World::markBlockAsNeedsUpdate(int x, int y, int z)
{
#if PLATFORM_XBOX && XBOX_MESH_DIAGNOSTICS
    ++s_xboxDirtySingles;
#endif
    if (lightingDirtyRegions.isActive())
    {
        lightingDirtyRegions.add(this, x, y, z);
        return;
    }
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->markBlockRangeNeedsUpdate(x, y, z, x, y, z);
    }
}

void World::markBlocksDirty(int minX, int minY, int minZ, int maxX, int maxY, int maxZ)
{
#if PLATFORM_XBOX && XBOX_MESH_DIAGNOSTICS
    ++s_xboxDirtyRanges;
    s_xboxDirtyRangeBlocks += static_cast<long>(maxX - minX + 1) * (maxY - minY + 1) * (maxZ - minZ + 1);
#endif
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->markBlockRangeNeedsUpdate(minX, minY, minZ, maxX, maxY, maxZ);
    }
}

void World::notifyChunkPublishedForRender(int_t chunkX, int_t chunkZ)
{
    for (size_t i = 0; i < worldAccesses.size(); ++i)
        worldAccesses[i]->onChunkPublished(chunkX, chunkZ);
}

void World::notifyBlocksOfNeighborChange(int x, int y, int z, int blockId)
{
    if (chunkLocalDecoration.isActive())
        return;
#if WORLD_TICK_BLAME
    BlameTimer neighTimer(s_neighNs);
#endif
    notifyBlockOfNeighborChange(x - 1, y, z, blockId);
    notifyBlockOfNeighborChange(x + 1, y, z, blockId);
    notifyBlockOfNeighborChange(x, y - 1, z, blockId);
    notifyBlockOfNeighborChange(x, y + 1, z, blockId);
    notifyBlockOfNeighborChange(x, y, z - 1, blockId);
    notifyBlockOfNeighborChange(x, y, z + 1, blockId);
}

void World::notifyBlocksOfNeighborChange(int x, int y, int z, int blockId, int exceptSide)
{
    if (chunkLocalDecoration.isActive())
        return;
    if (exceptSide != 4) notifyBlockOfNeighborChange(x - 1, y, z, blockId);
    if (exceptSide != 5) notifyBlockOfNeighborChange(x + 1, y, z, blockId);
    if (exceptSide != 0) notifyBlockOfNeighborChange(x, y - 1, z, blockId);
    if (exceptSide != 1) notifyBlockOfNeighborChange(x, y + 1, z, blockId);
    if (exceptSide != 2) notifyBlockOfNeighborChange(x, y, z - 1, blockId);
    if (exceptSide != 3) notifyBlockOfNeighborChange(x, y, z + 1, blockId);
}

void World::func_96440_m(int_t x, int_t y, int_t z, int_t blockId)
{
    for (int_t side = 0; side < 4; ++side)
    {
        int_t neighborX = x + Direction::offsetX[side];
        int_t neighborZ = z + Direction::offsetZ[side];
        int_t neighborId = getBlockId(neighborX, y, neighborZ);
        if (neighborId != 0 && Block::isComparatorId(neighborId))
        {
            Block *neighbor = Block::blocksList[neighborId];
            if (neighbor != nullptr)
                neighbor->onNeighborBlockChange(this, neighborX, y, neighborZ, blockId);
        }
        else if (neighborId != 0 && Block::isNormalCube(neighborId))
        {
            neighborX += Direction::offsetX[side];
            neighborZ += Direction::offsetZ[side];
            neighborId = getBlockId(neighborX, y, neighborZ);
            if (neighborId != 0 && Block::isComparatorId(neighborId))
            {
                Block *neighbor = Block::blocksList[neighborId];
                if (neighbor != nullptr)
                    neighbor->onNeighborBlockChange(this, neighborX, y, neighborZ, blockId);
            }
        }
    }
}

void World::notifyBlockOfNeighborChange(int x, int y, int z, int blockId)
{
    if (editingBlocks || multiplayerWorld)
    {
        return;
    }
    
    Block* block = Block::blocksList[getBlockId(x, y, z)];
    if (block != nullptr)
    {
        block->onNeighborBlockChange(this, x, y, z, blockId);
    }
}

bool World::canBlockSeeTheSky(int x, int y, int z)
{
    if (chunkLocalDecoration.isActive())
        return y >= chunkLocalDecoration.getHeightValue(x, z);
#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
        return populationChunk->canBlockSeeTheSky(x & 0xf, y, z & 0xf);
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);
    return getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4))->canBlockSeeTheSky(x & 0xf, y, z & 0xf);
}

int World::getFullBlockLightValue(int x, int y, int z)
{
    // Unlit buffer: skylight is full above the column's height map and dark
    // below, which is what the finished chunk's initial skylight will say.
    if (chunkLocalDecoration.isActive())
        return y >= chunkLocalDecoration.getHeightValue(x, z) ? 15 : 0;

    if (y < 0)
    {
        return 0;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        y = WorldHeight::MAX_Y;
    }

#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
        return populationChunk->getBlockLightValue(x & 0xf, y, z & 0xf, 0);
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);

    return getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4))->getBlockLightValue(x & 0xf, y, z & 0xf, 0);
}

int World::getBlockLightValue(int x, int y, int z)
{
    return getBlockLightValue_do(x, y, z, true);
}

int World::getBlockLightValue_do(int x, int y, int z, bool flag)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return 15;
    }

    if (chunkLocalDecoration.isActive())
        return y >= chunkLocalDecoration.getHeightValue(x, z) ? 15 : 0;
    
    if (flag)
    {
        int blockId = getBlockId(x, y, z);
        if (blockId == Block::stairSingle->blockID || 
            blockId == Block::tilledField->blockID ||
            blockId == Block::stairCompactCobblestone->blockID ||
            blockId == Block::stairCompactPlanks->blockID)
        {
            int lightValue = getBlockLightValue_do(x, y + 1, z, false);
            lightValue = std::max(lightValue, getBlockLightValue_do(x + 1, y, z, false));
            lightValue = std::max(lightValue, getBlockLightValue_do(x - 1, y, z, false));
            lightValue = std::max(lightValue, getBlockLightValue_do(x, y, z + 1, false));
            lightValue = std::max(lightValue, getBlockLightValue_do(x, y, z - 1, false));
            return lightValue;
        }
    }
    
    if (y < 0)
    {
        return 0;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        y = WorldHeight::MAX_Y;
    }
    
    Chunk* chunk = nullptr;
#if PLATFORM_POPULATION_BLOCK_WRITER
    chunk = getPopulationFastChunk(x, y, z);
    if (chunk != nullptr)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
#endif
    if (chunk == nullptr)
    {
        if (populationFastPathActive)
            platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);
        chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    }
    x &= 0xf;
    z &= 0xf;
    return chunk->getBlockLightValue(x, y, z, skylightSubtracted);
}

bool World::canExistingBlockSeeTheSky(int x, int y, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return false;
    }
    
    if (y < 0)
    {
        return false;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return true;
    }
    
    if (!chunkExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4)))
    {
        return false;
    }
    
    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    x &= 0xf;
    z &= 0xf;
    return chunk->canBlockSeeTheSky(x, y, z);
}

int World::getHeightValue(int x, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return 0;
    }

    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.getHeightValue(x, z);

#if PLATFORM_POPULATION_BLOCK_WRITER
    Chunk *populationChunk = getPopulationFastChunk(x, WorldHeight::MIN_Y, z);
    if (populationChunk != nullptr)
    {
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
        return populationChunk->getHeightValue(x & 0xf, z & 0xf);
    }
#endif
    if (populationFastPathActive)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);
    
    if (!chunkExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4)))
    {
        return 0;
    }
    
    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    return chunk->getHeightValue(x & 0xf, z & 0xf);
}

int_t World::getPrecipitationHeight(int_t x, int_t z)
{
    Chunk *chunk = getChunkFromBlockCoords(x, z);
    return chunk != nullptr ? chunk->getPrecipitationHeight(x & 15, z & 15) : 0;
}

int_t World::getTopSolidOrLiquidBlock(int_t x, int_t z)
{
    if (chunkLocalDecoration.isActive())
        return chunkLocalDecoration.getTopSolidOrLiquidBlock(x, z);

    Chunk *chunk = nullptr;
#if PLATFORM_POPULATION_BLOCK_WRITER
    chunk = getPopulationFastChunk(x, WorldHeight::MIN_Y, z);
    if (chunk != nullptr)
        platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, true);
#endif
    if (chunk == nullptr)
    {
        if (populationFastPathActive)
            platformProfilePopulationAccess(PlatformPopulationAccessKind::ChunkLookup, false);
        chunk = getChunkFromBlockCoords(x, z);
    }
    if (chunk == nullptr)
        return -1;

    int_t y = chunk->getTopFilledSegment() + WorldHeight::SECTION_HEIGHT;
    const int_t localX = x & 15;
    const int_t localZ = z & 15;

    if (y >= WorldHeight::HEIGHT)
        y = WorldHeight::MAX_Y;

    for (; y > 0; --y)
    {
        const int_t blockId = chunk->getBlockID(localX, y, localZ);
        if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE)
            continue;

        Block *block = Block::blocksList[blockId];
        if (block != nullptr && block->blockMaterial->getIsSolid() && block->blockMaterial != Material::leaves)
            return y + 1;
    }

    return -1;
}

BiomeGenBase *World::getBiomeGenForCoords(int_t x, int_t z)
{
    WorldChunkManager *manager = getWorldChunkManager();
    if (blockExists(x, 0, z))
    {
        Chunk *chunk = getChunkFromBlockCoords(x, z);
        if (chunk != nullptr)
            return chunk->func_48490_a(x & 15, z & 15, manager);
    }

    return manager != nullptr ? manager->getBiomeGenAt(x, z) : BiomeGenBase::plains;
}

bool World::isBlockHydratedDirectly(int_t x, int_t y, int_t z)
{
    return isBlockHydrated(x, y, z, false);
}

bool World::isBlockHydratedIndirectly(int_t x, int_t y, int_t z)
{
    return isBlockHydrated(x, y, z, true);
}

bool World::isBlockHydrated(int_t x, int_t y, int_t z, bool requireEdge)
{
    // 1.7.10: the biome cools with height above y 64 (World.canBlockFreeze 1.7.10:1991-1993,
    // BiomeGenBase.getFloatTemperature :401-408), which is what freezes mountain lakes.
    BiomeGenBase *biome = getBiomeGenForCoords(x, z);
    if (biome == nullptr || Decorate1710::temperatureAt(biome->biomeID, x, y, z) > 0.15f)
        return false;

    if (y < WorldHeight::MIN_Y || y >= WorldHeight::HEIGHT ||
        getSavedLightValue(EnumSkyBlock::Block, x, y, z) >= 10)
        return false;

    const int_t blockId = getBlockId(x, y, z);
    if ((blockId != Block::waterStill->blockID && blockId != Block::waterMoving->blockID) ||
        getBlockMetadata(x, y, z) != 0)
        return false;

    if (!requireEdge)
        return true;

    bool surroundedByWater = true;
    if (getBlockMaterial(x - 1, y, z) != Material::water) surroundedByWater = false;
    if (getBlockMaterial(x + 1, y, z) != Material::water) surroundedByWater = false;
    if (getBlockMaterial(x, y, z - 1) != Material::water) surroundedByWater = false;
    if (getBlockMaterial(x, y, z + 1) != Material::water) surroundedByWater = false;
    return !surroundedByWater;
}

bool World::canSnowAt(int_t x, int_t y, int_t z)
{
    // World.canSnowAt(x, y, z, true) 1.7.10:2031-2047: height-aware temperature, then only
    // "air here and a snow layer could be placed" (the ice/packed ice/leaves rules live in
    // BlockSnow::canPlaceBlockAt).
    BiomeGenBase *biome = getBiomeGenForCoords(x, z);
    if (biome == nullptr || Decorate1710::temperatureAt(biome->biomeID, x, y, z) > 0.15f)
        return false;

    if (y < WorldHeight::MIN_Y || y >= WorldHeight::HEIGHT ||
        getSavedLightValue(EnumSkyBlock::Block, x, y, z) >= 10)
        return false;

    return getBlockMaterial(x, y, z) == Material::air && Block::snow->canPlaceBlockAt(this, x, y, z);
}

void World::neighborLightPropagationChanged(EnumSkyBlock* enumSkyBlock, int x, int y, int z, int lightValue)
{
    if (worldProvider->hasNoSky && enumSkyBlock == EnumSkyBlock::Sky)
    {
        return;
    }
    
    if (!blockExists(x, y, z))
    {
        return;
    }
    
    if (enumSkyBlock == EnumSkyBlock::Sky)
    {
        if (canExistingBlockSeeTheSky(x, y, z))
        {
            lightValue = 15;
        }
    }
    else if (enumSkyBlock == EnumSkyBlock::Block)
    {
        int blockId = getBlockId(x, y, z);
        if (Block::lightValue[blockId] > lightValue)
        {
            lightValue = Block::lightValue[blockId];
        }
        if (DynamicLights::activeFor(this))
        {
            const int_t dynamicLight = DynamicLights::getLightValue(this, x, y, z);
            if (dynamicLight > lightValue)
                lightValue = dynamicLight;
        }
    }
    
    if (getSavedLightValue(enumSkyBlock, x, y, z) != lightValue)
    {
        scheduleLightingUpdate(enumSkyBlock, x, y, z, x, y, z);
    }
}

int_t World::getSkyBlockTypeBrightness(EnumSkyBlock *enumSkyBlock, int_t x, int_t y, int_t z)
{
    if (enumSkyBlock == nullptr)
        return 0;
    if (worldProvider != nullptr && worldProvider->hasNoSky && enumSkyBlock == EnumSkyBlock::Sky)
        return 0;

    if (y < 0)
        y = 0;
    if (y >= WorldHeight::HEIGHT)
        return enumSkyBlock->defaultLightValue;
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
        return enumSkyBlock->defaultLightValue;

    const int_t chunkX = JavaArithmetic::intShr(x, 4);
    const int_t chunkZ = JavaArithmetic::intShr(z, 4);
    if (!chunkExists(chunkX, chunkZ))
        return enumSkyBlock->defaultLightValue;

    const int_t blockId = getBlockId(x, y, z);
    if (blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE && Block::useNeighborBrightness[blockId])
    {
        int_t brightness = getSavedLightValue(enumSkyBlock, x, y + 1, z);
        brightness = std::max(brightness, getSavedLightValue(enumSkyBlock, x + 1, y, z));
        brightness = std::max(brightness, getSavedLightValue(enumSkyBlock, x - 1, y, z));
        brightness = std::max(brightness, getSavedLightValue(enumSkyBlock, x, y, z + 1));
        brightness = std::max(brightness, getSavedLightValue(enumSkyBlock, x, y, z - 1));
        return brightness;
    }

    Chunk *chunk = getChunkFromChunkCoords(chunkX, chunkZ);
    return chunk != nullptr
        ? chunk->getSavedLightValue(enumSkyBlock, x & 0xf, y, z & 0xf)
        : enumSkyBlock->defaultLightValue;
}

int World::getSavedLightValue(EnumSkyBlock* enumSkyBlock, int x, int y, int z)
{
    if (enumSkyBlock == nullptr)
        return 0;
    if (y < 0)
        y = 0;
    if (y >= WorldHeight::HEIGHT)
        y = WorldHeight::MAX_Y;
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
        return enumSkyBlock->defaultLightValue;

    const int_t chunkX = JavaArithmetic::intShr(x, 4);
    const int_t chunkZ = JavaArithmetic::intShr(z, 4);
    if (!chunkExists(chunkX, chunkZ))
        return enumSkyBlock->defaultLightValue;

    Chunk* chunk = getChunkFromChunkCoords(chunkX, chunkZ);
    return chunk != nullptr
        ? chunk->getSavedLightValue(enumSkyBlock, x & 0xf, y, z & 0xf)
        : enumSkyBlock->defaultLightValue;
}

int_t World::getLightBrightnessForSkyBlocks(int_t x, int_t y, int_t z, int_t minimumBlockLight)
{
    int_t skyLight = getSkyBlockTypeBrightness(EnumSkyBlock::Sky, x, y, z);
    int_t blockLight = getSkyBlockTypeBrightness(EnumSkyBlock::Block, x, y, z);
    if (blockLight < minimumBlockLight)
        blockLight = minimumBlockLight;
    return (skyLight << 20) | (blockLight << 4);
}

void World::setLightValue(EnumSkyBlock* enumSkyBlock, int x, int y, int z, int lightValue)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
    {
        return;
    }
    
    if (y < 0)
    {
        return;
    }
    
    if (y >= WorldHeight::HEIGHT)
    {
        return;
    }
    
    if (!chunkExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4)))
    {
        return;
    }
    
    Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    chunk->setLightValue(enumSkyBlock, x & 0xf, y, z & 0xf, lightValue);

#if PLATFORM_XBOX
    // Inside a batched light flood (updateLightByType below) the cell joins its
    // section's dirty box instead of marking up to 8 renderers on its own.
    if (lightingDirtyRegions.isActive())
    {
        lightingDirtyRegions.add(this, x, y, z);
        return;
    }
#endif
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->markBlockAndNeighborsNeedsUpdate(x, y, z);
    }
}

void World::func_48464_p(int_t x, int_t y, int_t z)
{
    if (lightingDirtyRegions.isActive())
    {
        lightingDirtyRegions.add(this, x, y, z);
        return;
    }
    markingFromLighting = true;
    for (IWorldAccess *access : worldAccesses)
        if (access != nullptr)
            access->markBlockAndNeighborsNeedsUpdate(x, y, z);
    markingFromLighting = false;
}

float World::getBrightness(int x, int y, int z, int minLight)
{
#if PLATFORM_FORCE_FULLBRIGHT_TERRAIN
    // Match ChunkCache::getBrightness() and World::getLightBrightness(): while PS2
    // skylight propagation is incomplete, every brightness accessor must report
    // full light or geometry colored through this path (block-edit re-renders via
    // the world-backed RenderBlocks, particles, entity shadows) comes out black.
    (void)x; (void)y; (void)z; (void)minLight;
    return 1.0f;
#endif
    int lightValue = getBlockLightValue(x, y, z);
    if (lightValue < minLight)
    {
        lightValue = minLight;
    }

    return worldProvider->lightBrightnessTable[lightValue];
}

float World::getLightBrightness(int x, int y, int z)
{
#if PLATFORM_FORCE_FULLBRIGHT_TERRAIN
    (void)x; (void)y; (void)z;
    return 1.0f;
#endif
    return worldProvider->lightBrightnessTable[getBlockLightValue(x, y, z)];
}

bool World::isDaytime()
{
    return skylightSubtracted < 4;
}

MovingObjectPosition* World::rayTraceBlocks(Vec3D* vec1, Vec3D* vec2)
{
    return rayTraceBlocks(vec1, vec2, false, false);
}

MovingObjectPosition* World::rayTraceBlocks_do(Vec3D* vec1, Vec3D* vec2, bool flag)
{
    return rayTraceBlocks(vec1, vec2, flag, false);
}

#if PLATFORM_FLOAT_VECTOR_MATH
namespace
{
// Single-precision form of the block ray march in World::rayTraceBlocks below.
// Step order, the plane selection and the byte0 face codes follow the double
// version line for line; two things differ.
//
// The walk is carried relative to the integer block the ray starts in, so single
// precision buys resolution along the ray instead of resolution against the
// world origin -- the latter is what makes plain float unusable for Minecraft
// coordinates. The ray is bounded on both ends: the block picker asks for about
// five blocks and the loop itself stops after 200 steps, so the largest offset
// this frame has to represent is small and its ulp stays far below the block
// grid. Plane targets are whole blocks, so they are computed as integers and
// converted once, which keeps every axis crossing exact.
//
// The per-iteration std::isnan probes are also gone. Each is an __unorddf2 call
// on the EE, and the R5900 FPU cannot hand one back: it has no NaN encoding and
// flushes instead. The only way d3/d4/d5 could have been NaN is a 0/0 division,
// which needs flag2 set while d6 is zero -- impossible, because both endpoints
// having the same coordinate makes them floor to the same block and clears the
// flag. The caller still range-checks vec1 and vec2 before the march starts.
//
// vec1 is advanced in place in absolute world coordinates at the end of every
// step, because Block::collisionRayTrace reads it in world space.
MovingObjectPosition *rayMarchBlocksFloat(World *world, Vec3D *vec1, Vec3D *vec2,
                                          int_t startX, int_t startY, int_t startZ,
                                          int_t endX, int_t endY, int_t endZ,
                                          bool stopOnLiquid, bool ignoreNonCollidable)
{
    const int_t baseX = startX;
    const int_t baseY = startY;
    const int_t baseZ = startZ;

    float posX = (float)(vec1->xCoord - (double)baseX);
    float posY = (float)(vec1->yCoord - (double)baseY);
    float posZ = (float)(vec1->zCoord - (double)baseZ);
    const float endPosX = (float)(vec2->xCoord - (double)baseX);
    const float endPosY = (float)(vec2->yCoord - (double)baseY);
    const float endPosZ = (float)(vec2->zCoord - (double)baseZ);

    for (int_t l1 = 200; l1-- >= 0;)
    {
        if (startX == endX && startY == endY && startZ == endZ)
        {
            return nullptr;
        }

        bool flag2 = true;
        bool flag3 = true;
        bool flag4 = true;
        float d = 999.0f;
        float d1 = 999.0f;
        float d2 = 999.0f;

        if (endX > startX)
        {
            d = (float)(startX + 1 - baseX);
        }
        else if (endX < startX)
        {
            d = (float)(startX - baseX);
        }
        else
        {
            flag2 = false;
        }

        if (endY > startY)
        {
            d1 = (float)(startY + 1 - baseY);
        }
        else if (endY < startY)
        {
            d1 = (float)(startY - baseY);
        }
        else
        {
            flag3 = false;
        }

        if (endZ > startZ)
        {
            d2 = (float)(startZ + 1 - baseZ);
        }
        else if (endZ < startZ)
        {
            d2 = (float)(startZ - baseZ);
        }
        else
        {
            flag4 = false;
        }

        float d3 = 999.0f;
        float d4 = 999.0f;
        float d5 = 999.0f;
        const float d6 = endPosX - posX;
        const float d7 = endPosY - posY;
        const float d8 = endPosZ - posZ;

        if (flag2)
        {
            d3 = (d - posX) / d6;
        }

        if (flag3)
        {
            d4 = (d1 - posY) / d7;
        }

        if (flag4)
        {
            d5 = (d2 - posZ) / d8;
        }

        unsigned char byte0 = 0;

        if (d3 < d4 && d3 < d5)
        {
            if (endX > startX)
            {
                byte0 = 4;
            }
            else
            {
                byte0 = 5;
            }

            posX = d;
            posY += d7 * d3;
            posZ += d8 * d3;
        }
        else if (d4 < d5)
        {
            if (endY > startY)
            {
                byte0 = 0;
            }
            else
            {
                byte0 = 1;
            }

            posX += d6 * d4;
            posY = d1;
            posZ += d8 * d4;
        }
        else
        {
            if (endZ > startZ)
            {
                byte0 = 2;
            }
            else
            {
                byte0 = 3;
            }

            posX += d6 * d5;
            posY += d7 * d5;
            posZ = d2;
        }

        vec1->xCoord = (double)baseX + (double)posX;
        vec1->yCoord = (double)baseY + (double)posY;
        vec1->zCoord = (double)baseZ + (double)posZ;

        // floor(base + local) == base + floor(local) for an integer base, so the
        // block the march lands on is the one the double path would have picked.
        Vec3D *vec3d2 = Vec3D::createVector(vec1->xCoord, vec1->yCoord, vec1->zCoord);
        startX = JavaArithmetic::intAdd(baseX, MathHelper::floor_float(posX));
        vec3d2->xCoord = (double)startX;

        if (byte0 == 5)
        {
            startX = JavaArithmetic::intSub(startX, 1);
            vec3d2->xCoord++;
        }

        startY = JavaArithmetic::intAdd(baseY, MathHelper::floor_float(posY));
        vec3d2->yCoord = (double)startY;

        if (byte0 == 1)
        {
            startY = JavaArithmetic::intSub(startY, 1);
            vec3d2->yCoord++;
        }

        startZ = JavaArithmetic::intAdd(baseZ, MathHelper::floor_float(posZ));
        vec3d2->zCoord = (double)startZ;

        if (byte0 == 3)
        {
            startZ = JavaArithmetic::intSub(startZ, 1);
            vec3d2->zCoord++;
        }

        int_t j2 = world->getBlockId(startX, startY, startZ);
        int_t k2 = world->getBlockMetadata(startX, startY, startZ);
        Block* block1 = Block::blocksList[j2];

        if ((!ignoreNonCollidable || block1 == nullptr || block1->getCollisionBoundingBoxFromPool(world, startX, startY, startZ) != nullptr)
            && j2 > 0 && block1->canCollideCheck(k2, stopOnLiquid))
        {
            MovingObjectPosition* movingObjectPosition1 = block1->collisionRayTrace(world, startX, startY, startZ, vec1, vec2);
            if (movingObjectPosition1 != nullptr)
            {
                return movingObjectPosition1;
            }
        }
    }

    return nullptr;
}
}
#endif

MovingObjectPosition* World::rayTraceBlocks(Vec3D* vec1, Vec3D* vec2, bool flag, bool flag1)
{
    if (std::isnan(vec1->xCoord) || std::isnan(vec1->yCoord) || std::isnan(vec1->zCoord))
    {
        return nullptr;
    }
    
    if (std::isnan(vec2->xCoord) || std::isnan(vec2->yCoord) || std::isnan(vec2->zCoord))
    {
        return nullptr;
    }
    
    int endX = MathHelper::floor_double(vec2->xCoord);
    int endY = MathHelper::floor_double(vec2->yCoord);
    int endZ = MathHelper::floor_double(vec2->zCoord);
    int startX = MathHelper::floor_double(vec1->xCoord);
    int startY = MathHelper::floor_double(vec1->yCoord);
    int startZ = MathHelper::floor_double(vec1->zCoord);
    int blockId = getBlockId(startX, startY, startZ);
    int metadata = getBlockMetadata(startX, startY, startZ);
    Block* block = Block::blocksList[blockId];
    
    if ((!flag1 || block == nullptr || block->getCollisionBoundingBoxFromPool(this, startX, startY, startZ) != nullptr) 
        && blockId > 0 && block->canCollideCheck(metadata, flag))
    {
        MovingObjectPosition* movingObjectPosition = block->collisionRayTrace(this, startX, startY, startZ, vec1, vec2);
        if (movingObjectPosition != nullptr)
        {
            return movingObjectPosition;
        }
    }
    
#if PLATFORM_FLOAT_VECTOR_MATH
    return rayMarchBlocksFloat(this, vec1, vec2, startX, startY, startZ, endX, endY, endZ, flag, flag1);
#else
    for (int l1 = 200; l1-- >= 0;)
    {
        if (std::isnan(vec1->xCoord) || std::isnan(vec1->yCoord) || std::isnan(vec1->zCoord))
        {
            return nullptr;
        }

        if (startX == endX && startY == endY && startZ == endZ)
        {
            return nullptr;
        }
        
        bool flag2 = true;
        bool flag3 = true;
        bool flag4 = true;
        double d = 999.0;
        double d1 = 999.0;
        double d2 = 999.0;
        
        if (endX > startX)
        {
            d = (double)startX + 1.0;
        }
        else if (endX < startX)
        {
            d = (double)startX + 0.0;
        }
        else
        {
            flag2 = false;
        }
        
        if (endY > startY)
        {
            d1 = (double)startY + 1.0;
        }
        else if (endY < startY)
        {
            d1 = (double)startY + 0.0;
        }
        else
        {
            flag3 = false;
        }
        
        if (endZ > startZ)
        {
            d2 = (double)startZ + 1.0;
        }
        else if (endZ < startZ)
        {
            d2 = (double)startZ + 0.0;
        }
        else
        {
            flag4 = false;
        }
        
        double d3 = 999.0;
        double d4 = 999.0;
        double d5 = 999.0;
        double d6 = vec2->xCoord - vec1->xCoord;
        double d7 = vec2->yCoord - vec1->yCoord;
        double d8 = vec2->zCoord - vec1->zCoord;
        
        if (flag2)
        {
            d3 = (d - vec1->xCoord) / d6;
        }
        
        if (flag3)
        {
            d4 = (d1 - vec1->yCoord) / d7;
        }
        
        if (flag4)
        {
            d5 = (d2 - vec1->zCoord) / d8;
        }
        
        unsigned char byte0 = 0;
        
        if (d3 < d4 && d3 < d5)
        {
            if (endX > startX)
            {
                byte0 = 4;
            }
            else
            {
                byte0 = 5;
            }
            
            vec1->xCoord = d;
            vec1->yCoord += d7 * d3;
            vec1->zCoord += d8 * d3;
        }
        else if (d4 < d5)
        {
            if (endY > startY)
            {
                byte0 = 0;
            }
            else
            {
                byte0 = 1;
            }
            
            vec1->xCoord += d6 * d4;
            vec1->yCoord = d1;
            vec1->zCoord += d8 * d4;
        }
        else
        {
            if (endZ > startZ)
            {
                byte0 = 2;
            }
            else
            {
                byte0 = 3;
            }
            
            vec1->xCoord += d6 * d5;
            vec1->yCoord += d7 * d5;
            vec1->zCoord = d2;
        }
        
        Vec3D* vec3d2 = Vec3D::createVector(vec1->xCoord, vec1->yCoord, vec1->zCoord);
        startX = (int)(vec3d2->xCoord = MathHelper::floor_double(vec1->xCoord));
        
        if (byte0 == 5)
        {
            startX = JavaArithmetic::intSub(startX, 1);
            vec3d2->xCoord++;
        }
        
        startY = (int)(vec3d2->yCoord = MathHelper::floor_double(vec1->yCoord));
        
        if (byte0 == 1)
        {
            startY = JavaArithmetic::intSub(startY, 1);
            vec3d2->yCoord++;
        }
        
        startZ = (int)(vec3d2->zCoord = MathHelper::floor_double(vec1->zCoord));
        
        if (byte0 == 3)
        {
            startZ = JavaArithmetic::intSub(startZ, 1);
            vec3d2->zCoord++;
        }
        
        int j2 = getBlockId(startX, startY, startZ);
        int k2 = getBlockMetadata(startX, startY, startZ);
        Block* block1 = Block::blocksList[j2];
        
        if ((!flag1 || block1 == nullptr || block1->getCollisionBoundingBoxFromPool(this, startX, startY, startZ) != nullptr) 
            && j2 > 0 && block1->canCollideCheck(k2, flag))
        {
            MovingObjectPosition* movingObjectPosition1 = block1->collisionRayTrace(this, startX, startY, startZ, vec1, vec2);
            if (movingObjectPosition1 != nullptr)
            {
                return movingObjectPosition1;
            }
        }
    }

    return nullptr;
#endif
}

MovingObjectPosition *World::rayTraceBlocks_do_do(Vec3D *start, Vec3D *end, bool stopOnLiquid, bool ignoreNonCollidable)
{
    return rayTraceBlocks(start, end, stopOnLiquid, ignoreNonCollidable);
}


void World::playSoundAtEntity(Entity* entity, const jstring& soundName, float volume, float pitch)
{
    if (entity == nullptr)
        return;
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->playSound(soundName, entity->posX, entity->posY - (double)entity->yOffset, entity->posZ, volume, pitch);
    }
}

void World::playSoundEffect(double x, double y, double z, const jstring& soundName, float volume, float pitch)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->playSound(soundName, x, y, z, volume, pitch);
    }
}

void World::playRecord(const jstring& recordName, int x, int y, int z)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->playRecord(recordName, x, y, z);
    }
}

void World::spawnParticle(const jstring& particleName, double x, double y, double z, double velX, double velY, double velZ)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->spawnParticle(particleName, x, y, z, velX, velY, velZ);
    }
}

void World::makeFireworks(double x, double y, double z, double vx, double vy, double vz, NBTTagCompound *tag)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->makeFireworks(x, y, z, vx, vy, vz, tag);
    }
}

bool World::addWeatherEffect(Entity* entity)
{
    weatherEffects.push_back(entity);
    return true;
}

bool World::entityJoinedWorld(Entity* entity)
{
    if (entity == nullptr || !ModManager::isEntityAllowed(entity))
        return false;

    int chunkX = MathHelper::floor_double(entity->posX / 16.0);
    int chunkZ = MathHelper::floor_double(entity->posZ / 16.0);
    bool flag = false;
    
    if (entity->isPlayer())
    {
        flag = true;
    }

    if (flag || chunkExists(chunkX, chunkZ))
    {
        // Java can harmlessly keep the same object in an ArrayList more than once:
        // removing one reference does not destroy the object while another reference
        // still exists.  In C++ loadedEntityList owns its entries, so a duplicate turns
        // into a dangling pointer as soon as updateEntities() deletes the first copy.
        // changeWorld() exercises this path by joining the transferred player and then
        // calling spawnPlayerWithLoadedChunks() for that same player.
        // isLoadedEntityPointer() is O(1) on PC/Xbox/PS2, avoiding quadratic
        // scans when explosions spawn hundreds of item entities in one tick.
        if (isLoadedEntityPointer(entity))
            return true;

        if (entity->isPlayer())
        {
            EntityPlayer* entityPlayer = static_cast<EntityPlayer*>(entity);
            playerEntities.push_back(entityPlayer);
            updateAllPlayersSleepingFlag();
        }
        
        getChunkFromChunkCoords(chunkX, chunkZ)->addEntity(entity);
        loadedEntityList.push_back(entity);
        trackLoadedEntityPointer(entity);
        entityCountsDirty = true;
        obtainEntitySkin(entity);
        return true;
    }
    
    return false;
}

void World::obtainEntitySkin(Entity* entity)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->obtainEntitySkin(entity);
    }
}

void World::releaseEntitySkin(Entity* entity)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->releaseEntitySkin(entity);
    }
}

void World::onEntityRemoved(Entity* entity)
{
    if (villageCollectionObj != nullptr)
        villageCollectionObj->onEntityRemoved(entity);

    // Java's entity references keep their targets alive until the holder drops
    // the reference. In C++ the removed entity is destroyed immediately after
    // this hook, so old-AI EntityCreature targets must be cleared before that
    // happens or the next AI tick can dereference freed memory. Compare pointer
    // values only; the target is still valid here and is not dereferenced.
    for (Entity *loaded : loadedEntityList)
    {
        if (loaded == nullptr || loaded == entity)
            continue;
        EntityCreature *creature = dynamic_cast<EntityCreature *>(loaded);
        if (creature != nullptr && creature->getTarget() == entity)
            creature->setTarget(nullptr);
    }
}

void World::setEntityDead(Entity* entity)
{
    // The modern boat's second seat first: dropping the driver would move it forward.
    if (Entity *second = entity->getSecondPassenger())
    {
        second->mountEntity(nullptr);
    }
    if (entity->riddenByEntity != nullptr)
    {
        entity->riddenByEntity->mountEntity(nullptr);
    }
    
    if (entity->ridingEntity != nullptr)
    {
        entity->mountEntity(nullptr);
    }
    
    entity->setEntityDead();
    
    if (entity->isPlayer())
    {
        auto it = std::find(playerEntities.begin(), playerEntities.end(), static_cast<EntityPlayer*>(entity));
        if (it != playerEntities.end())
        {
            playerEntities.erase(it);
        }
        updateAllPlayersSleepingFlag();
    }
}


void World::queueEntityForDestruction(Entity *entity)
{
	if (entity != nullptr && entity->isDead &&
		std::find(unloadedEntityList.begin(), unloadedEntityList.end(), entity) == unloadedEntityList.end())
		unloadedEntityList.push_back(entity);
}

void World::forgetEntityPointer(Entity *entity)
{
    if (entity == nullptr)
        return;
    loadedEntityList.erase(std::remove(loadedEntityList.begin(), loadedEntityList.end(), entity), loadedEntityList.end());
    untrackLoadedEntityPointer(entity);
    entityCountsDirty = true;
    unloadedEntityList.erase(std::remove(unloadedEntityList.begin(), unloadedEntityList.end(), entity), unloadedEntityList.end());
    weatherEffects.erase(std::remove(weatherEffects.begin(), weatherEffects.end(), entity), weatherEffects.end());
    playerEntities.erase(std::remove_if(playerEntities.begin(), playerEntities.end(),
        [entity](EntityPlayer *p) { return static_cast<Entity *>(p) == entity; }), playerEntities.end());
}

void World::detachEntityForWorldChange(Entity *entity)
{
    if (entity == nullptr)
        return;

    loadedEntityList.erase(std::remove(loadedEntityList.begin(), loadedEntityList.end(), entity), loadedEntityList.end());
    untrackLoadedEntityPointer(entity);
    entityCountsDirty = true;
    unloadedEntityList.erase(std::remove(unloadedEntityList.begin(), unloadedEntityList.end(), entity), unloadedEntityList.end());
    weatherEffects.erase(std::remove(weatherEffects.begin(), weatherEffects.end(), entity), weatherEffects.end());

    if (entity->isPlayer())
        playerEntities.erase(std::remove(playerEntities.begin(), playerEntities.end(), static_cast<EntityPlayer*>(entity)), playerEntities.end());

    if (entity->addedToChunk)
    {
        Chunk *chunk = getChunkIfExists(entity->chunkCoordX, entity->chunkCoordZ);
        if (chunk != nullptr)
            chunk->removeEntity(entity);
    }
    if (chunkProvider != nullptr)
        chunkProvider->removeEntityFromLoadedChunks(entity);
    entity->addedToChunk = false;
}

void World::suspendModEntities(const std::string &modId)
{
    if (modId.empty())
        return;

    std::vector<Entity *> toSuspend;
    for (Entity *entity : loadedEntityList)
    {
        if (entity == nullptr || entity->isDead)
            continue;
        const char *owner = ModManager::getOwnerModForEntity(entity);
        if (owner != nullptr && modId == owner)
            toSuspend.push_back(entity);
    }

    for (Entity *entity : toSuspend)
    {
        if (!isLoadedEntityPointer(entity))
            continue;

        if (entity->riddenByEntity != nullptr)
        {
            Entity *rider = entity->riddenByEntity;
            rider->mountEntity(nullptr);
            rider->fallDistance = 0.0f;
        }
        if (entity->ridingEntity != nullptr)
        {
            entity->mountEntity(nullptr);
        }

        if (!multiplayerWorld)
        {
            const int_t cx = entity->addedToChunk
                ? entity->chunkCoordX
                : MathHelper::floor_double(entity->posX / 16.0);
            const int_t cz = entity->addedToChunk
                ? entity->chunkCoordZ
                : MathHelper::floor_double(entity->posZ / 16.0);
            Chunk *chunk = getChunkIfExists(cx, cz);
            if (chunk != nullptr)
            {
                NBTTagCompound *tag = new NBTTagCompound();
                if (entity->addEntityID(tag))
                {
                    chunk->addDormantModEntity(tag);
                    chunk->setChunkModified();
                }
                else
                {
                    delete tag;
                }
            }
        }

        detachEntityForWorldChange(entity);
        releaseEntitySkin(entity);
        onEntityRemoved(entity);
        destroyEntity(entity);
    }
}

void World::reviveModEntities(const std::string &modId)
{
    if (modId.empty() || multiplayerWorld || chunkProvider == nullptr)
        return;

    std::vector<Chunk *> chunks = chunkProvider->getLoadedChunksSnapshot();
    for (Chunk *chunk : chunks)
    {
        if (chunk == nullptr || chunk->dormantModEntities.empty())
            continue;

        std::vector<NBTTagCompound *> remaining;
        remaining.reserve(chunk->dormantModEntities.size());
        bool revivedAny = false;

        for (NBTTagCompound *tag : chunk->dormantModEntities)
        {
            if (tag == nullptr)
                continue;
            const char *owner = ModManager::getOwnerModForEntityId(tag->getString("id"));
            if (owner != nullptr && modId == owner)
            {
                Entity *entity = EntityList::createEntityFromNBT(tag, this);
                if (entity != nullptr && entityJoinedWorld(entity))
                {
                    delete tag;
                    revivedAny = true;
                    continue;
                }
                delete entity;
            }
            remaining.push_back(tag);
        }

        chunk->dormantModEntities = std::move(remaining);
        if (revivedAny)
            chunk->setChunkModified();
    }
}

int_t World::countDormantModEntities(const std::string &modId) const
{
    if (chunkProvider == nullptr)
        return 0;
    int_t count = 0;
    std::vector<Chunk *> chunks = chunkProvider->getLoadedChunksSnapshot();
    for (Chunk *chunk : chunks)
    {
        if (chunk == nullptr)
            continue;
        for (NBTTagCompound *tag : chunk->dormantModEntities)
        {
            if (tag == nullptr)
                continue;
            if (modId.empty())
            {
                ++count;
            }
            else
            {
                const char *owner = ModManager::getOwnerModForEntityId(tag->getString("id"));
                if (owner != nullptr && modId == owner)
                    ++count;
            }
        }
    }
    return count;
}

void World::addWorldAccess(IWorldAccess* worldAccess)
{
    worldAccesses.push_back(worldAccess);
}

void World::removeWorldAccess(IWorldAccess* worldAccess)
{
    auto it = std::find(worldAccesses.begin(), worldAccesses.end(), worldAccess);
    if (it != worldAccesses.end())
    {
        worldAccesses.erase(it);
    }
}

std::vector<AxisAlignedBB*> &World::getCollidingBoundingBoxes(Entity* entity, AxisAlignedBB* aabb)
{
    collidingBoundingBoxes.clear();
    AdminHooks::g_collidingEntity = entity;
    
#if PLATFORM_FAST_BLOCK_COLLISIONS
    platformCollectBlockCollisions(this, aabb, collidingBoundingBoxes);
#else
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);
    
    for (int x = minX; x < maxX; x++)
    {
        for (int z = minZ; z < maxZ; z++)
        {
            if (!blockExists(x, 64, z))
            {
                continue;
            }
            
            for (int y = minY - 1; y < maxY; y++)
            {
                Block* block = Block::blocksList[getBlockId(x, y, z)];
                if (block != nullptr)
                {
                    block->getCollidingBoundingBoxes(this, x, y, z, aabb, collidingBoundingBoxes);
                }
            }
        }
    }
#endif
    AdminHooks::g_collidingEntity = nullptr;
    
    double d = 0.25;
    const auto& list = getEntitiesWithinAABBExcludingEntity(entity, aabb->expand(d, d, d));
    const bool sourceIsMinecart = entity != nullptr && entity->isMinecart();
    size_t minecartBoxesAdded = 0;
    
    for (size_t j2 = 0; j2 < list.size(); j2++)
    {
        Entity *other = list[j2];
        if (sourceIsMinecart && other->isMinecart() && minecartBoxesAdded >= 8)
            continue;
        bool addedForOther = false;
        AxisAlignedBB* aabb1 = other->getBoundingBox();
        if (aabb1 != nullptr && aabb1->intersectsWith(aabb))
        {
            collidingBoundingBoxes.push_back(aabb1);
            addedForOther = true;
        }
        
        aabb1 = entity->getCollisionBox(other);
        if (aabb1 != nullptr && aabb1->intersectsWith(aabb))
        {
            collidingBoundingBoxes.push_back(aabb1);
            addedForOther = true;
        }
        if (addedForOther && sourceIsMinecart && other->isMinecart())
            ++minecartBoxesAdded;
    }
    
    return collidingBoundingBoxes;
}

#if PLATFORM_EARLY_COLLISION_EXIT
bool World::hasCollidingBoundingBoxes(Entity *entity, AxisAlignedBB *aabb)
{
    if (platformHasBlockCollision(this, aabb, collidingBoundingBoxes))
        return true;

    const double expansion = 0.25;
    const auto &entities = getEntitiesWithinAABBExcludingEntity(
        entity, aabb->expand(expansion, expansion, expansion));

    for (Entity *other : entities)
    {
        AxisAlignedBB *collision = other->getBoundingBox();
        if (collision != nullptr && collision->intersectsWith(aabb))
            return true;

        collision = entity->getCollisionBox(other);
        if (collision != nullptr && collision->intersectsWith(aabb))
            return true;
    }

    return false;
}
#endif

#if PLATFORM_FLOAT_COLLISION_SWEEP
void World::collectCollisionSweep(Entity *entity, AxisAlignedBB *aabb, PlatformCollisionSweep &sweep)
{
    platformCollectBlockCollisionSweep(this, aabb, sweep);

    const double d = 0.25;
    const auto &list = getEntitiesWithinAABBExcludingEntity(entity, aabb->expand(d, d, d));

    for (size_t j2 = 0; j2 < list.size(); j2++)
    {
        AxisAlignedBB *aabb1 = list[j2]->getBoundingBox();
        if (aabb1 != nullptr && aabb1->intersectsWith(aabb))
        {
            platformAppendCollisionSweepBox(sweep, aabb1);
        }

        aabb1 = entity->getCollisionBox(list[j2]);
        if (aabb1 != nullptr && aabb1->intersectsWith(aabb))
        {
            platformAppendCollisionSweepBox(sweep, aabb1);
        }
    }
}
#endif

int World::calculateSkylightSubtracted(float partialTicks)
{
    float celestialAngle = getCelestialAngle(partialTicks);
    float f2 = 1.0f - (MathHelper::cos(celestialAngle * 3.1415927f * 2.0f) * 2.0f + 0.5f);
    
    if (f2 < 0.0f)
    {
        f2 = 0.0f;
    }
    
    if (f2 > 1.0f)
    {
        f2 = 1.0f;
    }
    
    f2 = 1.0f - f2;
    f2 = (float)((double)f2 * (1.0 - (double)(getRainStrengthInterpolated(partialTicks) * 5.0f) / 16.0));
    f2 = (float)((double)f2 * (1.0 - (double)(getThunderStrengthInterpolated(partialTicks) * 5.0f) / 16.0));
    f2 = 1.0f - f2;
    
    return (int)(f2 * 11.0f);
}

Vec3D* World::getSkyColor(Entity* entity, float partialTicks)
{
    float celestialAngle = getCelestialAngle(partialTicks);
    float f2 = MathHelper::cos(celestialAngle * 3.1415927f * 2.0f) * 2.0f + 0.5f;
    
    if (f2 < 0.0f)
    {
        f2 = 0.0f;
    }
    
    if (f2 > 1.0f)
    {
        f2 = 1.0f;
    }
    
    int i = MathHelper::floor_double(entity->posX);
    int j = MathHelper::floor_double(entity->posZ);
    BiomeGenBase *biome = getBiomeGenForCoords(i, j);
    // 1.7.10 World.getSkyColor (:1064-1069): the temperature at the viewer's height.
    float f3 = biome != nullptr ? Decorate1710::temperatureAt(biome->biomeID, i, MathHelper::floor_double(entity->posY), j)
                                : BiomeGenBase::plains->getFloatTemperature();
    int k = (biome != nullptr ? biome : BiomeGenBase::plains)->getSkyColorByTemp(f3);
    
    float f4 = (float)(k >> 16 & 0xff) / 255.0f;
    float f5 = (float)(k >> 8 & 0xff) / 255.0f;
    float f6 = (float)(k & 0xff) / 255.0f;
    
    f4 *= f2;
    f5 *= f2;
    f6 *= f2;
    
    float f7 = getRainStrengthInterpolated(partialTicks);
    if (f7 > 0.0f)
    {
        float f8 = (f4 * 0.3f + f5 * 0.59f + f6 * 0.11f) * 0.6f;
        float f10 = 1.0f - f7 * 0.75f;
        f4 = f4 * f10 + f8 * (1.0f - f10);
        f5 = f5 * f10 + f8 * (1.0f - f10);
        f6 = f6 * f10 + f8 * (1.0f - f10);
    }
    
    float f9 = getThunderStrengthInterpolated(partialTicks);
    if (f9 > 0.0f)
    {
        float f11 = (f4 * 0.3f + f5 * 0.59f + f6 * 0.11f) * 0.2f;
        float f13 = 1.0f - f9 * 0.75f;
        f4 = f4 * f13 + f11 * (1.0f - f13);
        f5 = f5 * f13 + f11 * (1.0f - f13);
        f6 = f6 * f13 + f11 * (1.0f - f13);
    }
    
    if (field_27172_i > 0)
    {
        float f12 = (float)field_27172_i - partialTicks;
        if (f12 > 1.0f)
        {
            f12 = 1.0f;
        }
        f12 *= 0.45f;
        f4 = f4 * (1.0f - f12) + 0.8f * f12;
        f5 = f5 * (1.0f - f12) + 0.8f * f12;
        f6 = f6 * (1.0f - f12) + 1.0f * f12;
    }
    
    return Vec3D::createVector(f4, f5, f6);
}

float World::getCelestialAngle(float partialTicks)
{
    return worldProvider->calculateCelestialAngle(worldInfo->getWorldTime(), partialTicks);
}

float World::func_35464_b(float partialTicks)
{
    float value = 1.0f - (MathHelper::cos(getCelestialAngle(partialTicks) * 3.14159265358979323846f * 2.0f) * 2.0f + 0.2f);
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    value = 1.0f - value;
    value *= 1.0f - getRainStrengthInterpolated(partialTicks) * 5.0f / 16.0f;
    value *= 1.0f - getThunderStrengthInterpolated(partialTicks) * 5.0f / 16.0f;
    return value * 0.8f + 0.2f;
}

Vec3D* World::getCloudFogColor(float partialTicks)
{
    float celestialAngle = getCelestialAngle(partialTicks);
    float f2 = MathHelper::cos(celestialAngle * 3.1415927f * 2.0f) * 2.0f + 0.5f;
    
    if (f2 < 0.0f)
    {
        f2 = 0.0f;
    }
    
    if (f2 > 1.0f)
    {
        f2 = 1.0f;
    }
    
    float f3 = (float)(field_1019_F >> 16 & 255LL) / 255.0f;
    float f4 = (float)(field_1019_F >> 8 & 255LL) / 255.0f;
    float f5 = (float)(field_1019_F & 255LL) / 255.0f;
    
    float f6 = getRainStrengthInterpolated(partialTicks);
    if (f6 > 0.0f)
    {
        float f7 = (f3 * 0.3f + f4 * 0.59f + f5 * 0.11f) * 0.6f;
        float f9 = 1.0f - f6 * 0.95f;
        f3 = f3 * f9 + f7 * (1.0f - f9);
        f4 = f4 * f9 + f7 * (1.0f - f9);
        f5 = f5 * f9 + f7 * (1.0f - f9);
    }
    
    f3 *= f2 * 0.9f + 0.1f;
    f4 *= f2 * 0.9f + 0.1f;
    f5 *= f2 * 0.85f + 0.15f;
    
    float f8 = getThunderStrengthInterpolated(partialTicks);
    if (f8 > 0.0f)
    {
        float f10 = (f3 * 0.3f + f4 * 0.59f + f5 * 0.11f) * 0.2f;
        float f11 = 1.0f - f8 * 0.95f;
        f3 = f3 * f11 + f10 * (1.0f - f11);
        f4 = f4 * f11 + f10 * (1.0f - f11);
        f5 = f5 * f11 + f10 * (1.0f - f11);
    }
    
    return Vec3D::createVector(f3, f4, f5);
}

int_t World::getMoonPhase(float partialTicks)
{
    return worldProvider != nullptr ? worldProvider->getMoonPhase(worldInfo->getWorldTime(), partialTicks) : 0;
}

float World::getCurrentMoonPhaseFactor()
{
    // Java 1.6.4 WorldProvider.moonPhaseFactors, indexed by provider.getMoonPhase(worldTime).
    static const float kMoonPhaseFactors[8] = { 1.0f, 0.75f, 0.5f, 0.25f, 0.0f, 0.25f, 0.5f, 0.75f };
    const int_t phase = getMoonPhase(1.0f);
    return kMoonPhaseFactors[((phase % 8) + 8) % 8];
}

float World::getLocationTensionFactor(double x, double y, double z)
{
    return getTensionFactorForBlock(MathHelper::floor_double(x), MathHelper::floor_double(y), MathHelper::floor_double(z));
}

float World::getTensionFactorForBlock(int_t x, int_t y, int_t z)
{
    float tension = 0.0f;
    const bool hard = difficultySetting == 3;
    if (blockExists(x, y, z))
    {
        const float moon = getCurrentMoonPhaseFactor();
        Chunk *chunk = getChunkFromBlockCoords(x, z);
        const float inhabited = chunk != nullptr ? static_cast<float>(chunk->inhabitedTime) / 3600000.0f : 0.0f;
        tension += MathHelper::clamp_float(inhabited, 0.0f, 1.0f) * (hard ? 1.0f : 0.75f);
        tension += moon * 0.25f;
    }
    if (difficultySetting < 2)
        tension *= static_cast<float>(difficultySetting) / 2.0f;
    return MathHelper::clamp_float(tension, 0.0f, hard ? 1.5f : 1.0f);
}

float World::getCelestialAngleRadians(float partialTicks)
{
    return getCelestialAngle(partialTicks) * 3.14159265358979323846f * 2.0f;
}

Vec3D *World::drawClouds(float partialTicks)
{
    return getCloudFogColor(partialTicks);
}

Vec3D* World::getFogColor(float partialTicks)
{
    float celestialAngle = getCelestialAngle(partialTicks);
    return worldProvider->getFogColor(celestialAngle, partialTicks);
}

int World::findTopSolidBlock(int x, int z)
{
    Chunk* chunk = getChunkFromBlockCoords(x, z);
    int y = WorldHeight::MAX_Y;
    x &= 0xf;
    z &= 0xf;
    
    while (y > 0)
    {
        int blockId = chunk->getBlockID(x, y, z);
        Material* material = (blockId != 0) ? Block::blocksList[blockId]->blockMaterial : Material::air;
        
        if (!material->getIsSolid() && !material->getIsLiquid())
        {
            y--;
        }
        else
        {
            return y + 1;
        }
    }
    
    return -1;
}

float World::getStarBrightness(float partialTicks)
{
    float celestialAngle = getCelestialAngle(partialTicks);
    float f2 = 1.0f - (MathHelper::cos(celestialAngle * 3.1415927f * 2.0f) * 2.0f + 0.75f);
    
    if (f2 < 0.0f)
    {
        f2 = 0.0f;
    }
    
    if (f2 > 1.0f)
    {
        f2 = 1.0f;
    }
    
    return f2 * f2 * 0.5f;
}

void World::scheduleBlockUpdate(int x, int y, int z, int blockId, int delay)
{
    func_82740_a(x, y, z, blockId, delay, 0);
}

// This is Java 1.6.4 WorldServer.isBlockTickScheduledThisTick (WorldServer.java:268),
// used by BlockRedstoneLogic.java:112 and BlockComparator.java:128. 1.6.4 only
// renamed 1.5.2's isBlockTickScheduled: both look in the list of ticks due this
// tick that have not run yet (field_94579_S / pendingTickListEntriesThisTick;
// TickUpdates nulls each entry as it runs it, as Java's iterator removes it).
// Audit 210 point 6 was this rename; repeater/comparator timing already matches.
bool World::isBlockTickScheduled(int_t x, int_t y, int_t z, int_t blockId)
{
	NextTickListEntry probe(x, y, z, blockId);
	for (NextTickListEntry *entry : field_94579_S)
	{
		if (entry != nullptr && entry->equals(&probe))
			return true;
	}
	return false;
}

void World::func_82740_a(int_t x, int_t y, int_t z, int_t blockId, int_t delay, int_t priority)
{
	// 1.7.10 WorldServer.scheduleBlockUpdateWithPriority (:327-341): an immediate update
	// (world-gen springs) runs only if every chunk within 8 blocks is loaded.
	// The delayed path below checks only the block's own chunk (Java's var8 stays 0 there).
	const int IMMEDIATE_RANGE = 8;
	const int RANGE = 0;
	if (scheduledUpdatesAreImmediate && blockId > 0)
	{
		if (blockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[blockId] != nullptr && Block::blocksList[blockId]->func_82506_l())
		{
			if (checkChunksExist(JavaArithmetic::intSub(x, IMMEDIATE_RANGE), JavaArithmetic::intSub(y, IMMEDIATE_RANGE), JavaArithmetic::intSub(z, IMMEDIATE_RANGE),
								 JavaArithmetic::intAdd(x, IMMEDIATE_RANGE), JavaArithmetic::intAdd(y, IMMEDIATE_RANGE), JavaArithmetic::intAdd(z, IMMEDIATE_RANGE)))
			{
				int currentBlockId = getBlockId(x, y, z);
				if (currentBlockId == blockId && currentBlockId > 0)
				{
					Block::blocksList[currentBlockId]->updateTick(this, x, y, z, rand);
				}
			}
			return;
		}

		delay = 1;
	}

	if (!checkChunksExist(JavaArithmetic::intSub(x, RANGE), JavaArithmetic::intSub(y, RANGE), JavaArithmetic::intSub(z, RANGE),
						  JavaArithmetic::intAdd(x, RANGE), JavaArithmetic::intAdd(y, RANGE), JavaArithmetic::intAdd(z, RANGE)))
	{
		return;
	}

	const long_t scheduledTime = blockId > 0
		? JavaArithmetic::longAdd(static_cast<long_t>(delay), worldInfo->getWorldTotalTime())
		: 0;
	const int_t scheduledPriority = blockId > 0 ? priority : 0;

#if WORLD_CHUNK_TICK_SCHEDULER
	if (pcLegacyTickScheduler == nullptr)
		pcLegacyTickScheduler = new PcLegacyTickScheduler();
	pcLegacyTickScheduler->schedule(x, y, z, blockId, scheduledTime, scheduledPriority);
#else
	NextTickListEntry *entry = new NextTickListEntry(x, y, z, blockId);
	if (blockId > 0)
	{
		entry->setScheduledTime(scheduledTime);
		entry->func_82753_a(scheduledPriority);
	}

#if WORLD_TICK_BLAME
	const long long insertStart = System::nanoTime();
#endif
	auto inserted = scheduledTickSet.insert(entry);
	if (inserted.second)
	{
		scheduledTickTreeSet.insert(entry);
		scheduledTickOrder.add(entry);
	}
	else
	{
		delete entry;
	}
#if WORLD_TICK_BLAME
	// Suspect for the 50-90 ms lava rewrites: a rehash of the pending-tick sets.
	const double insertMs = (double)(System::nanoTime() - insertStart) / 1e6;
	if (insertMs >= 10.0)
		MC_LOG_INFO("world", "tick schedule %.1fms: pending=%u buckets=%u\n", insertMs,
		            (unsigned)scheduledTickSet.size(), (unsigned)scheduledTickSet.bucket_count());
#endif
#endif
}

void World::scheduleBlockUpdateFromLoad(int_t x, int_t y, int_t z, int_t blockId, int_t delay, int_t priority)
{
    const long_t scheduledTime = blockId > 0
        ? JavaArithmetic::longAdd(static_cast<long_t>(delay), worldInfo->getWorldTotalTime())
        : 0;

#if WORLD_CHUNK_TICK_SCHEDULER
    if (pcLegacyTickScheduler == nullptr)
        pcLegacyTickScheduler = new PcLegacyTickScheduler();
    pcLegacyTickScheduler->schedule(x, y, z, blockId, scheduledTime, priority);
#else
    NextTickListEntry *entry = new NextTickListEntry(x, y, z, blockId);
    entry->func_82753_a(priority);
    if (blockId > 0)
        entry->setScheduledTime(scheduledTime);

    auto inserted = scheduledTickSet.insert(entry);
    if (inserted.second)
    {
        scheduledTickTreeSet.insert(entry);
        scheduledTickOrder.add(entry);
    }
    else
        delete entry;
#endif
}

std::vector<NextTickListEntry *> World::getPendingBlockUpdates(Chunk *chunk, bool remove)
{
    std::vector<NextTickListEntry *> result;
    if (chunk == nullptr)
        return result;

    const int_t minX = JavaArithmetic::intSub(JavaArithmetic::intShl(chunk->xPosition, 4), 2);
    const int_t maxX = JavaArithmetic::intAdd(minX, 16 + 2);
    const int_t minZ = JavaArithmetic::intSub(JavaArithmetic::intShl(chunk->zPosition, 4), 2);
    const int_t maxZ = JavaArithmetic::intAdd(minZ, 16 + 2);

#if WORLD_CHUNK_TICK_SCHEDULER
    if (pcLegacyTickScheduler != nullptr)
        result = pcLegacyTickScheduler->getPendingForChunk(chunk->xPosition, chunk->zPosition, remove);
#else
    for (auto it = scheduledTickTreeSet.begin(); it != scheduledTickTreeSet.end(); )
    {
        NextTickListEntry *entry = *it;
        if (entry == nullptr || entry->xCoord < minX || entry->xCoord >= maxX ||
            entry->zCoord < minZ || entry->zCoord >= maxZ)
        {
            ++it;
            continue;
        }

        if (remove)
        {
            it = scheduledTickTreeSet.erase(it);
            scheduledTickSet.erase(entry);
            scheduledTickOrder.remove(entry);
        }
        else
        {
            ++it;
        }
        result.push_back(entry);
    }
#endif

    for (std::size_t i = 0; i < field_94579_S.size(); ++i)
    {
        NextTickListEntry *entry = field_94579_S[i];
        if (entry == nullptr || entry->xCoord < minX || entry->xCoord >= maxX ||
            entry->zCoord < minZ || entry->zCoord >= maxZ)
        {
            continue;
        }

        if (remove)
            field_94579_S[i] = nullptr;
        result.push_back(entry);
    }

    return result;
}

#if PLATFORM_BOUNDED_PATHFIND
// Per-tick A* path search budget (round-robin across all mobs). Reset at the
// start of every updateEntities() pass and consumed by getPathToEntity()/
// getEntityPathToXYZ(). A single world ticks on PS2, so a file-static is enough.
static int_t s_pathfindBudgetThisTick = 0;
#endif

#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
namespace
{
struct Ps2VillagerPerfWindow
{
	int_t ticks = 0;
	int_t lastVillagerCount = 0;
	std::uint64_t aiTotalUs = 0;
	std::uint32_t aiMaxTickUs = 0;
	std::uint64_t villageTotalUs = 0;
	std::uint32_t villageMaxTickUs = 0;
	std::uint32_t currentTickAiUs = 0;
	int_t currentTickVillagers = 0;

	void beginEntityPass()
	{
		currentTickAiUs = 0;
		currentTickVillagers = 0;
	}

	void recordVillagerUpdate(std::uint32_t us)
	{
		++currentTickVillagers;
		currentTickAiUs += us;
	}

	void endEntityPass()
	{
		lastVillagerCount = currentTickVillagers;
		if (currentTickVillagers < 5)
		{
			ticks = 0;
			aiTotalUs = 0;
			aiMaxTickUs = 0;
			villageTotalUs = 0;
			villageMaxTickUs = 0;
			return;
		}
		++ticks;
		aiTotalUs += currentTickAiUs;
		if (currentTickAiUs > aiMaxTickUs)
			aiMaxTickUs = currentTickAiUs;
	}

	void recordVillageTick(std::uint32_t us)
	{
		if (lastVillagerCount < 5 || ticks <= 0)
			return;
		villageTotalUs += us;
		if (us > villageMaxTickUs)
			villageMaxTickUs = us;
		if (ticks >= 100)
		{
			const unsigned long aiAvg = static_cast<unsigned long>(aiTotalUs / static_cast<std::uint64_t>(ticks));
			const unsigned long vilAvg = static_cast<unsigned long>(villageTotalUs / static_cast<std::uint64_t>(ticks));
			MC_LOG_INFO("villager",
			    "[villager] n=%d ai_avg=%luus ai_max=%luus village_avg=%luus village_max=%luus\n",
			    (int)lastVillagerCount, aiAvg, (unsigned long)aiMaxTickUs,
			    vilAvg, (unsigned long)villageMaxTickUs);
			ticks = 0;
			aiTotalUs = 0;
			aiMaxTickUs = 0;
			villageTotalUs = 0;
			villageMaxTickUs = 0;
		}
	}
};
static Ps2VillagerPerfWindow s_ps2VillagerPerf;
} // namespace
#endif

#if PLATFORM_PS2
void World::rebuildLoadedEntityIdIndex() const
{
	std::memset(loadedEntityIdIndex.occupied, 0, sizeof(loadedEntityIdIndex.occupied));
	loadedEntityIdIndexGeneration = entityUntrackGeneration;
	loadedEntityIdIndexListSize = loadedEntityList.size();
	if (loadedEntityList.size() > LoadedEntityIdIndex::kMaxEntries)
	{
		loadedEntityIdIndexOverflow = true;
		return;
	}
	loadedEntityIdIndexOverflow = false;
	for (Entity *entity : loadedEntityList)
	{
		if (entity == nullptr)
			continue;
		const int_t id = entity->entityId;
		std::size_t slot = (static_cast<std::uint32_t>(id) * 2654435761u) & LoadedEntityIdIndex::kMask;
		while (loadedEntityIdIndex.occupied[slot])
		{
			if (loadedEntityIdIndex.ids[slot] == id)
				break;
			slot = (slot + 1u) & LoadedEntityIdIndex::kMask;
		}
		loadedEntityIdIndex.ids[slot] = id;
		loadedEntityIdIndex.entities[slot] = entity;
		loadedEntityIdIndex.occupied[slot] = 1;
	}
}
#endif

void World::trackLoadedEntityPointer(Entity *entity)
{
#if PLATFORM_PC || PLATFORM_XBOX
    if (entity != nullptr)
    {
        loadedEntityPointerSet.insert(entity);
        loadedEntityPointerSetListSize = loadedEntityList.size();
    }
#elif PLATFORM_PS2
    if (entity != nullptr && !loadedEntityPointerIndexOverflow && !loadedEntityPointerIndex.insert(entity))
        loadedEntityPointerIndexOverflow = true;
#else
    (void)entity;
#endif
}

void World::untrackLoadedEntityPointer(Entity *entity)
{
    ++entityUntrackGeneration;
#if PLATFORM_PC || PLATFORM_XBOX
    if (entity != nullptr)
    {
        loadedEntityPointerSet.erase(entity);
        loadedEntityPointerSetListSize = loadedEntityList.size();
    }
#elif PLATFORM_PS2
    if (entity != nullptr && !loadedEntityPointerIndexOverflow)
        loadedEntityPointerIndex.erase(entity);
#else
    (void)entity;
#endif
}

void World::rebuildLoadedEntityPointerSet() const
{
#if PLATFORM_PC || PLATFORM_XBOX
    loadedEntityPointerSet.clear();
    loadedEntityPointerSet.insert(loadedEntityList.begin(), loadedEntityList.end());
    loadedEntityPointerSetListSize = loadedEntityList.size();
    static bool s_reportedDuplicates = false;
    if (!s_reportedDuplicates && loadedEntityPointerSet.size() != loadedEntityList.size())
    {
        s_reportedDuplicates = true;
        MC_LOG_ERROR("world", "loadedEntityList holds %u entries for %u distinct entities\n",
            (unsigned)loadedEntityList.size(), (unsigned)loadedEntityPointerSet.size());
    }
#elif PLATFORM_PS2
    loadedEntityPointerIndex.clear();
    loadedEntityPointerIndexOverflow = false;
    for (Entity *entity : loadedEntityList)
    {
        if (entity != nullptr && !loadedEntityPointerIndex.insert(entity))
        {
            loadedEntityPointerIndexOverflow = true;
            break;
        }
    }
#endif
}

bool World::isLoadedEntityPointer(const Entity *entity) const
{
    if (entity == nullptr)
        return false;
#if PLATFORM_PC || PLATFORM_XBOX
    // Rebuild only when the list changed since the last rebuild: comparing against the set size rebuilt on
    // every lookup whenever the list held a duplicate, which made each AABB query quadratic.
    if (loadedEntityList.size() != loadedEntityPointerSetListSize)
        rebuildLoadedEntityPointerSet();
    return loadedEntityPointerSet.find(entity) != loadedEntityPointerSet.end();
#elif PLATFORM_PS2
    if (loadedEntityPointerIndexOverflow)
    {
        if (loadedEntityList.size() <= Ps2EntityPointerIndex::kMaxEntries)
            rebuildLoadedEntityPointerSet();
        if (loadedEntityPointerIndexOverflow)
            return std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) != loadedEntityList.end();
    }
    else if (loadedEntityPointerIndex.size() != loadedEntityList.size())
    {
        rebuildLoadedEntityPointerSet();
        if (loadedEntityPointerIndexOverflow)
            return std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) != loadedEntityList.end();
    }
    return loadedEntityPointerIndex.contains(entity);
#else
    return std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) != loadedEntityList.end();
#endif
}

bool World::isLoadedTileEntityPointer(const TileEntity *tileEntity) const
{
    if (tileEntity == nullptr)
        return false;
    if (std::find(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity) != loadedTileEntityList.end())
        return true;
    return std::find(tileEntitiesToAdd.begin(), tileEntitiesToAdd.end(), tileEntity) != tileEntitiesToAdd.end();
}

void World::destroyEntity(Entity *entity)
{
    if (entity == nullptr)
        return;

    // Brain memories (1.16.5 mobs) keep entity ids; drop the id before the
    // entity is freed so it never resolves to a dangling pointer.
    B1165::Refs::forget(entity);
    if (chunkProvider != nullptr)
        chunkProvider->removeEntityFromLoadedChunks(entity);
    entity->addedToChunk = false;
    // Never leave a freed player in playerEntities: closeContainersUsing() and the
    // sleep checks walk it (crash 23-11, 1.5.2 on a 1.12.2 server, chunk unload).
    if (entity->isPlayer())
        playerEntities.erase(std::remove(playerEntities.begin(), playerEntities.end(), static_cast<EntityPlayer *>(entity)), playerEntities.end());
    deleteWorldOwnedEntity(entity);
}

#if PLATFORM_ENTITY_CHUNK_RETENTION
static int_t s_retentionChunksLoadedThisTick = 0;
#endif

void World::updateEntities()
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    s_retentionChunksLoadedThisTick = 0;
#endif
#if PLATFORM_BOUNDED_PATHFIND
    s_pathfindBudgetThisTick = PLATFORM_PATHFIND_BUDGET_PER_TICK;
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    // This function is the whole of the client tick phase named "entities",
    // which measured 27.8ms of a 93.3ms frame for 48 loaded entities on PS2.
    // Split it so the per-entity simulation is separable from the list
    // bookkeeping, the unload drain and the tile-entity pass around it.
    long_t platformPhaseStartNs = System::nanoTime();
#endif
    // Update weather effects
    for (size_t i = 0; i < weatherEffects.size(); i++)
    {
        Entity* entity = weatherEffects[i];
        entity->onUpdate();
        
        if (entity->isDead)
        {
            weatherEffects.erase(weatherEffects.begin() + i);
            onEntityRemoved(entity);
            destroyEntity(entity);
            i--;
        }
    }
    
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("entWeather", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif
    // Java: loadedEntityList.removeAll(unloadedEntityList). Keep the unload
    // list in insertion order because it is iterated immediately afterwards for
    // chunk removal, skin release and entity-removal callbacks.
    if (!unloadedEntityList.empty())
    {
        for (Entity *entity : unloadedEntityList)
            untrackLoadedEntityPointer(entity);
#if PLATFORM_PC || PLATFORM_XBOX
        loadedEntityList.erase(
            std::remove_if(loadedEntityList.begin(), loadedEntityList.end(),
                [this](Entity* entity)
                {
                    return loadedEntityPointerSet.find(entity) == loadedEntityPointerSet.end();
                }),
            loadedEntityList.end());
        loadedEntityPointerSetListSize = loadedEntityList.size();
#else
        loadedEntityList.erase(
            std::remove_if(loadedEntityList.begin(), loadedEntityList.end(),
                [this](Entity* entity)
                {
                    return std::find(unloadedEntityList.begin(), unloadedEntityList.end(), entity) != unloadedEntityList.end();
                }),
            loadedEntityList.end());
#endif
        entityCountsDirty = true;
    }

    // Remove unloaded entities from their chunks
    for (size_t j = 0; j < unloadedEntityList.size(); j++)
    {
        Entity* entity = unloadedEntityList[j];
        int chunkX = entity->chunkCoordX;
        int chunkZ = entity->chunkCoordZ;
        
        if (entity->addedToChunk)
        {
            Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
            if (chunk != nullptr)
                chunk->removeEntity(entity);
        }
    }
    
    for (size_t j = 0; j < unloadedEntityList.size(); j++)
    {
        releaseEntitySkin(unloadedEntityList[j]);
        onEntityRemoved(unloadedEntityList[j]);
        destroyEntity(unloadedEntityList[j]);
    }
    
    unloadedEntityList.clear();
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("entUnload", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif

#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
    // Which entity types the tick goes to: logged when a tick is slow (the
    // console log showed entTick at 50-800 ms for seconds on end).
    struct EntityTypeCost { const char *name; long_t ns; int count; };
    EntityTypeCost xboxEntityCost[24];
    int xboxEntityCostCount = 0;
    const long_t xboxEntityTickStart = System::nanoTime();
    // The slowest single entity this tick, where it was, and whether chunks
    // were published or unloaded during its tick (a chunk loaded for it).
    long_t xboxSlowNs = 0;
    const char *xboxSlowName = "";
    double xboxSlowX = 0, xboxSlowY = 0, xboxSlowZ = 0;
    unsigned xboxSlowChunkChanges = 0;
#endif
    // Update loaded entities
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
    s_ps2VillagerPerf.beginEntityPass();
#endif
    for (size_t l = 0; l < loadedEntityList.size(); l++)
    {
        Entity* entity = loadedEntityList[l];
        
        if (entity->ridingEntity != nullptr)
        {
            // isRiddenBy also counts the modern boat's second seat (buzon 225).
            if (!entity->ridingEntity->isDead && entity->ridingEntity->isRiddenBy(entity))
            {
                continue;
            }
            
            entity->ridingEntity->detachRider(entity);
            entity->ridingEntity = nullptr;
        }
        
        if (!entity->isDead)
        {
#if PLATFORM_PS2 && MC_LOG_LEVEL >= 2
            const std::uint32_t entityTickStart = platformProfileRenderPhaseBegin();
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
            const long_t xboxOneStart = System::nanoTime();
            const char *xboxTypeName = typeid(*entity).name();
            const std::uint32_t xboxTopologyBefore = chunkProvider->getChunkTopologyVersion();
            // Console 09-12-2026: the main thread sat 2 s in "entities" eating
            // 8 MB until out of memory (31 skeletons, ghasts, magma cubes by a
            // fortress). The watchdog now names the entity it is stuck on.
            static char s_xboxEntityWho[96];
            std::snprintf(s_xboxEntityWho, sizeof(s_xboxEntityWho), "%s at %d %d %d", xboxTypeName,
                          static_cast<int>(entity->posX), static_cast<int>(entity->posY), static_cast<int>(entity->posZ));
            XBOX_WATCHDOG_SUBPHASE("entities", s_xboxEntityWho);
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
            const bool isPs2Villager = (entity->getEntityClassID() == EntityVillager::CLASS_ID);
            const long_t ps2VillagerStartNs = isPs2Villager ? System::nanoTime() : 0LL;
#endif
            updateEntity(entity);
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
            if (isPs2Villager)
            {
                const long_t elapsedNs = System::nanoTime() - ps2VillagerStartNs;
                s_ps2VillagerPerf.recordVillagerUpdate(elapsedNs > 0 ? static_cast<std::uint32_t>(elapsedNs / 1000LL) : 0u);
            }
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
            {
                const long_t spent = System::nanoTime() - xboxOneStart;
                if (spent > xboxSlowNs)
                {
                    xboxSlowNs = spent;
                    xboxSlowName = xboxTypeName;
                    xboxSlowX = entity->posX;
                    xboxSlowY = entity->posY;
                    xboxSlowZ = entity->posZ;
                    xboxSlowChunkChanges = chunkProvider->getChunkTopologyVersion() - xboxTopologyBefore;
                }
                int slot = 0;
                while (slot < xboxEntityCostCount && xboxEntityCost[slot].name != xboxTypeName)
                    ++slot;
                if (slot == xboxEntityCostCount && xboxEntityCostCount < 24)
                    xboxEntityCost[xboxEntityCostCount++] = {xboxTypeName, 0, 0};
                if (slot < xboxEntityCostCount)
                {
                    xboxEntityCost[slot].ns += spent;
                    ++xboxEntityCost[slot].count;
                }
            }
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL == 2
            platformProfileEntityTickWork(entityTickStart, entity);
#elif PLATFORM_PS2 && MC_LOG_LEVEL > 2
            platformProfileEntityTick(entityTickStart, entity);
#endif
        }
        
        // updateEntity() can move this entity out of this world (portal or
        // dimension transition) and erase it from loadedEntityList. Index l
        // then refers to a different entity; erasing by that stale index would
        // delete an unrelated entity from the list and leave its chunk/skin
        // state dangling. Let the next pass handle the slot instead.
        if (l >= loadedEntityList.size() || loadedEntityList[l] != entity)
            continue;

        if (entity->isDead)
        {
            int chunkX = entity->chunkCoordX;
            int chunkZ = entity->chunkCoordZ;
            
            if (entity->addedToChunk)
            {
                Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
                if (chunk != nullptr)
                    chunk->removeEntity(entity);
            }
            
            loadedEntityList.erase(
                loadedEntityList.begin() + static_cast<std::vector<Entity *>::difference_type>(l));
            untrackLoadedEntityPointer(entity);
            entityCountsDirty = true;
            l--;
            releaseEntitySkin(entity);
            onEntityRemoved(entity);
            destroyEntity(entity);
        }
    }
    
#if PLATFORM_XBOX && MC_LOG_LEVEL >= 1
    {
        const long_t total = System::nanoTime() - xboxEntityTickStart;
        static long_t lastLog = 0;
        const long_t now = System::nanoTime();
        if (total > 40000000LL && now - lastLog > 1000000000LL)
        {
            lastLog = now;
            std::sort(xboxEntityCost, xboxEntityCost + xboxEntityCostCount,
                [](const EntityTypeCost &a, const EntityTypeCost &b) { return a.ns > b.ns; });
            char line[400];
            int len = std::snprintf(line, sizeof(line), "entTick=%.1fms entities=%d top:",
                static_cast<double>(total) / 1e6, static_cast<int>(loadedEntityList.size()));
            for (int i = 0; i < xboxEntityCostCount && i < 5 && len < 360; ++i)
            {
                const char *name = xboxEntityCost[i].name;
                if (std::strncmp(name, "class ", 6) == 0) name += 6;
                len += std::snprintf(line + len, sizeof(line) - len, " %s x%d %.1fms", name,
                    xboxEntityCost[i].count, static_cast<double>(xboxEntityCost[i].ns) / 1e6);
            }
            MC_LOG_INFO("xbox.ent", "%s\n", line);
            const char *slowName = xboxSlowName;
            if (std::strncmp(slowName, "class ", 6) == 0) slowName += 6;
            MC_LOG_INFO("xbox.ent", "slowest: %s %.1fms at %.1f %.1f %.1f chunkChanges=%u\n", slowName,
                static_cast<double>(xboxSlowNs) / 1e6, xboxSlowX, xboxSlowY, xboxSlowZ, xboxSlowChunkChanges);
        }
    }
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
    s_ps2VillagerPerf.endEntityPass();
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("entTick", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif

    // Update tile entities
    updatingTileEntities = true;
    
    for (auto it = loadedTileEntityList.begin(); it != loadedTileEntityList.end();)
    {
        TileEntity* tileEntity = *it;
        
        if (!tileEntity->isInvalid() && tileEntity->worldObj != nullptr &&
            blockExists(tileEntity->xCoord, tileEntity->yCoord, tileEntity->zCoord))
        {
            tileEntity->updateEntity();
        }
        
        if (tileEntity->isInvalid())
        {
            notifyTileEntityRenderersRemoved(tileEntity);
            closeContainersUsing(tileEntity);
            it = loadedTileEntityList.erase(it);
            const int_t chunkX = JavaArithmetic::intShr(tileEntity->xCoord, 4);
            const int_t chunkZ = JavaArithmetic::intShr(tileEntity->zCoord, 4);
            Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
            if (chunk != nullptr)
            {
                // Only if the chunk still maps this tile entity. Java keeps tile
                // entities queued during this pass out of the chunk map, but our
                // Chunk::getChunkBlockTileEntity installs a queued one when asked.
                // A sticky piston on a 1-tick clock places its pulled block here,
                // which re-extends it at once and queues a new moving head on this
                // same block: removing by position invalidated that head, and the
                // piston stayed stuck behind a moving block that never finished.
                chunk->removeChunkBlockTileEntityIfSame(tileEntity->xCoord & 0xf, tileEntity->yCoord,
                                                        tileEntity->zCoord & 0xf, tileEntity);
                // The call above skips a chunk that is not loaded; the delete
                // below must not leave the map pointing at it (buzon 250).
                chunk->detachTileEntityEntry(tileEntity->xCoord & 0xf, tileEntity->yCoord,
                                             tileEntity->zCoord & 0xf, tileEntity);
            }
            // The pending queue below is walked after this loop and would
            // otherwise dereference this pointer -- and could even reinstall it
            // into the chunk map. Java's list held a live reference, ours holds
            // an address that is about to be invalid.
            tileEntitiesToAdd.erase(std::remove(tileEntitiesToAdd.begin(), tileEntitiesToAdd.end(), tileEntity), tileEntitiesToAdd.end());
            delete tileEntity;
        }
        else
        {
            ++it;
        }
    }
    
    updatingTileEntities = false;

    if (!tileEntitiesToRemove.empty())
    {
        for (TileEntity *tileEntity : tileEntitiesToRemove)
        {
            loadedTileEntityList.erase(
                std::remove(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity),
                loadedTileEntityList.end());
        }
        tileEntitiesToRemove.clear();
    }
    
    if (!tileEntitiesToAdd.empty())
    {
        for (auto it = tileEntitiesToAdd.begin(); it != tileEntitiesToAdd.end();)
        {
            TileEntity* tileEntity = *it;
            
            if (!tileEntity->isInvalid())
            {
                auto findIt = std::find(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity);
                if (findIt == loadedTileEntityList.end())
                {
                    loadedTileEntityList.push_back(tileEntity);
                }
                
                const int_t chunkX = JavaArithmetic::intShr(tileEntity->xCoord, 4);
                const int_t chunkZ = JavaArithmetic::intShr(tileEntity->zCoord, 4);
                Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
                if (chunk != nullptr)
                    chunk->setChunkBlockTileEntity(tileEntity->xCoord & 0xf, tileEntity->yCoord, tileEntity->zCoord & 0xf, tileEntity);
                
                markBlockNeedsUpdate(tileEntity->xCoord, tileEntity->yCoord, tileEntity->zCoord);
            }
            
            it = tileEntitiesToAdd.erase(it);
        }
    }
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("entTile", System::nanoTime() - platformPhaseStartNs);
#endif
}

void World::addLoadedTileEntities(const std::vector<TileEntity*>& collection)
{
    if (updatingTileEntities)
    {
        for (TileEntity *tileEntity : collection)
        {
            if (tileEntity != nullptr &&
                std::find(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity) == loadedTileEntityList.end())
            {
                pushUniqueTileEntity(tileEntitiesToAdd, tileEntity);
            }
        }
    }
    else
    {
        for (TileEntity *tileEntity : collection)
            pushUniqueTileEntity(loadedTileEntityList, tileEntity);
    }
}

void World::ensureEntityChunkRetention(Entity *entity)
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    if (entity == nullptr || entity->isDead || entity->getChunkRetentionRadius() < 0)
        return;

    // Load the entity's chunk and its retention neighbours (3x3 for the
    // dragon) so it can keep ticking; see isChunkRequiredByRetainedEntity.
    // On Xbox, cap synchronous retention loads to 1 chunk per tick so crossing
    // a chunk edge never stacks 3+ End chunk loads/generations into one tick.
    const int_t radius = entity->getChunkRetentionRadius();
    const int_t chunkX = MathHelper::floor_double(entity->posX / 16.0);
    const int_t chunkZ = MathHelper::floor_double(entity->posZ / 16.0);
    for (int_t dx = -radius; dx <= radius; ++dx)
    {
        for (int_t dz = -radius; dz <= radius; ++dz)
        {
            if (!chunkExists(chunkX + dx, chunkZ + dz))
            {
#if PLATFORM_XBOX
                if (s_retentionChunksLoadedThisTick >= 1)
                    return;
                ++s_retentionChunksLoadedThisTick;
#endif
                getChunkFromChunkCoords(chunkX + dx, chunkZ + dz);
            }
        }
    }
#else
    (void)entity;
#endif
}

void World::prefetchEntityChunkRetention(Entity *entity)
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    if (entity == nullptr || entity->isDead || entity->getChunkRetentionRadius() < 0)
        return;
#if PLATFORM_XBOX
    if (s_retentionChunksLoadedThisTick >= 1)
        return;
#endif

    const double lookAheadTicks = 8.0;
    const int_t chunkX = MathHelper::floor_double((entity->posX + entity->motionX * lookAheadTicks) / 16.0);
    const int_t chunkZ = MathHelper::floor_double((entity->posZ + entity->motionZ * lookAheadTicks) / 16.0);
    const int_t currentChunkX = MathHelper::floor_double(entity->posX / 16.0);
    const int_t currentChunkZ = MathHelper::floor_double(entity->posZ / 16.0);
    if ((chunkX != currentChunkX || chunkZ != currentChunkZ) &&
        !chunkExists(chunkX, chunkZ) && isChunkInLoadRadius(chunkX, chunkZ))
    {
#if PLATFORM_XBOX
        ++s_retentionChunksLoadedThisTick;
#endif
        getChunkFromChunkCoords(chunkX, chunkZ);
    }
#else
    (void)entity;
#endif
}

// OptiFine 1.7.10 WorldServerOF.canSkipEntityUpdate:241-262: with a single player, a grown,
// unhurt mob past the render distance (16 blocks of slack) is not ticked. Single player only
// (this world runs the server side then); split screen has two players and never skips.
// Riders and mounts keep ticking so their pair stays together.
bool World::farSkipEnabled = true;

bool World::canSkipFarEntityUpdate(Entity *entity)
{
    if (!farSkipEnabled || multiplayerWorld || playerEntities.size() != 1)
        return false;
    EntityLivingBase *living = dynamic_cast<EntityLivingBase *>(entity);
    if (living == nullptr || dynamic_cast<EntityPlayer *>(entity) != nullptr || entity->riddenByEntity != nullptr)
        return false;
    if (living->isChild() || living->hurtTime > 0 || entity->ticksExisted < 20)
        return false;
    Entity *player = playerEntities[0];
    const double dx = std::max(std::fabs(entity->posX - player->posX) - 16.0, 0.0);
    const double dz = std::max(std::fabs(entity->posZ - player->posZ) - 16.0, 0.0);
    return !entity->isInRangeToRenderDist(dx * dx + dz * dz);
}

void World::updateEntity(Entity* entity)
{
    updateEntityWithOptionalForce(entity, true);
}

void World::updateEntityWithOptionalForce(Entity* entity, bool flag)
{
#if PLATFORM_ENTITY_CHUNK_RETENTION
    if (flag)
        ensureEntityChunkRetention(entity);
#endif
    int i = MathHelper::floor_double(entity->posX);
    int j = MathHelper::floor_double(entity->posZ);
#if PLATFORM_BOUNDED_PATHFIND
    // Vanilla waits for a 32-block radius before ticking an entity. Bounded
    // console caches use their platform-specific margin so entities near the
    // streaming edge do not remain frozen waiting for a full 5x5 chunk area.
    const int RANGE = PLATFORM_PLAYER_UPDATE_CHUNK_RANGE_BLOCKS;
#else
    const int RANGE = 32;
#endif
    
    if (flag)
    {
        bool chunksExist;
#if PLATFORM_CACHE_ENTITY_CHUNK_EXISTENCE
        const int_t minChunkX = JavaArithmetic::intShr(JavaArithmetic::intSub(i, RANGE), 4);
        const int_t minChunkZ = JavaArithmetic::intShr(JavaArithmetic::intSub(j, RANGE), 4);
        const int_t maxChunkX = JavaArithmetic::intShr(JavaArithmetic::intAdd(i, RANGE), 4);
        const int_t maxChunkZ = JavaArithmetic::intShr(JavaArithmetic::intAdd(j, RANGE), 4);
        const std::uint32_t topologyVersion = chunkProvider->getChunkTopologyVersion();
        if (!entity->getCachedChunkExistence(minChunkX, minChunkZ, maxChunkX, maxChunkZ, topologyVersion, chunksExist))
        {
            chunksExist = checkChunksExist(JavaArithmetic::intSub(i, RANGE), 0, JavaArithmetic::intSub(j, RANGE),
                                           JavaArithmetic::intAdd(i, RANGE), WorldHeight::HEIGHT, JavaArithmetic::intAdd(j, RANGE));
            entity->cacheChunkExistence(minChunkX, minChunkZ, maxChunkX, maxChunkZ, topologyVersion, chunksExist);
        }
#else
        chunksExist = checkChunksExist(JavaArithmetic::intSub(i, RANGE), 0, JavaArithmetic::intSub(j, RANGE),
                                       JavaArithmetic::intAdd(i, RANGE), WorldHeight::HEIGHT, JavaArithmetic::intAdd(j, RANGE));
#endif
        if (!chunksExist)
        {
            return;
        }
    }
    
    entity->lastTickPosX = entity->posX;
    entity->lastTickPosY = entity->posY;
    entity->lastTickPosZ = entity->posZ;
    entity->prevRotationYaw = entity->rotationYaw;
    entity->prevRotationPitch = entity->rotationPitch;
    
    if (flag && entity->addedToChunk)
    {
        if (entity->ridingEntity != nullptr)
        {
            entity->updateRidden();
        }
        else if (canSkipFarEntityUpdate(entity))
        {
            static_cast<EntityLivingBase *>(entity)->farSkippedTick();
        }
        else
        {
            entity->onUpdate();
        }
    }
    
    if (std::isnan(entity->posX) || std::isinf(entity->posX))
    {
        entity->posX = entity->lastTickPosX;
    }
    
    if (std::isnan(entity->posY) || std::isinf(entity->posY))
    {
        entity->posY = entity->lastTickPosY;
    }
    
    if (std::isnan(entity->posZ) || std::isinf(entity->posZ))
    {
        entity->posZ = entity->lastTickPosZ;
    }
    
    if (std::isnan(entity->rotationPitch) || std::isinf(entity->rotationPitch))
    {
        entity->rotationPitch = entity->prevRotationPitch;
    }
    
    if (std::isnan(entity->rotationYaw) || std::isinf(entity->rotationYaw))
    {
        entity->rotationYaw = entity->prevRotationYaw;
    }
    
    int k = MathHelper::floor_double(entity->posX / 16.0);
    int l = MathHelper::floor_double(entity->posY / 16.0);
    int i1 = MathHelper::floor_double(entity->posZ / 16.0);
#if PLATFORM_ENTITY_CHUNK_RETENTION
    if (flag && entity->getChunkRetentionRadius() >= 0)
    {
        ensureEntityChunkRetention(entity);
        prefetchEntityChunkRetention(entity);
    }
#endif
    
    if (!entity->addedToChunk || entity->chunkCoordX != k || entity->chunkCoordY != l || entity->chunkCoordZ != i1)
    {
        if (entity->addedToChunk)
        {
            Chunk *oldChunk = getChunkIfExists(entity->chunkCoordX, entity->chunkCoordZ);
            if (oldChunk != nullptr)
                oldChunk->removeEntityAtIndex(entity, entity->chunkCoordY);
        }

        Chunk *newChunk = getChunkIfExists(k, i1);
        if (newChunk != nullptr)
        {
            entity->addedToChunk = true;
            newChunk->addEntity(entity);
        }
        else
        {
            entity->addedToChunk = false;
        }
    }
    
    if (flag && entity->addedToChunk && entity->riddenByEntity != nullptr)
    {
        if (entity->riddenByEntity->isDead || entity->riddenByEntity->ridingEntity != entity)
        {
            entity->riddenByEntity->ridingEntity = nullptr;
            entity->riddenByEntity = nullptr;
        }
        else
        {
            updateEntity(entity->riddenByEntity);
        }
    }
    // Java 1.16.5 World.updateEntity ticks every passenger of a vehicle; here only
    // the modern boat has a second one (buzon 225), ticked like riddenByEntity.
    if (flag && entity->addedToChunk)
    {
        Entity *second = entity->getSecondPassenger();
        if (second != nullptr)
        {
            if (second->isDead || second->ridingEntity != entity)
            {
                if (second->ridingEntity == entity)
                    second->ridingEntity = nullptr;
                entity->detachRider(second);
            }
            else
            {
                updateEntity(second);
            }
        }
    }
}

bool World::checkIfAABBIsClear(AxisAlignedBB* aabb)
{
    const auto& list = getEntitiesWithinAABBExcludingEntity(nullptr, aabb);
    
    for (size_t i = 0; i < list.size(); i++)
    {
        Entity* entity = list[i];
        if (!entity->isDead && entity->preventEntitySpawning)
        {
            return false;
        }
    }
    
    return true;
}

bool World::getIsAnyLiquid(AxisAlignedBB* aabb)
{
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);
    
    if (aabb->minX < 0.0)
    {
        minX--;
    }
    if (aabb->minY < 0.0)
    {
        minY--;
    }
    if (aabb->minZ < 0.0)
    {
        minZ--;
    }
    
    for (int x = minX; x < maxX; x++)
    {
        for (int y = minY; y < maxY; y++)
        {
            for (int z = minZ; z < maxZ; z++)
            {
                Block* block = Block::blocksList[getBlockId(x, y, z)];
                if (block != nullptr && block->blockMaterial->getIsLiquid())
                {
                    return true;
                }
            }
        }
    }
    
    return false;
}

bool World::isBoundingBoxBurning(AxisAlignedBB* aabb)
{
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);
    
    if (checkChunksExist(minX, minY, minZ, maxX, maxY, maxZ))
    {
        for (int x = minX; x < maxX; x++)
        {
            for (int y = minY; y < maxY; y++)
            {
                for (int z = minZ; z < maxZ; z++)
                {
                    int blockId = getBlockId(x, y, z);
                    if (blockId == Block::fire->blockID || 
                        blockId == Block::lavaMoving->blockID || 
                        blockId == Block::lavaStill->blockID)
                    {
                        return true;
                    }
                }
            }
        }
    }
    
    return false;
}

bool World::handleMaterialAcceleration(AxisAlignedBB* aabb, Material* material, Entity* entity)
{
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);
    
    if (!checkChunksExist(minX, minY, minZ, maxX, maxY, maxZ))
    {
        return false;
    }
    
    bool flag = false;
    Vec3D* vec3d = Vec3D::createVector(0.0, 0.0, 0.0);

    const int clampedMinY = minY < 0 ? 0 : minY;
    const int clampedMaxY = maxY > WorldHeight::HEIGHT ? WorldHeight::HEIGHT : maxY;
    if (clampedMinY < clampedMaxY && minX < maxX && minZ < maxZ)
    {
        // Iterate chunk-by-chunk and section-by-section so empty air sections
        // are skipped in O(1) instead of issuing thousands of per-block chunk
        // map lookups (EntityDragon's 16x8x16 AABB alone spans ~2600 cells).
        const int minChunkX = JavaArithmetic::intShr(minX, 4);
        const int maxChunkX = JavaArithmetic::intShr(maxX - 1, 4);
        const int minChunkZ = JavaArithmetic::intShr(minZ, 4);
        const int maxChunkZ = JavaArithmetic::intShr(maxZ - 1, 4);
        const int minSecY = clampedMinY >> 4;
        const int maxSecY = (clampedMaxY - 1) >> 4;

        for (int cx = minChunkX; cx <= maxChunkX; ++cx)
        {
            const int chunkBaseX = cx << 4;
            const int x0 = minX > chunkBaseX ? minX - chunkBaseX : 0;
            const int x1 = maxX < chunkBaseX + 16 ? maxX - chunkBaseX : 16;
            for (int cz = minChunkZ; cz <= maxChunkZ; ++cz)
            {
                Chunk *chunk = getChunkIfExists(cx, cz);
                if (chunk == nullptr || chunk->isEmptyChunk())
                    continue;
                const int chunkBaseZ = cz << 4;
                const int z0 = minZ > chunkBaseZ ? minZ - chunkBaseZ : 0;
                const int z1 = maxZ < chunkBaseZ + 16 ? maxZ - chunkBaseZ : 16;

                for (int sy = minSecY; sy <= maxSecY; ++sy)
                {
                    const ExtendedBlockStorage *ebs = chunk->getBlockStorage(sy);
                    if (ebs == nullptr || ebs->getIsEmpty())
                        continue;
                    const int secBaseY = sy << 4;
                    const int y0 = clampedMinY > secBaseY ? clampedMinY - secBaseY : 0;
                    const int y1 = clampedMaxY < secBaseY + 16 ? clampedMaxY - secBaseY : 16;

                    for (int ly = y0; ly < y1; ++ly)
                    {
                        const int wy = secBaseY + ly;
                        for (int lz = z0; lz < z1; ++lz)
                        {
                            const int wz = chunkBaseZ + lz;
                            for (int lx = x0; lx < x1; ++lx)
                            {
                                const int blockId = ebs->getExtBlockID(lx, ly, lz);
                                if (blockId == 0)
                                    continue;
                                Block* block = Block::blocksList[blockId];
                                if (block == nullptr || block->blockMaterial != material)
                                    continue;

                                const float fluidSurface = (float)(wy + 1) - BlockFluid::getPercentAir(ebs->getExtBlockMetadata(lx, ly, lz));
                                if ((float)maxY >= fluidSurface)
                                {
                                    flag = true;
                                    block->velocityToAddToEntity(this, chunkBaseX + lx, wy, wz, entity, vec3d);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Admin mode Water (and the Miner): the current does not push the local player (NoPush,
    // like SalHack's Velocity): a flow used to pin the mining bot against a block (user 26-11).
    const bool noPush = material == Material::water &&
        (AdminHooks::onFor(AdminHooks::Water, entity) || AdminHooks::onFor(AdminHooks::Miner, entity));
    if (!noPush && vec3d->lengthVector() > 0.0)
    {
        vec3d = vec3d->normalize();
        double d = 0.014;
        entity->motionX += vec3d->xCoord * d;
        entity->motionY += vec3d->yCoord * d;
        entity->motionZ += vec3d->zCoord * d;
    }
    
    return flag;
}

bool World::isMaterialInBB(AxisAlignedBB* aabb, Material* material)
{
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);

    const int clampedMinY = minY < 0 ? 0 : minY;
    const int clampedMaxY = maxY > WorldHeight::HEIGHT ? WorldHeight::HEIGHT : maxY;
    if (clampedMinY >= clampedMaxY || minX >= maxX || minZ >= maxZ)
        return false;

    const int minChunkX = JavaArithmetic::intShr(minX, 4);
    const int maxChunkX = JavaArithmetic::intShr(maxX - 1, 4);
    const int minChunkZ = JavaArithmetic::intShr(minZ, 4);
    const int maxChunkZ = JavaArithmetic::intShr(maxZ - 1, 4);
    const int minSecY = clampedMinY >> 4;
    const int maxSecY = (clampedMaxY - 1) >> 4;

    for (int cx = minChunkX; cx <= maxChunkX; ++cx)
    {
        const int chunkBaseX = cx << 4;
        const int x0 = minX > chunkBaseX ? minX - chunkBaseX : 0;
        const int x1 = maxX < chunkBaseX + 16 ? maxX - chunkBaseX : 16;
        for (int cz = minChunkZ; cz <= maxChunkZ; ++cz)
        {
            Chunk *chunk = getChunkIfExists(cx, cz);
            if (chunk == nullptr || chunk->isEmptyChunk())
                continue;
            const int chunkBaseZ = cz << 4;
            const int z0 = minZ > chunkBaseZ ? minZ - chunkBaseZ : 0;
            const int z1 = maxZ < chunkBaseZ + 16 ? maxZ - chunkBaseZ : 16;

            for (int sy = minSecY; sy <= maxSecY; ++sy)
            {
                const ExtendedBlockStorage *ebs = chunk->getBlockStorage(sy);
                if (ebs == nullptr || ebs->getIsEmpty())
                    continue;
                const int secBaseY = sy << 4;
                const int y0 = clampedMinY > secBaseY ? clampedMinY - secBaseY : 0;
                const int y1 = clampedMaxY < secBaseY + 16 ? clampedMaxY - secBaseY : 16;

                for (int ly = y0; ly < y1; ++ly)
                {
                    for (int lz = z0; lz < z1; ++lz)
                    {
                        for (int lx = x0; lx < x1; ++lx)
                        {
                            const int blockId = ebs->getExtBlockID(lx, ly, lz);
                            if (blockId == 0)
                                continue;
                            Block* block = Block::blocksList[blockId];
                            if (block != nullptr && block->blockMaterial == material)
                                return true;
                        }
                    }
                }
            }
        }
    }
    
    return false;
}

bool World::isAABBInMaterial(AxisAlignedBB* aabb, Material* material)
{
    int minX = MathHelper::floor_double(aabb->minX);
    int maxX = MathHelper::floor_double(aabb->maxX + 1.0);
    int minY = MathHelper::floor_double(aabb->minY);
    int maxY = MathHelper::floor_double(aabb->maxY + 1.0);
    int minZ = MathHelper::floor_double(aabb->minZ);
    int maxZ = MathHelper::floor_double(aabb->maxZ + 1.0);
    
    for (int x = minX; x < maxX; x++)
    {
        for (int y = minY; y < maxY; y++)
        {
            for (int z = minZ; z < maxZ; z++)
            {
                Block* block = Block::blocksList[getBlockId(x, y, z)];
                if (block == nullptr || block->blockMaterial != material)
                {
                    continue;
                }
                
                int metadata = getBlockMetadata(x, y, z);
                double d = y + 1;
                if (metadata < 8)
                {
                    d = (double)(y + 1) - (double)metadata / 8.0;
                }
                
                if (d >= aabb->minY)
                {
                    return true;
                }
            }
        }
    }
    
    return false;
}

Explosion *World::createExplosion(Entity* entity, double x, double y, double z, float strength)
{
    return newExplosion(entity, x, y, z, strength, false, true);
}

Explosion *World::newExplosion(Entity* entity, double x, double y, double z, float strength, bool isFlaming, bool isSmoking)
{
    Explosion *explosion = new Explosion(this, entity, x, y, z, strength);
    explosion->isFlaming = isFlaming;
    explosion->isSmoking = isSmoking;
    explosion->doExplosionA();
    explosion->doExplosionB(true);
    return explosion;
}

GameRules &World::getGameRules()
{
    static GameRules s_fallbackRules;
    return worldInfo != nullptr ? worldInfo->getGameRulesInstance() : s_fallbackRules;
}

const GameRules &World::getGameRules() const
{
    static const GameRules s_fallbackRules;
    return worldInfo != nullptr ? worldInfo->getGameRulesInstance() : s_fallbackRules;
}

void World::toggleRain()
{
    if (worldInfo != nullptr)
        worldInfo->setRainTime(1);
}

float World::getBlockDensity(Vec3D* vec, AxisAlignedBB* aabb) // func_675_a
{
#if PLATFORM_FLOAT_EXPLOSION_MATH
    // Rebase the sampling box around the explosion origin before narrowing.
    // Entity AABBs are only a few blocks wide, so the hot interpolation stays
    // precise even when the world coordinates themselves are large.
    const float densityMinX = static_cast<float>(aabb->minX - vec->xCoord);
    const float densityMinY = static_cast<float>(aabb->minY - vec->yCoord);
    const float densityMinZ = static_cast<float>(aabb->minZ - vec->zCoord);
    const float densityWidth = static_cast<float>(aabb->maxX - aabb->minX);
    const float densityHeight = static_cast<float>(aabb->maxY - aabb->minY);
    const float densityDepth = static_cast<float>(aabb->maxZ - aabb->minZ);
    const float densityStepX = 1.0f / (densityWidth * 2.0f + 1.0f);
    const float densityStepY = 1.0f / (densityHeight * 2.0f + 1.0f);
    const float densityStepZ = 1.0f / (densityDepth * 2.0f + 1.0f);

    int visible = 0;
    int total = 0;

    for (float f = 0.0f; f <= 1.0f; f += densityStepX)
    {
        for (float f1 = 0.0f; f1 <= 1.0f; f1 += densityStepY)
        {
            for (float f2 = 0.0f; f2 <= 1.0f; f2 += densityStepZ)
            {
                const float sampleOffsetX = densityMinX + densityWidth * f;
                const float sampleOffsetY = densityMinY + densityHeight * f1;
                const float sampleOffsetZ = densityMinZ + densityDepth * f2;
                Vec3D *sample = Vec3D::createVector(
                    vec->xCoord + static_cast<double>(sampleOffsetX),
                    vec->yCoord + static_cast<double>(sampleOffsetY),
                    vec->zCoord + static_cast<double>(sampleOffsetZ));

                MovingObjectPosition* mopDensity = rayTraceBlocks(sample, vec);
                if (mopDensity == nullptr)
                    visible++;
                delete mopDensity;
                total++;
            }
        }
    }

    return static_cast<float>(visible) / static_cast<float>(total);
#else
    double d = 1.0 / ((aabb->maxX - aabb->minX) * 2.0 + 1.0);
    double d1 = 1.0 / ((aabb->maxY - aabb->minY) * 2.0 + 1.0);
    double d2 = 1.0 / ((aabb->maxZ - aabb->minZ) * 2.0 + 1.0);
    
    int visible = 0;
    int total = 0;
    
    for (float f = 0.0f; f <= 1.0f; f = (float)((double)f + d))
    {
        for (float f1 = 0.0f; f1 <= 1.0f; f1 = (float)((double)f1 + d1))
        {
            for (float f2 = 0.0f; f2 <= 1.0f; f2 = (float)((double)f2 + d2))
            {
                double d3 = aabb->minX + (aabb->maxX - aabb->minX) * (double)f;
                double d4 = aabb->minY + (aabb->maxY - aabb->minY) * (double)f1;
                double d5 = aabb->minZ + (aabb->maxZ - aabb->minZ) * (double)f2;
                
                MovingObjectPosition* mopDensity = rayTraceBlocks(Vec3D::createVector(d3, d4, d5), vec);
                if (mopDensity == nullptr)
                    visible++;
                delete mopDensity;
                total++;
            }
        }
    }
    
    return (float)visible / (float)total;
#endif
}

void World::onBlockHit(EntityPlayer* player, int x, int y, int z, int side)
{
    if (side == 0) y--;
    if (side == 1) y++;
    if (side == 2) z--;
    if (side == 3) z++;
    if (side == 4) x--;
    if (side == 5) x++;
    
    if (getBlockId(x, y, z) == Block::fire->blockID)
    {
        playAuxSFXAtEntity(player, 1004, x, y, z, 0);
        setBlockWithNotify(x, y, z, 0);
    }
}

Entity* World::findEntityByClass(const std::type_info& classType)
{
    return nullptr;
}

std::string World::getLoadedEntityStats()
{
    return "All: " + std::to_string(loadedEntityList.size());
}

std::string World::getChunkProviderStats()
{
    return chunkProvider->makeString();
}

int_t World::getLoadedChunkCount() const
{
    return chunkProvider != nullptr ? chunkProvider->getLoadedChunkCount() : -1;
}

jstring World::getDebugLoadedEntities() const
{
    return jstring("All: ") + jstring(std::to_string(loadedEntityList.size()));
}

jstring World::getProviderName() const
{
    return chunkProvider != nullptr ? chunkProvider->makeString() : jstring();
}

void World::addTileEntity(const std::vector<TileEntity *> &tileEntities)
{
    addLoadedTileEntities(tileEntities);
}

TileEntity* World::getBlockTileEntity(int x, int y, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000 || y < 0 || y >= WorldHeight::HEIGHT)
        return nullptr;
    Chunk *chunk = getChunkIfExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
    if (chunk != nullptr)
    {
        return chunk->getChunkBlockTileEntity(x & 0xf, y, z & 0xf);
    }
    
    return nullptr;
}

void World::setBlockTileEntity(int x, int y, int z, TileEntity* tileEntity)
{
    if (tileEntity == nullptr || x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000 || y < 0 || y >= WorldHeight::HEIGHT)
        return;
    if (!tileEntity->isInvalid())
    {
        if (updatingTileEntities)
        {
            tileEntity->xCoord = x;
            tileEntity->yCoord = y;
            tileEntity->zCoord = z;
            pushUniqueTileEntity(tileEntitiesToAdd, tileEntity);
        }
        else
        {
            pushUniqueTileEntity(loadedTileEntityList, tileEntity);
            Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
            if (chunk != nullptr)
            {
                chunk->setChunkBlockTileEntity(x & 0xf, y, z & 0xf, tileEntity);
            }
        }
        // A piston moves for two ticks, less than a section takes to mesh on
        // the consoles, so it is handed to the renderers directly.
        if (dynamic_cast<TileEntityPiston *>(tileEntity) != nullptr)
        {
            for (IWorldAccess *access : worldAccesses)
                access->onMovingBlockTileEntity(tileEntity);
        }
    }
}

TileEntity *World::getPendingTileEntity(int_t x, int_t y, int_t z)
{
    // While updateEntities() is running, setBlockTileEntity() only queues the
    // tile entity here -- the chunk map is not touched until the pass ends. Java
    // let Chunk::getChunkBlockTileEntity return null through that window and the
    // orphan it had just built was collected. In C++ that orphan leaks on every
    // call and, worse, the null makes TileEntityFurnace::canInteractWith fail,
    // which closes the player's furnace GUI mid-smelt. Chunk asks here instead.
    for (TileEntity *tileEntity : tileEntitiesToAdd)
    {
        if (tileEntity != nullptr && !tileEntity->isInvalid() &&
            tileEntity->xCoord == x && tileEntity->yCoord == y && tileEntity->zCoord == z)
            return tileEntity;
    }
    return nullptr;
}

void World::markTileEntityChunkModified(int_t x, int_t y, int_t z, TileEntity *tileentity)
{
    if (blockExists(x, y, z))
    {
        Chunk *chunk = getChunkFromBlockCoords(x, z);
        chunk->setChunkModified();
#if PLATFORM_SAVE_RUNTIME_CHUNK_EDITS_ON_UNLOAD
        if (!isPopulationFastPathChunk(chunk))
            chunk->markRuntimeSaveRequired();
#endif
    }

    // Vanilla also tells every IWorldAccess here, but its
    // RenderGlobal::doNothingWithTileEntity() is an empty method. Ours scrubs
    // the tile entity out of the render lists (it is the removal hook, see
    // notifyTileEntityRenderersRemoved), and this path fires on every
    // inventory change through TileEntity::onInventoryChanged(): calling it
    // here unregistered a chest from rendering each time it was used, until
    // something else happened to rebuild the chunk mesh.
    (void)tileentity;
}

void World::updateTileEntityChunkAndDoNothing(int_t x, int_t y, int_t z, TileEntity *tileEntity)
{
    markTileEntityChunkModified(x, y, z, tileEntity);
}

void World::removeBlockTileEntity(int x, int y, int z)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000 || y < 0 || y >= WorldHeight::HEIGHT)
        return;
    TileEntity* tileEntity = getBlockTileEntity(x, y, z);
    
    if (tileEntity != nullptr)
        notifyTileEntityRenderersRemoved(tileEntity);

    if (tileEntity != nullptr && updatingTileEntities)
    {
        tileEntity->invalidate();
    }
    else
    {
        if (tileEntity != nullptr)
        {
            // Close before freeing, not after: the container is what still holds
            // this pointer, and its next isUsableByPlayer() would run through a
            // freed vtable.
            closeContainersUsing(tileEntity);
            loadedTileEntityList.erase(std::remove(loadedTileEntityList.begin(), loadedTileEntityList.end(), tileEntity), loadedTileEntityList.end());
            tileEntitiesToAdd.erase(std::remove(tileEntitiesToAdd.begin(), tileEntitiesToAdd.end(), tileEntity), tileEntitiesToAdd.end());
        }

        Chunk* chunk = getChunkFromChunkCoords(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
        if (chunk != nullptr)
        {
            chunk->removeChunkBlockTileEntity(x & 0xf, y, z & 0xf);
            // removeChunkBlockTileEntity skips a chunk that is not loaded (as in
            // Java); the delete below must not leave the map pointing at it.
            chunk->detachTileEntityEntry(x & 0xf, y, z & 0xf, tileEntity);
        }

        // Chunk only removes its non-owning index entry: some callers (notably
        // updateEntities) already own the final delete.  This direct World API is
        // the owning removal path, so release the allocation after every world,
        // renderer and chunk reference has been scrubbed.
        delete tileEntity;
    }
}

void World::markTileEntityForDespawn(TileEntity *tileEntity)
{
    pushUniqueTileEntity(tileEntitiesToRemove, tileEntity);
}

bool World::isBlockOpaqueCube(int x, int y, int z)
{
    Block* block = Block::blocksList[getBlockId(x, y, z)];
    if (block == nullptr)
    {
        return false;
    }
    
    return block->isOpaqueCube();
}

bool World::isBlockNormalCube(int x, int y, int z)
{
    Block* block = Block::blocksList[getBlockId(x, y, z)];
    if (block == nullptr)
    {
        return false;
    }
    
    return block->blockMaterial->getIsTranslucent() && block->renderAsNormalBlock();
}

bool World::isBlockNormalCubeDefault(int_t x, int_t y, int_t z, bool defaultValue)
{
    if (x < -30000000 || z < -30000000 || x >= 30000000 || z >= 30000000)
        return defaultValue;

    if (chunkLocalDecoration.isActive())
    {
        if (!chunkLocalDecoration.contains(x, z))
            return defaultValue;
        const int_t localId = chunkLocalDecoration.getBlockId(x, y, z);
        Block *localBlock = localId > 0 && localId < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[localId] : nullptr;
        return localBlock != nullptr && localBlock->blockMaterial->isOpaque() && localBlock->renderAsNormalBlock();
    }

    Chunk *chunk = chunkProvider != nullptr ? chunkProvider->provideChunk(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4)) : nullptr;
    if (chunk == nullptr || chunk->isEmptyChunk())
        return defaultValue;

    const int_t blockId = getBlockId(x, y, z);
    Block *block = blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[blockId] : nullptr;
    return block != nullptr && block->blockMaterial->isOpaque() && block->renderAsNormalBlock();
}


void World::saveWorldIndirectly(IProgressUpdate* progressUpdate)
{
    saveWorld(true, progressUpdate);
    ThreadedFileIOBase::threadedIOInstance.waitForFinish();
}

bool World::updatingLighting()
{
    if (lightingUpdatesCounter >= 50)
        return false;

    lightingUpdatesCounter++;

    try
    {
        // Do a bounded amount of light propagation per rendered frame.  This
        // queue is fed heavily when chunks arrive; draining vanilla's 500 jobs
        // at once is a visible CPU stall on the low-console profiles even
        // though generation itself has already been throttled.
        int count = PLATFORM_LIGHTING_UPDATES_PER_FRAME;

        // A short queue is interactive work -- a placed torch, a dug block --
        // not chunk streaming, which arrives thousands of jobs at a time. Let
        // it finish this frame so the section is dirtied once, with its final
        // light, instead of once per frame of propagation.
        const bool interactiveBurst = PLATFORM_LIGHTING_INTERACTIVE_BURST > 0 &&
            (int)lightingToUpdate.size() <= PLATFORM_LIGHTING_INTERACTIVE_QUEUE_MAX;
        if (interactiveBurst && count < PLATFORM_LIGHTING_INTERACTIVE_BURST)
            count = PLATFORM_LIGHTING_INTERACTIVE_BURST;

#ifdef PS2_OPTIMIZATION_VALIDATION
        const int ps2ValidationLightingQueueStart = (int)lightingToUpdate.size();
        int ps2ValidationLightingJobs = 0;
        const auto ps2ValidationReportLighting = [&](bool countExit, bool budgetExit)
        {
            Ps2OptimizationValidation::lightingDrain(ps2ValidationLightingJobs, interactiveBurst,
                countExit, budgetExit, ps2ValidationLightingQueueStart);
        };
#endif

        // Wall-clock ceiling on top of that count. One job here is a flood fill
        // over a box, so the count alone does not bound a frame. Interactive
        // drains get a little more time than streaming lighting, but are still
        // bounded; the previous unlimited burst caused tens-of-ms stalls when a
        // short queue contained expensive open-area skylight columns.
        const long_t requestedLightingBudgetUs = interactiveBurst
            ? (long_t)PLATFORM_LIGHTING_INTERACTIVE_BUDGET_US
            : (long_t)PLATFORM_LIGHTING_BUDGET_US;
        const uint64_t budgetStartUs = requestedLightingBudgetUs > 0
            ? PlatformCompat::getMonotonicMicros()
            : 0;
        const uint64_t budgetUs = requestedLightingBudgetUs > 0
            ? (uint64_t)PlatformStreamingFrameBudget::clampUs(requestedLightingBudgetUs)
            : 0;
        PlatformStreamingFrameBudgetScope frameBudgetScope;

        // One render mark per touched section for the whole drain, issued when
        // this scope ends on any of the exits below.
        struct DirtyBatchScope
        {
            World *world;
            explicit DirtyBatchScope(World *w) : world(w) { world->lightingDirtyRegions.begin(); }
            ~DirtyBatchScope()
            {
                world->markingFromLighting = true;
                world->lightingDirtyRegions.end(world);
                world->markingFromLighting = false;
            }
            DirtyBatchScope(const DirtyBatchScope &) = delete;
            DirtyBatchScope &operator=(const DirtyBatchScope &) = delete;
        } dirtyBatchScope(this);

        while (lightingToUpdate.size() > 0)
        {
            if (--count <= 0)
            {
#ifdef PS2_OPTIMIZATION_VALIDATION
                ps2ValidationReportLighting(true, false);
#endif
                lightingUpdatesCounter--;
                return true;
            }

            MetadataChunkBlock metadataChunkBlock = lightingToUpdate.back();
            lightingToUpdate.pop_back();
            // Cleared before the job runs, so propagation inside it can queue
            // this cell again exactly as it could when the queue was scanned.
            if (isSingleCellLightingJob(metadataChunkBlock))
            {
                lightingQueuedCells.erase(LightingQueueCellSet::key(
                    metadataChunkBlock.skyBlock, metadataChunkBlock.minX,
                    metadataChunkBlock.minY, metadataChunkBlock.minZ));
            }
            metadataChunkBlock.updateLight(this);
#ifdef PS2_OPTIMIZATION_VALIDATION
            ++ps2ValidationLightingJobs;
#endif

            // Returning true is what the callers already understand as "there is
            // still lighting queued", so yielding on the clock needs no new
            // protocol: the per-frame caller comes back next frame and the
            // preload drain (Minecraft::preloadWorld) simply re-enters and
            // starts a fresh budget until the queue is empty.
            if (budgetUs > 0)
            {
                const uint64_t nowUs = PlatformCompat::getMonotonicMicros();
                if (nowUs > budgetStartUs &&
                    nowUs - budgetStartUs >= budgetUs)
                {
#ifdef PS2_OPTIMIZATION_VALIDATION
                    ps2ValidationReportLighting(false, true);
#endif
                    lightingUpdatesCounter--;
                    return true;
                }
            }
        }

#ifdef PS2_OPTIMIZATION_VALIDATION
        ps2ValidationReportLighting(false, false);
#endif
        lightingUpdatesCounter--;
        return false;
    }
    catch (...)
    {
        lightingUpdatesCounter--;
        throw;
    }
}

int_t World::getPendingLightingUpdateCount() const
{
    return (int_t)lightingToUpdate.size();
}

void World::updateAllLightTypes(int_t x, int_t y, int_t z)
{
    if (worldProvider != nullptr && !worldProvider->hasNoSky)
        updateLightByType(EnumSkyBlock::Sky, x, y, z);
    updateLightByType(EnumSkyBlock::Block, x, y, z);
}

int_t World::computeSkyLightValue(int_t currentLight, int_t x, int_t y, int_t z, int_t blockId, int_t opacity)
{
    (void)currentLight;
    (void)blockId;
    int_t result = 0;
    if (canBlockSeeTheSky(x, y, z))
    {
        result = 15;
    }
    else
    {
        if (opacity == 0)
            opacity = 1;
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x - 1, y, z) - opacity);
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x + 1, y, z) - opacity);
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x, y - 1, z) - opacity);
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x, y + 1, z) - opacity);
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x, y, z - 1) - opacity);
        result = std::max(result, getSavedLightValue(EnumSkyBlock::Sky, x, y, z + 1) - opacity);
    }
    return result;
}

int_t World::computeBlockLightValue(int_t currentLight, int_t x, int_t y, int_t z, int_t blockId, int_t opacity)
{
    (void)currentLight;
    int_t result = (blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE) ? Block::lightValue[blockId] : 0;
    if (DynamicLights::activeFor(this))
        result = std::max(result, DynamicLights::getLightValue(this, x, y, z));
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x - 1, y, z) - opacity);
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x + 1, y, z) - opacity);
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x, y - 1, z) - opacity);
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x, y + 1, z) - opacity);
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x, y, z - 1) - opacity);
    result = std::max(result, getSavedLightValue(EnumSkyBlock::Block, x, y, z + 1) - opacity);
    return result;
}

#if PLATFORM_XBOX
// A few deferred light updates a tick: the ones whose surroundings have
// loaded since are run (and leave the list); the rest wait their turn.
void World::retryDeferredLightUpdates()
{
    int_t budget = 32;
    while (budget-- > 0 && !deferredLightUpdates.empty())
    {
        if (deferredLightCursor >= deferredLightUpdates.size())
            deferredLightCursor = 0;
        const DeferredLightUpdate update = deferredLightUpdates[deferredLightCursor];
        const bool ownChunkGone = !chunkExists(JavaArithmetic::intShr(update.x, 4), JavaArithmetic::intShr(update.z, 4));
        if (!ownChunkGone && !doChunksNearChunkExist(update.x, update.y, update.z, 17))
        {
            ++deferredLightCursor;
            continue;
        }
        // Run it, or drop it if its own chunk was unloaded meanwhile (it gets
        // its light again when it is loaded).
        deferredLightUpdates[deferredLightCursor] = deferredLightUpdates.back();
        deferredLightUpdates.pop_back();
        if (!ownChunkGone)
            updateLightByType(update.type, update.x, update.y, update.z);
    }
}
#endif

void World::updateLightByType(EnumSkyBlock *type, int_t x, int_t y, int_t z)
{
    if (type == nullptr)
        return;

#if PLATFORM_CONSOLE_LOW
    // The low-memory console backend deliberately keeps OptiCraft's deferred and
    // mergeable lighting scheduler.  It preserves the result while avoiding the
    // synchronous 32K-entry flood fill on the gameplay thread.
    scheduleLightingUpdate(type, x, y, z, x, y, z);
    return;
#else
    if (!doChunksNearChunkExist(x, y, z, 17))
    {
#if PLATFORM_XBOX
        if (deferredLightUpdates.size() < 2048)
            deferredLightUpdates.push_back({type, x, y, z});
#endif
        return;
    }

#if PLATFORM_XBOX
    // 4J did the same in the LCE (Level::initCachePartial / getBrightnessCached):
    // the flood below reads light, opacity and ids ~13 times per cell, and each
    // read through World resolves the chunk again (bounds, canChunkExist, hash
    // map). One block-light flood cost 40-110 ms on the Xbox (Nether lava,
    // 07-12). The flood never leaves x/z +-18, so the 5x5 chunks around the
    // origin are resolved once here and read directly. Same values, same order;
    // anything outside the grid, or a world in population/decoration mode
    // (whose reads go through other buffers), uses the World path as before.
    Chunk *lightGrid[5][5];
    const int_t gridChunkX = JavaArithmetic::intShr(x, 4) - 2;
    const int_t gridChunkZ = JavaArithmetic::intShr(z, 4) - 2;
    const bool gridUsable = !chunkLocalDecoration.isActive() && !populationFastPathActive;
    for (int_t gz = 0; gz < 5; ++gz)
        for (int_t gx = 0; gx < 5; ++gx)
            lightGrid[gz][gx] = gridUsable && chunkExists(gridChunkX + gx, gridChunkZ + gz)
                ? getChunkFromChunkCoords(gridChunkX + gx, gridChunkZ + gz)
                : nullptr;
    auto gridChunk = [&](int_t wx, int_t wz) -> Chunk *
    {
        const int_t gx = JavaArithmetic::intShr(wx, 4) - gridChunkX;
        const int_t gz = JavaArithmetic::intShr(wz, 4) - gridChunkZ;
        if (gx < 0 || gx > 4 || gz < 0 || gz > 4)
            return nullptr;
        return lightGrid[gz][gx];
    };
    auto savedLight = [&](EnumSkyBlock *kind, int_t wx, int_t wy, int_t wz) -> int_t
    {
        Chunk *c = gridChunk(wx, wz);
        if (c == nullptr)
            return getSavedLightValue(kind, wx, wy, wz);
        if (wy < 0)
            wy = 0;
        if (wy >= WorldHeight::HEIGHT)
            wy = WorldHeight::MAX_Y;
        return c->getSavedLightValue(kind, wx & 0xf, wy, wz & 0xf);
    };
    auto blockIdAt = [&](int_t wx, int_t wy, int_t wz) -> int_t
    {
        Chunk *c = gridChunk(wx, wz);
        if (c == nullptr || wy < 0 || wy >= WorldHeight::HEIGHT)
            return getBlockId(wx, wy, wz);
        return c->getBlockID(wx & 0xf, wy, wz & 0xf);
    };
    auto opacityAt = [&](int_t wx, int_t wy, int_t wz) -> int_t
    {
        Chunk *c = gridChunk(wx, wz);
        if (c == nullptr || wy < 0 || wy >= WorldHeight::HEIGHT)
            return getBlockLightOpacity(wx, wy, wz);
        return c->getBlockLightOpacity(wx & 0xf, wy, wz & 0xf);
    };
    // computeSkyLightValue / computeBlockLightValue with the reads above.
    auto computeLight = [&](int_t cx, int_t cy, int_t cz, int_t id, int_t op) -> int_t
    {
        int_t result = 0;
        if (type == EnumSkyBlock::Sky)
        {
            if (canBlockSeeTheSky(cx, cy, cz))
                return 15;
            if (op == 0)
                op = 1;
        }
        else
        {
            result = (id >= 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::lightValue[id] : 0;
            if (DynamicLights::activeFor(this))
                result = std::max(result, DynamicLights::getLightValue(this, cx, cy, cz));
        }
        result = std::max(result, savedLight(type, cx - 1, cy, cz) - op);
        result = std::max(result, savedLight(type, cx + 1, cy, cz) - op);
        result = std::max(result, savedLight(type, cx, cy - 1, cz) - op);
        result = std::max(result, savedLight(type, cx, cy + 1, cz) - op);
        result = std::max(result, savedLight(type, cx, cy, cz - 1) - op);
        result = std::max(result, savedLight(type, cx, cy, cz + 1) - op);
        return result;
    };
    // Each setLightValue marked its 3x3x3 block neighbourhood dirty on its
    // own: a 15-light flood is thousands of cells, so thousands of renderer
    // enqueue/markDirty calls for the same few sections (a single flowing-lava
    // tick took 133 ms on the Xbox, 07-12). Batch them into one box per
    // section, flushed when the flood ends -- the queued-lighting drain
    // (updatingLighting) already does this. The flushed box gets the same
    // one-block margin (markBlockRangeNeedsUpdate), so the same renderers end
    // up dirty.
    struct LightFloodDirtyBatch
    {
        World *world;
        bool owns;
        explicit LightFloodDirtyBatch(World *w) : world(w), owns(!w->lightingDirtyRegions.isActive())
        {
            if (owns)
                world->lightingDirtyRegions.begin();
        }
        ~LightFloodDirtyBatch()
        {
            if (owns)
                world->lightingDirtyRegions.end(world);
        }
        LightFloodDirtyBatch(const LightFloodDirtyBatch &) = delete;
        LightFloodDirtyBatch &operator=(const LightFloodDirtyBatch &) = delete;
    } lightFloodDirtyBatch(this);
#if WORLD_TICK_BLAME
    struct FloodTimer
    {
        long long start;
        const int_t *cells;
        ~FloodTimer()
        {
            s_floodNs += System::nanoTime() - start;
            ++s_floodCount;
            s_floodCells += *cells;
        }
    };
#endif
#define LIGHT_SAVED(k, a, b, c) savedLight((k), (a), (b), (c))
#define LIGHT_ID(a, b, c) blockIdAt((a), (b), (c))
#define LIGHT_OPACITY(a, b, c) opacityAt((a), (b), (c))
#define LIGHT_COMPUTE(t, cur, a, b, c, id, op) computeLight((a), (b), (c), (id), (op))
#else
#define LIGHT_SAVED(k, a, b, c) getSavedLightValue((k), (a), (b), (c))
#define LIGHT_ID(a, b, c) getBlockId((a), (b), (c))
#define LIGHT_OPACITY(a, b, c) getBlockLightOpacity((a), (b), (c))
#define LIGHT_COMPUTE(t, cur, a, b, c, id, op) ((t) == EnumSkyBlock::Sky \
        ? computeSkyLightValue((cur), (a), (b), (c), (id), (op)) \
        : computeBlockLightValue((cur), (a), (b), (c), (id), (op)))
#endif

    int_t readIndex = 0;
    int_t writeIndex = 0;
#if PLATFORM_XBOX && WORLD_TICK_BLAME
    FloodTimer floodTimer{System::nanoTime(), &writeIndex};
#endif
    const int_t oldLight = LIGHT_SAVED(type, x, y, z);
    int_t blockId = LIGHT_ID(x, y, z);
    int_t opacity = LIGHT_OPACITY(x, y, z);
    if (opacity == 0)
        opacity = 1;

    const int_t newLight = LIGHT_COMPUTE(type, oldLight, x, y, z, blockId, opacity);

    if (newLight > oldLight)
    {
        lightUpdateBlockList[writeIndex++] = 133152;
    }
    else if (newLight < oldLight)
    {
        lightUpdateBlockList[writeIndex++] = 133152 + (oldLight << 18);
        while (readIndex < writeIndex)
        {
            const int_t packed = lightUpdateBlockList[readIndex++];
            const int_t px = (packed & 63) - 32 + x;
            const int_t py = ((packed >> 6) & 63) - 32 + y;
            const int_t pz = ((packed >> 12) & 63) - 32 + z;
            const int_t expected = (packed >> 18) & 15;
            const int_t actual = LIGHT_SAVED(type, px, py, pz);
            if (actual != expected)
                continue;

            setLightValue(type, px, py, pz, 0);
            if (expected <= 0)
                continue;

            const int_t dx = JavaArithmetic::intAbs(JavaArithmetic::intSub(px, x));
            const int_t dy = JavaArithmetic::intAbs(JavaArithmetic::intSub(py, y));
            const int_t dz = JavaArithmetic::intAbs(JavaArithmetic::intSub(pz, z));
            if (dx + dy + dz >= 17)
                continue;

            static const int_t offsets[6][3] = {
                {-1, 0, 0}, {1, 0, 0}, {0, -1, 0},
                {0, 1, 0}, {0, 0, -1}, {0, 0, 1}
            };
            for (const auto &offset : offsets)
            {
                const int_t nx = px + offset[0];
                const int_t ny = py + offset[1];
                const int_t nz = pz + offset[2];
                const int_t neighborLight = LIGHT_SAVED(type, nx, ny, nz);
                int_t neighborOpacity = LIGHT_OPACITY(nx, ny, nz);
                if (neighborOpacity == 0)
                    neighborOpacity = 1;
                const int_t propagated = expected - neighborOpacity;
                if (neighborLight == propagated && writeIndex < static_cast<int_t>(lightUpdateBlockList.size()))
                {
                    lightUpdateBlockList[writeIndex++] = (nx - x + 32)
                        | ((ny - y + 32) << 6)
                        | ((nz - z + 32) << 12)
                        | (propagated << 18);
                }
            }
        }
        readIndex = 0;
    }

    while (readIndex < writeIndex)
    {
        const int_t packed = lightUpdateBlockList[readIndex++];
        const int_t px = (packed & 63) - 32 + x;
        const int_t py = ((packed >> 6) & 63) - 32 + y;
        const int_t pz = ((packed >> 12) & 63) - 32 + z;
        const int_t current = LIGHT_SAVED(type, px, py, pz);
        blockId = LIGHT_ID(px, py, pz);
        opacity = LIGHT_OPACITY(px, py, pz);
        if (opacity == 0)
            opacity = 1;

        const int_t target = LIGHT_COMPUTE(type, current, px, py, pz, blockId, opacity);
        if (target == current)
            continue;

        setLightValue(type, px, py, pz, target);
        if (target <= current)
            continue;

        const int_t dx = JavaArithmetic::intAbs(JavaArithmetic::intSub(px, x));
        const int_t dy = JavaArithmetic::intAbs(JavaArithmetic::intSub(py, y));
        const int_t dz = JavaArithmetic::intAbs(JavaArithmetic::intSub(pz, z));
        if (dx + dy + dz >= 17 || writeIndex >= static_cast<int_t>(lightUpdateBlockList.size()) - 6)
            continue;

        static const int_t offsets[6][3] = {
            {-1, 0, 0}, {1, 0, 0}, {0, -1, 0},
            {0, 1, 0}, {0, 0, -1}, {0, 0, 1}
        };
        for (const auto &offset : offsets)
        {
            const int_t nx = px + offset[0];
            const int_t ny = py + offset[1];
            const int_t nz = pz + offset[2];
            if (LIGHT_SAVED(type, nx, ny, nz) < target)
            {
                lightUpdateBlockList[writeIndex++] = (nx - x + 32)
                    | ((ny - y + 32) << 6)
                    | ((nz - z + 32) << 12);
            }
        }
    }
#endif
#undef LIGHT_SAVED
#undef LIGHT_ID
#undef LIGHT_OPACITY
#undef LIGHT_COMPUTE
}

void World::scheduleLightingUpdate(EnumSkyBlock* enumSkyBlock, int minX, int minY, int minZ, int maxX, int maxY, int maxZ)
{
    scheduleLightingUpdate_do(enumSkyBlock, minX, minY, minZ, maxX, maxY, maxZ, true);
}

void World::scheduleLightingUpdate_do(EnumSkyBlock* enumSkyBlock, int minX, int minY, int minZ, int maxX, int maxY, int maxZ, bool flag)
{
#if PLATFORM_CONSOLE_LOW
#if PLATFORM_FORCE_FULLBRIGHT_TERRAIN
    // Terrain is rendered fullbright, so the recursive sky/block light flood-fill
    // is pure wasted EE work and is the main multi-second hitch when a new chunk
    // is generated. Skip queuing light updates entirely under this profile.
    (void)enumSkyBlock; (void)minX; (void)minY; (void)minZ;
    (void)maxX; (void)maxY; (void)maxZ; (void)flag;
    return;
#endif
#endif
    if (worldProvider->hasNoSky && enumSkyBlock == EnumSkyBlock::Sky)
    {
        return;
    }

    if (batchPopulationLightingUpdate(enumSkyBlock, minX, minY, minZ, maxX, maxY, maxZ))
        return;
    
    lightingUpdatesScheduled++;
    
    struct CounterGuard
    {
        int_t &counter;
        ~CounterGuard() { --counter; }
    } counterGuard{lightingUpdatesScheduled};

        if (lightingUpdatesScheduled == 50)
        {
            return;
        }
        
        int midX = (maxX + minX) / 2;
        int midZ = (maxZ + minZ) / 2;
        
        if (!blockExists(midX, 64, midZ))
        {
            return;
        }
        
        if (getChunkFromBlockCoords(midX, midZ)->isEmptyChunk())
        {
            return;
        }
        
        const int size = (int)lightingToUpdate.size();

        // A single cell is the common case (neighbour propagation) and is
        // answered by the cell set below instead of the tail scan; the scan
        // stays for box jobs, which the set cannot represent.
        const bool singleCell = minX == maxX && minY == maxY && minZ == maxZ;
        const ulong_t cellKey = singleCell
            ? LightingQueueCellSet::key(enumSkyBlock, minX, minY, minZ)
            : 0;

        if (flag && !singleCell)
        {
            int checkCount = PLATFORM_LIGHTING_MERGE_SCAN;
            // PS2 probes a much wider recent tail than vanilla. Recursive light
            // propagation tends to schedule overlapping neighbours close together,
            // so this catches the duplicates without an O(queue) scan per block.
            if (checkCount > size)
                checkCount = size;
            
            for (int i = 0; i < checkCount; i++)
            {
                MetadataChunkBlock& metadataChunkBlock = lightingToUpdate[lightingToUpdate.size() - i - 1];
                if (metadataChunkBlock.skyBlock == enumSkyBlock &&
                    metadataChunkBlock.tryMerge(minX, minY, minZ, maxX, maxY, maxZ))
                {
                    return;
                }
            }
        }
        
        if (size >= PLATFORM_LIGHTING_QUEUE_HARD_CAP)
        {
            // A saturated PS2 queue is already several seconds of propagation
            // work. Do not spend the last heap on more stale jobs; nearby changes
            // will be scheduled again as the backlog drains.
            return;
        }
        // Inserted only once every early return above is behind us, so the set
        // never claims a cell the queue does not hold.
        if (singleCell && !lightingQueuedCells.insert(cellKey))
            return;
        lightingToUpdate.emplace_back(enumSkyBlock, minX, minY, minZ, maxX, maxY, maxZ);

        const int MAX_UPDATES = 1000000;
        if (lightingToUpdate.size() > MAX_UPDATES)
        {
            // Logging here would be too noisy; clearing the queue matches the original abort behavior.
            lightingToUpdate.clear();
            lightingQueuedCells.clear();
        }
}

void World::calculateInitialSkylight()
{
    int i = calculateSkylightSubtracted(1.0f);
    if (i != skylightSubtracted)
    {
        skylightSubtracted = i;
    }
}

void World::setAllowedMobSpawns(bool hostile, bool peaceful)
{
    spawnHostileMobs = hostile;
    spawnPeacefulMobs = peaceful;
}

void World::setNaturalMobSpawningEnabled(bool enabled)
{
    naturalMobSpawningEnabled = enabled;
}

void World::setAllowedSpawnTypes(bool hostile, bool peaceful)
{
    setAllowedMobSpawns(hostile, peaceful);
}


void World::increaseInhabitedTime(long_t ticks)
{
    // Java 1.6.4 PlayerInstance.increaseInhabitedTime: every chunk a player has in view gains the world
    // time that passed while watched (the server's PlayerManager does it per chunk). Here: every 200
    // ticks, chunks within 8 of any player gain 200, counted once even when two split-screen players
    // see the same chunk. No memory per chunk beyond the saved long.
    const int_t radius = 8;
    for (size_t p = 0; p < playerEntities.size(); ++p)
    {
        EntityPlayer *player = playerEntities[p];
        if (player == nullptr)
            continue;
        const int_t cx = MathHelper::floor_double(player->posX) >> 4;
        const int_t cz = MathHelper::floor_double(player->posZ) >> 4;
        for (int_t x = cx - radius; x <= cx + radius; ++x)
        {
            for (int_t z = cz - radius; z <= cz + radius; ++z)
            {
                bool seenBefore = false;
                for (size_t q = 0; q < p && !seenBefore; ++q)
                {
                    EntityPlayer *other = playerEntities[q];
                    if (other == nullptr)
                        continue;
                    const int_t ox = MathHelper::floor_double(other->posX) >> 4;
                    const int_t oz = MathHelper::floor_double(other->posZ) >> 4;
                    seenBefore = x >= ox - radius && x <= ox + radius && z >= oz - radius && z <= oz + radius;
                }
                if (!seenBefore && chunkExists(x, z))
                {
                    Chunk *chunk = getChunkFromChunkCoords(x, z);
                    if (chunk != nullptr)
                        chunk->inhabitedTime += ticks;
                }
            }
        }
    }
}

void World::tick()
{
    if (worldInfo != nullptr && worldInfo->isHardcoreModeEnabled() && difficultySetting < 3)
        difficultySetting = 3;

    if (worldProvider != nullptr && worldProvider->worldChunkMgr != nullptr)
        worldProvider->worldChunkMgr->cleanupCache();

#if PLATFORM_PROFILE_RENDER_PHASES
    long_t platformPhaseStartNs = System::nanoTime();
#endif
    updateWeather();
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("worldWeather", System::nanoTime() - platformPhaseStartNs);
#endif

    if (isAllPlayersFullyAsleep())
    {
        // Minecraft 1.2.5 no longer performs the Beta sleep-spawn pass here.
        // Sleeping advances directly to the next day and wakes every player.
        // Java 1.6.4 WorldServer.tick: the skip to morning obeys doDaylightCycle.
        if (getGameRules().getGameRuleBooleanValue("doDaylightCycle"))
        {
            const long_t nextDay = JavaArithmetic::longAdd(worldInfo->getWorldTime(), 24000LL);
            worldInfo->setWorldTime(nextDay - nextDay % 24000LL);
        }
        wakeUpAllPlayers();
    }

#if !PLATFORM_SKIP_MOB_SPAWNING
    if (naturalMobSpawningEnabled && getGameRules().getGameRuleBooleanValue("doMobSpawning"))
    {
#if PLATFORM_PROFILE_RENDER_PHASES
        platformPhaseStartNs = System::nanoTime();
#endif
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
        const long_t mobSpawnStartNs = System::nanoTime();
#endif
        // 1.2.5 attempts hostile spawns every tick but passive/animal spawning only
        // every 400 world ticks. The Beta path called peaceful spawning every tick.
        const bool spawnPeacefulThisTick = spawnPeacefulMobs && (worldInfo->getWorldTotalTime() % 400LL == 0LL);
        SpawnerAnimals::performSpawning(this, spawnHostileMobs, spawnPeacefulThisTick);
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
        platformProfileMobSpawn(System::nanoTime() - mobSpawnStartNs);
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
        platformProfileTickPhase("mobSpawn", System::nanoTime() - platformPhaseStartNs);
#endif
    }
#endif

#if PLATFORM_PROFILE_RENDER_PHASES
    platformPhaseStartNs = System::nanoTime();
#endif
    chunkProvider->unload100OldestChunks();
#if PLATFORM_XBOX
    {
        // Counted inside the "chunkUnload" phase too; name it when it is the slow part.
        const long_t retryLightNs = System::nanoTime();
        retryDeferredLightUpdates();
        const long_t retryLightMs = (System::nanoTime() - retryLightNs) / 1000000LL;
        if (retryLightMs > 10)
            MC_LOG_WARN("chunk", "slow retryDeferredLightUpdates %dms\n", (int)retryLightMs);
    }
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("chunkUnload", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif

    int i = calculateSkylightSubtracted(1.0f);
    if (i != skylightSubtracted)
    {
        skylightSubtracted = i;
#if !PLATFORM_XBOX
        for (size_t j = 0; j < worldAccesses.size(); j++)
            worldAccesses[j]->updateAllRenderers();
#endif
        // Xbox: as in 1.2.5, the lightmap darkens the sky light at draw time
        // (RenderAPI_D3D8_XBOX.cpp), so dusk and dawn no longer rebuild every
        // chunk section about eleven times.
    }
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("skylightChange", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif

    const long_t totalTime = JavaArithmetic::longAdd(worldInfo->getWorldTotalTime(), 1LL);
    const long_t time = JavaArithmetic::longAdd(worldInfo->getWorldTime(), 1LL);
#if !PLATFORM_DISABLE_RUNTIME_AUTOSAVE
    // autosavePeriod is PLATFORM_AUTOSAVE_PERIOD_TICKS. Keep the platform I/O
    // policy while preserving the vanilla point in the world-tick sequence.
    if (totalTime % (long)autosavePeriod == 0LL)
    {
        lastAutosaveMillis = System::currentTimeMillis();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        // 11-12: autosave showed up as 66-136 ms spikes every minute or two in
        // the Nether log. Say which half costs it: level.dat/player/maps or
        // the batch of chunk NBT trees (logged on every autosave since 25-12).
        const long_t autosaveT0 = System::nanoTime();
#endif
#if PLATFORM_RUNTIME_AUTOSAVE_LEVEL_DATA
        const bool autosaveCanSave = chunkProvider->canSave(); // saveWorld() bails on both halves
        if (autosaveCanSave)
        {
#if PLATFORM_XBOX && XBOX_ASYNC_CHUNK_IO
            // Experimental build: level.dat is gzipped and written on the file
            // IO thread (SaveHandler::asyncLevelWrites); only its NBT is built here.
            SaveHandler::asyncLevelWrites = true;
#endif
            saveLevel();
#if PLATFORM_XBOX && XBOX_ASYNC_CHUNK_IO
            SaveHandler::asyncLevelWrites = false;
#endif
        }
#else
        const bool autosaveCanSave = true;
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        const long_t autosaveT1 = System::nanoTime();
#endif
        int_t autosaveChunks = 0;
        if (autosaveCanSave)
        {
#if PLATFORM_XBOX && XBOX_ASYNC_CHUNK_IO
            // Experimental build: the batch of dirty chunks is saved one per
            // tick over the next ticks instead of all in this one. Each chunk
            // is still written whole in a single tick (its NBT is built at
            // once), so nothing is torn; the batch was never atomic in Java.
            if (ChunkProvider *provider = dynamic_cast<ChunkProvider *>(chunkProvider))
            {
                autosaveChunkTicksLeft = PLATFORM_INCREMENTAL_CHUNK_SAVE_LIMIT;
                autosaveChunks = provider->saveSomeChunks(1, true);
                --autosaveChunkTicksLeft;
            }
            else
#endif
            chunkProvider->saveChunks(false, nullptr);
        }
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        const long_t autosaveT2 = System::nanoTime();
        MC_LOG_INFO("save", "autosave %.1fms: level=%.1f chunks=%.1f (%d now)\n",
                    (double)(autosaveT2 - autosaveT0) / 1.0e6, (double)(autosaveT1 - autosaveT0) / 1.0e6,
                    (double)(autosaveT2 - autosaveT1) / 1.0e6, autosaveChunks);
#endif
        (void)autosaveChunks;
    }
#if PLATFORM_XBOX && XBOX_ASYNC_CHUNK_IO
    else if (autosaveChunkTicksLeft > 0)
    {
        --autosaveChunkTicksLeft;
        if (ChunkProvider *provider = dynamic_cast<ChunkProvider *>(chunkProvider))
        {
            if (provider->saveSomeChunks(1, false) == 0)
                autosaveChunkTicksLeft = 0;
        }
    }
#endif
#else
    (void)autosavePeriod;
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("autosave", System::nanoTime() - platformPhaseStartNs);
#endif

    worldInfo->incrementTotalWorldTime(totalTime);
    // Java 1.6.4 WorldServer/WorldClient.tick: the day clock only runs with doDaylightCycle
    // (a server sends it as a negative time, see NetClientHandler::handleUpdateTime).
    if (getGameRules().getGameRuleBooleanValue("doDaylightCycle"))
        worldInfo->setWorldTime(time);
    if (!multiplayerWorld && totalTime % 200LL == 0LL)
        increaseInhabitedTime(200LL);
#if PLATFORM_PROFILE_RENDER_PHASES
    platformPhaseStartNs = System::nanoTime();
#endif
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
#if WORLD_CHUNK_TICK_SCHEDULER
    platformProfileTickQueue((long long)(pcLegacyTickScheduler != nullptr ? pcLegacyTickScheduler->size() : 0));
#else
    platformProfileTickQueue((long long)scheduledTickTreeSet.size());
#endif
    const long_t tickUpdatesStartNs = System::nanoTime();
#endif
    TickUpdates(false);
#if PLATFORM_PROFILE_STREAMING && MC_LOG_LEVEL >= 2
    platformProfileTickUpdates(System::nanoTime() - tickUpdatesStartNs);
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("blockUpdates", System::nanoTime() - platformPhaseStartNs);
    platformPhaseStartNs = System::nanoTime();
#endif
    updateBlocksAndPlayCaveSounds();
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("randomBlocks", System::nanoTime() - platformPhaseStartNs);
#endif

    // Vanilla 1.2.5 updates villages after scheduled/random block ticks.
#if PLATFORM_PROFILE_RENDER_PHASES
    platformPhaseStartNs = System::nanoTime();
#endif
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
    const long_t ps2VillageStartNs = (s_ps2VillagerPerf.lastVillagerCount >= 5) ? System::nanoTime() : 0LL;
#endif
    if (villageCollectionObj != nullptr && !multiplayerWorld)
        villageCollectionObj->tick();
    if (villageSiegeObj != nullptr && !multiplayerWorld)
        villageSiegeObj->tick();
    if (!multiplayerWorld && (++portalDrainTickCounter >= 10 || !portalDrainInitialized))
    {
        portalDrainTickCounter = 0;
        portalDrainInitialized = true;
        PortalTransferQueue *queue = getPortalTransferQueue(false);
        if (queue != nullptr && worldProvider != nullptr &&
            queue->hasPendingForDimension(worldProvider->worldType))
        {
            if (entityPortalTeleporter == nullptr)
                entityPortalTeleporter = std::make_unique<Teleporter>();
            if (worldInfo != nullptr)
                entityPortalTeleporter->tick(worldInfo->getWorldTotalTime());
            drainPendingPortalEntities(entityPortalTeleporter.get(), 8, true);
        }
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 0
    if (s_ps2VillagerPerf.lastVillagerCount >= 5)
    {
        const long_t elapsedNs = System::nanoTime() - ps2VillageStartNs;
        s_ps2VillagerPerf.recordVillageTick(elapsedNs > 0 ? static_cast<std::uint32_t>(elapsedNs / 1000LL) : 0u);
    }
#endif
#if PLATFORM_PROFILE_RENDER_PHASES
    platformProfileTickPhase("villages", System::nanoTime() - platformPhaseStartNs);
#endif
}

void World::calculateInitialWeather()
{
    if (worldInfo->getRaining())
    {
        rainingStrength = 1.0f;
        if (worldInfo->getThundering())
            thunderingStrength = 1.0f;
    }
}

void World::initializeWeatherStrengths()
{
    calculateInitialWeather();
}

void World::updateWeather()
{
    if (worldProvider->hasNoSky)
    {
        return;
    }
    
    if (field_27172_i > 0)
    {
        --field_27172_i;
    }
    
    int thunderTimeValue = worldInfo->getThunderTime();
    if (thunderTimeValue <= 0)
    {
        if (worldInfo->getThundering())
        {
            worldInfo->setThunderTime(rand.nextInt(12000) + 3600);
        }
        else
        {
            worldInfo->setThunderTime(rand.nextInt(0x29040) + 12000);
        }
    }
    else
    {
        thunderTimeValue--;
        worldInfo->setThunderTime(thunderTimeValue);
        if (thunderTimeValue <= 0)
        {
            worldInfo->setThundering(!worldInfo->getThundering());
        }
    }
    
    int rainTime = worldInfo->getRainTime();
    if (rainTime <= 0)
    {
        if (worldInfo->getRaining())
        {
            worldInfo->setRainTime(rand.nextInt(12000) + 12000);
        }
        else
        {
            worldInfo->setRainTime(rand.nextInt(0x29040) + 12000);
        }
    }
    else
    {
        rainTime--;
        worldInfo->setRainTime(rainTime);
        if (rainTime <= 0)
        {
            worldInfo->setRaining(!worldInfo->getRaining());
        }
    }
    
    prevRainingStrength = rainingStrength;
    if (worldInfo->getRaining())
    {
        rainingStrength = (float)((double)rainingStrength + 0.01);
    }
    else
    {
        rainingStrength = (float)((double)rainingStrength - 0.01);
    }
    
    if (rainingStrength < 0.0f)
    {
        rainingStrength = 0.0f;
    }
    if (rainingStrength > 1.0f)
    {
        rainingStrength = 1.0f;
    }
    
    prevThunderingStrength = thunderingStrength;
    if (worldInfo->getThundering())
    {
        thunderingStrength = (float)((double)thunderingStrength + 0.01);
    }
    else
    {
        thunderingStrength = (float)((double)thunderingStrength - 0.01);
    }
    
    if (thunderingStrength < 0.0f)
    {
        thunderingStrength = 0.0f;
    }
    if (thunderingStrength > 1.0f)
    {
        thunderingStrength = 1.0f;
    }
}

void World::clearWeather()
{
    worldInfo->setRainTime(0);
    worldInfo->setRaining(false);
    worldInfo->setThunderTime(0);
    worldInfo->setThundering(false);
}

void World::stopPrecipitation()
{
    clearWeather();
}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
// 11-12: lava residue never went down and cocoa never grew on the console,
// yet the code matches Java 1.5.2. These count what the random ticks really
// do (probes, ticking blocks hit, lava ticks/skips/decays, cocoa ticks/grows)
// and print it once a minute, so the log says which link is broken.
int g_rtProbes = 0, g_rtHits = 0, g_rtLavaTicks = 0, g_rtLavaSkips = 0, g_rtLavaDecays = 0, g_rtCocoaTicks = 0, g_rtCocoaGrows = 0;
#endif

void World::func_48461_r()
{
    const int_t range = PLATFORM_RANDOM_TICK_CHUNK_RADIUS;

#if PLATFORM_CACHE_RANDOM_TICK_CHUNKS
    bool rebuildChunkSelection = !positionsToUpdateCacheValid;
    std::size_t playerChunkIndex = 0;
    if (!rebuildChunkSelection)
    {
        for (EntityPlayer *player : playerEntities)
        {
            if (player == nullptr)
                continue;

            const int_t chunkX = MathHelper::floor_double(player->posX / 16.0);
            const int_t chunkZ = MathHelper::floor_double(player->posZ / 16.0);
            const std::uint64_t key = packChunkCoordKey(chunkX, chunkZ);
            if (playerChunkIndex >= positionsToUpdatePlayerChunkKeys.size() ||
                positionsToUpdatePlayerChunkKeys[playerChunkIndex] != key)
            {
                rebuildChunkSelection = true;
                break;
            }
            ++playerChunkIndex;
        }

        if (!rebuildChunkSelection && playerChunkIndex != positionsToUpdatePlayerChunkKeys.size())
            rebuildChunkSelection = true;
    }

    if (rebuildChunkSelection)
    {
        positionsToUpdate.clear();
        positionsToUpdatePlayerChunkKeys.clear();

        for (EntityPlayer *player : playerEntities)
        {
            if (player == nullptr)
                continue;

            const int_t chunkX = MathHelper::floor_double(player->posX / 16.0);
            const int_t chunkZ = MathHelper::floor_double(player->posZ / 16.0);
            positionsToUpdatePlayerChunkKeys.push_back(packChunkCoordKey(chunkX, chunkZ));
            for (int_t dx = -range; dx <= range; ++dx)
                for (int_t dz = -range; dz <= range; ++dz)
                    positionsToUpdate.add(ChunkCoordIntPair(JavaArithmetic::intAdd(chunkX, dx), JavaArithmetic::intAdd(chunkZ, dz)));
        }

        std::vector<ChunkCoordIntPair> rebuiltOrder = positionsToUpdate.valuesInIterationOrder();
        positionsToUpdateOrder.swap(rebuiltOrder);
        positionsToUpdateCacheValid = true;
    }
#else
    positionsToUpdate.clear();
    for (EntityPlayer *player : playerEntities)
    {
        if (player == nullptr)
            continue;
        const int_t chunkX = MathHelper::floor_double(player->posX / 16.0);
        const int_t chunkZ = MathHelper::floor_double(player->posZ / 16.0);
        for (int_t dx = -range; dx <= range; ++dx)
            for (int_t dz = -range; dz <= range; ++dz)
                positionsToUpdate.add(ChunkCoordIntPair(JavaArithmetic::intAdd(chunkX, dx), JavaArithmetic::intAdd(chunkZ, dz)));
    }
#endif

    if (soundCounter > 0)
        --soundCounter;

    // Vanilla 1.2.5 probes one random block near a random player each tick so
    // local lighting changes do not wait for an unrelated block update.
    if (!playerEntities.empty())
    {
        EntityPlayer *player = playerEntities[(std::size_t)rand.nextInt((int_t)playerEntities.size())];
        if (player != nullptr)
        {
            const int_t x = JavaArithmetic::intSub(JavaArithmetic::intAdd(MathHelper::floor_double(player->posX), rand.nextInt(11)), 5);
            const int_t y = JavaArithmetic::intSub(JavaArithmetic::intAdd(MathHelper::floor_double(player->posY), rand.nextInt(11)), 5);
            const int_t z = JavaArithmetic::intSub(JavaArithmetic::intAdd(MathHelper::floor_double(player->posZ), rand.nextInt(11)), 5);
            updateAllLightTypes(x, y, z);
        }
    }
}

void World::func_48458_a(int_t chunkOriginX, int_t chunkOriginZ, Chunk *chunk)
{
    if (chunk == nullptr)
        return;

    chunk->updateSkylight();

    if (soundCounter == 0)
    {
        updateLCG = JavaArithmetic::intFromBits(
            static_cast<uint_t>(updateLCG) * 3u + static_cast<uint_t>(UPDATE_LCG_INCREMENT));
        const int_t randomBits = JavaArithmetic::intShr(updateLCG, 2);
        int_t localX = randomBits & 15;
        int_t localZ = JavaArithmetic::intShr(randomBits, 8) & 15;
        const int_t localY = JavaArithmetic::intShr(randomBits, 16) & 127;
        const int_t blockId = chunk->getBlockID(localX, localY, localZ);
        localX = JavaArithmetic::intAdd(localX, chunkOriginX);
        localZ = JavaArithmetic::intAdd(localZ, chunkOriginZ);

        if (blockId == 0 &&
            getFullBlockLightValue(localX, localY, localZ) <= rand.nextInt(8) &&
            getSavedLightValue(EnumSkyBlock::Sky, localX, localY, localZ) <= 0)
        {
            EntityPlayer *player = getClosestPlayer((double)localX + 0.5, (double)localY + 0.5,
                                                    (double)localZ + 0.5, 8.0);
            if (player != nullptr &&
                player->getDistanceSq((double)localX + 0.5, (double)localY + 0.5,
                                      (double)localZ + 0.5) > 4.0)
            {
                playSoundEffect((double)localX + 0.5, (double)localY + 0.5, (double)localZ + 0.5,
                                "ambient.cave.cave", 0.7f, 0.8f + rand.nextFloat() * 0.2f);
                soundCounter = rand.nextInt(12000) + 6000;
            }
        }
    }

    chunk->enqueueRelightChecks();
}

void World::updateBlocksAndPlayCaveSounds()
{
#if WORLD_TICK_BLAME
    const long long blameStartNs = System::nanoTime();
    struct BlameFinish
    {
        long long start;
        ~BlameFinish() { s_randomBlame.finish("randomBlocks", System::nanoTime() - start); }
    } blameFinish{blameStartNs};
    const long long probeStartNs = System::nanoTime();
#endif
    func_48461_r();
#if WORLD_TICK_BLAME
    s_randomBlame.probeNs = System::nanoTime() - probeStartNs;
#endif

#if PLATFORM_CACHE_RANDOM_TICK_CHUNKS
    const size_t totalChunks = positionsToUpdateOrder.size();
#else
    static std::vector<std::uint64_t> s_tickOrder;
    s_tickOrder.clear();
    for (const ChunkCoordIntPair &pair : positionsToUpdate.valuesInIterationOrder())
        s_tickOrder.push_back(packChunkCoordKey(pair.chunkXPos, pair.chunkZPos));

    const size_t totalChunks = s_tickOrder.size();
#endif
    if (totalChunks == 0)
        return;

    // How many of them this tick. Full desktop visits all of them; low-CPU
    // profiles can take a rotating slice so the phase cost is spread out.
    size_t visitCount = totalChunks;
#if PLATFORM_RANDOM_TICK_CHUNKS_PER_TICK > 0
    if (totalChunks > (size_t)PLATFORM_RANDOM_TICK_CHUNKS_PER_TICK)
        visitCount = (size_t)PLATFORM_RANDOM_TICK_CHUNKS_PER_TICK;
#endif

    static size_t s_tickCursor = 0;
    if (s_tickCursor >= totalChunks)
        s_tickCursor = 0;

    // Visiting fewer chunks must not slow the world down.
    //
    // The round-robin exists to spread the PER-CHUNK overhead -- the cave-sound
    // light probe, the snow branch's precipitation/temperature checks, the
    // chunk lookup itself -- which is paid once per chunk visited. The random
    // BLOCK ticks are different: they drive grass spread, crop and sapling
    // growth, leaf decay and fluid flow, and cutting their count by 25/N would
    // slow all of that by the same factor.
    //
    // So scale the per-visit count by exactly the rotation factor. Total random
    // ticks issued per world tick is then identical to visiting every chunk
    // (25 chunks x 8 == 5 chunks x 40), only concentrated in the slice being
    // visited -- which is fine, because their positions are random within the
    // chunk either way. On PC visitCount == totalChunks, so the factor is 1 and
    // nothing changes.
    const size_t randomTickScale = (totalChunks + visitCount - 1) / visitCount;

#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
    // Per-branch attribution. slowTick can only ever name the whole phase, so a
    // 180ms "randomBlocks" tick gave no way to tell the cave-sound probe from
    // the snow/ice branch from the block updateTicks. Each accumulator is this
    // tick's total for one branch; the statics hold the worst tick in the
    // window. If System::nanoTime is dead on this hardware every figure reads
    // 0.0 -- that is a clock problem, not a "nothing costs anything" result.
    long long profSoundNs = 0;
    long long profSnowNs = 0;
    long long profTicksNs = 0;
    long long profMark = 0;
    static long long s_profSoundMaxNs = 0;
    static long long s_profSnowMaxNs = 0;
    static long long s_profTicksMaxNs = 0;
    static int s_profTicksSeen = 0;
#endif

    for (size_t visited = 0; visited < visitCount; visited++)
    {
        const size_t tickIndex = (s_tickCursor + visited) % totalChunks;
#if PLATFORM_CACHE_RANDOM_TICK_CHUNKS
        const ChunkCoordIntPair &pair = positionsToUpdateOrder[tickIndex];
        const int_t pairChunkX = pair.chunkXPos;
        const int_t pairChunkZ = pair.chunkZPos;
#else
        const std::uint64_t chunkKey = s_tickOrder[tickIndex];
        const int_t pairChunkX = unpackChunkCoordX(chunkKey);
        const int_t pairChunkZ = unpackChunkCoordZ(chunkKey);
#endif
        int chunkX = JavaArithmetic::intMul(pairChunkX, 16);
        int chunkZ = JavaArithmetic::intMul(pairChunkZ, 16);
#if PLATFORM_BOUNDED_WORLD
        // These random ticks (cave sounds, snow, lightning) are cosmetic. Calling
        // getChunkFromChunkCoords() on a missing chunk GENERATES it, so this scan
        // force-generates the whole area every tick -- the multi-second worldTick
        // stall when entering new terrain, and unbounded growth against a fixed
        // chunk budget. Only tick resident chunks and let the chunk mesher drive
        // generation (spread one section per frame).
        if (!chunkProvider->chunkExists(pairChunkX, pairChunkZ))
            continue;
#endif
        Chunk* chunk = getChunkFromChunkCoords(pairChunkX, pairChunkZ);
#if WORLD_TICK_BLAME
        const long long lightStartNs = System::nanoTime();
#endif
        func_48458_a(chunkX, chunkZ, chunk);
#if WORLD_TICK_BLAME
        s_randomBlame.extraNs += System::nanoTime() - lightStartNs;
#endif


        if (rand.nextInt(0x186a0) == 0 && isRaining() && isThundering())
        {
            updateLCG = JavaArithmetic::intFromBits(static_cast<uint_t>(updateLCG) * 3u + static_cast<uint_t>(UPDATE_LCG_INCREMENT));
            int randValue = JavaArithmetic::intShr(updateLCG, 2);
            const int_t lightningX = JavaArithmetic::intAdd(chunkX, randValue & 0xf);
            const int_t lightningZ = JavaArithmetic::intAdd(chunkZ, JavaArithmetic::intShr(randValue, 8) & 0xf);
            int lightningY = getPrecipitationHeight(lightningX, lightningZ);

            if (canLightningStrikeAt(lightningX, lightningY, lightningZ))
            {
                addWeatherEffect(new EntityLightningBolt(this, lightningX, lightningY, lightningZ));
                field_27172_i = 2;
            }
        }
        
        if (rand.nextInt(16) == 0)
        {
#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
            profMark = System::nanoTime();
#endif
            updateLCG = JavaArithmetic::intFromBits(static_cast<uint_t>(updateLCG) * 3u + static_cast<uint_t>(UPDATE_LCG_INCREMENT));
            int randValue = JavaArithmetic::intShr(updateLCG, 2);
            int snowX = randValue & 0xf;
            int snowZ = JavaArithmetic::intShr(randValue, 8) & 0xf;
            const int_t worldX = JavaArithmetic::intAdd(snowX, chunkX);
            const int_t worldZ = JavaArithmetic::intAdd(snowZ, chunkZ);
            const int_t snowY = getPrecipitationHeight(worldX, worldZ);

            const int_t belowSnowY = JavaArithmetic::intSub(snowY, 1);
            if (isBlockHydratedIndirectly(worldX, belowSnowY, worldZ))
                setBlockWithNotify(worldX, belowSnowY, worldZ, Block::ice->blockID);

            if (isRaining() && canSnowAt(worldX, snowY, worldZ))
                setBlockWithNotify(worldX, snowY, worldZ, Block::snow->blockID);

            if (isRaining() && canLightningStrikeAt(worldX, snowY, worldZ))
            {
                const int_t rainBlockId = getBlockId(worldX, belowSnowY, worldZ);
                if (rainBlockId > 0 && rainBlockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[rainBlockId] != nullptr)
                    Block::blocksList[rainBlockId]->fillWithRain(this, worldX, belowSnowY, worldZ);
            }
#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
            profSnowNs += System::nanoTime() - profMark;
#endif
        }

#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
        profMark = System::nanoTime();
#endif
        ExtendedBlockStorage **storage = chunk->getBlockStorageArray();
        auto tickRandomBlock = [&](ExtendedBlockStorage *section)
        {
            updateLCG = JavaArithmetic::intFromBits(
                static_cast<uint_t>(updateLCG) * 3u + static_cast<uint_t>(UPDATE_LCG_INCREMENT));
            int_t randValue = JavaArithmetic::intShr(updateLCG, 2);
            int_t tickX = randValue & 0xf;
            int_t tickZ = JavaArithmetic::intShr(randValue, 8) & 0xf;
            int_t tickY = JavaArithmetic::intShr(randValue, 16) & 0xf;
            int_t tickBlockId = section->getExtBlockID(tickX, tickY, tickZ);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
            ++g_rtProbes;
            if (tickBlockId > 0 && tickBlockId < Block::BLOCK_REGISTRY_SIZE && Block::tickOnLoad[tickBlockId]) ++g_rtHits;
#endif

            if (tickBlockId > 0 && tickBlockId < Block::BLOCK_REGISTRY_SIZE)
            {
                Block *block = Block::blocksList[tickBlockId];
                if (block != nullptr && Block::tickOnLoad[tickBlockId])
                {
#if WORLD_TICK_BLAME
                    const long long tickStartNs = System::nanoTime();
#endif
                    block->updateTick(this,
                        JavaArithmetic::intAdd(tickX, chunkX),
                        JavaArithmetic::intAdd(tickY, section->getYLocation()),
                        JavaArithmetic::intAdd(tickZ, chunkZ),
                        rand);
#if WORLD_TICK_BLAME
                    s_randomBlame.add((int)tickBlockId, System::nanoTime() - tickStartNs);
#endif
                }
            }
        };

#if PLATFORM_RANDOM_BLOCK_TICKS_PER_CHUNK > 0
        ExtendedBlockStorage *tickableSections[Chunk::SECTION_COUNT];
        int_t tickableSectionCount = 0;
        for (int_t sectionIndex = 0; sectionIndex < Chunk::SECTION_COUNT; ++sectionIndex)
        {
            ExtendedBlockStorage *section = storage[sectionIndex];
            if (section == nullptr || !section->getNeedsRandomTick())
                continue;
            tickableSections[tickableSectionCount++] = section;
        }

        if (tickableSectionCount > 0)
        {
            const int_t attempts = (int_t)(PLATFORM_RANDOM_BLOCK_TICKS_PER_CHUNK * randomTickScale);
            const int_t sectionStart = (int_t)((s_tickCursor + visited) % (size_t)tickableSectionCount);
            for (int_t attempt = 0; attempt < attempts; ++attempt)
            {
                const int_t sectionOffset = attempt % tickableSectionCount;
                tickRandomBlock(tickableSections[(sectionStart + sectionOffset) % tickableSectionCount]);
            }
        }
#else
        for (int_t sectionIndex = 0; sectionIndex < Chunk::SECTION_COUNT; ++sectionIndex)
        {
            ExtendedBlockStorage *section = storage[sectionIndex];
            if (section == nullptr || !section->getNeedsRandomTick())
                continue;

            // Minecraft 1.2.5 performs exactly three random block probes per
            // tickable 16x16x16 section. Console builds rotate the active chunk
            // set to spread fixed per-chunk work, so preserve the same long-term
            // tick rate by applying the existing visit rotation factor here.
            const int_t attempts = (int_t)(3 * randomTickScale);
            for (int_t attempt = 0; attempt < attempts; ++attempt)
            {
                tickRandomBlock(section);
            }
        }
#endif
#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
        profTicksNs += System::nanoTime() - profMark;
#endif
    }

    s_tickCursor = (s_tickCursor + visitCount) % totalChunks;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
    {
        static int s_rtTicks = 0;
        if (++s_rtTicks >= 1200)
        {
            MC_LOG_INFO("world", "random ticks/min: chunks=%d probes=%d hits=%d | lava ticks=%d skip=%d decay=%d | cocoa ticks=%d grow=%d\n",
                        (int)totalChunks, g_rtProbes, g_rtHits, g_rtLavaTicks, g_rtLavaSkips, g_rtLavaDecays, g_rtCocoaTicks, g_rtCocoaGrows);
            s_rtTicks = 0;
            g_rtProbes = g_rtHits = g_rtLavaTicks = g_rtLavaSkips = g_rtLavaDecays = g_rtCocoaTicks = g_rtCocoaGrows = 0;
        }
    }
#endif

#if PLATFORM_RANDOM_TICK_PROFILE_INTERVAL > 0
    if (profSoundNs > s_profSoundMaxNs) s_profSoundMaxNs = profSoundNs;
    if (profSnowNs  > s_profSnowMaxNs)  s_profSnowMaxNs  = profSnowNs;
    if (profTicksNs > s_profTicksMaxNs) s_profTicksMaxNs = profTicksNs;

    if (++s_profTicksSeen >= PLATFORM_RANDOM_TICK_PROFILE_INTERVAL)
    {
        MC_LOG_DEBUG("world", "randomBlocks worst tick over %d: sound=%.1fms snow=%.1fms ticks=%.1fms"
               " | chunks=%d/%d\n",
               (int)PLATFORM_RANDOM_TICK_PROFILE_INTERVAL,
               (double)s_profSoundMaxNs / 1000000.0,
               (double)s_profSnowMaxNs  / 1000000.0,
               (double)s_profTicksMaxNs / 1000000.0,
               (int)visitCount, (int)totalChunks);
        s_profSoundMaxNs = s_profSnowMaxNs = s_profTicksMaxNs = 0;
        s_profTicksSeen = 0;
    }
#endif
}

bool World::TickUpdates(bool flag)
{
#if WORLD_TICK_BLAME
    struct BlameFinish
    {
        long long start;
        ~BlameFinish() { s_scheduledBlame.finish("blockUpdates", System::nanoTime() - start); }
    } blameFinish{System::nanoTime()};
#endif
#if WORLD_CHUNK_TICK_SCHEDULER
    int size = pcLegacyTickScheduler != nullptr ? static_cast<int>(pcLegacyTickScheduler->size()) : 0;
#else
    int size = scheduledTickTreeSet.size();
    if (size != scheduledTickSet.size())
    {
        throw std::runtime_error("TickNextTick list out of synch");
    }
#endif

    if (size > 1000)
    {
        size = 1000;
    }

    for (NextTickListEntry *leftover : field_94579_S)
        delete leftover;
    field_94579_S.clear();

    for (int j = 0; j < size; j++)
    {
#if WORLD_CHUNK_TICK_SCHEDULER
        NextTickListEntry *entry = pcLegacyTickScheduler->popNext(worldInfo->getWorldTotalTime(), flag);
        if (entry == nullptr)
            break;
#else
        auto it = scheduledTickTreeSet.begin();
        NextTickListEntry* entry = *it;

        if (!flag && entry->scheduledTime > worldInfo->getWorldTotalTime())
        {
            break;
        }

        scheduledTickTreeSet.erase(it);
        scheduledTickSet.erase(entry);
        scheduledTickOrder.remove(entry);
#endif
        field_94579_S.push_back(entry);
    }

    for (std::size_t i = 0; i < field_94579_S.size(); ++i)
    {
        NextTickListEntry *entry = field_94579_S[i];
        if (entry == nullptr)
            continue;
        field_94579_S[i] = nullptr;

        const int RANGE = 0;
        if (checkChunksExist(JavaArithmetic::intSub(entry->xCoord, RANGE),
                             JavaArithmetic::intSub(entry->yCoord, RANGE),
                             JavaArithmetic::intSub(entry->zCoord, RANGE),
                             JavaArithmetic::intAdd(entry->xCoord, RANGE),
                             JavaArithmetic::intAdd(entry->yCoord, RANGE),
                             JavaArithmetic::intAdd(entry->zCoord, RANGE)))
        {
            int blockId = getBlockId(entry->xCoord, entry->yCoord, entry->zCoord);
            if (blockId > 0 && Block::isAssociatedBlockID(blockId, entry->blockID))
            {
#if WORLD_TICK_BLAME
                const long long tickStartNs = System::nanoTime();
#endif
                Block::blocksList[blockId]->updateTick(this, entry->xCoord, entry->yCoord, entry->zCoord, rand);
#if WORLD_TICK_BLAME
                s_scheduledBlame.add(blockId, System::nanoTime() - tickStartNs);
#endif
            }
        }
        else
        {
            scheduleBlockUpdate(entry->xCoord, entry->yCoord, entry->zCoord, entry->blockID, 0);
        }
        delete entry;
    }

    field_94579_S.clear();

#if WORLD_CHUNK_TICK_SCHEDULER
    return pcLegacyTickScheduler != nullptr && !pcLegacyTickScheduler->empty();
#else
    return scheduledTickTreeSet.size() != 0;
#endif
}

bool World::tickUpdates(bool flag)
{
    return TickUpdates(flag);
}

void World::tickBlocksAndAmbiance()
{
    updateBlocksAndPlayCaveSounds();
}

void World::dropOldChunks()
{
    if (chunkProvider == nullptr)
        return;
    while (chunkProvider->unload100OldestChunks())
    {
    }
}

void World::randomDisplayUpdates(int x, int y, int z)
{
#if PLATFORM_SKIP_WORLD_PARTICLES
    // The only thing randomDisplayTick produces is particles — torch flames,
    // lava drips, smoke, portal sparkles. With particles skipped this loop runs
    // 1000 iterations of 6 RNG calls plus a getBlockId chunk lookup and then
    // throws every result away: measured as the 347ms `slowTick=randomDisplay`
    // spike in the FRAME log, the single largest tick phase after populate.
    // The particles knob was gating the spawn, not the search.
    (void)x; (void)y; (void)z;
    return;
#else
    const int RANGE = 16;
#if PLATFORM_REUSE_RANDOM_DISPLAY_RNG
    Random &random = randomDisplayRandom;
#else
    Random random;
#endif

#if PLATFORM_CACHE_RANDOM_DISPLAY_CHUNKS
    // nextIntOffset(..., 16) stays within 15 blocks of the player, so all
    // 1000 probes fit inside at most a 3x3 chunk window. Keep the vanilla RNG
    // draws and particle density, but resolve each touched chunk only once.
    const int_t centerChunkX = JavaArithmetic::intShr(x, 4);
    const int_t centerChunkZ = JavaArithmetic::intShr(z, 4);
    Chunk *nearbyChunks[3][3] = {};
    bool nearbyChunkCached[3][3] = {};
#endif

    const int_t displayProbes = PocketOptimizations::enabled()
        ? PocketOptimizations::randomDisplayProbeCount(PLATFORM_RANDOM_DISPLAY_PROBES)
        : PLATFORM_RANDOM_DISPLAY_PROBES;
    for (int l = 0; l < displayProbes; l++)
    {
        int randX = rand.nextIntOffset(x, RANGE);
        int randY = rand.nextIntOffset(y, RANGE);
        int randZ = rand.nextIntOffset(z, RANGE);
#if PLATFORM_CACHE_RANDOM_DISPLAY_CHUNKS
        int blockId = 0;
        if (randX >= -30000000 && randZ >= -30000000 && randX < 30000000 && randZ < 30000000 &&
            randY >= 0 && randY < WorldHeight::HEIGHT)
        {
            const int_t chunkX = JavaArithmetic::intShr(randX, 4);
            const int_t chunkZ = JavaArithmetic::intShr(randZ, 4);
            const int_t cacheX = JavaArithmetic::intSub(chunkX, centerChunkX) + 1;
            const int_t cacheZ = JavaArithmetic::intSub(chunkZ, centerChunkZ) + 1;

            if (static_cast<uint_t>(cacheX) < 3u && static_cast<uint_t>(cacheZ) < 3u)
            {
                if (!nearbyChunkCached[cacheX][cacheZ])
                {
                    nearbyChunks[cacheX][cacheZ] = getChunkFromChunkCoords(chunkX, chunkZ);
                    nearbyChunkCached[cacheX][cacheZ] = true;
                }

                blockId = nearbyChunks[cacheX][cacheZ]->getBlockID(randX & 0xf, randY, randZ & 0xf);
            }
            else
            {
                blockId = getBlockId(randX, randY, randZ);
            }
        }
#else
        int blockId = getBlockId(randX, randY, randZ);
#endif

        if (blockId == 0 && rand.nextInt(8) > randY && worldProvider->getWorldHasNoSky())
        {
            const float_t particleX = rand.nextFloat();
            const float_t particleY = rand.nextFloat();
            const float_t particleZ = rand.nextFloat();
#if PLATFORM_XBOX
            // Void particles near bedrock: one in eight on the Xbox (each is a
            // live entity to tick and draw). A plain counter, so the world's
            // random sequence is the same as before.
            static unsigned voidParticleCounter = 0;
            if ((++voidParticleCounter & 7) != 0)
                continue;
#endif
            spawnParticle("depthsuspend",
                static_cast<double>(static_cast<float_t>(randX) + particleX),
                static_cast<double>(static_cast<float_t>(randY) + particleY),
                static_cast<double>(static_cast<float_t>(randZ) + particleZ),
                0.0, 0.0, 0.0);
        }
        else if (blockId > 0)
        {
            Block::blocksList[blockId]->randomDisplayTick(this, randX, randY, randZ, random);
        }
    }
#endif
}

std::vector<Entity*> &World::getEntitiesWithinAABBExcludingEntity(Entity* entity, AxisAlignedBB* aabb)
{
    entitiesWithinAABBExcludingEntity.clear();
    
    int minChunkX = MathHelper::floor_double((aabb->minX - 2.0) / 16.0);
    int maxChunkX = MathHelper::floor_double((aabb->maxX + 2.0) / 16.0);
    int minChunkZ = MathHelper::floor_double((aabb->minZ - 2.0) / 16.0);
    int maxChunkZ = MathHelper::floor_double((aabb->maxZ + 2.0) / 16.0);
    
    for (int cx = minChunkX; cx <= maxChunkX; cx++)
    {
        for (int cz = minChunkZ; cz <= maxChunkZ; cz++)
        {
            Chunk *chunk = getChunkIfExists(cx, cz);
            if (chunk != nullptr)
                chunk->getEntitiesWithinAABBForEntity(entity, aabb, entitiesWithinAABBExcludingEntity);
        }
    }
    
    return entitiesWithinAABBExcludingEntity;
}

std::vector<Entity*> World::getEntitiesWithinAABB(const std::type_info& classType, AxisAlignedBB* aabb)
{
    std::vector<Entity *> result;

    int minChunkX = MathHelper::floor_double((aabb->minX - 2.0) / 16.0);
    int maxChunkX = MathHelper::floor_double((aabb->maxX + 2.0) / 16.0);
    int minChunkZ = MathHelper::floor_double((aabb->minZ - 2.0) / 16.0);
    int maxChunkZ = MathHelper::floor_double((aabb->maxZ + 2.0) / 16.0);

    for (int cx = minChunkX; cx <= maxChunkX; cx++)
    {
        for (int cz = minChunkZ; cz <= maxChunkZ; cz++)
        {
            Chunk *chunk = getChunkIfExists(cx, cz);
            if (chunk != nullptr)
                chunk->getEntitiesOfTypeWithinAAAB(classType, aabb, result);
        }
    }

    return result;
}

Entity *World::findNearestEntityWithinAABB(const std::type_info &classType, AxisAlignedBB *aabb, Entity *excludingEntity)
{
    if (aabb == nullptr || excludingEntity == nullptr)
        return nullptr;

    const std::vector<Entity *> &entities = getEntitiesWithinAABB(classType, aabb);
    Entity *nearest = nullptr;
    double nearestDistanceSq = std::numeric_limits<double>::max();
    for (Entity *candidate : entities)
    {
        if (candidate == nullptr || candidate == excludingEntity || candidate->isDead)
            continue;
        double distanceSq = excludingEntity->getDistanceSqToEntity(candidate);
        if (distanceSq <= nearestDistanceSq)
        {
            nearest = candidate;
            nearestDistanceSq = distanceSq;
        }
    }
    return nearest;
}


Entity *World::getEntityByID(int_t entityId)
{
#if PLATFORM_PS2
	if (loadedEntityIdIndexGeneration != entityUntrackGeneration ||
	    loadedEntityIdIndexListSize != loadedEntityList.size())
	{
		rebuildLoadedEntityIdIndex();
	}

	if (!loadedEntityIdIndexOverflow)
	{
		std::size_t slot = (static_cast<std::uint32_t>(entityId) * 2654435761u) & LoadedEntityIdIndex::kMask;
		while (loadedEntityIdIndex.occupied[slot])
		{
			if (loadedEntityIdIndex.ids[slot] == entityId)
			{
				Entity *candidate = loadedEntityIdIndex.entities[slot];
				if (candidate != nullptr && candidate->entityId == entityId)
					return candidate;
			}
			slot = (slot + 1u) & LoadedEntityIdIndex::kMask;
		}
		if (multiplayerWorld)
		{
			for (EntityPlayer *player : playerEntities)
			{
				if (player != nullptr && player->entityId == entityId)
					return player;
			}
		}
		return nullptr;
	}
#endif

	for (Entity *entity : loadedEntityList)
	{
		if (entity != nullptr && entity->entityId == entityId)
			return entity;
	}
	return nullptr;
}

std::vector<Entity*> &World::getLoadedEntityList()
{
    return loadedEntityList;
}

int_t World::countEntities(EnumCreatureTypeTag tag)
{
	// Size alone is not a valid cache key: one mob can disappear while an
	// animal is added in the same tick, leaving the vector size unchanged but
	// the creature categories different. Explicitly invalidate on membership
	// changes so the Wii keeps the cheap cached counts without stale spawn caps.
	if (entityCountsDirty)
	{
		countedMonsters = 0;
		countedCreatures = 0;
		countedAmbientCreatures = 0;
		countedWaterCreatures = 0;
		for (Entity *entity : loadedEntityList)
		{
			// Vanilla counts EnumCreatureType.monster by IMob, not EntityMob:
			// slimes, magma cubes and ghasts are IMob without being EntityMob.
			// Counting only EntityMob left them uncapped -- 490 magma cubes in
			// a basalt delta (weight 100) on the Xbox, 07-12, 47-66 ms a tick.
			if (entity->isMob() || dynamic_cast<const IMob *>(entity) != nullptr) countedMonsters++;
			if (entity->isAnimal()) countedCreatures++;
			if (entity->isAmbientCreature()) countedAmbientCreatures++;
			if (entity->isWaterMob()) countedWaterCreatures++;
		}
		entityCountsDirty = false;
	}

	switch (tag)
	{
	case EnumCreatureTypeTag::monster_tag:
		return countedMonsters;
	case EnumCreatureTypeTag::creature_tag:
		return countedCreatures;
	case EnumCreatureTypeTag::ambient_tag:
		return countedAmbientCreatures;
	case EnumCreatureTypeTag::waterCreature_tag:
		return countedWaterCreatures;
	}
	return 0;
}

void World::addLoadedEntities(const std::vector<Entity*>& list)
{
    // Dedup (Java relied on GC; here a duplicate entry becomes a dangling pointer after
    // the entity is deleted+removed once by updateEntities -> crash in the render loop's
    // typeid(*entity)). Matches the existing guard in onEntityAdded around line 2985.
    for (size_t i = 0; i < list.size(); i++)
    {
        Entity* entity = list[i];
        if (std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) == loadedEntityList.end())
        {
            loadedEntityList.push_back(entity);
            entityCountsDirty = true;
        }
        trackLoadedEntityPointer(entity);
        obtainEntitySkin(entity);
    }
}

void World::unloadEntities(const std::vector<Entity*>& list)
{
    for (Entity *entity : list)
    {
        // A stale bucket entry may predate the authoritative cleanup in
        // destroyEntity(). Compare pointer values only before queueing an unload.
        if (std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) == loadedEntityList.end())
            continue;

        // A server chunk-unload only removes the local player from that chunk's
        // spatial index.  Minecraft still owns and uses the player as its camera;
        // queueing it with ordinary mobs would make updateEntities() destroy it.
        if (isActiveClientEntity(entity))
        {
            entity->addedToChunk = false;
            continue;
        }

#if PLATFORM_ENTITY_CHUNK_RETENTION
        if (!entity->isDead && entity->getChunkRetentionRadius() >= 0)
        {
            entity->addedToChunk = false;
            continue;
        }
#endif

        if (std::find(unloadedEntityList.begin(), unloadedEntityList.end(), entity) == unloadedEntityList.end())
            unloadedEntityList.push_back(entity);
    }
}

void World::unloadAllChunks()
{
    while (chunkProvider->unload100OldestChunks());
}


bool World::canMineBlock(EntityPlayer *, int_t, int_t, int_t)
{
    return true;
}

bool World::extinguishFire(EntityPlayer *player, int_t x, int_t y, int_t z, int_t side)
{
    if (side == 0) --y;
    if (side == 1) ++y;
    if (side == 2) --z;
    if (side == 3) ++z;
    if (side == 4) --x;
    if (side == 5) ++x;
    if (Block::fire != nullptr && getBlockId(x, y, z) == Block::fire->blockID)
    {
        playAuxSFXAtEntity(player, 1004, x, y, z, 0);
        setBlockWithNotify(x, y, z, 0);
        return true;
    }
    return false;
}

bool World::canBlockBePlacedAt(int blockId, int x, int y, int z, bool flag, int side)
{
    int existingBlockId = getBlockId(x, y, z);
    Block* existingBlock = Block::blocksList[existingBlockId];
    Block* newBlock = Block::blocksList[blockId];
    AxisAlignedBB* aabb = newBlock->getCollisionBoundingBoxFromPool(this, x, y, z);
    
    if (flag)
    {
        aabb = nullptr;
    }
    
    if (aabb != nullptr && !checkIfAABBIsClear(aabb))
    {
        return false;
    }
    
    if (existingBlock == Block::waterMoving || existingBlock == Block::waterStill || 
        existingBlock == Block::lavaMoving || existingBlock == Block::lavaStill || 
        existingBlock == Block::fire || existingBlock == Block::snow)
    {
        existingBlock = nullptr;
    }
    
    return blockId > 0 && existingBlock == nullptr && newBlock->canPlaceBlockOnSide(this, x, y, z, side);
}

bool World::func_48457_a(EntityPlayer *player, int_t x, int_t y, int_t z, int_t side)
{
    return extinguishFire(player, x, y, z, side);
}

Entity *World::func_4085_a(const std::type_info &)
{
    return nullptr;
}

Entity *World::getSkyBlockType(const std::type_info &classType)
{
    return func_4085_a(classType);
}

Pathfinder *World::getReusablePathfinder(IBlockAccess *blockAccess, bool openDoors, bool breakDoors,
                                         bool avoidWater, bool canSwim)
{
    if (pathfinderCache == nullptr)
        pathfinderCache = new Pathfinder(blockAccess, openDoors, breakDoors, avoidWater, canSwim);
    else
        pathfinderCache->reset(blockAccess, openDoors, breakDoors, avoidWater, canSwim);
    return pathfinderCache;
}

PathEntity* World::getPathToEntity(Entity* entity, Entity* target, float maxRange)
{
    return getPathToEntity(entity, target, maxRange, true, false, false, false);
}

PathEntity* World::getPathToEntity(Entity* entity, Entity* target, float maxRange, bool openDoors, bool breakDoors, bool avoidWater, bool canSwim)
{
#if PLATFORM_BOUNDED_PATHFIND
    // Round-robin: only a few mobs may run a full A* search per tick. Mobs that
    // miss their turn keep their previous path (or none) and retry next tick.
    if (s_pathfindBudgetThisTick <= 0)
        return nullptr;
    s_pathfindBudgetThisTick--;
#endif
    int startX = MathHelper::floor_double(entity->posX);
    int startY = MathHelper::floor_double(entity->posY + 1.0);
    int startZ = MathHelper::floor_double(entity->posZ);
    int range = (int)(maxRange + 16.0f);
    int minX = startX - range;
    int minY = startY - range;
    int minZ = startZ - range;
    int maxX = startX + range;
    int maxY = startY + range;
    int maxZ = startZ + range;
    
    ChunkCache chunkCache(this, minX, minY, minZ, maxX, maxY, maxZ);
#if PLATFORM_REUSE_PATHFINDER
    return getReusablePathfinder(&chunkCache, openDoors, breakDoors, avoidWater, canSwim)
        ->createEntityPathTo(entity, target, maxRange);
#else
    Pathfinder pathfinder(&chunkCache, openDoors, breakDoors, avoidWater, canSwim);
    return pathfinder.createEntityPathTo(entity, target, maxRange);
#endif
}

PathEntity *World::getPathEntityToEntity(Entity *entity, Entity *target, float maxRange,
                                         bool openDoors, bool breakDoors, bool avoidWater, bool canSwim)
{
    return getPathToEntity(entity, target, maxRange, openDoors, breakDoors, avoidWater, canSwim);
}

PathEntity* World::getEntityPathToXYZ(Entity* entity, int x, int y, int z, float maxRange)
{
    return getEntityPathToXYZ(entity, x, y, z, maxRange, true, false, false, false);
}

PathEntity* World::getEntityPathToXYZ(Entity* entity, int x, int y, int z, float maxRange, bool openDoors, bool breakDoors, bool avoidWater, bool canSwim)
{
#if PLATFORM_BOUNDED_PATHFIND
    if (s_pathfindBudgetThisTick <= 0)
        return nullptr;
    s_pathfindBudgetThisTick--;
#endif
    int startX = MathHelper::floor_double(entity->posX);
    int startY = MathHelper::floor_double(entity->posY);
    int startZ = MathHelper::floor_double(entity->posZ);
    int range = (int)(maxRange + 8.0f);
    int minX = startX - range;
    int minY = startY - range;
    int minZ = startZ - range;
    int maxX = startX + range;
    int maxY = startY + range;
    int maxZ = startZ + range;
    
    ChunkCache chunkCache(this, minX, minY, minZ, maxX, maxY, maxZ);
#if PLATFORM_REUSE_PATHFINDER
    return getReusablePathfinder(&chunkCache, openDoors, breakDoors, avoidWater, canSwim)
        ->createEntityPathTo(entity, x, y, z, maxRange);
#else
    Pathfinder pathfinder(&chunkCache, openDoors, breakDoors, avoidWater, canSwim);
    return pathfinder.createEntityPathTo(entity, x, y, z, maxRange);
#endif
}

int_t World::isBlockProvidingPowerTo(int x, int y, int z, int side)
{
    int blockId = getBlockId(x, y, z);
    if (blockId == 0)
    {
        return 0;
    }
    
    return Block::blocksList[blockId]->isProvidingStrongPower(this, x, y, z, side);
}

int_t World::getBlockPowerInput(int x, int y, int z)
{
    int_t power = 0;
    power = std::max(power, isBlockProvidingPowerTo(x, y - 1, z, 0));
    if (power >= 15) return power;
    power = std::max(power, isBlockProvidingPowerTo(x, y + 1, z, 1));
    if (power >= 15) return power;
    power = std::max(power, isBlockProvidingPowerTo(x, y, z - 1, 2));
    if (power >= 15) return power;
    power = std::max(power, isBlockProvidingPowerTo(x, y, z + 1, 3));
    if (power >= 15) return power;
    power = std::max(power, isBlockProvidingPowerTo(x - 1, y, z, 4));
    if (power >= 15) return power;
    power = std::max(power, isBlockProvidingPowerTo(x + 1, y, z, 5));
    return power;
}

bool World::isBlockGettingPowered(int x, int y, int z)
{
    return getBlockPowerInput(x, y, z) > 0;
}

int_t World::getIndirectPowerLevelTo(int x, int y, int z, int side)
{
    if (Block::isNormalCube(getBlockId(x, y, z)))
    {
        return getBlockPowerInput(x, y, z);
    }
    
    int blockId = getBlockId(x, y, z);
    if (blockId == 0)
    {
        return 0;
    }
    
    return Block::blocksList[blockId]->isProvidingWeakPower(this, x, y, z, side);
}

bool World::getIndirectPowerOutput(int x, int y, int z, int side)
{
    return getIndirectPowerLevelTo(x, y, z, side) > 0;
}

bool World::isBlockIndirectlyProvidingPowerTo(int x, int y, int z, int side)
{
    return getIndirectPowerLevelTo(x, y, z, side) > 0;
}

bool World::isBlockIndirectlyGettingPowered(int x, int y, int z)
{
    if (getIndirectPowerLevelTo(x, y - 1, z, 0) > 0) return true;
    if (getIndirectPowerLevelTo(x, y + 1, z, 1) > 0) return true;
    if (getIndirectPowerLevelTo(x, y, z - 1, 2) > 0) return true;
    if (getIndirectPowerLevelTo(x, y, z + 1, 3) > 0) return true;
    if (getIndirectPowerLevelTo(x - 1, y, z, 4) > 0) return true;
    return getIndirectPowerLevelTo(x + 1, y, z, 5) > 0;
}

int_t World::getStrongestIndirectPower(int x, int y, int z)
{
    int_t maxPower = 0;
    static const int offsetsX[6] = {0, 0, 0, 0, -1, 1};
    static const int offsetsY[6] = {-1, 1, 0, 0, 0, 0};
    static const int offsetsZ[6] = {0, 0, -1, 1, 0, 0};
    for (int side = 0; side < 6; ++side)
    {
        int_t power = getIndirectPowerLevelTo(x + offsetsX[side], y + offsetsY[side], z + offsetsZ[side], side);
        if (power >= 15) return 15;
        if (power > maxPower) maxPower = power;
    }
    return maxPower;
}

EntityPlayer* World::getClosestPlayerToEntity(Entity* entity, double maxDistance)
{
    return getClosestPlayer(entity->posX, entity->posY, entity->posZ, maxDistance);
}

EntityPlayer* World::getClosestVulnerablePlayerToEntity(Entity *entity, double maxDistance)
{
    return entity != nullptr ? getClosestVulnerablePlayer(entity->posX, entity->posY, entity->posZ, maxDistance) : nullptr;
}

EntityPlayer *World::getClosestVulnerablePlayer(double x, double y, double z, double maxDistance)
{
    double closestDist = -1.0;
    EntityPlayer *closestPlayer = nullptr;
    for (EntityPlayer *player : playerEntities)
    {
        // Java 1.5.2 World.java:2505-2523: skip dead/invulnerable players and
        // scale detection radius by sneaking (0.8) and invisibility (0.7 * max(0.1, armorRatio)).
        if (player == nullptr || player->capabilities.disableDamage || !player->isEntityAlive())
            continue;

        const double distSq = player->getDistanceSq(x, y, z);
        double effectiveMax = maxDistance;
        if (player->isSneaking())
            effectiveMax = maxDistance * 0.8;
        if (player->isInvisible())
        {
            // Java 1.5.2 EntityPlayer.java:693 (func_82243_bO): fraction of 4 armor slots worn.
            int_t wornPieces = 0;
            if (player->inventory != nullptr)
            {
                for (int_t slot = 0; slot < 4; ++slot)
                {
                    if (player->inventory->armorInventory[slot] != nullptr)
                        ++wornPieces;
                }
            }
            float armorVis = static_cast<float>(wornPieces) / 4.0f;
            if (armorVis < 0.1f)
                armorVis = 0.1f;
            effectiveMax *= static_cast<double>(0.7f * armorVis);
        }

        if ((maxDistance < 0.0 || distSq < effectiveMax * effectiveMax) &&
            (closestDist < 0.0 || distSq < closestDist))
        {
            closestDist = distSq;
            closestPlayer = player;
        }
    }
    return closestPlayer;
}

EntityPlayer* World::getClosestPlayer(double x, double y, double z, double maxDistance)
{
#if PLATFORM_SINGLE_LOCAL_PLAYER
    // Single-player-only profiles can avoid the generic player vector scan. The common entity-AI path therefore has
    // exactly one local player, so avoid the generic vector scan and keep the
    // local distance arithmetic on the hardware float FPU.
    if (playerEntities.size() == 1)
    {
        EntityPlayer *player = playerEntities[0];
#if PLATFORM_FLOAT_ENTITY_AI_MATH
        const float dx = (float)(player->posX - x);
        const float dy = (float)(player->posY - y);
        const float dz = (float)(player->posZ - z);
        const float distSq = dx * dx + dy * dy + dz * dz;
        const float maxDistanceFloat = (float)maxDistance;
        if (maxDistance < 0.0 || distSq < maxDistanceFloat * maxDistanceFloat)
        {
            return player;
        }
#else
        const double distSq = player->getDistanceSq(x, y, z);
        if (maxDistance < 0.0 || distSq < maxDistance * maxDistance)
        {
            return player;
        }
#endif
        return nullptr;
    }
#endif

    double closestDist = -1.0;
    EntityPlayer* closestPlayer = nullptr;
    
    for (size_t i = 0; i < playerEntities.size(); i++)
    {
        EntityPlayer* player = playerEntities[i];
        double distSq = player->getDistanceSq(x, y, z);
        
        if ((maxDistance < 0.0 || distSq < maxDistance * maxDistance) && 
            (closestDist == -1.0 || distSq < closestDist))
        {
            closestDist = distSq;
            closestPlayer = player;
        }
    }
    
    return closestPlayer;
}

EntityPlayer *World::func_48456_a(double x, double z, double maxDistance)
{
    double closestDist = -1.0;
    EntityPlayer *closest = nullptr;
    for (EntityPlayer *player : playerEntities)
    {
        if (player == nullptr)
            continue;
        const double distSq = player->getDistanceSq(x, player->posY, z);
        if ((maxDistance < 0.0 || distSq < maxDistance * maxDistance) &&
            (closestDist < 0.0 || distSq < closestDist))
        {
            closestDist = distSq;
            closest = player;
        }
    }
    return closest;
}


EntityPlayer* World::getPlayerEntityByName(const jstring& name)
{
    for (size_t i = 0; i < playerEntities.size(); i++)
    {
        if (name == playerEntities[i]->username)
        {
            return playerEntities[i];
        }
    }
    
    return nullptr;
}

void World::setChunkData(int x, int y, int z, int width, int height, int depth, const std::vector<byte_t> &data)
{
    int chunkX = JavaArithmetic::intShr(x, 4);
    int chunkZ = JavaArithmetic::intShr(z, 4);
    int endChunkX = JavaArithmetic::intShr((x + width) - 1, 4);
    int endChunkZ = JavaArithmetic::intShr((z + depth) - 1, 4);
    int offset = 0;
    int minY = y;
    int maxY = y + height;
    
    if (minY < 0)
    {
        minY = 0;
    }
    if (maxY > WorldHeight::HEIGHT)
    {
        maxY = WorldHeight::HEIGHT;
    }
    
    for (int cx = chunkX; cx <= endChunkX; cx++)
    {
        int localMinX = x - cx * 16;
        int localMaxX = (x + width) - cx * 16;
        
        if (localMinX < 0)
        {
            localMinX = 0;
        }
        if (localMaxX > 16)
        {
            localMaxX = 16;
        }
        
        for (int cz = chunkZ; cz <= endChunkZ; cz++)
        {
            int localMinZ = z - cz * 16;
            int localMaxZ = (z + depth) - cz * 16;
            
            if (localMinZ < 0)
            {
                localMinZ = 0;
            }
            if (localMaxZ > 16)
            {
                localMaxZ = 16;
            }
            
            offset = getChunkFromChunkCoords(cx, cz)->setChunkData(const_cast<byte_t *>(data.data()), localMinX, minY, localMinZ, 
                                                                     localMaxX, maxY, localMaxZ, offset);
            markBlocksDirty(cx * 16 + localMinX, minY, cz * 16 + localMinZ,
                           cx * 16 + localMaxX, maxY, cz * 16 + localMaxZ);
        }
    }
}

void World::sendQuittingDisconnectingPacket()
{
}

void World::checkSessionLock()
{
    saveHandler->checkSessionLock();
}

void World::func_82738_a(long_t time)
{
    worldInfo->incrementTotalWorldTime(time);
}

long_t World::getTotalWorldTime()
{
    return worldInfo->getWorldTotalTime();
}

long_t World::getWorldTotalTime()
{
    return worldInfo->getWorldTotalTime();
}

void World::setWorldTime(long_t time)
{
    worldInfo->setWorldTime(time);
}

long_t World::getSeed() const
{
    return worldInfo != nullptr ? worldInfo->getSeed() : 0LL;
}

long_t World::getRandomSeed()
{
    return worldInfo->getRandomSeed();
}

Random &World::setRandomSeed(int_t x, int_t z, int_t salt)
{
    const ulong_t seedBits =
        static_cast<ulong_t>(static_cast<long_t>(x)) * UINT64_C(341873128712) +
        static_cast<ulong_t>(static_cast<long_t>(z)) * UINT64_C(132897987541) +
        static_cast<ulong_t>(getRandomSeed()) +
        static_cast<ulong_t>(static_cast<long_t>(salt));
    rand.setSeed(JavaArithmetic::longFromBits(seedBits));
    return rand;
}

long_t World::getWorldTime()
{
    return worldInfo->getWorldTime();
}

ChunkCoordinates World::getSpawnPoint()
{
    // Same Java copy semantics without forcing every C++ caller to own a heap object.
    return ChunkCoordinates(worldInfo->getSpawnX(), worldInfo->getSpawnY(), worldInfo->getSpawnZ());
}

void World::setSpawnPoint(ChunkCoordinates* coordinates)
{
    worldInfo->setSpawn(coordinates->x, coordinates->y, coordinates->z);
}

void World::joinEntityInSurroundings(Entity* entity)
{
    int chunkX = MathHelper::floor_double(entity->posX / 16.0);
    int chunkZ = MathHelper::floor_double(entity->posZ / 16.0);
    // Vanilla's 5x5. This used to be PLATFORM_CHUNK_CACHE_RADIUS under the
    // console profile, which happened to be 2 on the PS2 and so changed nothing;
    // on a platform with a larger cache it would have GROWN the swept area past
    // vanilla, which is the opposite of what a memory budget wants. The radius is
    // vanilla everywhere now and the guard below is what does the actual work.
    const int RANGE = 2;

    for (int x = chunkX - RANGE; x <= chunkX + RANGE; x++)
    {
        for (int z = chunkZ - RANGE; z <= chunkZ + RANGE; z++)
        {
#if PLATFORM_BOUNDED_WORLD
            // Do not force-generate the whole 5x5 area here (it stalls for seconds
            // in new terrain). Touch only resident chunks; the mesher and on-demand
            // physics generate what is actually needed, spread across frames.
            if (!chunkProvider->chunkExists(x, z))
                continue;
#endif
            getChunkFromChunkCoords(x, z);
        }
    }
    
    auto it = std::find(loadedEntityList.begin(), loadedEntityList.end(), entity);
    if (it == loadedEntityList.end())
    {
        loadedEntityList.push_back(entity);
        trackLoadedEntityPointer(entity);
        entityCountsDirty = true;
    }
}

bool World::loadTexture(EntityPlayer* player, int x, int y, int z)
{
    return true;
}

void World::setEntityState(Entity* entity, byte_t byte0) // func_9425_a
{
    // Java's client half of the entity event. Here hurt/death (2, 3), the golem swing (4) and the
    // TNT cart fuse (10) already ran where they were sent: replaying them doubles them or recurses.
    if (entity == nullptr) return;
    switch (byte0)
    {
        case 6: case 7: case 8: case 11: case 12: case 13: case 14: case 15: case 16: case 17:
            entity->handleHealthUpdate(byte0);
            break;
        case 10:
            if (dynamic_cast<EntitySheep*>(entity) != nullptr) entity->handleHealthUpdate(byte0);
            break;
        default:
            break;
    }
}

void World::updateEntityList()
{
    for (auto it = unloadedEntityList.begin(); it != unloadedEntityList.end();)
    {
        Entity* entity = *it;
        auto findIt = std::find(loadedEntityList.begin(), loadedEntityList.end(), entity);
        if (findIt != loadedEntityList.end())
        {
            loadedEntityList.erase(findIt);
            untrackLoadedEntityPointer(entity);
            entityCountsDirty = true;
        }
        ++it;
    }
    
    for (size_t i = 0; i < unloadedEntityList.size(); i++)
    {
        Entity* entity = unloadedEntityList[i];
        int chunkX = entity->chunkCoordX;
        int chunkZ = entity->chunkCoordZ;
        
        if (entity->addedToChunk)
        {
            Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
            if (chunk != nullptr)
                chunk->removeEntity(entity);
        }
    }
    
    for (size_t j = 0; j < unloadedEntityList.size(); j++)
    {
        releaseEntitySkin(unloadedEntityList[j]);
    }
    
    unloadedEntityList.clear();
    
    for (size_t k = 0; k < loadedEntityList.size(); k++)
    {
        Entity* entity = loadedEntityList[k];
        
        if (entity->ridingEntity != nullptr)
        {
            // isRiddenBy also counts the modern boat's second seat (buzon 225).
            if (!entity->ridingEntity->isDead && entity->ridingEntity->isRiddenBy(entity))
            {
                continue;
            }
            
            entity->ridingEntity->detachRider(entity);
            entity->ridingEntity = nullptr;
        }
        
        if (entity->isDead)
        {
            int chunkX = entity->chunkCoordX;
            int chunkZ = entity->chunkCoordZ;
            
            if (entity->addedToChunk)
            {
                Chunk *chunk = getChunkIfExists(chunkX, chunkZ);
                if (chunk != nullptr)
                    chunk->removeEntity(entity);
            }
            
            loadedEntityList.erase(loadedEntityList.begin() + static_cast<std::ptrdiff_t>(k));
            untrackLoadedEntityPointer(entity);
            entityCountsDirty = true;
            k--;
            releaseEntitySkin(entity);
        }
    }
}

IChunkProvider* World::getIChunkProvider()
{
    return chunkProvider;
}

void World::playNoteAt(int x, int y, int z, int instrument, int pitch)
{
    int blockId = getBlockId(x, y, z);
    if (blockId > 0)
    {
        Block::blocksList[blockId]->powerBlock(this, x, y, z, instrument, pitch);
    }
}

ISaveHandler *World::getSaveHandler() const
{
    return saveHandler;
}

WorldInfo* World::getWorldInfo()
{
    return worldInfo;
}

bool World::isLimitedWorld() const
{
    return worldInfo != nullptr && worldInfo->isLimitedWorld();
}

bool World::isIslandWorld() const
{
    return worldInfo != nullptr && worldInfo->getWorldSizeType() == 1;
}


void World::updateAllPlayersSleepingFlag()
{
    allPlayersSleeping = !playerEntities.empty();
    
    for (auto it = playerEntities.begin(); it != playerEntities.end(); ++it)
    {
        EntityPlayer* player = *it;
        if (!player->isPlayerSleeping())
        {
            allPlayersSleeping = false;
            break;
        }
    }
}

void World::wakeUpAllPlayers()
{
    allPlayersSleeping = false;
    
    for (auto it = playerEntities.begin(); it != playerEntities.end(); ++it)
    {
        EntityPlayer* player = *it;
        if (player->isPlayerSleeping())
        {
            player->wakeUpPlayer(false, false, true);
        }
    }
    
    stopPrecipitation();
}

bool World::isAllPlayersFullyAsleep()
{
    if (allPlayersSleeping && !multiplayerWorld)
    {
        for (auto it = playerEntities.begin(); it != playerEntities.end(); ++it)
        {
            EntityPlayer* player = *it;
            if (!player->isPlayerFullyAsleep())
            {
                return false;
            }
        }
        
        return true;
    }
    
    return false;
}

float World::getThunderStrengthInterpolated(float partialTicks)
{
    return (prevThunderingStrength + (thunderingStrength - prevThunderingStrength) * partialTicks) * getRainStrengthInterpolated(partialTicks);
}

float World::getRainStrengthInterpolated(float partialTicks)
{
    return prevRainingStrength + (rainingStrength - prevRainingStrength) * partialTicks;
}

float World::getRainStrength(float f)
{
    return getRainStrengthInterpolated(f);
}

float World::getThunderStrength(float f)
{
    return getThunderStrengthInterpolated(f);
}

float World::getWeightedThunderStrength(float partialTicks)
{
    return getThunderStrengthInterpolated(partialTicks);
}


void World::setRainStrength(float strength)
{
    prevRainingStrength = strength;
    rainingStrength = strength;
}

bool World::isThundering()
{
    return (double)getThunderStrengthInterpolated(1.0f) > 0.9;
}

bool World::isRaining()
{
    return (double)getRainStrengthInterpolated(1.0f) > 0.2;
}

bool World::canLightningStrikeAt(int x, int y, int z)
{
    if (!isRaining())
        return false;
    if (!canBlockSeeTheSky(x, y, z))
        return false;
    if (getPrecipitationHeight(x, z) > y)
        return false;

    BiomeGenBase *biome = getBiomeGenForCoords(x, z);
    return biome != nullptr && !biome->getEnableSnow() && biome->canSpawnLightningBolt();
}

bool World::canBlockBeRainedOn(int x, int y, int z)
{
    return canLightningStrikeAt(x, y, z);
}

bool World::isBlockHighHumidity(int_t x, int_t, int_t z)
{
    BiomeGenBase *biome = getBiomeGenForCoords(x, z);
    return biome != nullptr && biome->isHighHumidity();
}

double World::getSeaLevel() const
{
    return worldInfo != nullptr && worldInfo->getTerrainType() == WorldType::FLAT ? 0.0 : 63.0;
}


void World::setItemData(const jstring& key, MapDataBase* mapData)
{
    mapStorage->setData(key, mapData);
}

MapDataBase* World::loadItemData(const std::type_info& classType, const jstring& key)
{
    return mapStorage->loadData(classType, key);
}

MapDataBase* World::loadItemData(const jstring& key, MapDataFactory factory)
{
    return mapStorage->loadData(key, factory);
}

int World::getUniqueDataId(const jstring& key)
{
    return mapStorage->getUniqueDataId(key);
}

void World::playAuxSFX(int type, int x, int y, int z, int data)
{
    playAuxSFXAtEntity(nullptr, type, x, y, z, data);
}

void World::playAuxSFXAtEntity(EntityPlayer* player, int type, int x, int y, int z, int data)
{
    for (size_t i = 0; i < worldAccesses.size(); i++)
    {
        worldAccesses[i]->playAuxSFX(player, type, x, y, z, data);
    }
}
bool World::isSafeToSave(int_t counter)
{
    // Java func_650_a: this is not only a boolean check; it performs
    // incremental chunk saving while the pause menu shows "Saving level...".
#if PLATFORM_XBOX
    // The menu calls this every frame. saveAllChunks() built the NBT of four
    // chunks (10-19 ms each on the console) plus the structure data in every
    // one of them, so opening the pause gave 7-17 frames in a row of 50-120 ms
    // (console log 26-12). Same chunks in the same order, one every few frames;
    // "Saving level.." stays up until none is left. Save & Quit does not go
    // through here: it still writes everything that is dirty.
    // Finding nothing dirty does not end it: with the pause open the worker
    // still delivers chunks, and decorating one also changes neighbours that
    // were already saved. Stopping there lost those blocks in a power cut.
    if (ChunkProvider *provider = dynamic_cast<ChunkProvider *>(chunkProvider))
    {
        constexpr int_t kFramesPerChunk = 3;
        if (counter == 0)
        {
            pauseSaveFinished = false;
            if (!provider->canSave())
            {
                pauseSaveFinished = true;
                return true;
            }
#if XBOX_ASYNC_CHUNK_IO
            // As the autosave: level.dat is compressed and written on the file
            // IO thread, and any later synchronous save waits for it.
            SaveHandler::asyncLevelWrites = true;
#endif
            saveLevel();
#if XBOX_ASYNC_CHUNK_IO
            SaveHandler::asyncLevelWrites = false;
#endif
            // No chunk in this frame, which already paid for level.dat.
        }
        else if (counter % kFramesPerChunk == 0)
        {
            pauseSaveFinished = provider->saveSomeChunks(1, true) == 0;
        }
        return pauseSaveFinished;
    }
#endif
    return saveAllChunks(counter);
}

void World::isTrapdoorOpen(int_t i, int_t j, int_t k, int_t l, int_t i1)
{
    playAuxSFXAtEntity(nullptr, i, j, k, l, i1);
}

void World::getTrapdoorFacing(EntityPlayer *entityplayer, int_t i, int_t j, int_t k, int_t l, int_t i1)
{
    playAuxSFXAtEntity(entityplayer, i, j, k, l, i1);
}


int_t World::getHeight()
{
    return WorldHeight::HEIGHT;
}

bool World::func_48452_a()
{
    return false;
}
bool World::doesBlockHaveSolidTopSurface(int_t x, int_t y, int_t z)
{
	const int_t id = getBlockId(x, y, z);
	Block *block = (id > 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
	return isBlockTopFacingSurfaceSolid(block, getBlockMetadata(x, y, z));
}

bool World::isBlockTopFacingSurfaceSolid(Block *block, int_t metadata)
{
	if (block == nullptr || block->blockMaterial == nullptr)
		return false;
	if (block->blockMaterial->isOpaque() && block->renderAsNormalBlock())
		return true;
	if (dynamic_cast<BlockStairs *>(block) != nullptr)
		return (metadata & 4) == 4;
	if (dynamic_cast<BlockHalfSlab *>(block) != nullptr)
		return (metadata & 8) == 8;
	if (dynamic_cast<BlockHopper *>(block) != nullptr)
		return true;
	if (dynamic_cast<BlockSnow *>(block) != nullptr)
		return (metadata & 7) == 7;
	return false;
}

void World::createBonusChest()
{
	static const WeightedRandomChestContent bonusChestContent[] = {
		WeightedRandomChestContent(Item::stick != nullptr ? Item::stick->itemID : 280, 0, 1, 3, 10),
		WeightedRandomChestContent(Block::planks != nullptr ? Block::planks->blockID : 5, 0, 1, 3, 10),
		WeightedRandomChestContent(Block::wood != nullptr ? Block::wood->blockID : 17, 0, 1, 3, 10),
		WeightedRandomChestContent(Item::axeStone != nullptr ? Item::axeStone->itemID : 275, 0, 1, 1, 3),
		WeightedRandomChestContent(Item::axeWood != nullptr ? Item::axeWood->itemID : 271, 0, 1, 1, 5),
		WeightedRandomChestContent(Item::pickaxeStone != nullptr ? Item::pickaxeStone->itemID : 274, 0, 1, 1, 3),
		WeightedRandomChestContent(Item::pickaxeWood != nullptr ? Item::pickaxeWood->itemID : 270, 0, 1, 1, 5),
		WeightedRandomChestContent(Item::appleRed != nullptr ? Item::appleRed->itemID : 260, 0, 2, 3, 5),
		WeightedRandomChestContent(Item::bread != nullptr ? Item::bread->itemID : 297, 0, 2, 3, 3)
	};

	WorldGeneratorBonusChest bonusChestGen(bonusChestContent, sizeof(bonusChestContent) / sizeof(bonusChestContent[0]), 10);
	for (int_t attempt = 0; attempt < 10; ++attempt)
	{
		int_t chestX = worldInfo->getSpawnX() + rand.nextInt(6) - rand.nextInt(6);
		int_t chestZ = worldInfo->getSpawnZ() + rand.nextInt(6) - rand.nextInt(6);
		int_t chestY = getTopSolidOrLiquidBlock(chestX, chestZ) + 1;
		if (bonusChestGen.generate(this, rand, chestX, chestY, chestZ))
			break;
	}
}

PortalTransferQueue *World::getPortalTransferQueue(bool createIfMissing)
{
	if (multiplayerWorld || mapStorage == nullptr)
		return nullptr;
	if (!createIfMissing && portalQueueMissingOnDisk)
		return nullptr;

	PortalTransferQueue *queue = dynamic_cast<PortalTransferQueue *>(
		mapStorage->loadData(PortalTransferQueue::kStorageName, &PortalTransferQueue::create));
	if (queue == nullptr)
	{
		if (!createIfMissing)
		{
			portalQueueMissingOnDisk = true;
			return nullptr;
		}
		queue = new PortalTransferQueue(PortalTransferQueue::kStorageName);
		mapStorage->setData(PortalTransferQueue::kStorageName, queue);
	}
	portalQueueMissingOnDisk = false;
	return queue;
}

bool World::enqueueEntityForPortalTransfer(Entity *entity, int_t targetDimension)
{
	if (multiplayerWorld || entity == nullptr || entity->isDead || entity->isPlayer() || entity->hasParts())
		return false;

	std::unique_ptr<NBTTagCompound> nbt = std::make_unique<NBTTagCompound>();
	if (!entity->addEntityID(nbt.get()))
		return false;

	const int_t sourceDim = worldProvider != nullptr ? worldProvider->worldType : 0;
	double destX = entity->posX;
	double destZ = entity->posZ;
	if (sourceDim > -1 && targetDimension == -1)
	{
		destX *= 0.125;
		destZ *= 0.125;
	}
	else if (sourceDim == -1 && targetDimension > -1)
	{
		destX *= 8.0;
		destZ *= 8.0;
	}
	if (destX < -29999872.0) destX = -29999872.0;
	if (destX > 29999872.0) destX = 29999872.0;
	if (destZ < -29999872.0) destZ = -29999872.0;
	if (destZ > 29999872.0) destZ = 29999872.0;

	PortalTransferQueue *queue = getPortalTransferQueue(true);
	if (queue == nullptr)
		return false;

	const std::string entityId = nbt->getString("id");
	PendingPortalEntity entry;
	entry.targetDimension = targetDimension;
	entry.sourceDimension = sourceDim;
	entry.destX = destX;
	entry.destY = entity->posY;
	entry.destZ = destZ;
	entry.rotationYaw = entity->rotationYaw;
	entry.rotationPitch = entity->rotationPitch;
	entry.portalCooldown = entity->getPortalCooldown();
	entry.teleportDirection = entity->getTeleportDirection();
	entry.entityNbt = std::move(nbt);

	if (!queue->enqueue(std::move(entry)))
	{
		MC_LOG_WARN("portal", "queue full for dim %d (%u/%u), keeping %s in dim %d\n",
		            static_cast<int>(targetDimension),
		            static_cast<unsigned>(queue->countForDimension(targetDimension)),
		            static_cast<unsigned>(PortalTransferQueue::kMaxPendingPerDimension),
		            entityId.c_str(),
		            static_cast<int>(sourceDim));
		return false;
	}

	MC_LOG_INFO("portal", "queued %s dim %d->%d src=(%.1f,%.1f,%.1f) dst=(%.1f,%.1f,%.1f) pending=%u\n",
	            entityId.c_str(),
	            static_cast<int>(sourceDim), static_cast<int>(targetDimension),
	            entity->posX, entity->posY, entity->posZ,
	            destX, entity->posY, destZ,
	            static_cast<unsigned>(queue->countForDimension(targetDimension)));

	// Mark dead without touching loadedEntityList directly; updateEntities()
	// drains and frees dead entities cleanly at the end of the tick.
	entity->setEntityDead();
	return true;
}

void World::flushInPortalEntities(int_t targetDimension)
{
	if (multiplayerWorld)
		return;

	// Catch any non-player entity already inside a portal on the exact tick
	// the player transitions (e.g. following right behind the player).
	const std::vector<Entity *> snapshot = loadedEntityList;
	for (Entity *entity : snapshot)
	{
		if (entity == nullptr || entity->isDead || entity->isPlayer() ||
		    entity->ridingEntity != nullptr || entity->riddenByEntity != nullptr ||
		    entity->timeUntilPortal > 0 || !entity->isInPortal())
		{
			continue;
		}
		entity->timeUntilPortal = entity->getPortalCooldown();
		entity->travelToDimension(targetDimension);
	}
}

void World::transferPortalQueueTo(World *destinationWorld)
{
	if (destinationWorld == nullptr || mapStorage == nullptr || destinationWorld->mapStorage == nullptr)
		return;

	// WHY: Minecraft::usePortal constructs destinationWorld BEFORE calling
	// oldWorld->saveWorldIndirectly(). Moving the in-memory PortalTransferQueue
	// directly guarantees newly queued entities arrive immediately (and even
	// on read-only/nosave storage) without an extra disk round-trip.
	MapDataBase *taken = mapStorage->takeData(PortalTransferQueue::kStorageName);
	if (taken != nullptr)
	{
		destinationWorld->mapStorage->setData(PortalTransferQueue::kStorageName, taken);
		destinationWorld->portalQueueMissingOnDisk = false;
	}
	else
	{
		destinationWorld->portalQueueMissingOnDisk = portalQueueMissingOnDisk;
	}
}

int_t World::drainPendingPortalEntities(Teleporter *teleporter, int_t maxToSpawn, bool allowCreatePortal)
{
	if (multiplayerWorld || teleporter == nullptr || worldProvider == nullptr || maxToSpawn <= 0)
		return 0;

	PortalTransferQueue *queue = getPortalTransferQueue(false);
	if (queue == nullptr)
		return 0;

	const int_t currentDim = worldProvider->worldType;
	if (!queue->hasPendingForDimension(currentDim))
		return 0;

	int_t spawned = 0;
	auto &entries = queue->entries();
	for (auto it = entries.begin(); it != entries.end() && spawned < maxToSpawn; )
	{
		PendingPortalEntity &entry = *it;
		if (entry.targetDimension != currentDim)
		{
			++it;
			continue;
		}
		if (entry.entityNbt == nullptr)
		{
			it = entries.erase(it);
			queue->markDirty();
			continue;
		}

		const int_t destChunkX = JavaArithmetic::intShr(MathHelper::floor_double(entry.destX), 4);
		const int_t destChunkZ = JavaArithmetic::intShr(MathHelper::floor_double(entry.destZ), 4);
		bool areaNear = chunkExists(destChunkX, destChunkZ) &&
		                !isChunkPopulationPendingForRendering(destChunkX, destChunkZ);
		if (!areaNear)
		{
			// Also materialize when a player is within the 128-block portal
			// search radius (a Nether portal shifted by terrain/lava can sit
			// several chunks away from the exact scaled coordinate).
			for (EntityPlayer *player : playerEntities)
			{
				if (player == nullptr)
					continue;
				const double dx = player->posX - entry.destX;
				const double dz = player->posZ - entry.destZ;
				if (dx * dx + dz * dz <= 128.0 * 128.0)
				{
					areaNear = true;
					break;
				}
			}
		}
		if (!areaNear)
		{
			++it;
			continue;
		}

		const std::string entityId = entry.entityNbt->getString("id");
		Entity *entity = EntityList::createEntityFromNBT(entry.entityNbt.get(), this);
		if (entity == nullptr)
		{
			MC_LOG_WARN("portal", "discarding unknown queued entity '%s' for dim %d\n",
			            entityId.c_str(), static_cast<int>(currentDim));
			it = entries.erase(it);
			queue->markDirty();
			continue;
		}
		if (!ModManager::isEntityAllowed(entity))
		{
			MC_LOG_WARN("portal", "discarding disallowed mod entity '%s' for dim %d\n",
			            entityId.c_str(), static_cast<int>(currentDim));
			delete entity;
			it = entries.erase(it);
			queue->markDirty();
			continue;
		}

		entity->setLocationAndAngles(entry.destX, entry.destY, entry.destZ,
		                             entry.rotationYaw, entry.rotationPitch);
		entity->timeUntilPortal = entry.portalCooldown;
		entity->setTeleportDirection(entry.teleportDirection);

		if (!teleporter->placeQueuedEntityInPortal(this, entity, allowCreatePortal))
		{
			delete entity;
			++it;
			continue;
		}

		const int_t placedChunkX = JavaArithmetic::intShr(MathHelper::floor_double(entity->posX), 4);
		const int_t placedChunkZ = JavaArithmetic::intShr(MathHelper::floor_double(entity->posZ), 4);
		if (!chunkExists(placedChunkX, placedChunkZ) || !entityJoinedWorld(entity))
		{
			delete entity;
			++it;
			continue;
		}

		const int_t srcDim = entry.sourceDimension;
		const double spawnedX = entity->posX;
		const double spawnedY = entity->posY;
		const double spawnedZ = entity->posZ;
		it = entries.erase(it);
		queue->markDirty();
		++spawned;

		MC_LOG_INFO("portal", "spawned %s dim %d->%d at (%.1f,%.1f,%.1f) remaining=%u\n",
		            entityId.c_str(),
		            static_cast<int>(srcDim), static_cast<int>(currentDim),
		            spawnedX, spawnedY, spawnedZ,
		            static_cast<unsigned>(queue->countForDimension(currentDim)));
	}

	return spawned;
}

