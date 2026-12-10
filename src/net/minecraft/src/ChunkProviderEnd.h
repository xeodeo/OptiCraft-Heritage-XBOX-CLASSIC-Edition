#pragma once

#include <vector>

#include "IChunkProvider.h"
#include "NoiseBuffer.h"
#include "NoiseGeneratorOctaves.h"
#include "java/Random.h"
#include "platform/PlatformTuning.h"

class BiomeGenBase;
class World;

// net.minecraft.src.ChunkProviderEnd
class ChunkProviderEnd : public IChunkProvider
{
public:
	ChunkProviderEnd(World *world, long_t seed);
	~ChunkProviderEnd() override;

	Chunk *prepareChunk(int_t x, int_t z) override;
	Chunk *loadChunk(int_t x, int_t z) override;
	Chunk *provideChunk(int_t x, int_t z) override;
	bool chunkExists(int_t x, int_t z) override;
	void populate(IChunkProvider *provider, int_t x, int_t z) override;
	bool saveChunks(bool saveAll, IProgressUpdate *progress) override;
	bool unload100OldestChunks() override;
	bool canSave() override;
	jstring makeString() override;
	std::vector<SpawnListEntry> *getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z) override;
	ChunkPosition *findClosestStructure(World *world, const jstring &name, int_t x, int_t y, int_t z) override;

	void generateTerrain(int_t chunkX, int_t chunkZ, byte_t *blocks, const std::vector<BiomeGenBase *> &biomes);
	void replaceBlocksForBiome(int_t chunkX, int_t chunkZ, byte_t *blocks, const std::vector<BiomeGenBase *> &biomes);

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	// Sliced End chunk generation (noise octaves -> terrain+surface -> chunk+skylight)
	// for bounded-frame Xbox/console streaming. Mirrors ChunkProviderHell's API.
	void beginGenerationTask(int_t x, int_t z);
	bool advanceGenerationTask();
	void cancelGenerationTask();
	bool hasGenerationTask() const;
	int_t generationTaskX() const;
	int_t generationTaskZ() const;
	Chunk *takeGeneratedChunk();

	// Sliced End population (ores -> spike check -> obsidian pillar 4 layers/slice
	// + crystal/bedrock -> central dragon spawn) preserving exact RNG and dragon
	// spawn policy without stalling frames on 1900-block obsidian pillars.
	void beginPopulateTask(IChunkProvider *provider, int_t x, int_t z);
	bool advancePopulateTask(IChunkProvider *provider);
	void cancelPopulateTask();
	bool hasPopulateTask() const;
	int_t populateTaskX() const;
	int_t populateTaskZ() const;
#endif

private:
	Random endRNG;
	NoiseGeneratorOctaves noiseGen1;
	NoiseGeneratorOctaves noiseGen2;
	NoiseGeneratorOctaves noiseGen3;

public:
	NoiseGeneratorOctaves noiseGen4;
	NoiseGeneratorOctaves noiseGen5;

private:
	TerrainNoiseBuffer &initializeNoiseField(TerrainNoiseBuffer &values, int_t x, int_t y, int_t z,
	                                        int_t sizeX, int_t sizeY, int_t sizeZ);
	static void finalizeNoiseFieldFromOctaves(TerrainNoiseBuffer &values,
	                                          const TerrainNoiseBuffer &data1,
	                                          const TerrainNoiseBuffer &data2,
	                                          const TerrainNoiseBuffer &data3,
	                                          const TerrainNoiseBuffer &data4,
	                                          const TerrainNoiseBuffer &data5,
	                                          int_t x, int_t z, int_t sizeX, int_t sizeY, int_t sizeZ);
	static void fillTerrainFromDensities(const TerrainNoiseBuffer &densitiesBuf, byte_t *blocks);

	World *endWorld;
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	struct IncrementalGenerationTask;
	struct IncrementalPopulateTask;
	IncrementalGenerationTask *genTask;
	IncrementalPopulateTask *popTask;
#endif
	TerrainNoiseBuffer densities;
	std::vector<BiomeGenBase *> biomesForGeneration;
	TerrainNoiseBuffer noiseData1;
	TerrainNoiseBuffer noiseData2;
	TerrainNoiseBuffer noiseData3;
	TerrainNoiseBuffer noiseData4;
	TerrainNoiseBuffer noiseData5;
};
