#pragma once
#include "NoiseBuffer.h"

#include <cstddef>
#include <memory>
#include <vector>

#include "IChunkProvider.h"
#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"
#include "NoiseGeneratorOctaves.h"
#include "Terrain1710.h"
#include "platform/PlatformTuning.h"

#if PLATFORM_USE_HEIGHTMAP_TERRAIN
#include "LiteTerrainShape.h"
#endif

class World;
class Chunk;
class BiomeGenBase;
class MapGenBase;
class MapGenMineshaft;
class MapGenStructure;
class MapGenVillage;
class MapGenStronghold;
class MapGenScatteredFeature;
class MapGenRuinedPortal;
class IProgressUpdate;
class WorldChunkManager;

// net.minecraft.src.ChunkProviderGenerate
class ChunkProviderGenerate : public IChunkProvider
{
public:
	ChunkProviderGenerate(World *world, long_t l, bool mapFeaturesEnabled = true,
	                      bool isolatedBiomeSource = false);
	~ChunkProviderGenerate() override;


	Chunk *prepareChunk(int_t i, int_t j) override;
	bool generateAsyncChunkData(int_t chunkX, int_t chunkZ, std::vector<byte_t> &data);
	Chunk *finishAsyncChunkData(int_t chunkX, int_t chunkZ, std::vector<byte_t> &data);
	Chunk *provideChunk(int_t i, int_t j) override;
	Chunk *loadChunk(int_t i, int_t j) override;

	bool    chunkExists(int_t i, int_t j) override;
	void    populate(IChunkProvider *ichunkprovider, int_t i, int_t j) override;
#if PLATFORM_INCREMENTAL_POPULATE
	bool    populateStep(IChunkProvider *ichunkprovider, int_t i, int_t j) override;
#endif
	bool    saveChunks(bool flag, IProgressUpdate *iprogressupdate) override;
	bool    unload100OldestChunks() override;
	bool    canSave() override;
	jstring makeString() override;
	std::vector<SpawnListEntry> *getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z) override;

	ChunkPosition *findClosestStructure(World *world, const jstring &name, int_t x, int_t y, int_t z) override;
	void recreateStructures(int_t x, int_t z) override;
	void saveStructureData(bool onlyIfLarge) override;

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	bool beginGenerationTask(int_t chunkX, int_t chunkZ);
	bool advanceGenerationTask();
	void cancelGenerationTask();
	bool hasGenerationTask() const;
	int_t generationTaskX() const;
	int_t generationTaskZ() const;
	Chunk *takeGeneratedChunk();
#endif

private:

	void seedChunkGeneration(int_t chunkX, int_t chunkZ);
	// Java 1.7.10 shape + surface into blocks/metadata (32768 each, x << 11 | z << 7 | y);
	// biomeIds gets the chunk's biome bytes.
	void generateBaseTerrain(int_t chunkX, int_t chunkZ, byte_t *blocks, byte_t *metadata, byte_t biomeIds[256]);
	void generateCaves(int_t chunkX, int_t chunkZ, byte_t *blocks);
	void generateRavines(int_t chunkX, int_t chunkZ, byte_t *blocks);
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	// Sliced forms of the two sweeps above, for advanceGenerationTask(). Each
	// advances cursor by at most PLATFORM_GENERATION_SOURCE_COLUMNS_PER_STEP
	// source columns and returns true once its sweep is complete.
	bool generateCavesStep(int_t chunkX, int_t chunkZ, byte_t *blocks, int_t &cursor);
	bool generateRavinesStep(int_t chunkX, int_t chunkZ, byte_t *blocks, int_t &cursor);
	bool generateStructuresStep(int_t chunkX, int_t chunkZ, byte_t *blocks, int_t &cursor);
#endif
	// Mineshafts, villages and strongholds in one source sweep
	// (MapGenBase::generateRangeShared); the three used to walk the same 17x17
	// columns and derive the same per-column seed independently.
	static constexpr int_t MAX_STRUCTURE_GENERATORS = 5;
	void generateStructures(int_t chunkX, int_t chunkZ, byte_t *blocks);
	int_t structureGenerators(MapGenStructure *out[MAX_STRUCTURE_GENERATORS]) const;
	// Bounds the three structure caches around the chunk just generated; see
	// PLATFORM_STRUCTURE_START_RETENTION_BLOCKS.
	void trimStructureStarts(int_t chunkX, int_t chunkZ);
#if PLATFORM_CHUNK_LOCAL_DECORATION
	// Vegetation/ore decoration against the generation buffer, before the
	// Chunk exists; see ChunkProviderGenerateDecorateLocal.cpp. metadata is a
	// byte per block in the blocks layout and is cleared here first.
	void decorateChunkLocal(int_t chunkX, int_t chunkZ, byte_t *blocks, byte_t *metadata,
	                        const byte_t biomeIds[256]);
	void seedChunkDecoration(Random &random, int_t chunkX, int_t chunkZ) const;
#endif
	void generateCopperOre(Chunk *chunk, int_t chunkX, int_t chunkZ);
	Chunk *buildGeneratedChunk(int_t chunkX, int_t chunkZ, const byte_t biomeIds[256],
	                           const byte_t *blocks, std::size_t blockCount,
	                           const byte_t *metadata = nullptr);
	void finishGeneratedChunkLighting(Chunk *chunk);
	WorldChunkManager *generationWorldChunkManager() const;

	// The 1.6.4 density/surface octaves (field_912_k..mobSpawnerNoise, ~160 KB of permutation
	// tables per provider, twice with the async thread's) and the 1.6.4 cave/ravine carvers are
	// gone: Terrain1710 builds its own 1.7.10 noises from the seed. rand only drives populate.
	Random rand;
	World *worldObj;
	std::unique_ptr<WorldChunkManager> isolatedWorldChunkManager;
	bool mapFeaturesEnabled;
	std::vector<byte_t> blocksScratch;
	// 1.7.10 terrain writes metadata (podzol, coarse dirt, red sand, stained clay), so the
	// buffer exists on every profile now, not only with chunk-local decoration.
	std::vector<byte_t> metadataScratch;
	// Java 1.7.10 terrain (Terrain1710.cpp): replaces the 1.6.4 noise above for overworld
	// shape, surface, caves and ravines. Built from the world seed like Java's own generators.
	std::unique_ptr<Terrain1710::Generator> terrain1710;
	// The 1:1 biomes of the chunk generateBaseTerrain() just did; generateCaves() hands them
	// to the carvers (dirt under carved grass takes the biome's top block).
	int_t terrainBiomes1710[256];


	MapGenMineshaft *mineshaftGenerator;
	MapGenVillage *villageGenerator;
	MapGenStronghold *strongholdGenerator;
	MapGenScatteredFeature *scatteredFeatureGenerator;
	// Mojang 1.16.5 Ruined Portals (only created for NewFeatures worlds).
	MapGenRuinedPortal *ruinedPortalGenerator;

	std::vector<BiomeGenBase *> biomesForGeneration;
#if PLATFORM_USE_HEIGHTMAP_TERRAIN
	std::vector<BiomeGenBase *> liteBiomeHalo;
	std::vector<LiteTerrain::BiomeBlendSample> liteBiomeSamples;
	byte_t liteColumnTop[256] = {};
	byte_t liteTerrainHeight[256] = {};
#endif



#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	enum class GenerationStage
	{
		BaseTerrain,
		Caves,
		Ravines,
		Structures,
#if PLATFORM_CHUNK_LOCAL_DECORATION
		Decorate,
#endif
		BuildChunk,
		Skylight,
		Done
	};

	struct GenerationTask
	{
		bool active = false;
		int_t chunkX = 0;
		int_t chunkZ = 0;
		GenerationStage stage = GenerationStage::BaseTerrain;
		// Position within the current stage's MapGenBase source sweep. Reset when
		// a sweep stage is entered; see MapGenBase::generateRange.
		int_t sourceCursor = 0;
		std::vector<byte_t> blocks;
		std::vector<byte_t> metadata; // 1.7.10 surface metadata, every profile
		byte_t biomeIds[256] = {};
		// This task's 1:1 biomes for the carvers; kept here, not in terrainBiomes1710, because
		// another chunk may run generateBaseTerrain() between two slices.
		int_t biomes1710[256] = {};
		Chunk *chunk = nullptr;
	};

	GenerationTask generationTask;
#endif

#if PLATFORM_INCREMENTAL_POPULATE
	enum class PopulateStage
	{
		Structures,
		WaterLake,
		LavaLake,
		Dungeons,
		BiomeDecoration,
		BiomeDecorationExtras,
		Spawning,
		Snow,
		Done
	};

	struct PopulateTask
	{
		bool active = false;
		int_t chunkX = 0;
		int_t chunkZ = 0;
		int_t blockX = 0;
		int_t blockZ = 0;
		BiomeGenBase *biome = nullptr;
		bool villageGenerated = false;
		bool decorationStarted = false;
		Random random{0};
		PopulateStage stage = PopulateStage::Structures;
		int_t index = 0;
		long long totalNs = 0;
	};

	void beginPopulateTask(int_t i, int_t j);
	bool advancePopulateTask();
	void finishPopulateTask();
	PopulateTask populateTask;
#endif
};
