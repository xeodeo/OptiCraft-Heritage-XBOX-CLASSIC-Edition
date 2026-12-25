#pragma once
#include "NoiseBuffer.h"

#include <vector>

#include "IChunkProvider.h"
#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"
#include "NoiseGeneratorOctaves.h"
#include "platform/PlatformTuning.h"
#include "platform/Log.h"

class BiomeGenBase;
class World;
class Chunk;
class MapGenBase;
class MapGenNetherBridge;
class MapGenRuinedPortal;
class MapGenBastion;
class IProgressUpdate;
namespace Nether1165
{
class Generator;
class Decorator;
}

// net.minecraft.src.ChunkProviderHell
class ChunkProviderHell : public IChunkProvider
{
public:
	ChunkProviderHell(World *world, long_t l);
	~ChunkProviderHell() override;

	void generateHellTerrain(int_t i, int_t j, byte_t *abyte0);  // func_4059_a
	void replaceHellBlocks(int_t i, int_t j, byte_t *abyte0);    // func_4058_b

	Chunk *prepareChunk(int_t i, int_t j) override;
	Chunk *provideChunk(int_t i, int_t j) override;

	bool    chunkExists(int_t i, int_t j) override;
	void    populate(IChunkProvider *ichunkprovider, int_t i, int_t j) override;
	bool    saveChunks(bool flag, IProgressUpdate *iprogressupdate) override;
	bool    unload100OldestChunks() override;
	bool    canSave() override;
	jstring makeString() override;
	std::vector<SpawnListEntry> *getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z) override;
	ChunkPosition *findClosestStructure(World *world, const jstring &name, int_t x, int_t y, int_t z) override;
	void recreateStructures(int_t x, int_t z) override;
	void saveStructureData(bool onlyIfLarge) override;

	bool isModernNether() const { return modernGenerator != nullptr; }

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	// Main-thread cost of the Nether (generation + decoration), reported every
	// few seconds as "nether.main" so builds can be compared per chunk.
	static void noteMainThreadWork(long_t ns, int_t chunksPublished, int_t chunksPopulated);
#endif

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	// Sliced chunk generation (Nether 1.16.5 and classic 1.5.2) for Xbox/console
	// bounded-frame streaming. Mirrors ChunkProviderGenerate's incremental API.
	void beginGenerationTask(int_t i, int_t j);
	bool advanceGenerationTask();
	void cancelGenerationTask();
	bool hasGenerationTask() const;
	int_t generationTaskX() const;
	int_t generationTaskZ() const;
	Chunk *takeGeneratedChunk();

	// Sliced Nether 1.16.5 population (neighbour terrain prewarm + structures +
	// Nether1165::Decorator slices) so publishPreparedChunk never stalls a frame.
	void beginPopulateTask(IChunkProvider *ichunkprovider, int_t i, int_t j);
	bool advancePopulateTask(IChunkProvider *ichunkprovider);
	void cancelPopulateTask();
	bool hasPopulateTask() const;
	int_t populateTaskX() const;
	int_t populateTaskZ() const;
#endif

private:
	void generateAncientDebris(Chunk *chunk, int_t chunkX, int_t chunkZ);
	Chunk *provideModernChunk(int_t i, int_t j);
	void populateModern(IChunkProvider *ichunkprovider, int_t i, int_t j);
	TerrainNoiseBuffer &generateNoiseField(TerrainNoiseBuffer &ad, int_t i, int_t j, int_t k,
	                                        int_t l, int_t i1, int_t j1); // func_4057_a

	// C++ constructs members in declaration order. Keep the Java RNG/noise order:
	// every NoiseGeneratorOctaves constructor consumes hellRNG immediately.
	Random hellRNG;
	NoiseGeneratorOctaves field_4169_i;
	NoiseGeneratorOctaves field_4168_j;
	NoiseGeneratorOctaves field_4167_k;
	NoiseGeneratorOctaves field_4166_l;
	NoiseGeneratorOctaves field_4165_m;

public:
	NoiseGeneratorOctaves field_4177_a;
	NoiseGeneratorOctaves field_4176_b;

private:
	World *worldObj;

	TerrainNoiseBuffer field_4163_o;
	TerrainNoiseBuffer field_4162_p;
	TerrainNoiseBuffer field_4161_q;
	TerrainNoiseBuffer field_4160_r;

	MapGenBase *caveGenerator;  // field_4159_s
	MapGenNetherBridge *netherBridgeGenerator;
	// Mojang 1.16.5 Ruined Portals & Bastion Remnants (Nether): only created for NewFeatures worlds.
	MapGenRuinedPortal *ruinedPortalGenerator;
	MapGenBastion *bastionGenerator;
	// From Mojang 1.16.5 (NoiseBasedChunkGenerator, nether settings): only
	// created for NewFeatures worlds; nullptr keeps the 1.5.2 Nether untouched.
	Nether1165::Generator *modernGenerator;
	// From Mojang 1.16.5 (Biome.generate): the biome decoration of the same
	// worlds, plus the terrain of unloaded neighbour chunks it reads/writes.
	Nether1165::Decorator *modernDecorator;

public:
	struct ModernTerrainCache; // ChunkProviderHell.cpp

private:
	ModernTerrainCache *modernCache;
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	struct IncrementalGenerationTask;
	struct IncrementalPopulateTask;
	IncrementalGenerationTask *genTask;
	IncrementalPopulateTask *popTask;
#endif

	std::vector<BiomeGenBase *> biomesForGeneration;
	TerrainNoiseBuffer field_4175_c;
	TerrainNoiseBuffer field_4174_d;
	TerrainNoiseBuffer field_4173_e;
	TerrainNoiseBuffer field_4172_f;
	TerrainNoiseBuffer field_4171_g;
};
