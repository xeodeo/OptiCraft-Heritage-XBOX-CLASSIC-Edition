#include "platform/Log.h"
#include "ChunkProviderEnd.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "BiomeEndDecorator.h"
#include "BiomeGenBase.h"
#include "Block.h"
#include "BlockSand.h"
#include "Chunk.h"
#include "EndDragonSpawnPolicy.h"
#include "EndDragonState.h"
#include "EntityDragon.h"
#include "EntityEnderCrystal.h"
#include "MathHelper.h"
#include "World.h"
#include "WorldChunkManager.h"
#include "java/Arithmetic.h"
#include "java/Math.h"
#include "java/System.h"

ChunkProviderEnd::ChunkProviderEnd(World *world, long_t seed) :
	endRNG(seed), noiseGen1(endRNG, 16), noiseGen2(endRNG, 16), noiseGen3(endRNG, 8),
	noiseGen4(endRNG, 10), noiseGen5(endRNG, 16), endWorld(world)
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	, genTask(nullptr), popTask(nullptr)
#endif
{
}

ChunkProviderEnd::~ChunkProviderEnd()
{
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	cancelGenerationTask();
	cancelPopulateTask();
	delete genTask;
	delete popTask;
	genTask = nullptr;
	popTask = nullptr;
#endif
}

void ChunkProviderEnd::fillTerrainFromDensities(const TerrainNoiseBuffer &densitiesBuf, byte_t *blocks)
{
	const int_t horizontalCells = 2;
	const int_t horizontalPoints = horizontalCells + 1;
	const int_t verticalPoints = 33;

	for (int_t cellX = 0; cellX < horizontalCells; ++cellX)
	{
		for (int_t cellZ = 0; cellZ < horizontalCells; ++cellZ)
		{
			for (int_t cellY = 0; cellY < 32; ++cellY)
			{
				const terrain_noise_real_t yStep = static_cast<terrain_noise_real_t>(0.25);
				terrain_noise_real_t d00 = densitiesBuf[((cellX + 0) * horizontalPoints + cellZ + 0) * verticalPoints + cellY];
				terrain_noise_real_t d01 = densitiesBuf[((cellX + 0) * horizontalPoints + cellZ + 1) * verticalPoints + cellY];
				terrain_noise_real_t d10 = densitiesBuf[((cellX + 1) * horizontalPoints + cellZ + 0) * verticalPoints + cellY];
				terrain_noise_real_t d11 = densitiesBuf[((cellX + 1) * horizontalPoints + cellZ + 1) * verticalPoints + cellY];
				const terrain_noise_real_t dy00 = (densitiesBuf[((cellX + 0) * horizontalPoints + cellZ + 0) * verticalPoints + cellY + 1] - d00) * yStep;
				const terrain_noise_real_t dy01 = (densitiesBuf[((cellX + 0) * horizontalPoints + cellZ + 1) * verticalPoints + cellY + 1] - d01) * yStep;
				const terrain_noise_real_t dy10 = (densitiesBuf[((cellX + 1) * horizontalPoints + cellZ + 0) * verticalPoints + cellY + 1] - d10) * yStep;
				const terrain_noise_real_t dy11 = (densitiesBuf[((cellX + 1) * horizontalPoints + cellZ + 1) * verticalPoints + cellY + 1] - d11) * yStep;

				for (int_t subY = 0; subY < 4; ++subY)
				{
					const terrain_noise_real_t xStep = static_cast<terrain_noise_real_t>(0.125);
					terrain_noise_real_t x0 = d00;
					terrain_noise_real_t x1 = d01;
					const terrain_noise_real_t dx0 = (d10 - d00) * xStep;
					const terrain_noise_real_t dx1 = (d11 - d01) * xStep;

					for (int_t subX = 0; subX < 8; ++subX)
					{
						int_t index = (subX + cellX * 8) << 11 | (cellZ * 8) << 7 | cellY * 4 + subY;
						const int_t zStride = 128;
						const terrain_noise_real_t zStep = static_cast<terrain_noise_real_t>(0.125);
						terrain_noise_real_t density = x0;
						const terrain_noise_real_t dz = (x1 - x0) * zStep;

						for (int_t subZ = 0; subZ < 8; ++subZ)
						{
							blocks[index] = density > static_cast<terrain_noise_real_t>(0.0) ? (byte_t)Block::whiteStone->blockID : 0;
							index += zStride;
							density += dz;
						}
						x0 += dx0;
						x1 += dx1;
					}

					d00 += dy00;
					d01 += dy01;
					d10 += dy10;
					d11 += dy11;
				}
			}
		}
	}
}

void ChunkProviderEnd::generateTerrain(int_t chunkX, int_t chunkZ, byte_t *blocks,
                                       const std::vector<BiomeGenBase *> &)
{
	const int_t horizontalCells = 2;
	const int_t horizontalPoints = horizontalCells + 1;
	const int_t verticalPoints = 33;
	densities = initializeNoiseField(densities, JavaArithmetic::intMul(chunkX, horizontalCells), 0,
	                                 JavaArithmetic::intMul(chunkZ, horizontalCells), horizontalPoints,
	                                 verticalPoints, horizontalPoints);
	fillTerrainFromDensities(densities, blocks);
}

void ChunkProviderEnd::replaceBlocksForBiome(int_t, int_t, byte_t *blocks,
                                             const std::vector<BiomeGenBase *> &)
{
	for (int_t x = 0; x < 16; ++x)
	{
		for (int_t z = 0; z < 16; ++z)
		{
			const int_t depth = 1;
			int_t remaining = -1;
			byte_t top = (byte_t)Block::whiteStone->blockID;
			byte_t filler = (byte_t)Block::whiteStone->blockID;
			for (int_t y = 127; y >= 0; --y)
			{
				const int_t index = (z * 16 + x) * 128 + y;
				const int_t id = blocks[index] & 255;
				if (id == 0)
				{
					remaining = -1;
				}
				else if (id == Block::stone->blockID)
				{
					if (remaining == -1)
					{
						if (depth <= 0)
						{
							top = 0;
							filler = (byte_t)Block::whiteStone->blockID;
						}
						remaining = depth;
						blocks[index] = top;
					}
					else if (remaining > 0)
					{
						--remaining;
						blocks[index] = filler;
					}
				}
			}
		}
	}
}

Chunk *ChunkProviderEnd::prepareChunk(int_t x, int_t z)
{
	return provideChunk(x, z);
}

Chunk *ChunkProviderEnd::loadChunk(int_t x, int_t z)
{
	return provideChunk(x, z);
}

Chunk *ChunkProviderEnd::provideChunk(int_t x, int_t z)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
#endif
	const long_t seedX = JavaArithmetic::longMul((long_t)x, 341873128712LL);
	const long_t seedZ = JavaArithmetic::longMul((long_t)z, 132897987541LL);
	endRNG.setSeed(JavaArithmetic::longAdd(seedX, seedZ));

	std::vector<byte_t> blocks(32768, 0);
	endWorld->getWorldChunkManager()->loadBlockGeneratorData(
		biomesForGeneration, JavaArithmetic::intMul(x, 16), JavaArithmetic::intMul(z, 16), 16, 16);
	generateTerrain(x, z, blocks.data(), biomesForGeneration);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tTerrain = System::nanoTime();
#endif
	replaceBlocksForBiome(x, z, blocks.data(), biomesForGeneration);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tReplace = System::nanoTime();
#endif
#if XBOX_AUTOPILOT
	{
		// Test builds: the seeded End terrain before population (spikes come later, from the
		// World's shared Random; see BiomeEndDecorator).
		std::uint32_t hash = 2166136261u;
		for (byte_t b : blocks)
			hash = (hash ^ static_cast<std::uint8_t>(b)) * 16777619u;
		MC_LOG_INFO("genhash", "end %d %d %08x\n", static_cast<int>(x), static_cast<int>(z), static_cast<unsigned>(hash));
	}
#endif

	Chunk *chunk = new Chunk(endWorld, blocks, x, z);
	std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
	for (std::size_t i = 0; i < biomeArray.size() && i < biomesForGeneration.size(); ++i)
		biomeArray[i] = biomesForGeneration[i] == nullptr ? 0 : (byte_t)biomesForGeneration[i]->biomeID;
	chunk->generateSkylightMap();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tEnd = System::nanoTime();
	const long_t totalUs = (tEnd - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		MC_LOG_WARN("end.gen",
		            "sync (%d,%d) total=%.1fms terrain=%.1f replace=%.1f chunk=%.1f\n",
		            x, z,
		            static_cast<double>(totalUs) / 1000.0,
		            static_cast<double>((tTerrain - t0) / 1000LL) / 1000.0,
		            static_cast<double>((tReplace - tTerrain) / 1000LL) / 1000.0,
		            static_cast<double>((tEnd - tReplace) / 1000LL) / 1000.0);
	}
#endif
	return chunk;
}

void ChunkProviderEnd::finalizeNoiseFieldFromOctaves(TerrainNoiseBuffer &values,
                                                     const TerrainNoiseBuffer &data1,
                                                     const TerrainNoiseBuffer &data2,
                                                     const TerrainNoiseBuffer &data3,
                                                     const TerrainNoiseBuffer &data4,
                                                     const TerrainNoiseBuffer &data5,
                                                     int_t x, int_t z, int_t sizeX, int_t sizeY, int_t sizeZ)
{
	const std::size_t requiredSize = checkedNoiseVolumeSize(sizeX, sizeY, sizeZ);
	if (values.size() != requiredSize)
		values.assign(requiredSize, 0.0);
	else
		std::fill(values.begin(), values.end(), 0.0);

	int_t noiseIndex = 0;
	int_t columnIndex = 0;
	for (int_t localX = 0; localX < sizeX; ++localX)
	{
		for (int_t localZ = 0; localZ < sizeZ; ++localZ)
		{
			terrain_noise_real_t var16 = (data4[columnIndex] + static_cast<terrain_noise_real_t>(256.0)) / static_cast<terrain_noise_real_t>(512.0);
			if (var16 > static_cast<terrain_noise_real_t>(1.0))
				var16 = static_cast<terrain_noise_real_t>(1.0);
			terrain_noise_real_t var18 = data5[columnIndex] / static_cast<terrain_noise_real_t>(8000.0);
			if (var18 < static_cast<terrain_noise_real_t>(0.0))
				var18 = -var18 * static_cast<terrain_noise_real_t>(0.3);
			var18 = var18 * static_cast<terrain_noise_real_t>(3.0) - static_cast<terrain_noise_real_t>(2.0);

			const float worldX = static_cast<float>(JavaArithmetic::intAdd(localX, x));
			const float worldZ = static_cast<float>(JavaArithmetic::intAdd(localZ, z));
			float islandHeight = 100.0f - MathHelper::sqrt_float(worldX * worldX + worldZ * worldZ) * 8.0f;
			if (islandHeight > 80.0f)
				islandHeight = 80.0f;
			if (islandHeight < -100.0f)
				islandHeight = -100.0f;

			if (var18 > static_cast<terrain_noise_real_t>(1.0))
				var18 = static_cast<terrain_noise_real_t>(1.0);
			var18 /= static_cast<terrain_noise_real_t>(8.0);
			var18 = static_cast<terrain_noise_real_t>(0.0);
			if (var16 < static_cast<terrain_noise_real_t>(0.0))
				var16 = static_cast<terrain_noise_real_t>(0.0);
			var16 += static_cast<terrain_noise_real_t>(0.5);
			var18 = var18 * static_cast<terrain_noise_real_t>(sizeY) / static_cast<terrain_noise_real_t>(16.0);
			++columnIndex;
			const terrain_noise_real_t centerY = static_cast<terrain_noise_real_t>(sizeY) / static_cast<terrain_noise_real_t>(2.0);

			for (int_t localY = 0; localY < sizeY; ++localY)
			{
				terrain_noise_real_t density;
				const terrain_noise_real_t verticalDistance = std::abs((static_cast<terrain_noise_real_t>(localY) - centerY) * static_cast<terrain_noise_real_t>(8.0) / var16);
				const terrain_noise_real_t low = data2[noiseIndex] / static_cast<terrain_noise_real_t>(512.0);
				const terrain_noise_real_t high = data3[noiseIndex] / static_cast<terrain_noise_real_t>(512.0);
				const terrain_noise_real_t blend = (data1[noiseIndex] / static_cast<terrain_noise_real_t>(10.0) + static_cast<terrain_noise_real_t>(1.0)) / static_cast<terrain_noise_real_t>(2.0);
				if (blend < static_cast<terrain_noise_real_t>(0.0))
					density = low;
				else if (blend > static_cast<terrain_noise_real_t>(1.0))
					density = high;
				else
					density = low + (high - low) * blend;
				density -= static_cast<terrain_noise_real_t>(8.0);
				density += islandHeight;

				const int_t topFade = 2;
				if (localY > sizeY / 2 - topFade)
				{
					terrain_noise_real_t fade = static_cast<terrain_noise_real_t>(static_cast<float>(localY - (sizeY / 2 - topFade)) / 64.0f);
					if (fade < static_cast<terrain_noise_real_t>(0.0)) fade = static_cast<terrain_noise_real_t>(0.0);
					if (fade > static_cast<terrain_noise_real_t>(1.0)) fade = static_cast<terrain_noise_real_t>(1.0);
					density = density * (static_cast<terrain_noise_real_t>(1.0) - fade) + static_cast<terrain_noise_real_t>(-3000.0) * fade;
				}

				if (localY < 8)
				{
					const terrain_noise_real_t fade = static_cast<terrain_noise_real_t>(static_cast<float>(8 - localY) / 7.0f);
					density = density * (static_cast<terrain_noise_real_t>(1.0) - fade) + static_cast<terrain_noise_real_t>(-30.0) * fade;
				}

				(void)verticalDistance;
				values[noiseIndex++] = density;
			}
		}
	}
}

TerrainNoiseBuffer &ChunkProviderEnd::initializeNoiseField(TerrainNoiseBuffer &values,
	int_t x, int_t y, int_t z, int_t sizeX, int_t sizeY, int_t sizeZ)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
	terrain_noise_real_t scaleXZ = static_cast<terrain_noise_real_t>(684.412f);
	const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
	noiseData4 = noiseGen4.getBiomeGenForCoordsFloat(noiseData4, x, z, sizeX, sizeZ, 1.121f, 1.121f, 0.5f);
	noiseData5 = noiseGen5.getBiomeGenForCoordsFloat(noiseData5, x, z, sizeX, sizeZ, 200.0f, 200.0f, 0.5f);
	scaleXZ *= static_cast<terrain_noise_real_t>(2.0f);
	const terrain_coord_real_t noiseX = static_cast<terrain_coord_real_t>(x);
	const terrain_coord_real_t noiseY = static_cast<terrain_coord_real_t>(y);
	const terrain_coord_real_t noiseZ = static_cast<terrain_coord_real_t>(z);
	noiseData1 = noiseGen3.generateNoiseOctavesFloat(noiseData1, noiseX, noiseY, noiseZ, sizeX, sizeY, sizeZ,
	                                                 scaleXZ / 80.0f, scaleY / 160.0f, scaleXZ / 80.0f);
	noiseData2 = noiseGen1.generateNoiseOctavesFloat(noiseData2, noiseX, noiseY, noiseZ, sizeX, sizeY, sizeZ,
	                                                 scaleXZ, scaleY, scaleXZ);
	noiseData3 = noiseGen2.generateNoiseOctavesFloat(noiseData3, noiseX, noiseY, noiseZ, sizeX, sizeY, sizeZ,
	                                                 scaleXZ, scaleY, scaleXZ);
#else
	terrain_noise_real_t scaleXZ = static_cast<terrain_noise_real_t>(684.412);
	const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
	noiseData4 = noiseGen4.getBiomeGenForCoords(noiseData4, x, z, sizeX, sizeZ, 1.121, 1.121, 0.5);
	noiseData5 = noiseGen5.getBiomeGenForCoords(noiseData5, x, z, sizeX, sizeZ, 200.0, 200.0, 0.5);
	scaleXZ *= static_cast<terrain_noise_real_t>(2.0);
	noiseData1 = noiseGen3.generateNoiseOctaves(noiseData1, x, y, z, sizeX, sizeY, sizeZ,
	                                            scaleXZ / static_cast<terrain_noise_real_t>(80.0), scaleY / static_cast<terrain_noise_real_t>(160.0), scaleXZ / static_cast<terrain_noise_real_t>(80.0));
	noiseData2 = noiseGen1.generateNoiseOctaves(noiseData2, x, y, z, sizeX, sizeY, sizeZ,
	                                            scaleXZ, scaleY, scaleXZ);
	noiseData3 = noiseGen2.generateNoiseOctaves(noiseData3, x, y, z, sizeX, sizeY, sizeZ,
	                                            scaleXZ, scaleY, scaleXZ);
#endif
	finalizeNoiseFieldFromOctaves(values, noiseData1, noiseData2, noiseData3, noiseData4, noiseData5,
	                              x, z, sizeX, sizeY, sizeZ);
	return values;
}

bool ChunkProviderEnd::chunkExists(int_t, int_t)
{
	return true;
}

void ChunkProviderEnd::populate(IChunkProvider *, int_t x, int_t z)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
#endif
	BlockSand::fallInstantly = true;
	const int_t blockX = JavaArithmetic::intMul(x, 16);
	const int_t blockZ = JavaArithmetic::intMul(z, 16);
	BiomeGenBase *biome = endWorld->getBiomeGenForCoords(JavaArithmetic::intAdd(blockX, 16), JavaArithmetic::intAdd(blockZ, 16));
	if (biome != nullptr)
		biome->decorate(endWorld, endWorld->rand, blockX, blockZ);
	BlockSand::fallInstantly = false;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t totalUs = (System::nanoTime() - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		MC_LOG_WARN("end.pop", "sync (%d,%d) total=%.1fms\n",
		            x, z, static_cast<double>(totalUs) / 1000.0);
	}
#endif
}

bool ChunkProviderEnd::saveChunks(bool, IProgressUpdate *) { return true; }
bool ChunkProviderEnd::unload100OldestChunks() { return false; }
bool ChunkProviderEnd::canSave() { return true; }
jstring ChunkProviderEnd::makeString() { return "RandomLevelSource"; }

std::vector<SpawnListEntry> *ChunkProviderEnd::getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t, int_t z)
{
	BiomeGenBase *biome = endWorld->getBiomeGenForCoords(x, z);
	return biome == nullptr ? nullptr : biome->getSpawnableList(type);
}

ChunkPosition *ChunkProviderEnd::findClosestStructure(World *, const jstring &, int_t, int_t, int_t)
{
	return nullptr;
}

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION

namespace
{
	bool hasLivingEnderDragonInWorld(World *world)
	{
		if (world == nullptr)
			return false;
		for (Entity *entity : world->loadedEntityList)
		{
			EntityDragon *dragon = dynamic_cast<EntityDragon *>(entity);
			if (dragon != nullptr && !dragon->isDead)
				return true;
		}
		return false;
	}
}

struct ChunkProviderEnd::IncrementalGenerationTask
{
	enum class Stage : std::uint8_t
	{
		Idle = 0,
		Noise45_1,
		Noise2_0,
		Noise2_1,
		Noise3_0,
		Noise3_1,
		TerrainAndSurface,
		BuildChunk,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	// Task-owned buffers keep an in-flight chunk bit-identical even if a sync
	// provideChunk() runs for a critical neighbour (cheb <= 1).
	TerrainNoiseBuffer data1;
	TerrainNoiseBuffer data2;
	TerrainNoiseBuffer data3;
	TerrainNoiseBuffer data4;
	TerrainNoiseBuffer data5;
	TerrainNoiseBuffer densitiesBuf;
	std::vector<byte_t> blocks;
	Chunk *resultChunk = nullptr;

	void releaseScratch()
	{
		TerrainNoiseBuffer().swap(data1);
		TerrainNoiseBuffer().swap(data2);
		TerrainNoiseBuffer().swap(data3);
		TerrainNoiseBuffer().swap(data4);
		TerrainNoiseBuffer().swap(data5);
		TerrainNoiseBuffer().swap(densitiesBuf);
		std::vector<byte_t>().swap(blocks);
	}
};

struct ChunkProviderEnd::IncrementalPopulateTask
{
	enum class Stage : std::uint8_t
	{
		Idle = 0,
		Ores,
		SpikeCheck,
		SpikeLayers,
		Dragon,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	int_t spikeX = 0;
	int_t spikeY = 0;
	int_t spikeTopY = 0;
	int_t spikeZ = 0;
	int_t spikeRadius = 0;
	// Task-local RNG copied from endWorld->rand at beginPopulateTask() so ticks
	// or mobs between frames cannot shift pillar/crystal/dragon RNG draws.
	Random rng;
};

void ChunkProviderEnd::beginGenerationTask(int_t x, int_t z)
{
	cancelGenerationTask();
	if (genTask == nullptr)
		genTask = new IncrementalGenerationTask();

	genTask->active = true;
	genTask->cx = x;
	genTask->cz = z;
	genTask->resultChunk = nullptr;
	genTask->stage = IncrementalGenerationTask::Stage::Noise45_1;
}

bool ChunkProviderEnd::advanceGenerationTask()
{
	if (genTask == nullptr || !genTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(genTask->stage);
#endif
	const int_t horizontalCells = 2;
	const int_t sizeX = horizontalCells + 1; // 3
	const int_t sizeY = 33;
	const int_t sizeZ = horizontalCells + 1; // 3
	const int_t nx = JavaArithmetic::intMul(genTask->cx, horizontalCells);
	const int_t nz = JavaArithmetic::intMul(genTask->cz, horizontalCells);
	bool finished = false;

	switch (genTask->stage)
	{
	case IncrementalGenerationTask::Stage::Noise45_1:
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		terrain_noise_real_t scaleXZ = static_cast<terrain_noise_real_t>(684.412f);
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
		genTask->data4 = noiseGen4.getBiomeGenForCoordsFloat(genTask->data4, nx, nz, sizeX, sizeZ, 1.121f, 1.121f, 0.5f);
		genTask->data5 = noiseGen5.getBiomeGenForCoordsFloat(genTask->data5, nx, nz, sizeX, sizeZ, 200.0f, 200.0f, 0.5f);
		scaleXZ *= static_cast<terrain_noise_real_t>(2.0f);
		genTask->data1 = noiseGen3.generateNoiseOctavesFloat(
			genTask->data1, static_cast<terrain_coord_real_t>(nx), 0.0f, static_cast<terrain_coord_real_t>(nz),
			sizeX, sizeY, sizeZ, scaleXZ / 80.0f, scaleY / 160.0f, scaleXZ / 80.0f);
#else
		terrain_noise_real_t scaleXZ = static_cast<terrain_noise_real_t>(684.412);
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
		genTask->data4 = noiseGen4.getBiomeGenForCoords(genTask->data4, nx, nz, sizeX, sizeZ, 1.121, 1.121, 0.5);
		genTask->data5 = noiseGen5.getBiomeGenForCoords(genTask->data5, nx, nz, sizeX, sizeZ, 200.0, 200.0, 0.5);
		scaleXZ *= static_cast<terrain_noise_real_t>(2.0);
		genTask->data1 = noiseGen3.generateNoiseOctaves(
			genTask->data1, nx, 0, nz, sizeX, sizeY, sizeZ,
			scaleXZ / static_cast<terrain_noise_real_t>(80.0), scaleY / static_cast<terrain_noise_real_t>(160.0),
			scaleXZ / static_cast<terrain_noise_real_t>(80.0));
#endif
		genTask->stage = IncrementalGenerationTask::Stage::Noise2_0;
		break;
	}

	case IncrementalGenerationTask::Stage::Noise2_0:
	{
		// Split 16-octave noiseGen1 into two bit-identical 8-octave slices.
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0f);
		genTask->data2 = noiseGen1.generateNoiseOctavesFloatRange(
			genTask->data2, static_cast<terrain_coord_real_t>(nx), 0.0f, static_cast<terrain_coord_real_t>(nz),
			sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 0, 8, true);
#else
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0);
		genTask->data2 = noiseGen1.generateNoiseOctavesRange(
			genTask->data2, nx, 0, nz, sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 0, 8, true);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::Noise2_1;
		break;
	}

	case IncrementalGenerationTask::Stage::Noise2_1:
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0f);
		genTask->data2 = noiseGen1.generateNoiseOctavesFloatRange(
			genTask->data2, static_cast<terrain_coord_real_t>(nx), 0.0f, static_cast<terrain_coord_real_t>(nz),
			sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 8, 16, false);
#else
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0);
		genTask->data2 = noiseGen1.generateNoiseOctavesRange(
			genTask->data2, nx, 0, nz, sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 8, 16, false);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::Noise3_0;
		break;
	}

	case IncrementalGenerationTask::Stage::Noise3_0:
	{
		// Split 16-octave noiseGen2 into two bit-identical 8-octave slices.
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0f);
		genTask->data3 = noiseGen2.generateNoiseOctavesFloatRange(
			genTask->data3, static_cast<terrain_coord_real_t>(nx), 0.0f, static_cast<terrain_coord_real_t>(nz),
			sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 0, 8, true);
#else
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0);
		genTask->data3 = noiseGen2.generateNoiseOctavesRange(
			genTask->data3, nx, 0, nz, sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 0, 8, true);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::Noise3_1;
		break;
	}

	case IncrementalGenerationTask::Stage::Noise3_1:
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412f);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0f);
		genTask->data3 = noiseGen2.generateNoiseOctavesFloatRange(
			genTask->data3, static_cast<terrain_coord_real_t>(nx), 0.0f, static_cast<terrain_coord_real_t>(nz),
			sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 8, 16, false);
#else
		const terrain_noise_real_t scaleY = static_cast<terrain_noise_real_t>(684.412);
		const terrain_noise_real_t scaleXZ = scaleY * static_cast<terrain_noise_real_t>(2.0);
		genTask->data3 = noiseGen2.generateNoiseOctavesRange(
			genTask->data3, nx, 0, nz, sizeX, sizeY, sizeZ, scaleXZ, scaleY, scaleXZ, 8, 16, false);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::TerrainAndSurface;
		break;
	}

	case IncrementalGenerationTask::Stage::TerrainAndSurface:
	{
		finalizeNoiseFieldFromOctaves(genTask->densitiesBuf, genTask->data1, genTask->data2,
		                              genTask->data3, genTask->data4, genTask->data5,
		                              nx, nz, sizeX, sizeY, sizeZ);
		genTask->blocks.assign(32768, 0);
		fillTerrainFromDensities(genTask->densitiesBuf, genTask->blocks.data());
		replaceBlocksForBiome(genTask->cx, genTask->cz, genTask->blocks.data(), biomesForGeneration);
		TerrainNoiseBuffer().swap(genTask->data1);
		TerrainNoiseBuffer().swap(genTask->data2);
		TerrainNoiseBuffer().swap(genTask->data3);
		TerrainNoiseBuffer().swap(genTask->data4);
		TerrainNoiseBuffer().swap(genTask->data5);
		TerrainNoiseBuffer().swap(genTask->densitiesBuf);
		genTask->stage = IncrementalGenerationTask::Stage::BuildChunk;
		break;
	}

	case IncrementalGenerationTask::Stage::BuildChunk:
	{
		const long_t seedX = JavaArithmetic::longMul((long_t)genTask->cx, 341873128712LL);
		const long_t seedZ = JavaArithmetic::longMul((long_t)genTask->cz, 132897987541LL);
		endRNG.setSeed(JavaArithmetic::longAdd(seedX, seedZ));

		endWorld->getWorldChunkManager()->loadBlockGeneratorData(
			biomesForGeneration, JavaArithmetic::intMul(genTask->cx, 16), JavaArithmetic::intMul(genTask->cz, 16), 16, 16);
		Chunk *chunk = new Chunk(endWorld, genTask->blocks, genTask->cx, genTask->cz);
		std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
		for (std::size_t i = 0; i < biomeArray.size() && i < biomesForGeneration.size(); ++i)
			biomeArray[i] = biomesForGeneration[i] == nullptr ? 0 : (byte_t)biomesForGeneration[i]->biomeID;
		chunk->generateSkylightMap();
		genTask->resultChunk = chunk;
		genTask->releaseScratch();
		genTask->stage = IncrementalGenerationTask::Stage::Done;
		finished = true;
		break;
	}

	case IncrementalGenerationTask::Stage::Done:
	default:
		finished = true;
		break;
	}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceUs = (System::nanoTime() - sliceT0) / 1000LL;
	if (sliceUs >= 15000LL)
	{
		MC_LOG_WARN("end.slice", "gen (%d,%d) stage=%d took=%.1fms\n",
		            genTask->cx, genTask->cz, stageTag, static_cast<double>(sliceUs) / 1000.0);
	}
#endif
	return finished;
}

void ChunkProviderEnd::cancelGenerationTask()
{
	if (genTask == nullptr)
		return;
	if (genTask->resultChunk != nullptr)
	{
		delete genTask->resultChunk;
		genTask->resultChunk = nullptr;
	}
	genTask->releaseScratch();
	genTask->active = false;
	genTask->stage = IncrementalGenerationTask::Stage::Idle;
}

bool ChunkProviderEnd::hasGenerationTask() const
{
	return genTask != nullptr && genTask->active;
}

int_t ChunkProviderEnd::generationTaskX() const
{
	return genTask != nullptr ? genTask->cx : 0;
}

int_t ChunkProviderEnd::generationTaskZ() const
{
	return genTask != nullptr ? genTask->cz : 0;
}

Chunk *ChunkProviderEnd::takeGeneratedChunk()
{
	if (genTask == nullptr || !genTask->active || genTask->stage != IncrementalGenerationTask::Stage::Done)
		return nullptr;
	Chunk *chunk = genTask->resultChunk;
	genTask->resultChunk = nullptr;
	genTask->active = false;
	genTask->stage = IncrementalGenerationTask::Stage::Idle;
	return chunk;
}

void ChunkProviderEnd::beginPopulateTask(IChunkProvider *, int_t x, int_t z)
{
	cancelPopulateTask();
	if (popTask == nullptr)
		popTask = new IncrementalPopulateTask();

	popTask->active = true;
	popTask->cx = x;
	popTask->cz = z;
	popTask->spikeX = 0;
	popTask->spikeY = 0;
	popTask->spikeTopY = 0;
	popTask->spikeZ = 0;
	popTask->spikeRadius = 0;
	popTask->rng = endWorld->rand;
	popTask->stage = IncrementalPopulateTask::Stage::Ores;
}

bool ChunkProviderEnd::advancePopulateTask(IChunkProvider *)
{
	if (popTask == nullptr || !popTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(popTask->stage);
#endif
	const int_t blockX = JavaArithmetic::intMul(popTask->cx, 16);
	const int_t blockZ = JavaArithmetic::intMul(popTask->cz, 16);
	Random &rng = popTask->rng;
	const bool prevFall = BlockSand::fallInstantly;
	BlockSand::fallInstantly = true;

	bool finished = false;
	switch (popTask->stage)
	{
	case IncrementalPopulateTask::Stage::Ores:
	{
		BiomeGenBase *biome = endWorld->getBiomeGenForCoords(
			JavaArithmetic::intAdd(blockX, 16), JavaArithmetic::intAdd(blockZ, 16));
		if (biome == nullptr)
		{
			endWorld->rand = rng;
			popTask->active = false;
			popTask->stage = IncrementalPopulateTask::Stage::Done;
			finished = true;
			break;
		}
		if (BiomeEndDecorator *endDec = dynamic_cast<BiomeEndDecorator *>(biome->biomeDecorator))
		{
			endDec->runEndOres(endWorld, rng, blockX, blockZ);
			popTask->stage = IncrementalPopulateTask::Stage::SpikeCheck;
		}
		else
		{
			// Fallback for any non-End decorator: run full decorate() and finish.
			biome->decorate(endWorld, rng, blockX, blockZ);
			endWorld->rand = rng;
			popTask->active = false;
			popTask->stage = IncrementalPopulateTask::Stage::Done;
			finished = true;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::SpikeCheck:
	{
		// Exact match of BiomeEndDecorator::decorate() + WorldGenSpikes::generate()
		// preconditions and RNG draw order.
		bool hasSpike = false;
		if (rng.nextInt(5) == 0)
		{
			const int_t sx = JavaArithmetic::intAdd(JavaArithmetic::intAdd(blockX, rng.nextInt(16)), 8);
			const int_t sz = JavaArithmetic::intAdd(JavaArithmetic::intAdd(blockZ, rng.nextInt(16)), 8);
			const int_t sy = endWorld->getTopSolidOrLiquidBlock(sx, sz);
			const int_t replaceID = Block::whiteStone->blockID;
			if (endWorld->isAirBlock(sx, sy, sz) && endWorld->getBlockId(sx, JavaArithmetic::intSub(sy, 1), sz) == replaceID)
			{
				const int_t height = JavaArithmetic::intAdd(rng.nextInt(32), 6);
				const int_t radius = JavaArithmetic::intAdd(rng.nextInt(4), 1);
				const int_t minX = JavaArithmetic::intSub(sx, radius);
				const int_t maxX = JavaArithmetic::intAdd(sx, radius);
				const int_t minZ = JavaArithmetic::intSub(sz, radius);
				const int_t maxZ = JavaArithmetic::intAdd(sz, radius);
				const int_t maxRadiusSq = JavaArithmetic::intAdd(JavaArithmetic::intMul(radius, radius), 1);

				bool baseValid = true;
				for (int_t checkX = minX; checkX <= maxX && baseValid; checkX = JavaArithmetic::intAdd(checkX, 1))
				{
					for (int_t checkZ = minZ; checkZ <= maxZ; checkZ = JavaArithmetic::intAdd(checkZ, 1))
					{
						const int_t dx = JavaArithmetic::intSub(checkX, sx);
						const int_t dz = JavaArithmetic::intSub(checkZ, sz);
						const int_t distSq = JavaArithmetic::intAdd(JavaArithmetic::intMul(dx, dx), JavaArithmetic::intMul(dz, dz));
						if (distSq <= maxRadiusSq &&
							endWorld->getBlockId(checkX, JavaArithmetic::intSub(sy, 1), checkZ) != replaceID)
						{
							baseValid = false;
							break;
						}
					}
				}
				if (baseValid)
				{
					popTask->spikeX = sx;
					popTask->spikeY = sy;
					popTask->spikeTopY = JavaArithmetic::intAdd(sy, height);
					popTask->spikeZ = sz;
					popTask->spikeRadius = radius;
					hasSpike = true;
				}
			}
		}
		popTask->stage = hasSpike ? IncrementalPopulateTask::Stage::SpikeLayers : IncrementalPopulateTask::Stage::Dragon;
		break;
	}

	case IncrementalPopulateTask::Stage::SpikeLayers:
	{
		// Place at most 4 Y-layers of obsidian per slice (~200 setBlockWithNotify
		// calls max vs ~1900 in one shot for a radius-4 height-37 pillar).
		const int_t sx = popTask->spikeX;
		const int_t sz = popTask->spikeZ;
		const int_t radius = popTask->spikeRadius;
		const int_t minX = JavaArithmetic::intSub(sx, radius);
		const int_t maxX = JavaArithmetic::intAdd(sx, radius);
		const int_t minZ = JavaArithmetic::intSub(sz, radius);
		const int_t maxZ = JavaArithmetic::intAdd(sz, radius);
		const int_t maxRadiusSq = JavaArithmetic::intAdd(JavaArithmetic::intMul(radius, radius), 1);
		const int_t yLimit = popTask->spikeTopY < 128 ? popTask->spikeTopY : 128;
		const int_t yEnd = popTask->spikeY + 4 < yLimit ? popTask->spikeY + 4 : yLimit;

		for (int_t blockY = popTask->spikeY; blockY < yEnd; blockY = JavaArithmetic::intAdd(blockY, 1))
		{
			for (int_t blockXCur = minX; blockXCur <= maxX; blockXCur = JavaArithmetic::intAdd(blockXCur, 1))
			{
				for (int_t blockZCur = minZ; blockZCur <= maxZ; blockZCur = JavaArithmetic::intAdd(blockZCur, 1))
				{
					const int_t dx = JavaArithmetic::intSub(blockXCur, sx);
					const int_t dz = JavaArithmetic::intSub(blockZCur, sz);
					const int_t distSq = JavaArithmetic::intAdd(JavaArithmetic::intMul(dx, dx), JavaArithmetic::intMul(dz, dz));
					if (distSq <= maxRadiusSq)
						endWorld->setBlockWithNotify(blockXCur, blockY, blockZCur, Block::obsidian->blockID);
				}
			}
		}
		popTask->spikeY = yEnd;
		if (popTask->spikeY >= yLimit)
		{
			EntityEnderCrystal *crystal = new EntityEnderCrystal(endWorld);
			crystal->setLocationAndAngles(static_cast<double>(static_cast<float>(sx) + 0.5f),
			                              static_cast<double>(popTask->spikeTopY),
			                              static_cast<double>(static_cast<float>(sz) + 0.5f),
			                              rng.nextFloat() * 360.0f, 0.0f);
			if (!endWorld->spawnEntityInWorld(crystal))
				delete crystal;
			endWorld->setBlockWithNotify(sx, popTask->spikeTopY, sz, Block::bedrock->blockID);
			popTask->stage = IncrementalPopulateTask::Stage::Dragon;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Dragon:
	{
		if (EndDragonSpawnPolicy::isCentralChunk(blockX, blockZ))
		{
			const bool defeated = EndDragonState::get(endWorld)->isDefeated();
			if (EndDragonSpawnPolicy::shouldSpawnDragon(blockX, blockZ, defeated, hasLivingEnderDragonInWorld(endWorld)))
			{
				EntityDragon *dragon = new EntityDragon(endWorld);
				dragon->setLocationAndAngles(0.0, 128.0, 0.0,
				                             rng.nextFloat() * 360.0f, 0.0f);
				if (!endWorld->spawnEntityInWorld(dragon))
					delete dragon;
			}
		}
		endWorld->rand = rng;
		popTask->active = false;
		popTask->stage = IncrementalPopulateTask::Stage::Done;
		finished = true;
		break;
	}

	case IncrementalPopulateTask::Stage::Done:
	default:
		popTask->active = false;
		finished = true;
		break;
	}

	BlockSand::fallInstantly = prevFall;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceUs = (System::nanoTime() - sliceT0) / 1000LL;
	if (sliceUs >= 15000LL)
	{
		MC_LOG_WARN("end.slice", "pop (%d,%d) stage=%d took=%.1fms\n",
		            popTask->cx, popTask->cz, stageTag, static_cast<double>(sliceUs) / 1000.0);
	}
#endif
	return finished;
}

void ChunkProviderEnd::cancelPopulateTask()
{
	if (popTask == nullptr)
		return;
	popTask->active = false;
	popTask->stage = IncrementalPopulateTask::Stage::Idle;
}

bool ChunkProviderEnd::hasPopulateTask() const
{
	return popTask != nullptr && popTask->active;
}

int_t ChunkProviderEnd::populateTaskX() const
{
	return popTask != nullptr ? popTask->cx : 0;
}

int_t ChunkProviderEnd::populateTaskZ() const
{
	return popTask != nullptr ? popTask->cz : 0;
}

#endif // PLATFORM_INCREMENTAL_CHUNK_GENERATION
