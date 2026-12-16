#pragma once

#include "java/String.h"
#include "java/Type.h"

#include <vector>
#include <cstdint>

class Chunk;
class Entity;
class IProgressUpdate;
class World;
class ChunkPosition;
class SpawnListEntry;
class EnumCreatureType;

// net.minecraft.src.IChunkProvider
class IChunkProvider
{
public:
	virtual ~IChunkProvider() = default;
	virtual bool chunkExists(int_t i, int_t j) = 0;
	virtual Chunk *getChunkIfExists(int_t i, int_t j)
	{
		return chunkExists(i, j) ? provideChunk(i, j) : nullptr;
	}
	virtual Chunk *provideChunk(int_t i, int_t j) = 0;
	virtual Chunk *prepareChunk(int_t i, int_t j) = 0;
	virtual Chunk *loadChunk(int_t i, int_t j) { return prepareChunk(i, j); }
	virtual void populate(IChunkProvider *ichunkprovider, int_t i, int_t j) = 0;
	virtual bool populateStep(IChunkProvider *ichunkprovider, int_t i, int_t j)
	{
		populate(ichunkprovider, i, j);
		return true;
	}
	virtual bool saveChunks(bool flag, IProgressUpdate *iprogressupdate) = 0;
	// Java 1.6.4 saves structure starts to data/<Structure>.dat with the world
	// (MapGenStructureData). Generators override this; onlyIfLarge is set on
	// autosaves so they only write once enough has piled up.
	virtual void saveStructureData(bool onlyIfLarge) { (void)onlyIfLarge; }

	// Not in Java: a mod world generator (ChocoCraft's Gysahl bushes, a Forge
	// IWorldGenerator in the original) run once a surface chunk has had its vanilla
	// population. It must use its own Random so the vanilla terrain never changes.
	using ModPopulateHook = void (*)(World *world, int_t chunkX, int_t chunkZ);
	static ModPopulateHook modPopulateHook;
	virtual bool unload100OldestChunks() = 0;
	virtual bool canSave() = 0;
	virtual jstring makeString() = 0;

	virtual std::vector<SpawnListEntry> *getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z)
	{
		(void)type;
		(void)x;
		(void)y;
		(void)z;
		return nullptr;
	}
	virtual ChunkPosition *findClosestStructure(World *world, const jstring &name, int_t x, int_t y, int_t z)
	{
		(void)world;
		(void)name;
		(void)x;
		(void)y;
		(void)z;
		return nullptr;
	}

	// Numeric counterpart to makeString() for low-memory diagnostics. The
	// default covers generator-only providers that do not own a resident cache.
	virtual int_t getLoadedChunkCount() const { return -1; }
	// Changes whenever chunkExists() can return a different result for the same coordinates.
	virtual std::uint32_t getChunkTopologyVersion() const { return 0; }
	virtual bool isChunkPopulationPending(int_t i, int_t j) const
	{
		(void)i;
		(void)j;
		return false;
	}
	virtual std::vector<Chunk *> getLoadedChunksSnapshot() const { return {}; }
	virtual void removeEntityFromLoadedChunks(Entity *entity) { (void)entity; }
	virtual void recreateStructures(int_t x, int_t z)
	{
		(void)x;
		(void)z;
	}
};
