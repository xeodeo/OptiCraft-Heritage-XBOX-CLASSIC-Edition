#pragma once

#include <cstddef>
#include <cstdint>
#include <typeinfo>
#include <unordered_map>
#include <vector>

#include "platform/PlatformConfig.h"

#include "java/HashSet.h"
#include "java/Random.h"
#include "java/Type.h"
#include "ChunkPosition.h"
#include "EnumSkyBlock.h"
#include "WorldHeight.h"
#include "platform/PlatformTuning.h"
#if PLATFORM_ENTITY_QUERY_CACHE
#include "platform/world/PlatformEntityQueryCache.h"
#endif

class AxisAlignedBB;
class BlockContainer;
class ExtendedBlockStorage;
class IChunkProvider;
class BiomeGenBase;
class WorldChunkManager;
class ChunkCoordIntPair;
class TileEntity;
class World;
class Entity;
class NBTTagCompound;

struct ChunkPositionHash
{
	size_t operator()(const ChunkPosition &p) const { return (size_t)(uint_t)p.hashCode(); }
};

struct ChunkPositionEqual
{
	bool operator()(const ChunkPosition &a, const ChunkPosition &b) const { return a.equals(b); }
};

// net.minecraft.src.Chunk
class Chunk
{
public:
	static constexpr int_t SECTION_COUNT = WorldHeight::SECTION_COUNT;
	static constexpr int_t SECTION_HEIGHT = WorldHeight::SECTION_HEIGHT;
	static constexpr int_t WORLD_HEIGHT = WorldHeight::HEIGHT;

	Chunk(World *world, int_t i, int_t j);
	Chunk(World *world, const std::vector<byte_t> &abyte0, int_t i, int_t j);
	// metadata, when given, is a byte per block in the same layout as blocks
	// (generator buffers carry chunk-local decoration that way); only the low
	// nibble of each entry is stored.
	Chunk(World *world, const byte_t *blocks, std::size_t blockCount, int_t i, int_t j,
	      const byte_t *metadata = nullptr);
	virtual ~Chunk();

	virtual bool isAtLocation(int_t i, int_t j);
	virtual int_t getHeightValue(int_t i, int_t j);
	virtual int_t getTopFilledSegment() const;
	void func_4143_d();
	ExtendedBlockStorage **getBlockStorageArray();
	ExtendedBlockStorage *const *getBlockStorageArray() const;
	void setStorageArrays(ExtendedBlockStorage *const *storage, int_t count = SECTION_COUNT);
	ExtendedBlockStorage *getBlockStorage(int_t sectionY);
	const ExtendedBlockStorage *getBlockStorage(int_t sectionY) const;

	virtual void initBlockLight();
	virtual void generateHeightMap();
	virtual void generateSkylightMap();
	virtual void onChunkLoadData();

	virtual int_t getBlockLightOpacity(int_t i, int_t j, int_t k);
	virtual int_t getBlockID(int_t i, int_t j, int_t k);
	virtual bool setBlockIDWithMetadata(int_t i, int_t j, int_t k, int_t l, int_t i1);
	virtual bool setBlockID(int_t i, int_t j, int_t k, int_t l);
	bool setVegetationBlockIDWithMetadataForPopulation(int_t i, int_t j, int_t k,
	                                                   int_t blockId, int_t metadata);
	int_t flushPopulationSkylightColumns();
	// Runs one column skylight relight + occlusion mark after a bulk block break
	// cleared one or more blocks in local column (i, k) up to maxClearedY.
	void relightClearedColumn(int_t i, int_t maxClearedY, int_t k);
	bool replaceBlockIDForPopulation(int_t i, int_t j, int_t k,
	                                 int_t expectedId, int_t newId);
	virtual int_t getBlockMetadata(int_t i, int_t j, int_t k);
	virtual bool setBlockMetadata(int_t i, int_t j, int_t k, int_t l);
	std::uint32_t getBlockSectionRevision(int_t sectionY) const;

	virtual int_t getSavedLightValue(EnumSkyBlock *enumskyblock, int_t i, int_t j, int_t k);
	virtual void setLightValue(EnumSkyBlock *enumskyblock, int_t i, int_t j, int_t k, int_t l);
	virtual int_t getBlockLightValue(int_t i, int_t j, int_t k, int_t l);

	virtual void addEntity(Entity *entity);
	virtual void removeEntity(Entity *entity);
	virtual void removeEntityAtIndex(Entity *entity, int_t i);
	void removeEntityFromAllSections(Entity *entity);
	void addDormantModEntity(NBTTagCompound *tag);
	void clearDormantModEntities();
	virtual bool canBlockSeeTheSky(int_t i, int_t j, int_t k);

	virtual TileEntity *getChunkBlockTileEntity(int_t i, int_t j, int_t k);
	virtual void addTileEntity(TileEntity *tileentity);
	virtual void setChunkBlockTileEntity(int_t i, int_t j, int_t k, TileEntity *tileentity);
	virtual void removeChunkBlockTileEntity(int_t i, int_t j, int_t k);
	// Removes the entry only while it still holds tileentity (not in Java, see World::updateEntities).
	void removeChunkBlockTileEntityIfSame(int_t i, int_t j, int_t k, TileEntity *tileentity);
	// Drops the map entry if it still holds tileentity, loaded or not; for callers about to delete it.
	void detachTileEntityEntry(int_t i, int_t j, int_t k, TileEntity *tileentity);

	virtual void onChunkLoad();
	virtual void onChunkUnload();
	virtual void setChunkModified();
	void markRuntimeSaveRequired();
	void clearRuntimeSaveRequired();
	bool isRuntimeSaveRequired() const;

	virtual void getEntitiesWithinAABBForEntity(Entity *entity, AxisAlignedBB *axisalignedbb, std::vector<Entity *> &list);
	virtual void getEntitiesOfTypeWithinAAAB(const std::type_info &type, AxisAlignedBB *axisalignedbb, std::vector<Entity *> &list);

	virtual bool needsSaving(bool flag);

	// Beta protocol compatibility path. The 1.2.5 protocol uses section masks and
	// func_48494_a() below; keeping this method lets the current multiplayer code
	// remain usable while Packet51 is migrated separately.
	virtual int_t setChunkData(byte_t *abyte0, int_t i, int_t j, int_t k,
	                           int_t l, int_t i1, int_t j1, int_t k1);

	// Minecraft 1.2.5 section payload loader (Packet51/52 layout). Returns false
	// when the supplied buffer is shorter than the masks require and leaves data
	// already copied into earlier sections untouched, matching stream semantics
	// while preventing out-of-bounds reads in C++.
	// Protocol 61 Packet56MapChunks sets skyLightSent=false in Nether/End (2 nibble planes instead of 3).
	bool func_48494_a(const byte_t *bytes, std::size_t length,
	                  int_t primaryBitMask, int_t addBitMask,
	                  bool includeBiomeData, std::size_t *bytesConsumed = nullptr,
	                  bool hasSkylight = true);

	// Inverse of func_48494_a(includeBiomeData=true): writes this column in the
	// 1.5.2 network layout so WorldClient can park a far multiplayer column
	// compressed and re-import it unchanged later (the server never resends a
	// column it still considers loaded).
	void exportNetworkColumn(std::vector<byte_t> &out, int_t &primaryBitMask,
	                         int_t &addBitMask, bool hasSkylight) const;

	virtual bool getAreLevelsEmpty(int_t minY, int_t maxY) const;
	void removeUnknownBlocks();
	void populateChunk(IChunkProvider *provider, IChunkProvider *generator, int_t chunkX, int_t chunkZ);
	int_t getPrecipitationHeight(int_t localX, int_t localZ);
	ChunkCoordIntPair getChunkCoordIntPair() const;
	BiomeGenBase *func_48490_a(int_t localX, int_t localZ, WorldChunkManager *manager);
	void updateSkylight();
	void resetRelightChecks();
	void enqueueRelightChecks();

	std::vector<byte_t> &getBiomeArray();
	const std::vector<byte_t> &getBiomeArray() const;
	bool setBiomeArray(std::vector<byte_t> biomeData);

	Random getRandomWithSeed(long_t l);
	virtual bool isEmpty();
	virtual bool isEmptyChunk();
	void remapBlocks();

	static bool isLit;

	bool field_50120_o;
	bool isChunkLoaded;
	World *worldObj;
	int_t precipitationHeightMap[256];
	bool updateSkylightColumns[256];
	int_t heightMap[256];
	const int_t xPosition;
	const int_t zPosition;
	std::unordered_map<ChunkPosition, TileEntity *, ChunkPositionHash, ChunkPositionEqual> chunkTileEntityMap;
	JavaHashSet<ChunkPosition, ChunkPositionHash, ChunkPositionEqual> chunkTileEntityOrder;
	std::vector<Entity *> entities[SECTION_COUNT];
	// Preserved NBT compounds for entities belonging to disabled mods (encargo 115).
	// Owned by this Chunk; written back verbatim on chunk save and revived if the mod is re-enabled.
	std::vector<NBTTagCompound *> dormantModEntities;
#if PLATFORM_ENTITY_QUERY_CACHE
	std::uint32_t entitySectionRevision[SECTION_COUNT];
	std::uint32_t entitySectionValidatedGen[SECTION_COUNT] = {};
	std::uint32_t entitySectionValidatedRev[SECTION_COUNT] = {};
	PlatformEntityQueryCache<Entity> *entityQueryCaches[SECTION_COUNT];
#endif
	bool isTerrainPopulated;
	// Java 1.6.4 Chunk.inhabitedTime: ticks players have spent near this chunk (NBT "InhabitedTime"),
	// read by World::getTensionFactorForBlock. 1.5.2 ignores the extra tag, so shared saves still open.
	long_t inhabitedTime = 0;
	bool isModified;
	bool runtimeSaveRequired;
	// Set instead of calling generateSkylightMap() immediately when the write
	// happens inside World's population fast path (see
	// World::isPopulationFastPathChunk). One chunk decoration step can place
	// dozens of blocks above the existing heightmap (a tree's trunk and leaves,
	// almost all of them), each of which used to trigger its own full 16x16
	// column rescan; endPopulationFastPath() now collapses those into one.
	bool skylightRegenPending = false;
	bool neverSave;
	bool hasEntities;
	long_t lastSaveTime;
	long_t lastAccessTick;
	std::uint32_t blockSectionRevision[SECTION_COUNT];

private:
	ExtendedBlockStorage *ensureBlockStorage(int_t sectionY);
	void clearBlockStorage(int_t sectionY);
	void propagateSkylightOcclusion(int_t i, int_t j);

	// Chunk residency memo for one updateSkylight_do() pass.
	//
	// The gap-lighting scan asks doChunksNearChunkExist(range 16) up to five
	// times per column, and each of those walks a 3x3 chunk rectangle through the
	// provider hash -- up to ~11500 lookups for one chunk. Every rectangle it can
	// ask about lies inside this chunk's 5x5 neighbourhood, so resolve that once
	// and answer from here. Only valid for the duration of the pass; relightBlock
	// takes the same path with a null memo and queries World directly.
	struct SkylightNeighbourhood
	{
		static const int_t RADIUS = 2;
		static const int_t AXIS = RADIUS * 2 + 1;

		int_t originChunkX = 0;
		int_t originChunkZ = 0;
		bool  loaded[AXIS * AXIS] = {};
	};

	void updateSkylight_do();
	int_t skylightNeighbourHeight(int_t worldX, int_t worldZ) const;
	bool skylightNeighboursLoaded(int_t worldX, int_t worldZ,
	                              const SkylightNeighbourhood *neighbourhood) const;
	void checkSkylightNeighborHeight(int_t i, int_t j, int_t k,
	                                 const SkylightNeighbourhood *neighbourhood);
	void updateSkylightNeighborHeight(int_t i, int_t j, int_t minY, int_t maxY,
	                                  const SkylightNeighbourhood *neighbourhood);
	void relightBlock(int_t i, int_t j, int_t k);
	void generateSkylightMap(const std::uint32_t *columnMask);
	bool isValidLocalPosition(int_t x, int_t y, int_t z) const;

	ExtendedBlockStorage *storageArrays[SECTION_COUNT];
	std::vector<byte_t> blockBiomeArray;
	bool initialHeightMapReady;
	std::uint32_t populationSkylightDirty[8];
	bool isGapLightingUpdated;
	int_t queuedLightChecks;
};
