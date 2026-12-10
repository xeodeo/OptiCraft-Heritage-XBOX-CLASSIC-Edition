#pragma once
#include "NoiseBuffer.h"

#include <vector>

#include "IChunkProvider.h"
#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"
#include "NoiseGeneratorOctaves.h"
#include "platform/PlatformTuning.h"

class BiomeGenBase;
class World;
class Chunk;
class MapGenBase;
class MapGenNetherBridge;
class IProgressUpdate;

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

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	// Sliced 1.2.5 Nether generation (noise octaves -> terrain fill -> surface/bedrock
	// -> cave/bridge sweeps -> chunk build) for bounded-frame Xbox/console streaming.
	void beginGenerationTask(int_t i, int_t j);
	bool advanceGenerationTask();
	void cancelGenerationTask();
	bool hasGenerationTask() const;
	int_t generationTaskX() const;
	int_t generationTaskZ() const;
	Chunk *takeGeneratedChunk();

	// Sliced 1.2.5 Nether population (fortress -> lava -> fire -> glowstone1 ->
	// glowstone2 -> mushrooms) preserving exact per-chunk hellRNG draw order.
	void beginPopulateTask(IChunkProvider *ichunkprovider, int_t i, int_t j);
	bool advancePopulateTask(IChunkProvider *ichunkprovider);
	void cancelPopulateTask();
	bool hasPopulateTask() const;
	int_t populateTaskX() const;
	int_t populateTaskZ() const;
#endif

private:
	TerrainNoiseBuffer &generateNoiseField(TerrainNoiseBuffer &ad, int_t i, int_t j, int_t k,
	                                        int_t l, int_t i1, int_t j1); // func_4057_a
	static void finalizeNoiseFieldFromOctaves(TerrainNoiseBuffer &ad,
	                                          const TerrainNoiseBuffer &f,
	                                          const TerrainNoiseBuffer &g,
	                                          const TerrainNoiseBuffer &c,
	                                          const TerrainNoiseBuffer &d,
	                                          const TerrainNoiseBuffer &e,
	                                          int_t l, int_t i1, int_t j1);
	static void fillTerrainFromNoiseField(const TerrainNoiseBuffer &noiseField, byte_t *abyte0);
	void replaceHellBlocksWith(int_t i, int_t j, byte_t *abyte0, Random &rng,
	                           TerrainNoiseBuffer &bufP, TerrainNoiseBuffer &bufQ, TerrainNoiseBuffer &bufR);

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
