#pragma once

#include "World.h"
#include "java/HashSet.h"
#include "java/String.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include "platform/PlatformTuning.h"

class ChunkProviderClient;
class MCHash;
class NetClientHandler;
class WorldBlockPositionType;
class WorldSettings;

#include "WorldClientEntityIdentity.h"

// Xbox (15-12, user): on a server the far columns the Xbox never draws kept ~5 MB
// of block and light arrays (server view-distance 6 = 169 columns). They are
// parked zlib-compressed instead (~5-10 KB each) and re-imported on approach.
// They cannot simply be dropped: the server never resends a column it still
// considers loaded, so a dropped one would come back as a hole.
#if PLATFORM_XBOX && !PLATFORM_MP_DEFERRED_CHUNKS
#define WORLDCLIENT_PARK_COLUMNS 1
#else
#define WORLDCLIENT_PARK_COLUMNS 0
#endif

class WorldClient : public World
{
public:
	WorldClient(NetClientHandler *sendQueue, long_t seed, int_t dimension);
	WorldClient(NetClientHandler *sendQueue, const WorldSettings &settings, int_t dimension, int_t difficulty);
	~WorldClient() override;

	void tick() override;
	// Java 1.6+/1.5.2 convention: negative Packet4UpdateTime freezes daylight cycle at abs(time).
	void setWorldTime(long_t time) override;
	void invalidateBlockReceiveRegion(int_t minX, int_t minY, int_t minZ,
	                                  int_t maxX, int_t maxY, int_t maxZ);
	void setSpawnLocation() override;
	void scheduleBlockUpdate(int_t x, int_t y, int_t z, int_t blockId, int_t delay) override;
	bool TickUpdates(bool force) override;
	void doPreChunk(int_t chunkX, int_t chunkZ, bool load);
	bool shouldKeepChunk(int_t chunkX, int_t chunkZ) const;
	void cacheCompressedChunk(int_t chunkX, int_t chunkZ, bool includeInitialize,
	                          int_t primaryMask, int_t addMask,
	                          std::vector<byte_t> compressed,
	                          bool hasSkylight = true);
#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS
	void finishDeferredChunkPacketBatch();
#endif
	void deferBlockChange(int_t x, int_t y, int_t z, int_t blockId, int_t metadata);
	// Packet130 can arrive before the column is resident; keep the four lines
	// until blockExists() becomes true instead of dropping the text forever.
	void deferSignUpdate(int_t x, int_t y, int_t z, const jstring *lines);
	void dropDeferredSignUpdate(int_t x, int_t y, int_t z);
	void prioritizePlayerChunk(int_t chunkX, int_t chunkZ);
	std::size_t getDeferredChunkCount() const { return deferredChunks.size(); }
	std::size_t getDeferredChunkBytes() const { return deferredChunkBytes; }
	ulong_t getDeferredChunkEvictions() const { return deferredChunkEvictions; }
	ulong_t getDeferredChunkBudgetOverflows() const { return deferredChunkBudgetOverflows; }
	std::size_t getDeferredPromotionPendingCount() const;
	ulong_t getDeferredChunkPromotions() const { return deferredChunkPromotions; }
	ulong_t getDeferredChunkCorruptions() const { return deferredChunkCorruptions; }
	std::size_t getPendingEntitySpawnCount() const { return entitySpawnQueue.size(); }
	std::size_t getKnownEntityCount() const { return knownEntities.size(); }
	ulong_t getDeferredEntityChunkPromotions() const { return deferredEntityChunkPromotions; }
	bool entityJoinedWorld(Entity *entity) override;
	void setEntityDead(Entity *entity) override;
	// The local player crossing a dimension change must also leave knownEntities:
	// ~WorldClient hands every known entity back to World for deletion.
	void detachEntityForWorldChange(Entity *entity) override;
	void forgetEntityPointer(Entity *entity) override;
	void unloadEntities(const std::vector<Entity *> &list) override;
	void addEntityToWorld(int_t entityId, Entity *entity);
	void applyNetworkPosition(Entity *entity, double x, double y, double z, float yaw, float pitch);
	Entity *getEntityByID(int_t entityId) override;
	Entity *removeEntityFromWorld(int_t entityId);
	bool setBlockMetadata(int_t x, int_t y, int_t z, int_t metadata) override;
	bool setBlockAndMetadata(int_t x, int_t y, int_t z, int_t blockId, int_t metadata) override;
	bool setBlock(int_t x, int_t y, int_t z, int_t blockId) override;
	bool setBlockAndMetadataAndInvalidate(int_t x, int_t y, int_t z, int_t blockId, int_t metadata);
	void sendQuittingDisconnectingPacket() override;
#if PLATFORM_PS2
	// Server weather events set an instantaneous value. Update both interpolation
	// endpoints; otherwise every render tick fades from a stale previous value.
	void setRainStrength(float strength) { World::setRainStrength(strength); }
#else
	void setRainStrength(float strength) { rainingStrength = strength; }
#endif

protected:
	IChunkProvider *getChunkProvider() override;
	void updateBlocksAndPlayCaveSounds() override;
	void obtainEntitySkin(Entity *entity) override;
	void releaseEntitySkin(Entity *entity) override;
	void onEntityRemoved(Entity *entity) override;
	void updateWeather() override;

public:
	// Java 1.7.10 S2BPacketChangeGameState 7 and 8. From the first one on, the strengths of
	// this world are the server's: the local fade would undo them (it does not know when it
	// is thundering, no packet says so).
	void setServerWeatherStrength(bool thunder, float strength);

	// Any packet that edits a column must call this first (no-op unless parked).
	void ensureColumnUnparked(int_t chunkX, int_t chunkZ);
	// A full column replace or an unload makes a parked copy obsolete.
	void forgetParkedColumn(int_t chunkX, int_t chunkZ);

private:
	void dropResidentColumn(int_t chunkX, int_t chunkZ);
#if WORLDCLIENT_PARK_COLUMNS
	void parkDistantColumns();
	bool parkColumn(Chunk *chunk);
	bool unparkColumn(ulong_t key);
	struct ParkedColumn
	{
		int_t chunkX = 0, chunkZ = 0;
		int_t primaryMask = 0, addMask = 0;
		bool hasSkylight = true;
		std::size_t rawSize = 0;
		std::vector<byte_t> compressed;
	};
	std::unordered_map<ulong_t, ParkedColumn> parkedColumns;
	// Columns a packet forced back recently are not re-parked for a while, so a
	// far redstone clock or another player building cannot thrash zlib.
	std::unordered_map<ulong_t, std::uint32_t> recentlyUnparked;
	std::size_t parkedColumnBytes = 0;
	std::uint32_t parkTick = 0;
	std::uint32_t parkedTotal = 0, unparkedTotal = 0;
#if MC_LOG_LEVEL > 0
	void logColumnProbe(const EntityPlayer *player, int_t view);
	double columnProbeLastX = 0.0, columnProbeLastZ = 0.0;
	std::uint32_t columnProbeNextTick = 0;
	int columnProbeFast = 0;
	unsigned long columnProbeMapChunks = 0, columnProbeUnloads = 0;
	std::uint32_t columnProbeParked = 0, columnProbeUnparked = 0;
	unsigned long nearUnloads = 0;
#endif
#endif
	void trimClientChunkCache();
	void promoteDeferredChunks(const std::vector<Entity *> *priorityEntities = nullptr);
	bool promoteDeferredChunk(int_t chunkX, int_t chunkZ);
	void enforceDeferredChunkBudget();
	void forgetDeferredChunk(int_t chunkX, int_t chunkZ);
	void applyDeferredSignUpdates();

	struct DeferredSignUpdate
	{
		int_t x = 0, y = 0, z = 0;
		std::string text[4];
	};
	std::vector<DeferredSignUpdate> deferredSignUpdates;

	struct DeferredBlockChange
	{
		int_t x, y, z, blockId, metadata;
	};
	struct DeferredMapUpdate
	{
		int_t primaryMask = 0, addMask = 0;
		bool hasSkylight = true;
		std::vector<byte_t> compressed;
	};
	struct DeferredChunk
	{
		int_t chunkX = 0, chunkZ = 0;
		int_t primaryMask = 0, addMask = 0;
		bool hasSkylight = true;
		std::vector<byte_t> compressed;
		std::vector<DeferredMapUpdate> sectionUpdates;
		std::vector<DeferredBlockChange> changes;
		ulong_t stamp = 0;
	};
	std::unordered_map<ulong_t, DeferredChunk> deferredChunks;
	std::size_t deferredChunkBytes = 0;
	std::size_t deferredBlockChangeCount = 0;
	ulong_t deferredChunkStamp = 0;
	ulong_t deferredChunkEvictions = 0;
	ulong_t deferredChunkBudgetOverflows = 0;
	bool deferredChunkBudgetExceeded = false;
	ulong_t deferredChunkPromotions = 0;
	ulong_t deferredChunkCorruptions = 0;
	ulong_t deferredEntityChunkPromotions = 0;
	std::size_t entityRetryCursor = 0;
	std::vector<WorldBlockPositionType *> pendingBlockChanges;
	bool serverWeather = false;
	NetClientHandler *sendQueue;
	ChunkProviderClient *clientChunkProvider;
	MCHash *entityHash;
	JavaHashSet<Entity *, WorldClientEntityHash, WorldClientEntityEqual> knownEntities;
	JavaHashSet<Entity *, WorldClientEntityHash, WorldClientEntityEqual> entitySpawnQueue;
};
