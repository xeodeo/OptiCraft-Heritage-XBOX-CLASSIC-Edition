#include "WorldClient.h"
#include "platform/world/ViewDistancePolicy.h"
#include "WorldRenderer.h"
#include "pc/render/PcLegacyTerrainStaging.h"
#include "platform/Log.h"
#include "WorldSettings.h"
#include "WorldInfo.h"
#include "java/Arithmetic.h"

#include "Chunk.h"
#include "ChunkCoordinates.h"
#include "ChunkCoordIntPair.h"
#include "ChunkProviderClient.h"
#include "Entity.h"
#include "EntityArrow.h"
#include "EntityClientPlayerMP.h"
#include "EntityPlayer.h"
#include "TileEntity.h"
#include "TileEntitySign.h"
#include "TileEntitySkull.h"
#include "TileEntityMobSpawner.h"
#include "TileEntityCommandBlock.h"
#include "RenderGlobal.h"
#include "WorldProviderSurface.h"
#include "IWorldAccess.h"
#include "MCHash.h"
#include "Minecraft.h"
#include "NetClientHandler.h"
#include "Packet255KickDisconnect.h"
#include "SaveHandlerMP.h"
#include "WorldBlockPositionType.h"
#include "WorldInfo.h"
#include "WorldProvider.h"
#include "WorldHeight.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>
#include <zlib.h>
#include "platform/PlatformTuning.h"
#include "xbox/system/XboxWatchdog.h"

namespace
{
bool isActiveClientEntity(Entity *entity)
{
    Minecraft *minecraft = Minecraft::getMinecraft();
    return minecraft != nullptr &&
           (static_cast<void *>(minecraft->thePlayer) == static_cast<void *>(entity) ||
            static_cast<void *>(minecraft->renderViewEntity) == static_cast<void *>(entity));
}

long_t getChunkDistance(int_t chunkX, int_t chunkZ, int_t centerX, int_t centerZ)
{
    const long_t dx = std::abs(static_cast<long_t>(chunkX) - static_cast<long_t>(centerX));
    const long_t dz = std::abs(static_cast<long_t>(chunkZ) - static_cast<long_t>(centerZ));
    return std::max(dx, dz);
}

#if PLATFORM_MP_DEFERRED_CHUNKS
bool inflateDeferredChunkPacket(const std::vector<byte_t> &compressed, int_t primaryMask,
                                bool includeInitialize, std::vector<byte_t> &out)
{
    int_t sectionCount = 0;
    for (int_t section = 0; section < 16; ++section)
        sectionCount += (primaryMask >> section) & 1;

    const std::size_t outputSize = 12288u * static_cast<std::size_t>(sectionCount)
        + (includeInitialize ? 256u : 0u);
    if (compressed.empty() || outputSize == 0)
        return false;

    out.assign(outputSize, 0);
    uLongf actual = static_cast<uLongf>(out.size());
    if (uncompress(reinterpret_cast<Bytef *>(out.data()), &actual,
                   reinterpret_cast<const Bytef *>(compressed.data()),
                   static_cast<uLong>(compressed.size())) != Z_OK)
        return false;
    // Keep the worst-case size (zero tail), like Packet51MapChunk::ensureDecompressed.
    return true;
}
#endif
}


WorldClient::WorldClient(NetClientHandler *queue, long_t seed, int_t dimension)
	: World(new SaveHandlerMP(), "MpServer", WorldProvider::getProviderForDimension(dimension), seed),
	  sendQueue(queue), clientChunkProvider(nullptr), entityHash(new MCHash())
{
	ChunkCoordinates spawn(8, 64, 8); // stack: setSpawnPoint only copies x/y/z, the Java ptr was GC'd
	setSpawnPoint(&spawn);
	setMapStorage(queue->getMapStorage());

	// World's ctor already ran chunkProvider = getChunkProvider(), but a virtual
	// call from the base ctor dispatches to World::getChunkProvider (the
	// WorldClient vtable isn't active yet), so it built a plain ChunkProvider and
	// left clientChunkProvider null -> doPreChunk crashed. Redo it here, where the
	// override resolves correctly, and discard the base provider. (Base-ctor
	// virtual gotcha.)
	delete chunkProvider;
	chunkProvider = getChunkProvider();
#if PLATFORM_MP_DEFERRED_CHUNKS
	// Fix the bucket array at the configured ceiling. Growing and rehashing this
	// map in the middle of the initial Packet51 burst needlessly fragments the
	// small console heap.
	deferredChunks.reserve(PLATFORM_MP_MAX_DEFERRED_CHUNKS);
#endif
	deferredSignUpdates.reserve(32);
}

WorldClient::WorldClient(NetClientHandler *queue, const WorldSettings &settings, int_t dimension, int_t difficulty)
	: WorldClient(queue, settings.getSeed(), dimension)
{
	difficultySetting = difficulty;
	if (worldInfo != nullptr)
	{
		worldInfo->setTerrainType(settings.getTerrainType());
		// The provider copied worldInfo's terrain type in registerWorld, which the
		// base ctor ran while worldInfo still said DEFAULT (Java passes the
		// WorldSettings into World's ctor, so its provider sees FLAT straight away).
		// Left stale, a superflat server got the default void fog (Y*1/32, so at
		// Y=4 the fog colour is x0.016) and a horizon at 64: black sky at noon,
		// void particles, and clouds fading into black. Register again so the
		// provider (fog, horizon, sky blend, flat biome source) matches the server.
		if (worldProvider != nullptr && worldProvider->terrainType != worldInfo->getTerrainType())
		{
			delete worldProvider->worldChunkMgr;
			worldProvider->worldChunkMgr = nullptr;
			worldProvider->registerWorld(this);
		}
	}
}

WorldClient::~WorldClient()
{
	for (WorldBlockPositionType *change : pendingBlockChanges)
		delete change;

	// Network entities waiting for a chunk are intentionally detached from
	// World::loadedEntityList. Reattach their ownership before the base World
	// destructor builds its deduplicated delete set, otherwise a disconnect
	// while a chunk is absent would leak those allocations.
	for (Entity *entity : knownEntities.valuesInIterationOrder())
	{
		if (entity != nullptr &&
		    std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) == loadedEntityList.end())
		{
			loadedEntityList.push_back(entity);
			trackLoadedEntityPointer(entity);
		}
	}

	delete entityHash;
}

void WorldClient::setWorldTime(long_t time)
{
	// Servers with gamerule doDaylightCycle=false encode frozen time as negative dayTime.
	if (time < 0LL)
	{
		time = -time;
		getGameRules().setOrCreateGameRule("doDaylightCycle", "false");
	}
	else
	{
		getGameRules().setOrCreateGameRule("doDaylightCycle", "true");
	}
	World::setWorldTime(time);
}

void WorldClient::tick()
{
	func_82738_a(JavaArithmetic::longAdd(getTotalWorldTime(), 1LL));
	if (!getGameRules().hasRule("doDaylightCycle") || getGameRules().getGameRuleBooleanValue("doDaylightCycle"))
		World::setWorldTime(JavaArithmetic::longAdd(getWorldTime(), 1LL));
#if PLATFORM_PS2 || PLATFORM_XBOX
	// This override does not run World::tick(). Advance the client-only weather
	// interpolation once per tick, including expiration of lightning flashes.
	// Do not run the base world's server-side weather timers or simulation.
	// User 27-11: on Xbox /weather rain and the "Clima" option did nothing because
	// rainingStrength stayed at 0 (client-side interpolation was never ticked).
	updateWeather();
#endif
	int_t light = calculateSkylightSubtracted(1.0f);
	if (light != skylightSubtracted)
	{
		skylightSubtracted = light;
		for (IWorldAccess *access : worldAccesses) access->updateAllRenderers();
	}

	// Packet processing used to happen after the pending-entity retry. On PS2 a
	// spawn and its map chunk could therefore not be joined until a later world
	// tick, and the general terrain promotion order could delay that still more.
	// Keep the same bounded promotion/cache policy, but make received state ready
	// before retrying its entities.
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
	sendQueue->processReadPackets();
	std::vector<Entity *> spawnCandidates = entitySpawnQueue.valuesInIterationOrder();
	selectClientEntityRetryBatch(spawnCandidates, entityRetryCursor, 24);
	promoteDeferredChunks(&spawnCandidates);
	trimClientChunkCache();
#else
	std::vector<Entity *> spawnCandidates = entitySpawnQueue.valuesInIterationOrder();
	if (spawnCandidates.size() > 10)
		spawnCandidates.resize(10);
#endif
	for (Entity *entity : spawnCandidates)
	{
		// Java removes iterator().next() before attempting the spawn. A failed
		// WorldClient::spawnEntityInWorld call then re-adds the entity, moving it
		// to the current HashSet bucket head and preserving the vanilla retry order.
		entitySpawnQueue.remove(entity);

		if (entity == nullptr || entity->isDead)
			continue;
		const bool loaded = std::find(loadedEntityList.begin(), loadedEntityList.end(), entity) != loadedEntityList.end();
		if (!loaded)
		{
			if (entityJoinedWorld(entity))
			{
#if PLATFORM_PS2
				MC_LOG_DEBUG("net.entity", "attached id=%d chunk=%d,%d pending=%zu\n",
					entity->entityId,
					MathHelper::floor_double(entity->posX / 16.0),
					MathHelper::floor_double(entity->posZ / 16.0),
					entitySpawnQueue.size());
#endif
			}
		}
		else if (!entity->addedToChunk)
		{
			const int_t chunkX = MathHelper::floor_double(entity->posX / 16.0);
			const int_t chunkZ = MathHelper::floor_double(entity->posZ / 16.0);
			if (chunkExists(chunkX, chunkZ))
				getChunkFromChunkCoords(chunkX, chunkZ)->addEntity(entity);
			else
				entitySpawnQueue.add(entity);
		}
	}

#if PLATFORM_WII
	Minecraft *minecraft = Minecraft::getMinecraft();
	if (minecraft != nullptr && minecraft->thePlayer != nullptr && minecraft->thePlayer->worldObj == this)
	{
		EntityClientPlayerMP *player = dynamic_cast<EntityClientPlayerMP *>(minecraft->thePlayer);
		if (player != nullptr)
			player->flushMotionUpdatesForWorldTick();
	}
#endif


#if !(PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS)
	{
		XBOX_WATCHDOG_SUBPHASE("worldTick", "netRead");
		sendQueue->processReadPackets();
	}
#if PLATFORM_MP_DEFERRED_CHUNKS
	promoteDeferredChunks();
	trimClientChunkCache();
#endif
#endif
#if WORLDCLIENT_PARK_COLUMNS
	parkDistantColumns();
#endif
	// Packet130 may have arrived before its column was imported. Resolve any
	// queued sign text now that this tick's promotions and imports are done.
	applyDeferredSignUpdates();
	for (auto it = pendingBlockChanges.begin(); it != pendingBlockChanges.end();)
	{
		WorldBlockPositionType *change = *it;
		if (--change->field_1206_d == 0)
		{
			World::setBlockAndMetadata(change->field_1202_a, change->field_1201_b, change->field_1207_c,
			                           change->field_1205_e, change->field_1204_f);
			World::markBlockNeedsUpdate(change->field_1202_a, change->field_1201_b, change->field_1207_c);
			delete change;
			it = pendingBlockChanges.erase(it);
		}
		else ++it;
	}

	if (clientChunkProvider != nullptr)
		clientChunkProvider->unload100OldestChunks();
	{
		XBOX_WATCHDOG_SUBPHASE("worldTick", "caveSounds");
		updateBlocksAndPlayCaveSounds();
	}
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS && MC_LOG_LEVEL >= 2
	// Sample the actual working set without materializing missing chunks.
	static unsigned int healthTicks = 0;
	if (++healthTicks >= 100 && clientChunkProvider != nullptr &&
		!playerEntities.empty() && playerEntities[0] != nullptr)
	{
		healthTicks = 0;
		const int_t cx = MathHelper::floor_double(playerEntities[0]->posX / 16.0);
		const int_t cz = MathHelper::floor_double(playerEntities[0]->posZ / 16.0);
		int resident = 0, pending = 0, missing = 0;
		const int_t monitorRadius = platformViewDistanceChunkCacheRadius();
		for (int dz = -monitorRadius; dz <= monitorRadius; ++dz)
		for (int dx = -monitorRadius; dx <= monitorRadius; ++dx)
		{
			if (clientChunkProvider->hasChunk(cx + dx, cz + dz)) { ++resident; continue; }
			const auto entry = deferredChunks.find(ChunkCoordIntPair::chunkXZ2Long(cx + dx, cz + dz));
			if (entry != deferredChunks.end() && !entry->second.compressed.empty()) ++pending;
			else ++missing;
		}
		MC_LOG_DEBUG("net.chunk", "workingSet center=%d,%d resident=%d pending=%d missingBase=%d"
			" cache=%zu bytes=%zu evicted=%lu promoted=%lu corrupt=%lu packets=%lu unloads=%lu rain=%d strength=%.3f\n",
			(int)cx, (int)cz, resident, pending, missing, deferredChunks.size(), deferredChunkBytes,
			(unsigned long)deferredChunkEvictions, (unsigned long)deferredChunkPromotions,
			(unsigned long)deferredChunkCorruptions, sendQueue->getMapChunkCount(),
			sendQueue->getPreChunkUnloadCount(), worldInfo->getRaining() ? 1 : 0, (double)rainingStrength);
	}
#endif
}

void WorldClient::invalidateBlockReceiveRegion(int_t minX, int_t minY, int_t minZ,
	                                            int_t maxX, int_t maxY, int_t maxZ)
{
	for (auto it = pendingBlockChanges.begin(); it != pendingBlockChanges.end();)
	{
		WorldBlockPositionType *change = *it;
		if (change->field_1202_a >= minX && change->field_1201_b >= minY && change->field_1207_c >= minZ &&
		    change->field_1202_a <= maxX && change->field_1201_b <= maxY && change->field_1207_c <= maxZ)
		{
			delete change;
			it = pendingBlockChanges.erase(it);
		}
		else ++it;
	}
}

IChunkProvider *WorldClient::getChunkProvider()
{
	clientChunkProvider = new ChunkProviderClient(this);
	return clientChunkProvider;
}

void WorldClient::setSpawnLocation() { ChunkCoordinates spawn(8, 64, 8); setSpawnPoint(&spawn); }
void WorldClient::updateBlocksAndPlayCaveSounds()
{
	func_48461_r();
#if PLATFORM_CACHE_RANDOM_TICK_CHUNKS
	const std::vector<ChunkCoordIntPair> &tickOrder = positionsToUpdateOrder;
#else
	const std::vector<ChunkCoordIntPair> tickOrder = positionsToUpdate.valuesInIterationOrder();
#endif
	for (const ChunkCoordIntPair &pair : tickOrder)
	{
#if PLATFORM_BOUNDED_WORLD
		if (clientChunkProvider == nullptr || !clientChunkProvider->chunkExists(pair.chunkXPos, pair.chunkZPos))
			continue;
#endif
		Chunk *chunk = getChunkFromChunkCoords(pair.chunkXPos, pair.chunkZPos);
		func_48458_a(JavaArithmetic::intMul(pair.chunkXPos, 16), JavaArithmetic::intMul(pair.chunkZPos, 16), chunk);
	}
}
void WorldClient::scheduleBlockUpdate(int_t, int_t, int_t, int_t, int_t) {}
bool WorldClient::TickUpdates(bool) { return false; }

void WorldClient::doPreChunk(int_t chunkX, int_t chunkZ, bool load)
{
	if (load)
	{
		// CraftBukkit re-announces loaded columns without resending terrain.
		ensureColumnUnparked(chunkX, chunkZ);
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
		// Packet50 only announces that the server considers this column loaded.
		// Do not materialize an empty Chunk here: doing so makes the following
		// Packet51 look resident and forces its zlib inflate + section import to run
		// synchronously inside NetworkManager::processReadPackets(). A normal server
		// view-distance burst can otherwise spend most of a PS2 world tick decoding
		// terrain the renderer has not reached yet. Packet51 stays compressed in the
		// deferred cache and promoteDeferredChunks() creates the real column under the
		// bounded per-tick promotion budget.
		return;
#elif PLATFORM_MP_DEFERRED_CHUNKS
		// Other bounded clients keep their existing pre-chunk materialization policy.
		if (!shouldKeepChunk(chunkX, chunkZ))
			return;
		clientChunkProvider->ensureChunk(chunkX, chunkZ);
#else
		// A server's "column loaded" announcement must not wipe a column the
		// client already holds (CraftBukkit 1.2.5 re-announces loaded columns
		// without re-sending Packet51 terrain payloads).
		clientChunkProvider->ensureChunk(chunkX, chunkZ);
#endif
	}
	else
	{
#if WORLDCLIENT_PARK_COLUMNS && MC_LOG_LEVEL > 0
		if (Minecraft *mc = Minecraft::getMinecraft())
			if (mc->thePlayer != nullptr && mc->renderGlobal != nullptr)
			{
				const int_t px = JavaArithmetic::intShr(MathHelper::floor_double(mc->thePlayer->posX), 4);
				const int_t pz = JavaArithmetic::intShr(MathHelper::floor_double(mc->thePlayer->posZ), 4);
				const int_t view = std::max<int_t>(3, mc->renderGlobal->getRenderChunksWide() / 2);
				if (std::abs(chunkX - px) <= view && std::abs(chunkZ - pz) <= view)
					++nearUnloads;
			}
#endif
		forgetDeferredChunk(chunkX, chunkZ);
		forgetParkedColumn(chunkX, chunkZ);
		dropResidentColumn(chunkX, chunkZ);
	}
}

void WorldClient::dropResidentColumn(int_t chunkX, int_t chunkZ)
{
#if PLATFORM_INCREMENTAL_TERRAIN_BUILD
	// The incremental mesh build keeps raw Chunk pointers across frames. When the
	// server drops a column (respawn far away, 23-11 crash on a 1.2.5 server),
	// abandon a build that reads it; it restarts next frame from fresh data.
	if (WorldRenderer *building = pcLegacyTerrainStagingOwner())
	{
		const int_t bx0 = (building->posX - 1) >> 4;
		const int_t bz0 = (building->posZ - 1) >> 4;
		const int_t bx1 = (building->posX + building->sizeWidth + 1) >> 4;
		const int_t bz1 = (building->posZ + building->sizeDepth + 1) >> 4;
		if (chunkX >= bx0 && chunkX <= bx1 && chunkZ >= bz0 && chunkZ <= bz1)
			building->abandonTerrainBuild();
	}
#endif
	clientChunkProvider->unloadChunk(chunkX, chunkZ);
	markBlocksDirty(JavaArithmetic::intMul(chunkX, 16), 0, JavaArithmetic::intMul(chunkZ, 16), JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkX, 16), 15), WorldHeight::HEIGHT, JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkZ, 16), 15));
}

void WorldClient::cacheCompressedChunk(int_t chunkX, int_t chunkZ, bool includeInitialize,
    int_t primaryMask, int_t addMask, std::vector<byte_t> compressed, bool hasSkylight)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    constexpr std::size_t MAX_SECTION_UPDATES = 16;
    const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ);
    auto existing = deferredChunks.find(key);
    // A delta without a retained initialize packet cannot reconstruct a chunk.
    // Do not create an unbounded collection of unusable placeholder entries.
    if (!includeInitialize && existing == deferredChunks.end())
        return;

    DeferredChunk &entry = deferredChunks[key];
    entry.chunkX = chunkX;
    entry.chunkZ = chunkZ;

    if (includeInitialize)
    {
        deferredChunkBytes -= entry.compressed.size();
        for (const DeferredMapUpdate &update : entry.sectionUpdates)
            deferredChunkBytes -= update.compressed.size();
        deferredBlockChangeCount -= entry.changes.size();

        entry.primaryMask = primaryMask;
        entry.addMask = addMask;
        entry.hasSkylight = hasSkylight;
        entry.compressed = std::move(compressed);
        entry.sectionUpdates.clear();
        entry.changes.clear();
        deferredChunkBytes += entry.compressed.size();
    }
    else if (!entry.compressed.empty())
    {
        if (entry.sectionUpdates.size() >= MAX_SECTION_UPDATES)
        {
            deferredChunkBytes -= entry.sectionUpdates.front().compressed.size();
            entry.sectionUpdates.erase(entry.sectionUpdates.begin());
        }
        entry.sectionUpdates.push_back({primaryMask, addMask, hasSkylight, std::move(compressed)});
        deferredChunkBytes += entry.sectionUpdates.back().compressed.size();
    }

    entry.stamp = ++deferredChunkStamp;
#if !PLATFORM_PS2
    // Keep the original per-packet accounting behavior on Wii.
    enforceDeferredChunkBudget();
#endif
#else
    (void)chunkX; (void)chunkZ; (void)includeInitialize;
    (void)primaryMask; (void)addMask; (void)compressed; (void)hasSkylight;
#endif
}

#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
void WorldClient::finishDeferredChunkPacketBatch()
{
    enforceDeferredChunkBudget();
}
#endif

void WorldClient::deferSignUpdate(int_t x, int_t y, int_t z, const jstring *lines)
{
	if (lines == nullptr)
		return;

	constexpr std::size_t MAX_DEFERRED_SIGNS = 256;
	for (DeferredSignUpdate &update : deferredSignUpdates)
	{
		if (update.x == x && update.y == y && update.z == z)
		{
			for (int_t i = 0; i < 4; ++i)
				update.text[i] = lines[i];
			return;
		}
	}

	if (deferredSignUpdates.size() >= MAX_DEFERRED_SIGNS)
		deferredSignUpdates.erase(deferredSignUpdates.begin());

	DeferredSignUpdate update;
	update.x = x;
	update.y = y;
	update.z = z;
	for (int_t i = 0; i < 4; ++i)
		update.text[i] = lines[i];
	deferredSignUpdates.push_back(std::move(update));
}

void WorldClient::dropDeferredSignUpdate(int_t x, int_t y, int_t z)
{
	for (auto it = deferredSignUpdates.begin(); it != deferredSignUpdates.end(); ++it)
	{
		if (it->x == x && it->y == y && it->z == z)
		{
			deferredSignUpdates.erase(it);
			return;
		}
	}
}

void WorldClient::applyDeferredSignUpdates()
{
	if (deferredSignUpdates.empty())
		return;

	for (auto it = deferredSignUpdates.begin(); it != deferredSignUpdates.end();)
	{
		if (!blockExists(it->x, it->y, it->z))
		{
			++it;
			continue;
		}

		TileEntity *tileEntity = getBlockTileEntity(it->x, it->y, it->z);
		TileEntitySign *sign = dynamic_cast<TileEntitySign *>(tileEntity);
		if (sign != nullptr)
		{
			for (int_t i = 0; i < 4; ++i)
				sign->signText[i] = it->text[i];
			sign->onInventoryChanged();
		}
		it = deferredSignUpdates.erase(it);
	}
}

void WorldClient::deferBlockChange(int_t x, int_t y, int_t z, int_t blockId, int_t metadata)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    constexpr std::size_t MAX_DEFERRED_CHUNKS = PLATFORM_MP_MAX_DEFERRED_CHUNKS;
    constexpr std::size_t MAX_CHANGES_PER_CHUNK = PLATFORM_MP_MAX_CHANGES_PER_CHUNK;
    constexpr std::size_t MAX_DEFERRED_CHANGES = PLATFORM_MP_MAX_DEFERRED_CHANGES;
    const int_t chunkX = JavaArithmetic::intShr(x, 4);
    const int_t chunkZ = JavaArithmetic::intShr(z, 4);
    const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ);
    auto existing = deferredChunks.find(key);
    if (existing == deferredChunks.end() && deferredChunks.size() >= MAX_DEFERRED_CHUNKS)
        return;
    DeferredChunk &entry = deferredChunks[key];
    entry.chunkX = chunkX;
    entry.chunkZ = chunkZ;
    for (DeferredBlockChange &change : entry.changes)
    {
        if (change.x == x && change.y == y && change.z == z)
        {
            change.blockId = blockId;
            change.metadata = metadata;
            entry.stamp = ++deferredChunkStamp;
            return;
        }
    }
    if (entry.changes.size() >= MAX_CHANGES_PER_CHUNK ||
        deferredBlockChangeCount >= MAX_DEFERRED_CHANGES)
        return;
    entry.changes.push_back({x, y, z, blockId, metadata});
    ++deferredBlockChangeCount;
    entry.stamp = ++deferredChunkStamp;
#else
    (void)x; (void)y; (void)z; (void)blockId; (void)metadata;
#endif
}

void WorldClient::forgetDeferredChunk(int_t chunkX, int_t chunkZ)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ);
    auto it = deferredChunks.find(key);
    if (it == deferredChunks.end())
        return;
    deferredChunkBytes -= it->second.compressed.size();
    for (const DeferredMapUpdate &update : it->second.sectionUpdates)
        deferredChunkBytes -= update.compressed.size();
    deferredBlockChangeCount -= it->second.changes.size();
    deferredChunks.erase(it);
#if !PLATFORM_PS2
    // Preserve the original deferred-cache accounting behavior off PS2.
    enforceDeferredChunkBudget();
#endif
#else
    (void)chunkX; (void)chunkZ;
#endif
}

void WorldClient::enforceDeferredChunkBudget()
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    constexpr std::size_t MAX_BYTES = PLATFORM_MP_COMPRESSED_CHUNK_CACHE_BYTES;
#if PLATFORM_PS2
    constexpr std::size_t MAX_CHUNKS = PLATFORM_MP_MAX_DEFERRED_CHUNKS;
    auto overLimit = [&]()
    {
        return deferredChunkBytes > MAX_BYTES || deferredChunks.size() > MAX_CHUNKS;
    };

    const bool startedOverLimit = overLimit();
    if (startedOverLimit && !deferredChunkBudgetExceeded)
        ++deferredChunkBudgetOverflows;
    deferredChunkBudgetExceeded = startedOverLimit;
    if (!startedOverLimit)
        return;

    int_t centerX = 0;
    int_t centerZ = 0;
    const bool havePlayer = !playerEntities.empty() && playerEntities[0] != nullptr;
    if (havePlayer)
    {
        centerX = JavaArithmetic::intShr(MathHelper::floor_double(playerEntities[0]->posX), 4);
        centerZ = JavaArithmetic::intShr(MathHelper::floor_double(playerEntities[0]->posZ), 4);
    }

    struct EvictionCandidate
    {
        ulong_t key;
        bool hasBase;
        bool inWorkingSet;
        bool resident;
        long_t distance;
        ulong_t stamp;
    };

    std::vector<EvictionCandidate> victims;
    victims.reserve(deferredChunks.size());
    for (const auto &pair : deferredChunks)
    {
        const DeferredChunk &candidate = pair.second;
        const long_t distance = havePlayer
            ? getChunkDistance(candidate.chunkX, candidate.chunkZ, centerX, centerZ)
            : 0;
        victims.push_back({
            pair.first,
            !candidate.compressed.empty(),
            havePlayer && distance <= static_cast<long_t>(platformViewDistanceChunkUnloadRadius()),
            clientChunkProvider != nullptr && clientChunkProvider->hasChunk(candidate.chunkX, candidate.chunkZ),
            distance,
            candidate.stamp
        });
    }

    // Build the victim order once per network dispatch. The old path rescanned
    // the whole unordered_map for every single eviction; a view-distance 10 burst
    // could therefore turn cache pressure into quadratic EE work even though none
    // of those distant chunks was being inflated or rendered.
    std::sort(victims.begin(), victims.end(), [](const EvictionCandidate &a, const EvictionCandidate &b)
    {
        if (a.hasBase != b.hasBase)
            return !a.hasBase;
        if (a.inWorkingSet != b.inWorkingSet)
            return !a.inWorkingSet;
        if (a.distance != b.distance)
            return a.distance > b.distance;
        if (a.resident != b.resident)
            return a.resident;
        return a.stamp < b.stamp;
    });

    for (const EvictionCandidate &victim : victims)
    {
        if (!overLimit())
            break;
        auto it = deferredChunks.find(victim.key);
        if (it == deferredChunks.end())
            continue;
        deferredChunkBytes -= it->second.compressed.size();
        for (const DeferredMapUpdate &update : it->second.sectionUpdates)
            deferredChunkBytes -= update.compressed.size();
        deferredBlockChangeCount -= it->second.changes.size();
        deferredChunks.erase(it);
        ++deferredChunkEvictions;
    }

    deferredChunkBudgetExceeded = overLimit();
#else
    // Wii's budget is a soft reporting threshold. The server still owns these
    // columns and the protocol cannot request them again after local eviction.
    const bool overBudget = deferredChunkBytes > MAX_BYTES;
    if (overBudget && !deferredChunkBudgetExceeded)
        ++deferredChunkBudgetOverflows;
    deferredChunkBudgetExceeded = overBudget;
#endif
#endif
}

std::size_t WorldClient::getDeferredPromotionPendingCount() const
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    if (playerEntities.empty() || playerEntities[0] == nullptr || clientChunkProvider == nullptr)
        return 0;
    std::size_t count = 0;
    for (const auto &pair : deferredChunks)
    {
        const DeferredChunk &entry = pair.second;
        if (!entry.compressed.empty() && shouldKeepChunk(entry.chunkX, entry.chunkZ) &&
            !clientChunkProvider->hasChunk(entry.chunkX, entry.chunkZ))
            ++count;
    }
    return count;
#else
    return 0;
#endif
}

void WorldClient::prioritizePlayerChunk(int_t chunkX, int_t chunkZ)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    if (clientChunkProvider == nullptr || clientChunkProvider->hasChunk(chunkX, chunkZ))
        return;
    promoteDeferredChunk(chunkX, chunkZ);
#else
    (void)chunkX;
    (void)chunkZ;
#endif
}

bool WorldClient::promoteDeferredChunk(int_t chunkX, int_t chunkZ)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    if (clientChunkProvider == nullptr || clientChunkProvider->hasChunk(chunkX, chunkZ))
        return false;

    const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ);
    auto it = deferredChunks.find(key);
    if (it == deferredChunks.end() || it->second.compressed.empty())
        return false;

    DeferredChunk &entry = it->second;
    std::vector<byte_t> data;
    if (!inflateDeferredChunkPacket(entry.compressed, entry.primaryMask, true, data))
    {
        forgetDeferredChunk(entry.chunkX, entry.chunkZ);
        ++deferredChunkCorruptions;
        return false;
    }

    Chunk *chunk = clientChunkProvider->prepareChunk(entry.chunkX, entry.chunkZ);
    if (chunk == nullptr || !chunk->func_48494_a(data.data(), data.size(),
                                                 entry.primaryMask, entry.addMask, true,
                                                 nullptr, entry.hasSkylight))
    {
        forgetDeferredChunk(entry.chunkX, entry.chunkZ);
        ++deferredChunkCorruptions;
        return false;
    }

    for (const DeferredMapUpdate &update : entry.sectionUpdates)
    {
        if (!inflateDeferredChunkPacket(update.compressed, update.primaryMask, false, data) ||
            !chunk->func_48494_a(data.data(), data.size(), update.primaryMask, update.addMask, false,
                                 nullptr, update.hasSkylight))
        {
            forgetDeferredChunk(entry.chunkX, entry.chunkZ);
            ++deferredChunkCorruptions;
            return false;
        }
    }

    const int_t minX = JavaArithmetic::intShl(entry.chunkX, 4);
    const int_t minZ = JavaArithmetic::intShl(entry.chunkZ, 4);
    const int_t maxX = JavaArithmetic::intAdd(minX, 15);
    const int_t maxZ = JavaArithmetic::intAdd(minZ, 15);
    invalidateBlockReceiveRegion(minX, 0, minZ, maxX, WorldHeight::HEIGHT, maxZ);
#if PLATFORM_PS2
    // RenderGlobal expands dirty ranges by one block. Dirtying the complete
    // 16x16 column therefore also queues all eight neighbouring chunk columns,
    // multiplying the multiplayer mesh backlog even though only this column was
    // imported. Use the same interior range as ChunkProvider::notifyChunkPublished
    // so the expansion lands exactly on this chunk's bounds.
    markBlocksDirty(minX + 1, 1, minZ + 1, maxX - 1, WorldHeight::HEIGHT - 2, maxZ - 1);
    notifyChunkPublishedForRender(entry.chunkX, entry.chunkZ);
#else
    markBlocksDirty(minX, 0, minZ, maxX, WorldHeight::HEIGHT, maxZ);
#endif
    for (const DeferredBlockChange &change : entry.changes)
        setBlockAndMetadataAndInvalidate(change.x, change.y, change.z,
                                         change.blockId, change.metadata);
    entry.stamp = ++deferredChunkStamp;
    ++deferredChunkPromotions;
    return true;
#else
    (void)chunkX;
    (void)chunkZ;
    return false;
#endif
}

void WorldClient::promoteDeferredChunks(const std::vector<Entity *> *priorityEntities)
{
#if PLATFORM_MP_DEFERRED_CHUNKS
    if (playerEntities.empty() || playerEntities[0] == nullptr || clientChunkProvider == nullptr)
        return;
#if PLATFORM_PS2
    EntityPlayer *player = playerEntities[0];
    const int_t centerX = JavaArithmetic::intShr(MathHelper::floor_double(player->posX), 4);
    const int_t centerZ = JavaArithmetic::intShr(MathHelper::floor_double(player->posZ), 4);
    const double movementX = player->motionX;
    const double movementZ = player->motionZ;

    auto queuedEntityInChunk = [&](int_t chunkX, int_t chunkZ) -> Entity *
    {
        if (priorityEntities == nullptr)
            return nullptr;
        for (Entity *entity : *priorityEntities)
        {
            if (entity == nullptr || entity->isDead)
                continue;
            if (MathHelper::floor_double(entity->posX / 16.0) == chunkX &&
                MathHelper::floor_double(entity->posZ / 16.0) == chunkZ)
                return entity;
        }
        return nullptr;
    };

    for (int_t promoted = 0; promoted < PLATFORM_MP_CHUNK_PROMOTIONS_PER_TICK; ++promoted)
    {
        auto best = deferredChunks.end();
        long_t bestDistance = std::numeric_limits<long_t>::max();
        double bestAhead = -std::numeric_limits<double>::max();
        bool bestHasEntity = false;
        ulong_t bestStamp = std::numeric_limits<ulong_t>::max();
        Entity *bestPriorityEntity = nullptr;

        for (auto it = deferredChunks.begin(); it != deferredChunks.end(); ++it)
        {
            const DeferredChunk &candidate = it->second;
            if (candidate.compressed.empty() ||
                !shouldKeepChunk(candidate.chunkX, candidate.chunkZ) ||
                clientChunkProvider->hasChunk(candidate.chunkX, candidate.chunkZ))
                continue;

            const long_t distance = getChunkDistance(candidate.chunkX, candidate.chunkZ, centerX, centerZ);
            const double ahead =
                static_cast<double>(candidate.chunkX - centerX) * movementX +
                static_cast<double>(candidate.chunkZ - centerZ) * movementZ;
            Entity *priorityEntity = queuedEntityInChunk(candidate.chunkX, candidate.chunkZ);
            const bool hasEntity = priorityEntity != nullptr;

            // Terrain closest to the player is authoritative for promotion order.
            // Pending remote entities may break ties inside the same distance ring,
            // but must not consume a slot while a nearer terrain column is missing.
            // Within a ring, bias toward the direction of travel so the next border
            // is resident before the player reaches it.
            const bool better = best == deferredChunks.end() ||
                distance < bestDistance ||
                (distance == bestDistance && ahead > bestAhead) ||
                (distance == bestDistance && ahead == bestAhead && hasEntity != bestHasEntity && hasEntity) ||
                (distance == bestDistance && ahead == bestAhead && hasEntity == bestHasEntity &&
                 candidate.stamp < bestStamp);
            if (!better)
                continue;

            best = it;
            bestDistance = distance;
            bestAhead = ahead;
            bestHasEntity = hasEntity;
            bestStamp = candidate.stamp;
            bestPriorityEntity = priorityEntity;
        }

        if (best == deferredChunks.end())
            break;

        const int_t chunkX = best->second.chunkX;
        const int_t chunkZ = best->second.chunkZ;
        const bool promotedChunk = promoteDeferredChunk(chunkX, chunkZ);
        if (promotedChunk && bestPriorityEntity != nullptr)
        {
            ++deferredEntityChunkPromotions;
            MC_LOG_DEBUG("net.entity", "prioritized id=%d chunk=%d,%d pending=%zu\n",
                bestPriorityEntity->entityId, chunkX, chunkZ, entitySpawnQueue.size());
        }
        if (!promotedChunk &&
            deferredChunks.find(ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ)) != deferredChunks.end())
            break;
    }
#else
    const int_t centerX = JavaArithmetic::intShr(MathHelper::floor_double(playerEntities[0]->posX), 4);
    const int_t centerZ = JavaArithmetic::intShr(MathHelper::floor_double(playerEntities[0]->posZ), 4);

    for (int_t promoted = 0; promoted < PLATFORM_MP_CHUNK_PROMOTIONS_PER_TICK; ++promoted)
    {
        auto best = deferredChunks.end();
        long_t bestDistance = std::numeric_limits<long_t>::max();
        ulong_t bestStamp = std::numeric_limits<ulong_t>::max();
		Entity *priorityEntity = nullptr;

		// A queued entity cannot enter loadedEntityList (and RenderGlobal cannot
		// draw it) until its real chunk replaces the shared EmptyChunk. Prefer its
		// resident-window chunk while consuming the same bounded promotion slot.
		if (priorityEntities != nullptr)
		{
		for (Entity *entity : *priorityEntities)
		{
			if (entity == nullptr || entity->isDead)
				continue;
			const int_t entityChunkX = MathHelper::floor_double(entity->posX / 16.0);
			const int_t entityChunkZ = MathHelper::floor_double(entity->posZ / 16.0);
			if (!shouldKeepChunk(entityChunkX, entityChunkZ) || clientChunkProvider->hasChunk(entityChunkX, entityChunkZ))
				continue;
			auto candidate = deferredChunks.find(ChunkCoordIntPair::chunkXZ2Long(entityChunkX, entityChunkZ));
			if (candidate == deferredChunks.end() || candidate->second.compressed.empty())
				continue;
			const long_t distance = getChunkDistance(entityChunkX, entityChunkZ, centerX, centerZ);
			if (best == deferredChunks.end() || distance < bestDistance ||
				(distance == bestDistance && candidate->second.stamp < bestStamp))
			{
				best = candidate;
				bestDistance = distance;
				bestStamp = candidate->second.stamp;
				priorityEntity = entity;
			}
		}
		}

		if (priorityEntity == nullptr)
		{
        for (auto it = deferredChunks.begin(); it != deferredChunks.end(); ++it)
        {
            const DeferredChunk &candidate = it->second;
            if (candidate.compressed.empty() ||
                !shouldKeepChunk(candidate.chunkX, candidate.chunkZ) ||
                clientChunkProvider->hasChunk(candidate.chunkX, candidate.chunkZ))
                continue;
            const long_t distance = getChunkDistance(candidate.chunkX, candidate.chunkZ, centerX, centerZ);
            if (distance < bestDistance ||
                (distance == bestDistance && candidate.stamp < bestStamp))
            {
                best = it;
                bestDistance = distance;
                bestStamp = candidate.stamp;
            }
        }
		}
        if (best == deferredChunks.end())
            break;

        const int_t chunkX = best->second.chunkX;
        const int_t chunkZ = best->second.chunkZ;
		const bool promotedChunk = promoteDeferredChunk(chunkX, chunkZ);
		if (promotedChunk && priorityEntity != nullptr)
		{
			++deferredEntityChunkPromotions;
			MC_LOG_DEBUG("net.entity", "prioritized id=%d chunk=%d,%d pending=%zu\n",
				priorityEntity->entityId, chunkX, chunkZ, entitySpawnQueue.size());
		}
        if (!promotedChunk &&
            deferredChunks.find(ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ)) != deferredChunks.end())
            break;
    }
#endif
#endif
}

bool WorldClient::shouldKeepChunk(int_t chunkX, int_t chunkZ) const
{
#if PLATFORM_MP_DEFERRED_CHUNKS
	if (playerEntities.empty() || playerEntities[0] == nullptr)
		return false;
	const EntityPlayer *player = playerEntities[0];
	const int_t centerX = JavaArithmetic::intShr(JavaArithmetic::doubleToInt(std::floor(player->posX)), 4);
	const int_t centerZ = JavaArithmetic::intShr(JavaArithmetic::doubleToInt(std::floor(player->posZ)), 4);
#if PLATFORM_PS2
	// From erluza 574be913: promotion window follows the runtime PS2 view-distance rung.
	return getChunkDistance(chunkX, chunkZ, centerX, centerZ) <= platformViewDistanceChunkCacheRadius();
#else
	return getChunkDistance(chunkX, chunkZ, centerX, centerZ) <= PLATFORM_CHUNK_UNLOAD_RADIUS;
#endif
#else
	(void)chunkX;
	(void)chunkZ;
	return true;
#endif
}

void WorldClient::trimClientChunkCache()
{
#if PLATFORM_MP_DEFERRED_CHUNKS
	if (playerEntities.empty() || playerEntities[0] == nullptr || clientChunkProvider == nullptr)
		return;
	const EntityPlayer *player = playerEntities[0];
	const int_t centerX = JavaArithmetic::intShr(JavaArithmetic::doubleToInt(std::floor(player->posX)), 4);
	const int_t centerZ = JavaArithmetic::intShr(JavaArithmetic::doubleToInt(std::floor(player->posZ)), 4);
	clientChunkProvider->unloadOutsideRadius(centerX, centerZ, platformViewDistanceChunkUnloadRadius());
#endif
}

void WorldClient::applyNetworkPosition(Entity *entity, double x, double y, double z, float yaw, float pitch)
{
#if PLATFORM_PS2
	// Interpolation only runs for attached, ticking entities. A detached object
	// otherwise keeps its old pos forever while serverPos continues to advance.
	const int_t oldX = MathHelper::floor_double(entity->posX / 16.0);
	const int_t oldZ = MathHelper::floor_double(entity->posZ / 16.0);
	const int_t margin = PLATFORM_PLAYER_UPDATE_CHUNK_RANGE_BLOCKS;
	const int_t bx = MathHelper::floor_double(entity->posX);
	const int_t bz = MathHelper::floor_double(entity->posZ);
	const bool stalled = !entity->addedToChunk || !chunkExists(oldX, oldZ) ||
		!checkChunksExist(bx - margin, 0, bz - margin, bx + margin, WorldHeight::HEIGHT, bz + margin);
	if (!isActiveClientEntity(entity) && !entity->isDead && stalled)
	{
		detachEntityForWorldChange(entity);
		entity->setPositionAndRotation2(x, y, z, yaw, pitch, 0);
		entity->setPositionAndRotation(x, y, z, yaw, pitch);
		entity->lastTickPosX = entity->prevPosX = x;
		entity->lastTickPosY = entity->prevPosY = y;
		entity->lastTickPosZ = entity->prevPosZ = z;
		entitySpawnQueue.add(entity);
		MC_LOG_TRACE("net.entity", "resume-position id=%d oldChunk=%d,%d newChunk=%d,%d\n",
			entity->entityId, oldX, oldZ, MathHelper::floor_double(x / 16.0), MathHelper::floor_double(z / 16.0));
		return;
	}
#endif
	entity->setPositionAndRotation2(x, y, z, yaw, pitch, 3);
}

bool WorldClient::entityJoinedWorld(Entity *entity)
{
	// False means "this world adopted nothing" (same as Java), so spawn-or-free
	// callers (fireballs, arrows, item drops) can safely delete the entity when
	// its column is missing. Only pre-registered network spawns (added to
	// knownEntities by addEntityToWorld before calling here) park for retry.
#if PLATFORM_PS2
	if (entity == nullptr || entity->isDead)
		return false;
	// World's player exception must only apply to the local camera. Remote
	// players must never attach to the shared EmptyChunk.
	if (!isActiveClientEntity(entity) && !chunkExists(
		MathHelper::floor_double(entity->posX / 16.0), MathHelper::floor_double(entity->posZ / 16.0)))
	{
		if (!knownEntities.contains(entity))
			return false; // client-side spawn-or-free: unowned, caller frees
		entitySpawnQueue.add(entity);
		return true;      // network spawn: adopted, parked until the column arrives
	}
#endif
	if (entity == nullptr)
		return false;
	const bool preRegistered = knownEntities.contains(entity);
	const bool added = World::entityJoinedWorld(entity);
	if (added)
		knownEntities.add(entity);
	else if (preRegistered)
		entitySpawnQueue.add(entity);
	return added || preRegistered;
}

void WorldClient::detachEntityForWorldChange(Entity *entity)
{
	if (entity == nullptr)
		return;
	knownEntities.remove(entity);
	entitySpawnQueue.remove(entity);
	World::detachEntityForWorldChange(entity);
}

void WorldClient::forgetEntityPointer(Entity *entity)
{
	if (entity == nullptr)
		return;
	// Pointer-only: the object may already be freed by the world that owns it now.
	knownEntities.remove(entity);
	entitySpawnQueue.remove(entity);
	World::forgetEntityPointer(entity);
}

void WorldClient::setEntityDead(Entity *entity)
{
	if (entity == nullptr)
		return;

	const bool loaded = isLoadedEntityPointer(entity);
	// Remove by pointer before the entity ID can be reused by a later spawn.
	// A deferred entity is not in loadedEntityList, so it also needs an explicit
	// unload entry to preserve C++ ownership until updateEntities deletes it.
	entitySpawnQueue.remove(entity);
	knownEntities.remove(entity);
	World::setEntityDead(entity);
	if (!loaded)
		queueEntityForDestruction(entity);
#if PLATFORM_PS2
	MC_LOG_DEBUG("net.entity", "retired id=%d loaded=%d pending=%zu known=%zu\n",
		entity->entityId, loaded ? 1 : 0, entitySpawnQueue.size(), knownEntities.size());
#endif
}

void WorldClient::unloadEntities(const std::vector<Entity *> &list)
{
	// Java WorldClient keeps live network entities strongly referenced in
	// entityList/entitySpawnQueue when their chunk unloads. World::unloadEntities
	// cannot be used for those objects in C++ because World::updateEntities owns
	// and destroys entries queued there. Preserve them explicitly and detach them
	// from the active-tick list until their chunk becomes available again.
	std::vector<Entity *> destroyOnUnload;
	for (Entity *entity : list)
	{
		if (entity == nullptr)
			continue;

		auto loadedIt = std::find(loadedEntityList.begin(), loadedEntityList.end(), entity);
		if (loadedIt == loadedEntityList.end())
			continue;

		// The local player remains an active client object even if the server
		// unloads the column under it. Keep ticking it, but detach its chunk link.
		if (isActiveClientEntity(entity))
		{
			entity->addedToChunk = false;
			if (knownEntities.contains(entity))
				entitySpawnQueue.add(entity);
			continue;
		}

		if (!entity->isDead && knownEntities.contains(entity))
		{
			loadedEntityList.erase(loadedIt);
			untrackLoadedEntityPointer(entity);
			entityCountsDirty = true;
			entity->addedToChunk = false;
			// A remote player waiting for its chunk is not in loadedEntityList, so it
			// must not stay in playerEntities either (all platforms, not just PS2).
			if (entity->isPlayer())
				playerEntities.erase(std::remove(playerEntities.begin(), playerEntities.end(), static_cast<EntityPlayer *>(entity)), playerEntities.end());
#if PLATFORM_PS2
			MC_LOG_DEBUG("net.entity", "chunk-detach id=%d chunk=%d,%d\n", entity->entityId, entity->chunkCoordX, entity->chunkCoordZ);
#endif
			releaseEntitySkin(entity);
			continue;
		}

		destroyOnUnload.push_back(entity);
	}

	if (!destroyOnUnload.empty())
		World::unloadEntities(destroyOnUnload);
}

void WorldClient::obtainEntitySkin(Entity *entity)
{
	World::obtainEntitySkin(entity);
	entitySpawnQueue.remove(entity);
}

void WorldClient::releaseEntitySkin(Entity *entity)
{
	World::releaseEntitySkin(entity);
	if (!knownEntities.contains(entity))
		return;

	// Java only requeues live entities. Dead ones are removed from entityList
	// instead of being resurrected on the next client tick.
	if (!entity->isDead)
		entitySpawnQueue.add(entity);
	else
	{
		entitySpawnQueue.remove(entity);
		knownEntities.remove(entity);
	}
}

void WorldClient::onEntityRemoved(Entity *entity)
{
	World::onEntityRemoved(entity);
	// World is about to `delete entity`. Drop every non-owning reference so the next
	// tick()'s entitySpawnQueue flush can't dereference freed memory. Must run after
	// releaseEntitySkin (which re-inserts dying entities into entitySpawnQueue) and
	// right before the delete. Java never needed this: entities were GC-managed, so a
	// stale pointer in the queue was still a live object.
	for (Entity *candidate : knownEntities.valuesInIterationOrder())
	{
		if (candidate == nullptr || candidate == entity ||
		    candidate->getEntityClassID() != EntityArrow::CLASS_ID)
			continue;
		EntityArrow *arrow = static_cast<EntityArrow *>(candidate);
		if (arrow->owner == entity)
			arrow->owner = nullptr;
	}

	entitySpawnQueue.remove(entity);
	knownEntities.remove(entity);
	if (static_cast<Entity *>(entityHash->lookup(entity->entityId)) == entity)
		entityHash->removeObject(entity->entityId);
}

void WorldClient::addEntityToWorld(int_t entityId, Entity *entity)
{
	if (Entity *oldEntity = getEntityByID(entityId)) setEntityDead(oldEntity);

	// Assign the server ID before publishing the object; ownership sets use
	// pointer identity, while entityHash remains the authoritative ID lookup.
	entity->entityId = entityId;
	knownEntities.add(entity);
	const bool joined = entityJoinedWorld(entity);
	if (!joined)
	{
		entitySpawnQueue.add(entity);
#if PLATFORM_PS2
		MC_LOG_DEBUG("net.entity", "spawn queued id=%d chunk=%d,%d pending=%zu known=%zu\n",
			entityId, MathHelper::floor_double(entity->posX / 16.0),
			MathHelper::floor_double(entity->posZ / 16.0), entitySpawnQueue.size(), knownEntities.size());
#endif
	}
	else
	{
#if PLATFORM_PS2
		MC_LOG_DEBUG("net.entity", "spawn joined id=%d loaded=%zu known=%zu\n",
			entityId, loadedEntityList.size(), knownEntities.size());
#endif
	}
	entityHash->addKey(entityId, entity);
}

Entity *WorldClient::getEntityByID(int_t entityId)
{
	Entity *entity = entityHash != nullptr ? static_cast<Entity *>(entityHash->lookup(entityId)) : nullptr;
	if (entity != nullptr)
		return entity;
	return World::getEntityByID(entityId);
}

Entity *WorldClient::removeEntityFromWorld(int_t entityId)
{
	Entity *entity = static_cast<Entity *>(entityHash->removeObject(entityId));
	if (entity != nullptr)
	{
		const bool wasLoaded = isLoadedEntityPointer(entity);
		const bool wasPending = entitySpawnQueue.contains(entity);
#if PLATFORM_PS2
		MC_LOG_DEBUG("net.entity", "destroy received id=%d loaded=%d pending=%d known=%zu\n",
			entityId, wasLoaded ? 1 : 0, wasPending ? 1 : 0, knownEntities.size());
#endif
		knownEntities.remove(entity);
		setEntityDead(entity);
	}
	else
		MC_LOG_DEBUG("net.entity", "destroy unknown id=%d\n", entityId);
	return entity;
}

bool WorldClient::setBlockMetadata(int_t x, int_t y, int_t z, int_t metadata)
{
	int_t oldId = getBlockId(x, y, z), oldMetadata = getBlockMetadata(x, y, z);
	if (!World::setBlockMetadata(x, y, z, metadata)) return false;
	pendingBlockChanges.push_back(new WorldBlockPositionType(this, x, y, z, oldId, oldMetadata));
	return true;
}

bool WorldClient::setBlockAndMetadata(int_t x, int_t y, int_t z, int_t blockId, int_t metadata)
{
	int_t oldId = getBlockId(x, y, z), oldMetadata = getBlockMetadata(x, y, z);
	if (!World::setBlockAndMetadata(x, y, z, blockId, metadata)) return false;
	pendingBlockChanges.push_back(new WorldBlockPositionType(this, x, y, z, oldId, oldMetadata));
	return true;
}

bool WorldClient::setBlock(int_t x, int_t y, int_t z, int_t blockId)
{
	int_t oldId = getBlockId(x, y, z), oldMetadata = getBlockMetadata(x, y, z);
	if (!World::setBlock(x, y, z, blockId)) return false;
	pendingBlockChanges.push_back(new WorldBlockPositionType(this, x, y, z, oldId, oldMetadata));
	return true;
}

bool WorldClient::setBlockAndMetadataAndInvalidate(int_t x, int_t y, int_t z, int_t blockId, int_t metadata)
{
	invalidateBlockReceiveRegion(x, y, z, x, y, z);
	if (!World::setBlockAndMetadata(x, y, z, blockId, metadata)) return false;
	notifyBlockChange(x, y, z, blockId);
	return true;
}

void WorldClient::sendQuittingDisconnectingPacket()
{
	sendQueue->sendPacketAndFlush(new Packet255KickDisconnect("Quitting"));
}

void WorldClient::updateWeather()
{
	if (worldProvider->hasNoSky) return;
	if (field_27172_i > 0)
		--field_27172_i;
	if (serverWeather)
	{
		// Java 1.7.10 World.updateWeather does nothing on a client.
		prevRainingStrength = rainingStrength;
		prevThunderingStrength = thunderingStrength;
		return;
	}
	prevRainingStrength = rainingStrength;
	rainingStrength = worldInfo->getRaining()
		? (float)((double)rainingStrength + 0.01)
		: (float)((double)rainingStrength - 0.01);
	if (rainingStrength < 0.0f) rainingStrength = 0.0f;
    if (rainingStrength > 1.0f) rainingStrength = 1.0f;
	prevThunderingStrength = thunderingStrength;
	thunderingStrength = worldInfo->getThundering()
		? (float)((double)thunderingStrength + 0.01)
		: (float)((double)thunderingStrength - 0.01);
	if (thunderingStrength < 0.0f) thunderingStrength = 0.0f;
    if (thunderingStrength > 1.0f) thunderingStrength = 1.0f;
}

void WorldClient::setServerWeatherStrength(bool thunder, float strength)
{
	// Also drops a NaN, which the clamps in updateWeather() would keep forever.
	if (!(strength >= 0.0f && strength <= 1.0f))
		return;
	serverWeather = true;
	if (thunder)
	{
		prevThunderingStrength = strength;
		thunderingStrength = strength;
	}
	else
		setRainStrength(strength);
}

void WorldClient::forgetParkedColumn(int_t chunkX, int_t chunkZ)
{
#if WORLDCLIENT_PARK_COLUMNS
	auto it = parkedColumns.find(ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ));
	if (it == parkedColumns.end())
		return;
	parkedColumnBytes -= it->second.compressed.size();
	parkedColumns.erase(it);
#else
	(void)chunkX;
	(void)chunkZ;
#endif
}

void WorldClient::ensureColumnUnparked(int_t chunkX, int_t chunkZ)
{
#if WORLDCLIENT_PARK_COLUMNS
	if (parkedColumns.empty())
		return;
	const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ);
	if (parkedColumns.find(key) == parkedColumns.end())
		return;
	unparkColumn(key);
	recentlyUnparked[key] = parkTick;
#else
	(void)chunkX;
	(void)chunkZ;
#endif
}

#if WORLDCLIENT_PARK_COLUMNS
bool WorldClient::parkColumn(Chunk *chunk)
{
	// Columns holding client-only state that the server will not resend stay
	// resident: entities (unloading removes them from the world and the server
	// keeps tracking them, so they would stay invisible) and sign/skull/spawner/
	// command-block tile entities (their text and NBT live only here).
	for (int_t section = 0; section < Chunk::SECTION_COUNT; ++section)
		if (!chunk->entities[section].empty())
			return false;
	for (const auto &entry : chunk->chunkTileEntityMap)
	{
		TileEntity *te = entry.second;
		if (te != nullptr && (dynamic_cast<TileEntitySign *>(te) != nullptr ||
		                      dynamic_cast<TileEntitySkull *>(te) != nullptr ||
		                      dynamic_cast<TileEntityMobSpawner *>(te) != nullptr ||
		                      dynamic_cast<TileEntityCommandBlock *>(te) != nullptr))
			return false;
	}

	ParkedColumn parked;
	parked.chunkX = chunk->xPosition;
	parked.chunkZ = chunk->zPosition;
	parked.hasSkylight = worldProvider == nullptr || !worldProvider->hasNoSky;
	std::vector<byte_t> raw;
	chunk->exportNetworkColumn(raw, parked.primaryMask, parked.addMask, parked.hasSkylight);
	parked.rawSize = raw.size();
	uLongf bound = compressBound(static_cast<uLong>(raw.size()));
	parked.compressed.resize(bound);
	if (compress2(reinterpret_cast<Bytef *>(parked.compressed.data()), &bound,
	              reinterpret_cast<const Bytef *>(raw.data()), static_cast<uLong>(raw.size()),
	              Z_BEST_SPEED) != Z_OK)
		return false;
	parked.compressed.resize(bound);
	parked.compressed.shrink_to_fit();

	const ulong_t key = ChunkCoordIntPair::chunkXZ2Long(parked.chunkX, parked.chunkZ);
	const int_t chunkX = parked.chunkX, chunkZ = parked.chunkZ;
	parkedColumnBytes += parked.compressed.size();
	parkedColumns[key] = std::move(parked);
	dropResidentColumn(chunkX, chunkZ);
	++parkedTotal;
	return true;
}

bool WorldClient::unparkColumn(ulong_t key)
{
	auto it = parkedColumns.find(key);
	if (it == parkedColumns.end() || clientChunkProvider == nullptr)
		return false;
	ParkedColumn parked = std::move(it->second);
	parkedColumnBytes -= parked.compressed.size();
	parkedColumns.erase(it);

	std::vector<byte_t> raw(parked.rawSize);
	uLongf rawLen = static_cast<uLongf>(raw.size());
	if (uncompress(reinterpret_cast<Bytef *>(raw.data()), &rawLen,
	               reinterpret_cast<const Bytef *>(parked.compressed.data()),
	               static_cast<uLong>(parked.compressed.size())) != Z_OK || rawLen != raw.size())
	{
		MC_LOG_ERROR("net.park", "corrupt parked column %d,%d\n", parked.chunkX, parked.chunkZ);
		return false;
	}
	Chunk *chunk = clientChunkProvider->prepareChunk(parked.chunkX, parked.chunkZ);
	if (chunk == nullptr || !chunk->func_48494_a(raw.data(), raw.size(), parked.primaryMask,
	                                             parked.addMask, true, nullptr, parked.hasSkylight))
		return false;
	if (dynamic_cast<WorldProviderSurface *>(worldProvider) == nullptr)
		chunk->resetRelightChecks();
	const int_t minX = JavaArithmetic::intShl(parked.chunkX, 4);
	const int_t minZ = JavaArithmetic::intShl(parked.chunkZ, 4);
	markBlocksDirty(minX, 0, minZ, minX + 15, WorldHeight::HEIGHT, minZ + 15);
	// Entities that walked in while it was parked were indexed in the shared
	// blank column; index them in the real one so hits and collisions find them.
	for (Entity *entity : loadedEntityList)
		if (entity != nullptr && !entity->isDead && entity->addedToChunk &&
		    entity->chunkCoordX == parked.chunkX && entity->chunkCoordZ == parked.chunkZ)
			chunk->addEntity(entity);
	++unparkedTotal;
	return true;
}

#if MC_LOG_LEVEL > 0
// 220: network half of the teleport-hole probe (RenderGlobal logs the mesh half).
// Inside the drawn radius every column should be resident; "missing" ones never
// arrived (or were unloaded by the server: nearUnloads), "parked" ones are waiting
// for unparkColumn. Counts of map chunks / unloads received since the last line
// tell whether the server is still sending.
void WorldClient::logColumnProbe(const EntityPlayer *player, int_t view)
{
	const double jumpX = player->posX - columnProbeLastX;
	const double jumpZ = player->posZ - columnProbeLastZ;
	columnProbeLastX = player->posX;
	columnProbeLastZ = player->posZ;
	if (jumpX * jumpX + jumpZ * jumpZ > 48.0 * 48.0)
	{
		columnProbeFast = 12;
		columnProbeNextTick = parkTick;
	}
	if (parkTick < columnProbeNextTick)
		return;
	columnProbeNextTick = parkTick + (columnProbeFast > 0 ? 20u : 100u);
	if (columnProbeFast > 0)
		--columnProbeFast;

	const int_t centerX = JavaArithmetic::intShr(MathHelper::floor_double(player->posX), 4);
	const int_t centerZ = JavaArithmetic::intShr(MathHelper::floor_double(player->posZ), 4);
	int resident = 0, parked = 0, missing = 0;
	char missingList[96] = "";
	std::size_t missingLen = 0;
	for (int_t dz = -view; dz <= view; ++dz)
		for (int_t dx = -view; dx <= view; ++dx)
		{
			const int_t cx = centerX + dx, cz = centerZ + dz;
			if (clientChunkProvider->hasChunk(cx, cz))
				++resident;
			else if (parkedColumns.count(ChunkCoordIntPair::chunkXZ2Long(cx, cz)) != 0)
				++parked;
			else
			{
				++missing;
				if (missingLen + 12 < sizeof(missingList))
					missingLen += std::snprintf(missingList + missingLen, sizeof(missingList) - missingLen, " %d,%d", (int)cx, (int)cz);
			}
		}
	const unsigned long mapChunks = sendQueue != nullptr ? sendQueue->getMapChunkCount() : 0;
	const unsigned long unloads = sendQueue != nullptr ? sendQueue->getPreChunkUnloadCount() : 0;
	Minecraft *mc = Minecraft::getMinecraft();
	MC_LOG_INFO("net.cols", "at %d,%d view=%d: resident=%d parked=%d missing=%d%s | rx map+%lu unload+%lu (near %lu) | park+%u unpark+%u | loaded=%d p0local=%d\n",
	            (int)centerX, (int)centerZ, (int)view, resident, parked, missing, missingList,
	            mapChunks - columnProbeMapChunks, unloads - columnProbeUnloads, nearUnloads,
	            (unsigned)(parkedTotal - columnProbeParked), (unsigned)(unparkedTotal - columnProbeUnparked),
	            (int)clientChunkProvider->getLoadedChunkCount(),
	            (int)(!playerEntities.empty() && mc != nullptr && playerEntities[0] == mc->thePlayer));
	columnProbeMapChunks = mapChunks;
	columnProbeUnloads = unloads;
	columnProbeParked = parkedTotal;
	columnProbeUnparked = unparkedTotal;
	nearUnloads = 0;
}
#endif

void WorldClient::parkDistantColumns()
{
	++parkTick;
	Minecraft *mc = Minecraft::getMinecraft();
	// Centre on the local player, not playerEntities[0]: a respawn re-adds the
	// local player at the end of that list, and with anyone else on the server
	// slot 0 is then another player, so the columns around us got parked as
	// "far" (entity-free ones vanished into holes until the next teleport).
	if (mc == nullptr || mc->thePlayer == nullptr || mc->thePlayer->worldObj != this ||
	    clientChunkProvider == nullptr || mc->renderGlobal == nullptr)
		return;
	const EntityPlayer *player = mc->thePlayer;
	const int_t centerX = JavaArithmetic::intShr(MathHelper::floor_double(player->posX), 4);
	const int_t centerZ = JavaArithmetic::intShr(MathHelper::floor_double(player->posZ), 4);
	// Drawn radius + 1 stays resident (meshes read their neighbours); everything
	// farther is parked. The first build parked beyond drawn + 3 = 6, which is
	// exactly a view-distance 6 server's edge, so nothing was ever saved (log
	// 15-12: parked=0 resident=169 view=3).
	const int_t view = std::max<int_t>(3, mc->renderGlobal->getRenderChunksWide() / 2);
#if MC_LOG_LEVEL > 0
	logColumnProbe(player, view);
#endif
	const int_t keepRadius = view + 1;
	const int_t parkRadius = view + 1;
	auto dist = [&](int_t x, int_t z)
	{
		return std::max(std::abs(x - centerX), std::abs(z - centerZ));
	};

	// Bring back what the player approaches, nearest first, 2 per tick.
	if (!parkedColumns.empty())
	{
		std::vector<std::pair<int_t, ulong_t>> near;
		for (const auto &entry : parkedColumns)
		{
			const int_t d = dist(entry.second.chunkX, entry.second.chunkZ);
			if (d <= keepRadius)
				near.push_back({d, entry.first});
		}
		std::sort(near.begin(), near.end());
		for (std::size_t i = 0; i < near.size() && i < 2; ++i)
			unparkColumn(near[i].second);
	}

	// Park once a second, farthest first, at most 6 columns (~1-2 ms each).
	if (parkTick % 20 != 0)
		return;
	for (auto it = recentlyUnparked.begin(); it != recentlyUnparked.end();)
		it = (parkTick - it->second > 600) ? recentlyUnparked.erase(it) : std::next(it);
	std::vector<Chunk *> far;
	clientChunkProvider->collectOutsideRadius(centerX, centerZ, parkRadius, far);
	std::sort(far.begin(), far.end(), [&](Chunk *a, Chunk *b)
	{
		return dist(a->xPosition, a->zPosition) > dist(b->xPosition, b->zPosition);
	});
	int_t parkedNow = 0;
	for (Chunk *chunk : far)
	{
		if (parkedNow >= 6)
			break;
		if (recentlyUnparked.count(ChunkCoordIntPair::chunkXZ2Long(chunk->xPosition, chunk->zPosition)) != 0)
			continue;
		if (parkColumn(chunk))
			++parkedNow;
	}
	if (parkTick % 600 == 0)
		MC_LOG_INFO("net.park", "parked=%u (%u KB) resident=%d view=%d parkedTotal=%u unparkedTotal=%u\n",
		            (unsigned)parkedColumns.size(), (unsigned)(parkedColumnBytes / 1024),
		            (int)clientChunkProvider->getLoadedChunkCount(), (int)view,
		            (unsigned)parkedTotal, (unsigned)unparkedTotal);
}
#endif
