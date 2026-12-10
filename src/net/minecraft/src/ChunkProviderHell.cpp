#include "platform/Log.h"
#include "java/Math.h"
#include "ChunkProviderHell.h"
#include "java/Arithmetic.h"
#include "java/System.h"

#include <cmath>
#include <stdexcept>

#include "World.h"
#include "WorldChunkManager.h"
#include "Chunk.h"
#include "Block.h"
#include "MapGenCavesHell.h"
#include "MapGenNetherBridge.h"
#include "WorldGenHellLava.h"
#include "WorldGenFire.h"
#include "WorldGenGlowStone1.h"
#include "WorldGenGlowStone2.h"
#include "WorldGenFlowers.h"
#include "BlockSand.h"
#include "BlockFlower.h"
#include "BiomeGenBase.h"
#include "EnumCreatureType.h"

ChunkProviderHell::ChunkProviderHell(World *world, long_t l)
	: hellRNG(l)
	, field_4169_i(hellRNG, 16)
	, field_4168_j(hellRNG, 16)
	, field_4167_k(hellRNG, 8)
	, field_4166_l(hellRNG, 4)
	, field_4165_m(hellRNG, 4)
	, field_4177_a(hellRNG, 10)
	, field_4176_b(hellRNG, 16)
	, worldObj(world)
	, caveGenerator(nullptr)
	, netherBridgeGenerator(nullptr)
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	, genTask(nullptr)
	, popTask(nullptr)
#endif
{
	field_4162_p.resize(256);
	field_4161_q.resize(256);
	field_4160_r.resize(256);
	caveGenerator = new MapGenCavesHell();
	netherBridgeGenerator = new MapGenNetherBridge();
}

ChunkProviderHell::~ChunkProviderHell()
{
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	cancelGenerationTask();
	cancelPopulateTask();
	delete genTask;
	delete popTask;
	genTask = nullptr;
	popTask = nullptr;
#endif
	delete caveGenerator;
	delete netherBridgeGenerator;
}

void ChunkProviderHell::fillTerrainFromNoiseField(const TerrainNoiseBuffer &noiseField, byte_t *abyte0)
{
	const int_t byte0 = 4;
	const int_t byte1 = 32;
	const int_t byte2 = 17;
	const int_t l = byte0 + 1;

	for (int_t i1 = 0; i1 < byte0; i1++)
	{
		for (int_t j1 = 0; j1 < byte0; j1++)
		{
			for (int_t k1 = 0; k1 < 16; k1++)
			{
				const terrain_noise_real_t d = static_cast<terrain_noise_real_t>(0.125f);
				terrain_noise_real_t d1 = noiseField[((i1 + 0) * l + (j1 + 0)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d2 = noiseField[((i1 + 0) * l + (j1 + 1)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d3 = noiseField[((i1 + 1) * l + (j1 + 0)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d4 = noiseField[((i1 + 1) * l + (j1 + 1)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d5 = (noiseField[((i1 + 0) * l + (j1 + 0)) * byte2 + (k1 + 1)] - d1) * d;
				terrain_noise_real_t d6 = (noiseField[((i1 + 0) * l + (j1 + 1)) * byte2 + (k1 + 1)] - d2) * d;
				terrain_noise_real_t d7 = (noiseField[((i1 + 1) * l + (j1 + 0)) * byte2 + (k1 + 1)] - d3) * d;
				terrain_noise_real_t d8 = (noiseField[((i1 + 1) * l + (j1 + 1)) * byte2 + (k1 + 1)] - d4) * d;

				for (int_t l1 = 0; l1 < 8; l1++)
				{
					const terrain_noise_real_t d9 = static_cast<terrain_noise_real_t>(0.25f);
					terrain_noise_real_t d10 = d1;
					terrain_noise_real_t d11 = d2;
					const terrain_noise_real_t d12 = (d3 - d1) * d9;
					const terrain_noise_real_t d13 = (d4 - d2) * d9;

					for (int_t i2 = 0; i2 < 4; i2++)
					{
						int_t j2 = (i2 + i1 * 4) << 11 | (0 + j1 * 4) << 7 | (k1 * 8 + l1);
						const int_t stride = 128;
						const terrain_noise_real_t d14 = static_cast<terrain_noise_real_t>(0.25f);
						terrain_noise_real_t d15 = d10;
						const terrain_noise_real_t d16 = (d11 - d10) * d14;

						for (int_t k2 = 0; k2 < 4; k2++)
						{
							int_t l2 = 0;
							if (k1 * 8 + l1 < byte1)
								l2 = Block::lavaStill->blockID;
							if (d15 > static_cast<terrain_noise_real_t>(0.0f))
								l2 = Block::netherrack->blockID;
							abyte0[j2] = (byte_t)l2;
							j2 += stride;
							d15 += d16;
						}
						d10 += d12;
						d11 += d13;
					}
					d1 += d5;
					d2 += d6;
					d3 += d7;
					d4 += d8;
				}
			}
		}
	}
}

void ChunkProviderHell::generateHellTerrain(int_t i, int_t j, byte_t *abyte0)
{
	const int_t byte0 = 4;
	const int_t k = byte0 + 1;
	const int_t byte2 = 17;
	const int_t l = byte0 + 1;
	field_4163_o = generateNoiseField(field_4163_o, i * byte0, 0, j * byte0, k, byte2, l);
	fillTerrainFromNoiseField(field_4163_o, abyte0);
}

void ChunkProviderHell::replaceHellBlocks(int_t i, int_t j, byte_t *abyte0)
{
	replaceHellBlocksWith(i, j, abyte0, hellRNG, field_4162_p, field_4161_q, field_4160_r);
}

void ChunkProviderHell::replaceHellBlocksWith(int_t i, int_t j, byte_t *abyte0, Random &rng,
                                              TerrainNoiseBuffer &bufP, TerrainNoiseBuffer &bufQ, TerrainNoiseBuffer &bufR)
{
	const int_t byte0 = 64;
#if PLATFORM_FLOAT_TERRAIN_NOISE
	const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(0.03125f);
	const terrain_coord_real_t blockX = static_cast<terrain_coord_real_t>(JavaArithmetic::intMul(i, 16));
	const terrain_coord_real_t blockZ = static_cast<terrain_coord_real_t>(JavaArithmetic::intMul(j, 16));
	bufP = field_4166_l.generateNoiseOctavesFloat(bufP, blockX, blockZ, 0.0f, 16, 16, 1, d, d, 1.0f);
	bufQ = field_4166_l.generateNoiseOctavesFloat(bufQ, blockX, 109.0f, blockZ, 16, 1, 16, d, 1.0f, d);
	bufR = field_4165_m.generateNoiseOctavesFloat(bufR, blockX, blockZ, 0.0f, 16, 16, 1, d * 2.0f, d * 2.0f, d * 2.0f);
#else
	double d = 0.03125;
	bufP = field_4166_l.generateNoiseOctaves(bufP, (double)JavaArithmetic::intMul(i, 16), (double)JavaArithmetic::intMul(j, 16), 0.0, 16, 16, 1, d, d, 1.0);
	bufQ = field_4166_l.generateNoiseOctaves(bufQ, (double)JavaArithmetic::intMul(i, 16), 109.0, (double)JavaArithmetic::intMul(j, 16), 16, 1, 16, d, 1.0, d);
	bufR = field_4165_m.generateNoiseOctaves(bufR, (double)JavaArithmetic::intMul(i, 16), (double)JavaArithmetic::intMul(j, 16), 0.0, 16, 16, 1, d * 2.0, d * 2.0, d * 2.0);
#endif

	for (int_t k = 0; k < 16; k++)
	{
		for (int_t l = 0; l < 16; l++)
		{
#if PLATFORM_FLOAT_TERRAIN_NOISE
			const std::size_t surfaceIndex = static_cast<std::size_t>(k + l * 16);
			const terrain_noise_real_t soulSandRandom = static_cast<terrain_noise_real_t>(rng.nextDoubleFloat());
			const terrain_noise_real_t gravelRandom = static_cast<terrain_noise_real_t>(rng.nextDoubleFloat());
			const terrain_noise_real_t depthRandom = static_cast<terrain_noise_real_t>(rng.nextDoubleFloat());
			bool flag = bufP[surfaceIndex]
				+ soulSandRandom * static_cast<terrain_noise_real_t>(0.2f) > static_cast<terrain_noise_real_t>(0.0f);
			bool flag1 = bufQ[surfaceIndex]
				+ gravelRandom * static_cast<terrain_noise_real_t>(0.2f) > static_cast<terrain_noise_real_t>(0.0f);
			int_t i1 = JavaArithmetic::floatToInt(
				bufR[surfaceIndex] / static_cast<terrain_noise_real_t>(3.0f)
				+ static_cast<terrain_noise_real_t>(3.0f)
				+ depthRandom * static_cast<terrain_noise_real_t>(0.25f));
#else
			bool flag  = bufP[k + l * 16] + rng.nextDouble() * 0.2 > 0.0;
			bool flag1 = bufQ[k + l * 16] + rng.nextDouble() * 0.2 > 0.0;
			int_t i1 = JavaArithmetic::doubleToInt(
				bufR[k + l * 16] / 3.0 + 3.0 + rng.nextDouble() * 0.25);
#endif
			int_t j1 = -1;
			byte_t byte1 = (byte_t)Block::netherrack->blockID;
			byte_t byte2 = (byte_t)Block::netherrack->blockID;

			for (int_t k1 = 127; k1 >= 0; k1--)
			{
				int_t l1 = (l * 16 + k) * 128 + k1;
#if PLATFORM_FLOAT_TERRAIN_NOISE
				if (k1 >= 127 - rng.nextInt5())
#else
				if (k1 >= 127 - rng.nextInt(5))
#endif
				{
					abyte0[l1] = (byte_t)Block::bedrock->blockID;
					continue;
				}
#if PLATFORM_FLOAT_TERRAIN_NOISE
				if (k1 <= rng.nextInt5())
#else
				if (k1 <= 0 + rng.nextInt(5))
#endif
				{
					abyte0[l1] = (byte_t)Block::bedrock->blockID;
					continue;
				}
				byte_t byte3 = abyte0[l1];
				if (byte3 == 0) { j1 = -1; continue; }
				if (byte3 != (byte_t)Block::netherrack->blockID) continue;

				if (j1 == -1)
				{
					if (i1 <= 0)
					{
						byte1 = 0;
						byte2 = (byte_t)Block::netherrack->blockID;
					}
					else if (k1 >= byte0 - 4 && k1 <= byte0 + 1)
					{
						byte1 = (byte_t)Block::netherrack->blockID;
						byte2 = (byte_t)Block::netherrack->blockID;
						if (flag1) { byte1 = (byte_t)Block::gravel->blockID; }
						if (flag1) { byte2 = (byte_t)Block::netherrack->blockID; }
						if (flag)  { byte1 = (byte_t)Block::slowSand->blockID; }
						if (flag)  { byte2 = (byte_t)Block::slowSand->blockID; }
					}
					if (k1 < byte0 && byte1 == 0)
						byte1 = (byte_t)Block::lavaStill->blockID;
					j1 = i1;
					if (k1 >= byte0 - 1)
						abyte0[l1] = byte1;
					else
						abyte0[l1] = byte2;
					continue;
				}
				if (j1 > 0)
				{
					j1--;
					abyte0[l1] = byte2;
				}
			}
		}
	}
}

Chunk *ChunkProviderHell::prepareChunk(int_t i, int_t j)
{
	return provideChunk(i, j);
}

Chunk *ChunkProviderHell::provideChunk(int_t i, int_t j)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
#endif
	const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(i)) * 0x4f9939f508ULL
	                            + static_cast<ulong_t>(static_cast<long_t>(j)) * 0x1ef1565bd5ULL;
	hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));
	std::vector<byte_t> abyte0(32768, 0);
	generateHellTerrain(i, j, abyte0.data());
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tTerrain = System::nanoTime();
#endif
	replaceHellBlocks(i, j, abyte0.data());
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tReplace = System::nanoTime();
#endif
	caveGenerator->generate(this, worldObj, i, j, abyte0.data());
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tCaves = System::nanoTime();
#endif
	netherBridgeGenerator->generate(this, worldObj, i, j, abyte0.data());
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tBridge = System::nanoTime();
#endif
	Chunk *chunk = new Chunk(worldObj, abyte0, i, j);
	worldObj->getWorldChunkManager()->loadBlockGeneratorData(
		biomesForGeneration, JavaArithmetic::intMul(i, 16), JavaArithmetic::intMul(j, 16), 16, 16);
	std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
	for (std::size_t index = 0; index < biomeArray.size() && index < biomesForGeneration.size(); ++index)
	{
		if (biomesForGeneration[index] != nullptr)
			biomeArray[index] = static_cast<byte_t>(biomesForGeneration[index]->biomeID);
	}
	chunk->resetRelightChecks();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tEnd = System::nanoTime();
	const long_t totalUs = (tEnd - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		MC_LOG_WARN("nether.gen",
		            "sync (%d,%d) total=%.1fms terrain=%.1f replace=%.1f caves=%.1f bridge=%.1f chunk=%.1f\n",
		            i, j,
		            static_cast<double>(totalUs) / 1000.0,
		            static_cast<double>((tTerrain - t0) / 1000LL) / 1000.0,
		            static_cast<double>((tReplace - tTerrain) / 1000LL) / 1000.0,
		            static_cast<double>((tCaves - tReplace) / 1000LL) / 1000.0,
		            static_cast<double>((tBridge - tCaves) / 1000LL) / 1000.0,
		            static_cast<double>((tEnd - tBridge) / 1000LL) / 1000.0);
	}
#endif
	return chunk;
}

void ChunkProviderHell::finalizeNoiseFieldFromOctaves(TerrainNoiseBuffer &ad,
                                                      const TerrainNoiseBuffer &f,
                                                      const TerrainNoiseBuffer &g,
                                                      const TerrainNoiseBuffer &c,
                                                      const TerrainNoiseBuffer &d,
                                                      const TerrainNoiseBuffer &e,
                                                      int_t l, int_t i1, int_t j1)
{
	if (ad.empty())
	{
		const std::size_t noiseCount = checkedNoiseVolumeSize(l, i1, j1);
		if (noiseCount == 0)
			throw std::length_error("Invalid Nether noise field size");
		ad.resize(noiseCount);
	}

	int_t k1 = 0;
	int_t l1 = 0;

	std::vector<terrain_noise_real_t> ad1(i1);
	for (int_t i2 = 0; i2 < i1; i2++)
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		ad1[i2] = std::cos((static_cast<float>(i2) * 3.1415927f * 6.0f) / static_cast<float>(i1)) * 2.0f;
		terrain_noise_real_t d2 = static_cast<float>(i2);
#else
		ad1[i2] = JavaMath::cos(((double)i2 * 3.1415926535897931 * 6.0) / (double)i1) * 2.0;
		terrain_noise_real_t d2 = static_cast<double>(i2);
#endif
		if (i2 > i1 / 2) d2 = static_cast<terrain_noise_real_t>(i1 - 1 - i2);
		if (d2 < static_cast<terrain_noise_real_t>(4.0))
		{
			d2 = static_cast<terrain_noise_real_t>(4.0) - d2;
			ad1[i2] -= d2 * d2 * d2 * static_cast<terrain_noise_real_t>(10.0);
		}
	}

	for (int_t j2 = 0; j2 < l; j2++)
	{
		for (int_t k2 = 0; k2 < j1; k2++)
		{
			terrain_noise_real_t d3 = (f[l1] + static_cast<terrain_noise_real_t>(256.0)) / static_cast<terrain_noise_real_t>(512.0);
			if (d3 > static_cast<terrain_noise_real_t>(1.0)) d3 = static_cast<terrain_noise_real_t>(1.0);
			terrain_noise_real_t d4 = static_cast<terrain_noise_real_t>(0.0);
			terrain_noise_real_t d5 = g[l1] / static_cast<terrain_noise_real_t>(8000.0);
			if (d5 < static_cast<terrain_noise_real_t>(0.0)) d5 = -d5;
			d5 = d5 * static_cast<terrain_noise_real_t>(3.0) - static_cast<terrain_noise_real_t>(3.0);
			if (d5 < static_cast<terrain_noise_real_t>(0.0))
			{
				d5 /= static_cast<terrain_noise_real_t>(2.0);
				if (d5 < static_cast<terrain_noise_real_t>(-1.0)) d5 = static_cast<terrain_noise_real_t>(-1.0);
				d5 /= static_cast<terrain_noise_real_t>(1.4);
				d5 /= static_cast<terrain_noise_real_t>(2.0);
				d3 = static_cast<terrain_noise_real_t>(0.0);
			}
			else
			{
				if (d5 > static_cast<terrain_noise_real_t>(1.0)) d5 = static_cast<terrain_noise_real_t>(1.0);
				d5 /= static_cast<terrain_noise_real_t>(6.0);
			}
			d3 += static_cast<terrain_noise_real_t>(0.5);
			d5 = (d5 * static_cast<terrain_noise_real_t>(i1)) / static_cast<terrain_noise_real_t>(16.0);
			l1++;

			for (int_t l2 = 0; l2 < i1; l2++)
			{
				terrain_noise_real_t d6 = static_cast<terrain_noise_real_t>(0.0);
				terrain_noise_real_t d7 = ad1[l2];
				terrain_noise_real_t d8 = d[k1] / static_cast<terrain_noise_real_t>(512.0);
				terrain_noise_real_t d9 = e[k1] / static_cast<terrain_noise_real_t>(512.0);
				terrain_noise_real_t d10 = (c[k1] / static_cast<terrain_noise_real_t>(10.0) + static_cast<terrain_noise_real_t>(1.0)) / static_cast<terrain_noise_real_t>(2.0);
				if (d10 < static_cast<terrain_noise_real_t>(0.0))       d6 = d8;
				else if (d10 > static_cast<terrain_noise_real_t>(1.0))  d6 = d9;
				else                  d6 = d8 + (d9 - d8) * d10;
				d6 -= d7;
				if (l2 > i1 - 4)
				{
					terrain_noise_real_t d11 = (float)(l2 - (i1 - 4)) / 3.0f;
					d6 = d6 * (static_cast<terrain_noise_real_t>(1.0) - d11) + static_cast<terrain_noise_real_t>(-10.0) * d11;
				}
				if (static_cast<terrain_noise_real_t>(l2) < d4)
				{
					terrain_noise_real_t d12 = (d4 - static_cast<terrain_noise_real_t>(l2)) / static_cast<terrain_noise_real_t>(4.0);
					if (d12 < static_cast<terrain_noise_real_t>(0.0)) d12 = static_cast<terrain_noise_real_t>(0.0);
					if (d12 > static_cast<terrain_noise_real_t>(1.0)) d12 = static_cast<terrain_noise_real_t>(1.0);
					d6 = d6 * (static_cast<terrain_noise_real_t>(1.0) - d12) + static_cast<terrain_noise_real_t>(-10.0) * d12;
				}
				ad[k1] = static_cast<terrain_noise_real_t>(d6);
				k1++;
			}
		}
	}
}

TerrainNoiseBuffer &ChunkProviderHell::generateNoiseField(TerrainNoiseBuffer &ad,
	int_t i, int_t j, int_t k, int_t l, int_t i1, int_t j1)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
	const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
	const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
	const terrain_coord_real_t noiseX = static_cast<terrain_coord_real_t>(i);
	const terrain_coord_real_t noiseY = static_cast<terrain_coord_real_t>(j);
	const terrain_coord_real_t noiseZ = static_cast<terrain_coord_real_t>(k);
	field_4172_f = field_4177_a.generateNoiseOctavesFloat(field_4172_f, noiseX, noiseY, noiseZ, l, 1, j1, 1.0f, 0.0f, 1.0f);
	field_4171_g = field_4176_b.generateNoiseOctavesFloat(field_4171_g, noiseX, noiseY, noiseZ, l, 1, j1, 100.0f, 0.0f, 100.0f);
	field_4175_c = field_4167_k.generateNoiseOctavesFloat(field_4175_c, noiseX, noiseY, noiseZ, l, i1, j1, d / 80.0f, d1 / 60.0f, d / 80.0f);
	field_4174_d = field_4169_i.generateNoiseOctavesFloat(field_4174_d, noiseX, noiseY, noiseZ, l, i1, j1, d, d1, d);
	field_4173_e = field_4168_j.generateNoiseOctavesFloat(field_4173_e, noiseX, noiseY, noiseZ, l, i1, j1, d, d1, d);
#else
	const double d  = 684.412;
	const double d1 = 2053.236;
	field_4172_f = field_4177_a.generateNoiseOctaves(field_4172_f, (double)i, (double)j, (double)k, l, 1, j1, 1.0, 0.0, 1.0);
	field_4171_g = field_4176_b.generateNoiseOctaves(field_4171_g, (double)i, (double)j, (double)k, l, 1, j1, 100.0, 0.0, 100.0);
	field_4175_c = field_4167_k.generateNoiseOctaves(field_4175_c, (double)i, (double)j, (double)k, l, i1, j1, d / 80.0, d1 / 60.0, d / 80.0);
	field_4174_d = field_4169_i.generateNoiseOctaves(field_4174_d, (double)i, (double)j, (double)k, l, i1, j1, d, d1, d);
	field_4173_e = field_4168_j.generateNoiseOctaves(field_4173_e, (double)i, (double)j, (double)k, l, i1, j1, d, d1, d);
#endif
	finalizeNoiseFieldFromOctaves(ad, field_4172_f, field_4171_g, field_4175_c, field_4174_d, field_4173_e, l, i1, j1);
	return ad;
}

bool ChunkProviderHell::chunkExists(int_t i, int_t j)
{
	return true;
}

void ChunkProviderHell::populate(IChunkProvider *ichunkprovider, int_t i, int_t j)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
#endif
	BlockSand::fallInstantly = true;
	int_t k = JavaArithmetic::intMul(i, 16);
	int_t l = JavaArithmetic::intMul(j, 16);
	netherBridgeGenerator->generateStructuresInChunk(worldObj, hellRNG, i, j);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tStruct = System::nanoTime();
#endif

	for (int_t i1 = 0; i1 < 8; i1++)
	{
		int_t k1 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t i3 = hellRNG.nextInt(120) + 4;
		int_t k4 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenHellLava(Block::lavaMoving->blockID).generate(worldObj, hellRNG, k1, i3, k4);
	}

	int_t j1 = hellRNG.nextInt(hellRNG.nextInt(10) + 1) + 1;
	for (int_t l1 = 0; l1 < j1; l1++)
	{
		int_t j3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t l4 = hellRNG.nextInt(120) + 4;
		int_t i6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenFire().generate(worldObj, hellRNG, j3, l4, i6);
	}

	j1 = hellRNG.nextInt(hellRNG.nextInt(10) + 1);
	for (int_t i2 = 0; i2 < j1; i2++)
	{
		int_t k3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t i5 = hellRNG.nextInt(120) + 4;
		int_t j6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenGlowStone1().generate(worldObj, hellRNG, k3, i5, j6);
	}

	for (int_t j2 = 0; j2 < 10; j2++)
	{
		int_t l3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t j5 = hellRNG.nextInt(128);
		int_t k6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenGlowStone2().generate(worldObj, hellRNG, l3, j5, k6);
	}

	if (hellRNG.nextInt(1) == 0)
	{
		int_t k2 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t i4 = hellRNG.nextInt(128);
		int_t k5 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenFlowers(Block::mushroomBrown->blockID).generate(worldObj, hellRNG, k2, i4, k5);
	}
	if (hellRNG.nextInt(1) == 0)
	{
		int_t l2 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, hellRNG.nextInt(16)), 8);
		int_t j4 = hellRNG.nextInt(128);
		int_t l5 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, hellRNG.nextInt(16)), 8);
		WorldGenFlowers(Block::mushroomRed->blockID).generate(worldObj, hellRNG, l2, j4, l5);
	}

	BlockSand::fallInstantly = false;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tEnd = System::nanoTime();
	const long_t totalUs = (tEnd - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		MC_LOG_WARN("nether.pop",
		            "sync (%d,%d) total=%.1fms struct=%.1f features=%.1f\n",
		            i, j,
		            static_cast<double>(totalUs) / 1000.0,
		            static_cast<double>((tStruct - t0) / 1000LL) / 1000.0,
		            static_cast<double>((tEnd - tStruct) / 1000LL) / 1000.0);
	}
#endif
}

std::vector<SpawnListEntry> *ChunkProviderHell::getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z)
{
	if (type.getCreatureTag() == EnumCreatureTypeTag::monster_tag && netherBridgeGenerator != nullptr &&
		netherBridgeGenerator->isInsideStructure(x, y, z))
		return netherBridgeGenerator->getSpawnList();

	BiomeGenBase *biome = worldObj->getBiomeGenForCoords(x, z);
	return biome == nullptr ? nullptr : biome->getSpawnableList(type);
}

ChunkPosition *ChunkProviderHell::findClosestStructure(World *, const jstring &, int_t, int_t, int_t)
{
	return nullptr;
}

bool ChunkProviderHell::saveChunks(bool flag, IProgressUpdate *iprogressupdate)
{
	return true;
}

bool ChunkProviderHell::unload100OldestChunks()
{
	return false;
}

bool ChunkProviderHell::canSave()
{
	return true;
}

jstring ChunkProviderHell::makeString()
{
	return "HellRandomLevelSource";
}

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION

struct ChunkProviderHell::IncrementalGenerationTask
{
	enum class Stage : std::uint8_t
	{
		Idle = 0,
		NoiseAB_C,
		NoiseD0,
		NoiseD1,
		NoiseE0,
		NoiseE1,
		TerrainFill,
		ReplaceBlocks,
		Caves,
		Bridge,
		BuildChunk,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	int_t caveCursor = 0;
	int_t bridgeCursor = 0;
	// Task-owned RNG and noise buffers keep an in-flight chunk bit-identical
	// even if a synchronous provideChunk() runs for a critical neighbour (cheb <= 1).
	Random genRng;
	TerrainNoiseBuffer noiseF;
	TerrainNoiseBuffer noiseG;
	TerrainNoiseBuffer noiseC;
	TerrainNoiseBuffer noiseD;
	TerrainNoiseBuffer noiseE;
	TerrainNoiseBuffer noiseField;
	TerrainNoiseBuffer noiseP;
	TerrainNoiseBuffer noiseQ;
	TerrainNoiseBuffer noiseR;
	std::vector<byte_t> abyte0;
	Chunk *resultChunk = nullptr;

	void releaseScratch()
	{
		TerrainNoiseBuffer().swap(noiseF);
		TerrainNoiseBuffer().swap(noiseG);
		TerrainNoiseBuffer().swap(noiseC);
		TerrainNoiseBuffer().swap(noiseD);
		TerrainNoiseBuffer().swap(noiseE);
		TerrainNoiseBuffer().swap(noiseField);
		TerrainNoiseBuffer().swap(noiseP);
		TerrainNoiseBuffer().swap(noiseQ);
		TerrainNoiseBuffer().swap(noiseR);
		std::vector<byte_t>().swap(abyte0);
	}
};

struct ChunkProviderHell::IncrementalPopulateTask
{
	enum class Stage : std::uint8_t
	{
		Idle = 0,
		Fortress,
		Lava,
		Fire,
		Glowstone1,
		Glowstone2,
		Mushrooms,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	int_t cursor = 0;
	int_t count = 0;
	bool countReady = false;
	// Task-local RNG copied from hellRNG at beginPopulateTask() so interleaved
	// sync provideChunk() calls cannot disturb the per-chunk feature RNG order.
	Random rng;
};

void ChunkProviderHell::beginGenerationTask(int_t i, int_t j)
{
	cancelGenerationTask();
	if (genTask == nullptr)
		genTask = new IncrementalGenerationTask();

	genTask->active = true;
	genTask->cx = i;
	genTask->cz = j;
	genTask->caveCursor = 0;
	genTask->bridgeCursor = 0;
	genTask->resultChunk = nullptr;
	const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(i)) * 0x4f9939f508ULL
	                            + static_cast<ulong_t>(static_cast<long_t>(j)) * 0x1ef1565bd5ULL;
	genTask->genRng.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));
	genTask->stage = IncrementalGenerationTask::Stage::NoiseAB_C;
}

bool ChunkProviderHell::advanceGenerationTask()
{
	if (genTask == nullptr || !genTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(genTask->stage);
#endif
	const int_t noiseI = genTask->cx * 4;
	const int_t noiseK = genTask->cz * 4;
	bool finished = false;

	switch (genTask->stage)
	{
	case IncrementalGenerationTask::Stage::NoiseAB_C:
	{
		// First slice: 2D depth/scale octaves (25 pts each) + 8-octave main noise (425 pts).
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
		const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
		const terrain_coord_real_t nx = static_cast<terrain_coord_real_t>(noiseI);
		const terrain_coord_real_t nz = static_cast<terrain_coord_real_t>(noiseK);
		genTask->noiseF = field_4177_a.generateNoiseOctavesFloat(genTask->noiseF, nx, 0.0f, nz, 5, 1, 5, 1.0f, 0.0f, 1.0f);
		genTask->noiseG = field_4176_b.generateNoiseOctavesFloat(genTask->noiseG, nx, 0.0f, nz, 5, 1, 5, 100.0f, 0.0f, 100.0f);
		genTask->noiseC = field_4167_k.generateNoiseOctavesFloat(genTask->noiseC, nx, 0.0f, nz, 5, 17, 5, d / 80.0f, d1 / 60.0f, d / 80.0f);
#else
		const double d = 684.412;
		const double d1 = 2053.236;
		genTask->noiseF = field_4177_a.generateNoiseOctaves(genTask->noiseF, (double)noiseI, 0.0, (double)noiseK, 5, 1, 5, 1.0, 0.0, 1.0);
		genTask->noiseG = field_4176_b.generateNoiseOctaves(genTask->noiseG, (double)noiseI, 0.0, (double)noiseK, 5, 1, 5, 100.0, 0.0, 100.0);
		genTask->noiseC = field_4167_k.generateNoiseOctaves(genTask->noiseC, (double)noiseI, 0.0, (double)noiseK, 5, 17, 5, d / 80.0, d1 / 60.0, d / 80.0);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::NoiseD0;
		break;
	}

	case IncrementalGenerationTask::Stage::NoiseD0:
	{
		// Split 16-octave lower limit noise into 2 bit-identical 8-octave slices.
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
		const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
		genTask->noiseD = field_4169_i.generateNoiseOctavesFloatRange(
			genTask->noiseD, static_cast<terrain_coord_real_t>(noiseI), 0.0f, static_cast<terrain_coord_real_t>(noiseK),
			5, 17, 5, d, d1, d, 0, 8, true);
#else
		genTask->noiseD = field_4169_i.generateNoiseOctavesRange(
			genTask->noiseD, (double)noiseI, 0.0, (double)noiseK,
			5, 17, 5, 684.412, 2053.236, 684.412, 0, 8, true);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::NoiseD1;
		break;
	}

	case IncrementalGenerationTask::Stage::NoiseD1:
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
		const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
		genTask->noiseD = field_4169_i.generateNoiseOctavesFloatRange(
			genTask->noiseD, static_cast<terrain_coord_real_t>(noiseI), 0.0f, static_cast<terrain_coord_real_t>(noiseK),
			5, 17, 5, d, d1, d, 8, 16, false);
#else
		genTask->noiseD = field_4169_i.generateNoiseOctavesRange(
			genTask->noiseD, (double)noiseI, 0.0, (double)noiseK,
			5, 17, 5, 684.412, 2053.236, 684.412, 8, 16, false);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::NoiseE0;
		break;
	}

	case IncrementalGenerationTask::Stage::NoiseE0:
	{
		// Split 16-octave upper limit noise into 2 bit-identical 8-octave slices.
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
		const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
		genTask->noiseE = field_4168_j.generateNoiseOctavesFloatRange(
			genTask->noiseE, static_cast<terrain_coord_real_t>(noiseI), 0.0f, static_cast<terrain_coord_real_t>(noiseK),
			5, 17, 5, d, d1, d, 0, 8, true);
#else
		genTask->noiseE = field_4168_j.generateNoiseOctavesRange(
			genTask->noiseE, (double)noiseI, 0.0, (double)noiseK,
			5, 17, 5, 684.412, 2053.236, 684.412, 0, 8, true);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::NoiseE1;
		break;
	}

	case IncrementalGenerationTask::Stage::NoiseE1:
	{
#if PLATFORM_FLOAT_TERRAIN_NOISE
		const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(684.412f);
		const terrain_coord_real_t d1 = static_cast<terrain_coord_real_t>(2053.236f);
		genTask->noiseE = field_4168_j.generateNoiseOctavesFloatRange(
			genTask->noiseE, static_cast<terrain_coord_real_t>(noiseI), 0.0f, static_cast<terrain_coord_real_t>(noiseK),
			5, 17, 5, d, d1, d, 8, 16, false);
#else
		genTask->noiseE = field_4168_j.generateNoiseOctavesRange(
			genTask->noiseE, (double)noiseI, 0.0, (double)noiseK,
			5, 17, 5, 684.412, 2053.236, 684.412, 8, 16, false);
#endif
		genTask->stage = IncrementalGenerationTask::Stage::TerrainFill;
		break;
	}

	case IncrementalGenerationTask::Stage::TerrainFill:
	{
		genTask->noiseField.clear();
		finalizeNoiseFieldFromOctaves(genTask->noiseField, genTask->noiseF, genTask->noiseG,
		                              genTask->noiseC, genTask->noiseD, genTask->noiseE, 5, 17, 5);
		genTask->abyte0.assign(32768, 0);
		fillTerrainFromNoiseField(genTask->noiseField, genTask->abyte0.data());
		// Free 3D noise buffers immediately before surface/caves.
		TerrainNoiseBuffer().swap(genTask->noiseF);
		TerrainNoiseBuffer().swap(genTask->noiseG);
		TerrainNoiseBuffer().swap(genTask->noiseC);
		TerrainNoiseBuffer().swap(genTask->noiseD);
		TerrainNoiseBuffer().swap(genTask->noiseE);
		TerrainNoiseBuffer().swap(genTask->noiseField);
		genTask->stage = IncrementalGenerationTask::Stage::ReplaceBlocks;
		break;
	}

	case IncrementalGenerationTask::Stage::ReplaceBlocks:
	{
		genTask->noiseP.resize(256);
		genTask->noiseQ.resize(256);
		genTask->noiseR.resize(256);
		replaceHellBlocksWith(genTask->cx, genTask->cz, genTask->abyte0.data(),
		                      genTask->genRng, genTask->noiseP, genTask->noiseQ, genTask->noiseR);
		TerrainNoiseBuffer().swap(genTask->noiseP);
		TerrainNoiseBuffer().swap(genTask->noiseQ);
		TerrainNoiseBuffer().swap(genTask->noiseR);
		genTask->caveCursor = 0;
		genTask->bridgeCursor = 0;
		genTask->stage = IncrementalGenerationTask::Stage::Caves;
		break;
	}

	case IncrementalGenerationTask::Stage::Caves:
	{
		if (caveGenerator == nullptr ||
		    caveGenerator->generateRange(worldObj, genTask->cx, genTask->cz, genTask->abyte0.data(),
		                                 genTask->caveCursor, PLATFORM_GENERATION_SOURCE_COLUMNS_PER_STEP))
		{
			genTask->stage = IncrementalGenerationTask::Stage::Bridge;
		}
		break;
	}

	case IncrementalGenerationTask::Stage::Bridge:
	{
		if (netherBridgeGenerator == nullptr ||
		    netherBridgeGenerator->generateRange(worldObj, genTask->cx, genTask->cz, genTask->abyte0.data(),
		                                         genTask->bridgeCursor, PLATFORM_STRUCTURE_SOURCE_COLUMNS_PER_STEP))
		{
			genTask->stage = IncrementalGenerationTask::Stage::BuildChunk;
		}
		break;
	}

	case IncrementalGenerationTask::Stage::BuildChunk:
	{
		// Keep hellRNG state in sync with the finished chunk just like provideChunk().
		hellRNG = genTask->genRng;
		Chunk *chunk = new Chunk(worldObj, genTask->abyte0, genTask->cx, genTask->cz);
		worldObj->getWorldChunkManager()->loadBlockGeneratorData(
			biomesForGeneration, JavaArithmetic::intMul(genTask->cx, 16), JavaArithmetic::intMul(genTask->cz, 16), 16, 16);
		std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
		for (std::size_t index = 0; index < biomeArray.size() && index < biomesForGeneration.size(); ++index)
		{
			if (biomesForGeneration[index] != nullptr)
				biomeArray[index] = static_cast<byte_t>(biomesForGeneration[index]->biomeID);
		}
		chunk->resetRelightChecks();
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
		MC_LOG_WARN("nether.slice", "gen (%d,%d) stage=%d took=%.1fms\n",
		            genTask->cx, genTask->cz, stageTag, static_cast<double>(sliceUs) / 1000.0);
	}
#endif
	return finished;
}

void ChunkProviderHell::cancelGenerationTask()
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

bool ChunkProviderHell::hasGenerationTask() const
{
	return genTask != nullptr && genTask->active;
}

int_t ChunkProviderHell::generationTaskX() const
{
	return genTask != nullptr ? genTask->cx : 0;
}

int_t ChunkProviderHell::generationTaskZ() const
{
	return genTask != nullptr ? genTask->cz : 0;
}

Chunk *ChunkProviderHell::takeGeneratedChunk()
{
	if (genTask == nullptr || !genTask->active || genTask->stage != IncrementalGenerationTask::Stage::Done)
		return nullptr;
	Chunk *chunk = genTask->resultChunk;
	genTask->resultChunk = nullptr;
	genTask->active = false;
	genTask->stage = IncrementalGenerationTask::Stage::Idle;
	return chunk;
}

void ChunkProviderHell::beginPopulateTask(IChunkProvider *ichunkprovider, int_t i, int_t j)
{
	(void)ichunkprovider;
	cancelPopulateTask();
	if (popTask == nullptr)
		popTask = new IncrementalPopulateTask();

	popTask->active = true;
	popTask->cx = i;
	popTask->cz = j;
	popTask->cursor = 0;
	popTask->count = 0;
	popTask->countReady = false;
	popTask->rng = hellRNG;
	popTask->stage = IncrementalPopulateTask::Stage::Fortress;
}

bool ChunkProviderHell::advancePopulateTask(IChunkProvider *ichunkprovider)
{
	(void)ichunkprovider;
	if (popTask == nullptr || !popTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(popTask->stage);
#endif
	const int_t k = JavaArithmetic::intMul(popTask->cx, 16);
	const int_t l = JavaArithmetic::intMul(popTask->cz, 16);
	Random &rng = popTask->rng;
	const bool prevFall = BlockSand::fallInstantly;
	BlockSand::fallInstantly = true;

	bool finished = false;
	switch (popTask->stage)
	{
	case IncrementalPopulateTask::Stage::Fortress:
		if (netherBridgeGenerator != nullptr)
			netherBridgeGenerator->generateStructuresInChunk(worldObj, rng, popTask->cx, popTask->cz);
		popTask->cursor = 0;
		popTask->count = 8;
		popTask->countReady = true;
		popTask->stage = IncrementalPopulateTask::Stage::Lava;
		break;

	case IncrementalPopulateTask::Stage::Lava:
	{
		const int_t end = popTask->cursor + 4 < popTask->count ? popTask->cursor + 4 : popTask->count;
		for (int_t i1 = popTask->cursor; i1 < end; ++i1)
		{
			const int_t k1 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t i3 = rng.nextInt(120) + 4;
			const int_t k4 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenHellLava(Block::lavaMoving->blockID).generate(worldObj, rng, k1, i3, k4);
		}
		popTask->cursor = end;
		if (popTask->cursor >= popTask->count)
		{
			popTask->cursor = 0;
			popTask->countReady = false;
			popTask->stage = IncrementalPopulateTask::Stage::Fire;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Fire:
	{
		if (!popTask->countReady)
		{
			const int_t bound = rng.nextInt(10) + 1;
			popTask->count = rng.nextInt(bound) + 1;
			popTask->cursor = 0;
			popTask->countReady = true;
		}
		const int_t end = popTask->cursor + 4 < popTask->count ? popTask->cursor + 4 : popTask->count;
		for (int_t l1 = popTask->cursor; l1 < end; ++l1)
		{
			const int_t j3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t l4 = rng.nextInt(120) + 4;
			const int_t i6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenFire().generate(worldObj, rng, j3, l4, i6);
		}
		popTask->cursor = end;
		if (popTask->cursor >= popTask->count)
		{
			popTask->cursor = 0;
			popTask->countReady = false;
			popTask->stage = IncrementalPopulateTask::Stage::Glowstone1;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Glowstone1:
	{
		if (!popTask->countReady)
		{
			const int_t bound = rng.nextInt(10) + 1;
			popTask->count = rng.nextInt(bound);
			popTask->cursor = 0;
			popTask->countReady = true;
		}
		const int_t end = popTask->cursor + 3 < popTask->count ? popTask->cursor + 3 : popTask->count;
		for (int_t i2 = popTask->cursor; i2 < end; ++i2)
		{
			const int_t k3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t i5 = rng.nextInt(120) + 4;
			const int_t j6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenGlowStone1().generate(worldObj, rng, k3, i5, j6);
		}
		popTask->cursor = end;
		if (popTask->cursor >= popTask->count)
		{
			popTask->cursor = 0;
			popTask->count = 10;
			popTask->countReady = true;
			popTask->stage = IncrementalPopulateTask::Stage::Glowstone2;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Glowstone2:
	{
		const int_t end = popTask->cursor + 3 < popTask->count ? popTask->cursor + 3 : popTask->count;
		for (int_t j2 = popTask->cursor; j2 < end; ++j2)
		{
			const int_t l3 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t j5 = rng.nextInt(128);
			const int_t k6 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenGlowStone2().generate(worldObj, rng, l3, j5, k6);
		}
		popTask->cursor = end;
		if (popTask->cursor >= popTask->count)
		{
			popTask->stage = IncrementalPopulateTask::Stage::Mushrooms;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Mushrooms:
	{
		if (rng.nextInt(1) == 0)
		{
			const int_t k2 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t i4 = rng.nextInt(128);
			const int_t k5 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenFlowers(Block::mushroomBrown->blockID).generate(worldObj, rng, k2, i4, k5);
		}
		if (rng.nextInt(1) == 0)
		{
			const int_t l2 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(k, rng.nextInt(16)), 8);
			const int_t j4 = rng.nextInt(128);
			const int_t l5 = JavaArithmetic::intAdd(JavaArithmetic::intAdd(l, rng.nextInt(16)), 8);
			WorldGenFlowers(Block::mushroomRed->blockID).generate(worldObj, rng, l2, j4, l5);
		}
		hellRNG = rng;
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
		MC_LOG_WARN("nether.slice", "pop (%d,%d) stage=%d took=%.1fms\n",
		            popTask->cx, popTask->cz, stageTag, static_cast<double>(sliceUs) / 1000.0);
	}
#endif
	return finished;
}

void ChunkProviderHell::cancelPopulateTask()
{
	if (popTask == nullptr)
		return;
	popTask->active = false;
	popTask->stage = IncrementalPopulateTask::Stage::Idle;
}

bool ChunkProviderHell::hasPopulateTask() const
{
	return popTask != nullptr && popTask->active;
}

int_t ChunkProviderHell::populateTaskX() const
{
	return popTask != nullptr ? popTask->cx : 0;
}

int_t ChunkProviderHell::populateTaskZ() const
{
	return popTask != nullptr ? popTask->cz : 0;
}

#endif // PLATFORM_INCREMENTAL_CHUNK_GENERATION
