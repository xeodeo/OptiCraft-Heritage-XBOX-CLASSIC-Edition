#include "platform/Log.h"
#include "java/Math.h"
#include "ChunkProviderHell.h"
#include "java/Arithmetic.h"
#include "java/System.h"

#include <cmath>
#include <cstring>
#include <stdexcept>

#include "World.h"
#include "WorldChunkManager.h"
#include "Chunk.h"
#include "Block.h"
#include "MapGenCavesHell.h"
#include "MapGenNetherBridge.h"
#include "MapGenRuinedPortal.h"
#include "MapGenBastion.h"
#include "WorldGenHellLava.h"
#include "WorldGenMinable.h"
#include "WorldGenFire.h"
#include "WorldGenGlowStone1.h"
#include "WorldGenGlowStone2.h"
#include "WorldGenFlowers.h"
#include "BlockSand.h"
#include "BlockFlower.h"
#include "BlockFire.h"
#include "BiomeGenBase.h"
#include "EnumCreatureType.h"
#include "NewFeatures.h"
#include "Nether1165Features.h"
#include "Nether1165Generator.h"
#include "EntityBlaze.h"
#include "EntityMagmaCube.h"
#include "EntityPigZombie.h"
#include "EntitySkeleton.h"
#include "SpawnListEntry.h"
#include <typeindex>

#include <list>

#if XBOX_AUTOPILOT
// Test builds only: a fingerprint of each freshly generated 1.16.5 Nether
// terrain column (palette + biomes, before any decoration), so the threaded
// generator can be checked to give exactly the main thread's terrain.
static void autotestLogNetherTerrain(const char *where, int_t cx, int_t cz,
	const std::uint8_t *palette, const std::uint8_t *biomes)
{
	std::uint32_t hash = 2166136261u;
	for (std::size_t i = 0; i < 32768; ++i)
		hash = (hash ^ palette[i]) * 16777619u;
	for (std::size_t i = 0; i < 256; ++i)
		hash = (hash ^ biomes[i]) * 16777619u;
	MC_LOG_INFO("netherterr", "%d %d %08x %s\n", static_cast<int>(cx), static_cast<int>(cz),
	            static_cast<unsigned>(hash), where);
}
#endif

// The 1.16.5 FEATURES step decorates a chunk only once every neighbour has
// its terrain; its features read and write up to ~12 blocks into them. Here a
// chunk is decorated in populate(), when only its +x/+z neighbours are sure
// to be loaded. A neighbour that is not loaded gets its 1.16.5 terrain built
// into this cache (the same bytes provideModernChunk would build), the
// decoration reads/writes it there, and provideModernChunk later takes the
// entry instead of generating the chunk again, so the writes land in it.
// Bounded: if an entry is dropped (or its chunk was saved to disk and is
// loaded from there instead), the writes into it are lost.
struct ChunkProviderHell::ModernTerrainCache
{
	static const std::size_t MAX_ENTRIES = 8; // 8 x 32.25 KB
	struct HighBlock
	{
		std::uint8_t x, y, z, block; // y - 128 (roof mushrooms)
	};
	struct Entry
	{
		int_t cx, cz;
		std::vector<std::uint8_t> blocks; // 16x16x128 palette, Nether1165::blockIndex
		std::uint8_t biomes[256];
		std::vector<HighBlock> high;
	};
	std::list<Entry> entries; // most recently used first
	// 1.5.2 block id <-> palette, built on first use (the blocks exist by then).
	std::vector<std::uint8_t> paletteOfId;
	int_t idOfPalette[Nether1165::PALETTE_COUNT];
	int_t missCount = 0;

	Entry *find(int_t cx, int_t cz)
	{
		for (auto it = entries.begin(); it != entries.end(); ++it)
		{
			if (it->cx == cx && it->cz == cz)
			{
				if (it != entries.begin())
					entries.splice(entries.begin(), entries, it);
				return &entries.front();
			}
		}
		return nullptr;
	}

	Entry &obtain(Nether1165::Generator &gen, int_t cx, int_t cz)
	{
		if (Entry *e = find(cx, cz))
			return *e;
		++missCount;
		if (entries.size() >= MAX_ENTRIES)
			entries.pop_back();
		entries.emplace_front();
		Entry &e = entries.front();
		e.cx = cx;
		e.cz = cz;
		e.blocks.resize(16 * 16 * Nether1165::HEIGHT);
		gen.generateChunk(cx, cz, e.blocks.data(), e.biomes);
#if XBOX_AUTOPILOT
		autotestLogNetherTerrain("miss", cx, cz, e.blocks.data(), e.biomes);
#endif
		return e;
	}

	void insertPrewarmed(int_t cx, int_t cz, std::vector<std::uint8_t> &blocks, const std::uint8_t biomes[256])
	{
		if (find(cx, cz) != nullptr)
			return;
		if (entries.size() >= MAX_ENTRIES)
			entries.pop_back();
		entries.emplace_front();
		Entry &e = entries.front();
		e.cx = cx;
		e.cz = cz;
		e.blocks.swap(blocks);
		std::memcpy(e.biomes, biomes, sizeof e.biomes);
	}

	bool take(int_t cx, int_t cz, Entry &out)
	{
		for (auto it = entries.begin(); it != entries.end(); ++it)
		{
			if (it->cx == cx && it->cz == cz)
			{
				out = std::move(*it);
				entries.erase(it);
				return true;
			}
		}
		return false;
	}
};

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
namespace
{
long_t s_mainNs = 0;
long_t s_mainMaxNs = 0;
int_t s_mainChunks = 0;
int_t s_mainPops = 0;
long_t s_mainReportNs = 0;
}

void ChunkProviderHell::noteMainThreadWork(long_t ns, int_t chunksPublished, int_t chunksPopulated)
{
	s_mainNs += ns;
	if (ns > s_mainMaxNs)
		s_mainMaxNs = ns;
	s_mainChunks += chunksPublished;
	s_mainPops += chunksPopulated;
	const long_t now = System::nanoTime();
	if (s_mainReportNs == 0)
		s_mainReportNs = now;
	if (now - s_mainReportNs < 5000000000LL)
		return;
	if (s_mainChunks > 0 || s_mainPops > 0)
	{
		const int_t perUnit = s_mainChunks > 0 ? s_mainChunks : 1;
		MC_LOG_INFO("nether.main",
		            "5s: chunks=%d pops=%d mainMs=%.1f perChunk=%.1fms maxCall=%.1fms\n",
		            s_mainChunks, s_mainPops,
		            static_cast<double>(s_mainNs / 1000LL) / 1000.0,
		            static_cast<double>(s_mainNs / 1000LL) / 1000.0 / perUnit,
		            static_cast<double>(s_mainMaxNs / 1000LL) / 1000.0);
	}
	s_mainNs = 0;
	s_mainMaxNs = 0;
	s_mainChunks = 0;
	s_mainPops = 0;
	s_mainReportNs = now;
}
#endif


namespace
{
bool isHellAirExposedInChunk(Chunk *chunk, int_t x, int_t y, int_t z)
{
	static const int_t dx[6] = {1, -1, 0, 0, 0, 0};
	static const int_t dy[6] = {0, 0, 1, -1, 0, 0};
	static const int_t dz[6] = {0, 0, 0, 0, 1, -1};
	for (int_t i = 0; i < 6; ++i)
	{
		const int_t nx = x + dx[i];
		const int_t ny = y + dy[i];
		const int_t nz = z + dz[i];
		if (nx < 0 || nx >= 16 || nz < 0 || nz >= 16 || ny < 0 || ny >= 128)
			continue;
		if (chunk->getBlockID(nx, ny, nz) == 0)
			return true;
	}
	return false;
}

void scatterAncientDebrisInChunk(Chunk *chunk, Random &random,
                                 int_t originX, int_t originY, int_t originZ, int_t size)
{
	const int_t netherrackId = Block::netherrack->blockID;
	const int_t ancientId = Block::ancientDebris->blockID;
	for (int_t i = 0; i < size; ++i)
	{
		const int_t x = originX + random.nextInt(8) - random.nextInt(8);
		const int_t y = originY + random.nextInt(8) - random.nextInt(8);
		const int_t z = originZ + random.nextInt(8) - random.nextInt(8);
		if (x < 0 || x >= 16 || z < 0 || z >= 16 || y < 0 || y >= 128)
			continue;
		if (chunk->getBlockID(x, y, z) != netherrackId)
			continue;
		if (isHellAirExposedInChunk(chunk, x, y, z))
			continue;
		chunk->replaceBlockIDForPopulation(x, y, z, netherrackId, ancientId);
	}
}
}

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
	, ruinedPortalGenerator(nullptr)
	, bastionGenerator(nullptr)
	, modernGenerator(nullptr)
	, modernDecorator(nullptr)
	, modernCache(nullptr)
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
	// The 1.5.2 noise generators above are still built (and consume hellRNG)
	// in NewFeatures worlds, so nothing about the OFF path depends on the flag.
	if (NewFeatures::enabledForWorld(world))
	{
		modernGenerator = new Nether1165::Generator(l);
		modernDecorator = new Nether1165::Decorator(*modernGenerator);
		modernCache = new ModernTerrainCache();
		ruinedPortalGenerator = new MapGenRuinedPortal(true);
		bastionGenerator = new MapGenBastion(modernGenerator);
	}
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
	delete ruinedPortalGenerator;
	delete bastionGenerator;
	delete modernCache;
	delete modernDecorator;
	delete modernGenerator;
}

void ChunkProviderHell::generateHellTerrain(int_t i, int_t j, byte_t *abyte0)
{
	const int_t byte0 = 4;
	const int_t byte1 = 32;
	int_t k = byte0 + 1;
	const int_t byte2 = 17;
	int_t l = byte0 + 1;
	field_4163_o = generateNoiseField(field_4163_o, i * byte0, 0, j * byte0, k, byte2, l);

	for (int_t i1 = 0; i1 < byte0; i1++)
	{
		for (int_t j1 = 0; j1 < byte0; j1++)
		{
			for (int_t k1 = 0; k1 < 16; k1++)
			{
				const terrain_noise_real_t d = static_cast<terrain_noise_real_t>(0.125f);
				terrain_noise_real_t d1 = field_4163_o[((i1 + 0) * l + (j1 + 0)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d2 = field_4163_o[((i1 + 0) * l + (j1 + 1)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d3 = field_4163_o[((i1 + 1) * l + (j1 + 0)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d4 = field_4163_o[((i1 + 1) * l + (j1 + 1)) * byte2 + (k1 + 0)];
				terrain_noise_real_t d5 = (field_4163_o[((i1 + 0) * l + (j1 + 0)) * byte2 + (k1 + 1)] - d1) * d;
				terrain_noise_real_t d6 = (field_4163_o[((i1 + 0) * l + (j1 + 1)) * byte2 + (k1 + 1)] - d2) * d;
				terrain_noise_real_t d7 = (field_4163_o[((i1 + 1) * l + (j1 + 0)) * byte2 + (k1 + 1)] - d3) * d;
				terrain_noise_real_t d8 = (field_4163_o[((i1 + 1) * l + (j1 + 1)) * byte2 + (k1 + 1)] - d4) * d;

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

void ChunkProviderHell::replaceHellBlocks(int_t i, int_t j, byte_t *abyte0)
{
	const int_t byte0 = 64;
#if PLATFORM_FLOAT_TERRAIN_NOISE
	const terrain_coord_real_t d = static_cast<terrain_coord_real_t>(0.03125f);
	const terrain_coord_real_t blockX = static_cast<terrain_coord_real_t>(JavaArithmetic::intMul(i, 16));
	const terrain_coord_real_t blockZ = static_cast<terrain_coord_real_t>(JavaArithmetic::intMul(j, 16));
	field_4162_p = field_4166_l.generateNoiseOctavesFloat(field_4162_p, blockX, blockZ, 0.0f, 16, 16, 1, d, d, 1.0f);
	field_4161_q = field_4166_l.generateNoiseOctavesFloat(field_4161_q, blockX, 109.0f, blockZ, 16, 1, 16, d, 1.0f, d);
	field_4160_r = field_4165_m.generateNoiseOctavesFloat(field_4160_r, blockX, blockZ, 0.0f, 16, 16, 1, d * 2.0f, d * 2.0f, d * 2.0f);
#else
	double d = 0.03125;
	field_4162_p = field_4166_l.generateNoiseOctaves(field_4162_p, (double)JavaArithmetic::intMul(i, 16), (double)JavaArithmetic::intMul(j, 16), 0.0, 16, 16, 1, d, d, 1.0);
	field_4161_q = field_4166_l.generateNoiseOctaves(field_4161_q, (double)JavaArithmetic::intMul(i, 16), 109.0, (double)JavaArithmetic::intMul(j, 16), 16, 1, 16, d, 1.0, d);
	field_4160_r = field_4165_m.generateNoiseOctaves(field_4160_r, (double)JavaArithmetic::intMul(i, 16), (double)JavaArithmetic::intMul(j, 16), 0.0, 16, 16, 1, d * 2.0, d * 2.0, d * 2.0);
#endif

	for (int_t k = 0; k < 16; k++)
	{
		for (int_t l = 0; l < 16; l++)
		{
#if PLATFORM_FLOAT_TERRAIN_NOISE
			const std::size_t surfaceIndex = static_cast<std::size_t>(k + l * 16);
			const terrain_noise_real_t soulSandRandom = static_cast<terrain_noise_real_t>(hellRNG.nextDoubleFloat());
			const terrain_noise_real_t gravelRandom = static_cast<terrain_noise_real_t>(hellRNG.nextDoubleFloat());
			const terrain_noise_real_t depthRandom = static_cast<terrain_noise_real_t>(hellRNG.nextDoubleFloat());
			bool flag = field_4162_p[surfaceIndex]
				+ soulSandRandom * static_cast<terrain_noise_real_t>(0.2f) > static_cast<terrain_noise_real_t>(0.0f);
			bool flag1 = field_4161_q[surfaceIndex]
				+ gravelRandom * static_cast<terrain_noise_real_t>(0.2f) > static_cast<terrain_noise_real_t>(0.0f);
			int_t i1 = JavaArithmetic::floatToInt(
				field_4160_r[surfaceIndex] / static_cast<terrain_noise_real_t>(3.0f)
				+ static_cast<terrain_noise_real_t>(3.0f)
				+ depthRandom * static_cast<terrain_noise_real_t>(0.25f));
#else
			bool flag  = field_4162_p[k + l * 16] + hellRNG.nextDouble() * 0.2 > 0.0;
			bool flag1 = field_4161_q[k + l * 16] + hellRNG.nextDouble() * 0.2 > 0.0;
			int_t i1 = JavaArithmetic::doubleToInt(
				field_4160_r[k + l * 16] / 3.0 + 3.0 + hellRNG.nextDouble() * 0.25);
#endif
			int_t j1 = -1;
			byte_t byte1 = (byte_t)Block::netherrack->blockID;
			byte_t byte2 = (byte_t)Block::netherrack->blockID;

			for (int_t k1 = 127; k1 >= 0; k1--)
			{
				int_t l1 = (l * 16 + k) * 128 + k1;
#if PLATFORM_FLOAT_TERRAIN_NOISE
				if (k1 >= 127 - hellRNG.nextInt5())
#else
				if (k1 >= 127 - hellRNG.nextInt(5))
#endif
				{
					abyte0[l1] = (byte_t)Block::bedrock->blockID;
					continue;
				}
#if PLATFORM_FLOAT_TERRAIN_NOISE
				if (k1 <= hellRNG.nextInt5())
#else
				if (k1 <= 0 + hellRNG.nextInt(5))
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
	if (modernGenerator != nullptr)
		return provideModernChunk(i, j);
	const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(i)) * 0x4f9939f508ULL
	                            + static_cast<ulong_t>(static_cast<long_t>(j)) * 0x1ef1565bd5ULL;
	hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));
	std::vector<byte_t> abyte0(32768, 0);
	generateHellTerrain(i, j, abyte0.data());
	replaceHellBlocks(i, j, abyte0.data());
	caveGenerator->generate(this, worldObj, i, j, abyte0.data());
	netherBridgeGenerator->generate(this, worldObj, i, j, abyte0.data());
	if (bastionGenerator != nullptr)
		bastionGenerator->generate(this, worldObj, i, j, abyte0.data());
	if (ruinedPortalGenerator != nullptr)
		ruinedPortalGenerator->generate(this, worldObj, i, j, abyte0.data());
	Chunk *chunk = new Chunk(worldObj, abyte0, i, j);
	generateAncientDebris(chunk, i, j);
	worldObj->getWorldChunkManager()->loadBlockGeneratorData(
		biomesForGeneration, JavaArithmetic::intMul(i, 16), JavaArithmetic::intMul(j, 16), 16, 16);
	std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
	for (std::size_t index = 0; index < biomeArray.size() && index < biomesForGeneration.size(); ++index)
	{
		if (biomesForGeneration[index] != nullptr)
			biomeArray[index] = static_cast<byte_t>(biomesForGeneration[index]->biomeID);
	}
	chunk->resetRelightChecks();
	return chunk;
}

namespace
{
// Nether1165 decoration palette -> 1.5.2 block id; -1 if the block is missing
// (no newfeatures.pak): the feature then skips that write.
int_t decorationBlockId(int_t paletteIndex)
{
	Block *block = nullptr;
	switch (paletteIndex)
	{
	case Nether1165::FIRE: block = Block::fire; break;
	case Nether1165::SOUL_FIRE: block = Block::soulFire; break;
	case Nether1165::GLOWSTONE: block = Block::glowStone; break;
	case Nether1165::BROWN_MUSHROOM: block = Block::mushroomBrown; break;
	case Nether1165::RED_MUSHROOM: block = Block::mushroomRed; break;
	case Nether1165::NETHER_QUARTZ_ORE: block = Block::oreNetherQuartz; break;
	case Nether1165::NETHER_GOLD_ORE: block = Block::netherGoldOre; break;
	case Nether1165::ANCIENT_DEBRIS: block = Block::ancientDebris; break;
	case Nether1165::CRIMSON_ROOTS: block = Block::crimsonRoots; break;
	case Nether1165::WARPED_ROOTS: block = Block::warpedRoots; break;
	case Nether1165::NETHER_SPROUTS: block = Block::netherSprouts; break;
	case Nether1165::CRIMSON_FUNGUS: block = Block::crimsonFungus; break;
	case Nether1165::WARPED_FUNGUS: block = Block::warpedFungus; break;
	case Nether1165::CRIMSON_STEM: block = Block::crimsonStem; break;
	case Nether1165::WARPED_STEM: block = Block::warpedStem; break;
	case Nether1165::SHROOMLIGHT: block = Block::shroomlight; break;
	case Nether1165::WEEPING_VINES: block = Block::weepingVines; break;
	case Nether1165::WEEPING_VINES_PLANT: block = Block::weepingVinesPlant; break;
	case Nether1165::TWISTING_VINES: block = Block::twistingVines; break;
	case Nether1165::TWISTING_VINES_PLANT: block = Block::twistingVinesPlant; break;
	default: return -1;
	}
	return block != nullptr ? block->blockID : -1;
}

// Nether1165 palette -> 1.5.2 block. The 26.3 blocks live above id 255 (16-bit
// ExtendedBlockStorage) and may be missing in a build without the pak; then the
// column keeps netherrack rather than leaving holes.
int_t modernBlockId(int_t paletteIndex)
{
	Block *block = nullptr;
	switch (paletteIndex)
	{
	case Nether1165::AIR: return 0;
	case Nether1165::NETHERRACK: block = Block::netherrack; break;
	case Nether1165::LAVA: block = Block::lavaStill; break;
	case Nether1165::BEDROCK: block = Block::bedrock; break;
	case Nether1165::SOUL_SAND: block = Block::slowSand; break;
	case Nether1165::SOUL_SOIL: block = Block::soulSoil; break;
	case Nether1165::GRAVEL: block = Block::gravel; break;
	case Nether1165::BLACKSTONE: block = Block::blackstone; break;
	case Nether1165::BASALT: block = Block::basalt; break;
	case Nether1165::CRIMSON_NYLIUM: block = Block::crimsonNylium; break;
	case Nether1165::WARPED_NYLIUM: block = Block::warpedNylium; break;
	case Nether1165::MAGMA_BLOCK: block = Block::magmaBlock; break;
	case Nether1165::NETHER_WART_BLOCK: block = Block::netherWartBlock; break;
	case Nether1165::WARPED_WART_BLOCK: block = Block::warpedWartBlock; break;
	default: return decorationBlockId(paletteIndex) > 0 ? decorationBlockId(paletteIndex) : 0;
	}
	return (block != nullptr ? block : Block::netherrack)->blockID;
}
}

namespace
{
// 1.5.2 block id -> Nether1165 palette, for what the features read.
std::uint8_t paletteOfBlockId(int_t id)
{
	if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE)
		return Nether1165::AIR;
	struct Known
	{
		Block *block;
		std::uint8_t palette;
	};
	const Known known[] = {
		{Block::netherrack, Nether1165::NETHERRACK}, {Block::lavaStill, Nether1165::LAVA},
		{Block::lavaMoving, Nether1165::LAVA}, {Block::bedrock, Nether1165::BEDROCK},
		{Block::slowSand, Nether1165::SOUL_SAND}, {Block::soulSoil, Nether1165::SOUL_SOIL},
		{Block::gravel, Nether1165::GRAVEL}, {Block::blackstone, Nether1165::BLACKSTONE},
		{Block::basalt, Nether1165::BASALT}, {Block::crimsonNylium, Nether1165::CRIMSON_NYLIUM},
		{Block::warpedNylium, Nether1165::WARPED_NYLIUM}, {Block::magmaBlock, Nether1165::MAGMA_BLOCK},
		{Block::netherWartBlock, Nether1165::NETHER_WART_BLOCK}, {Block::warpedWartBlock, Nether1165::WARPED_WART_BLOCK},
		{Block::fire, Nether1165::FIRE}, {Block::soulFire, Nether1165::SOUL_FIRE},
		{Block::glowStone, Nether1165::GLOWSTONE}, {Block::mushroomBrown, Nether1165::BROWN_MUSHROOM},
		{Block::mushroomRed, Nether1165::RED_MUSHROOM}, {Block::oreNetherQuartz, Nether1165::NETHER_QUARTZ_ORE},
		{Block::netherGoldOre, Nether1165::NETHER_GOLD_ORE}, {Block::ancientDebris, Nether1165::ANCIENT_DEBRIS},
		{Block::crimsonRoots, Nether1165::CRIMSON_ROOTS}, {Block::warpedRoots, Nether1165::WARPED_ROOTS},
		{Block::netherSprouts, Nether1165::NETHER_SPROUTS}, {Block::crimsonFungus, Nether1165::CRIMSON_FUNGUS},
		{Block::warpedFungus, Nether1165::WARPED_FUNGUS}, {Block::crimsonStem, Nether1165::CRIMSON_STEM},
		{Block::warpedStem, Nether1165::WARPED_STEM}, {Block::shroomlight, Nether1165::SHROOMLIGHT},
		{Block::weepingVines, Nether1165::WEEPING_VINES}, {Block::weepingVinesPlant, Nether1165::WEEPING_VINES_PLANT},
		{Block::twistingVines, Nether1165::TWISTING_VINES}, {Block::twistingVinesPlant, Nether1165::TWISTING_VINES_PLANT},
		{Block::netherBrick, Nether1165::NETHER_BRICKS}, {Block::netherFence, Nether1165::NETHER_BRICK_FENCE},
		{Block::stairsNetherBrick, Nether1165::NETHER_BRICK_STAIRS}, {Block::netherStalk, Nether1165::NETHER_WART},
		{Block::chest, Nether1165::CHEST}, {Block::mobSpawner, Nether1165::SPAWNER},
		{Block::waterStill, Nether1165::WATER}, {Block::waterMoving, Nether1165::WATER},
	};
	for (const Known &k : known)
		if (k.block != nullptr && k.block->blockID == id)
			return k.palette;
	Block *block = Block::blocksList[id];
	if (block == nullptr)
		return Nether1165::AIR;
	return block->isOpaqueCube() ? Nether1165::OTHER_SOLID : Nether1165::OTHER_NONSOLID;
}

// What Nether1165::Decorator sees: loaded chunks through the World, the rest
// through the terrain cache.
class ModernDecorationLevel : public Nether1165::DecorationLevel
{
public:
	ModernDecorationLevel(World *world, IChunkProvider *provider, Nether1165::Generator &gen,
	                      ChunkProviderHell::ModernTerrainCache &cache)
		: world(world), provider(provider), gen(gen), cache(cache)
	{
		if (cache.paletteOfId.empty())
		{
			const int_t size = Block::BLOCK_REGISTRY_SIZE;
			cache.paletteOfId.resize(static_cast<std::size_t>(size));
			for (int_t id = 0; id < size; ++id)
				cache.paletteOfId[static_cast<std::size_t>(id)] = paletteOfBlockId(id);
			for (int_t p = 0; p < Nether1165::PALETTE_COUNT; ++p)
				cache.idOfPalette[p] = p < Nether1165::BLOCK_COUNT ? modernBlockId(p) : decorationBlockId(p);
			cache.idOfPalette[Nether1165::AIR] = 0;
		}
	}

	std::uint8_t getBlock(int_t x, int_t y, int_t z) override
	{
		select(x >> 4, z >> 4);
		if (chunk != nullptr)
			return cache.paletteOfId[static_cast<std::size_t>(chunk->getBlockID(x & 15, y, z & 15))];
		if (y < Nether1165::HEIGHT)
			return entry->blocks[Nether1165::blockIndex(x & 15, y, z & 15)];
		for (const auto &h : entry->high)
			if (h.x == (x & 15) && h.z == (z & 15) && h.y == y - Nether1165::HEIGHT)
				return h.block;
		return Nether1165::AIR;
	}

	void setBlock(int_t x, int_t y, int_t z, std::uint8_t block, int_t age) override
	{
		int_t id = cache.idOfPalette[block];
		if (id < 0)
			return;
		// SpringFeature schedules a liquid tick: flowing lava does that in onBlockAdded.
		if (block == Nether1165::LAVA && age == 1 && Block::lavaMoving != nullptr)
			id = Block::lavaMoving->blockID;
		select(x >> 4, z >> 4);
		if (chunk != nullptr)
		{
			// GrowingPlantHeadBlock.AGE is not kept: the 1.5.2 vines do not grow.
			world->setBlockAndMetadataForPopulation(x, y, z, id, 0);
			return;
		}
		if (y < Nether1165::HEIGHT)
		{
			entry->blocks[Nether1165::blockIndex(x & 15, y, z & 15)] = block;
			return;
		}
		for (auto &h : entry->high)
		{
			if (h.x == (x & 15) && h.z == (z & 15) && h.y == y - Nether1165::HEIGHT)
			{
				h.block = block;
				return;
			}
		}
		entry->high.push_back({static_cast<std::uint8_t>(x & 15), static_cast<std::uint8_t>(y - Nether1165::HEIGHT),
		                       static_cast<std::uint8_t>(z & 15), block});
	}

private:
	void select(int_t cx, int_t cz)
	{
		if (valid && cx == lastCx && cz == lastCz)
			return;
		valid = true;
		lastCx = cx;
		lastCz = cz;
		chunk = provider->chunkExists(cx, cz) ? provider->getChunkIfExists(cx, cz) : nullptr;
		if (chunk != nullptr && chunk->isEmptyChunk())
			chunk = nullptr;
		entry = chunk == nullptr ? &cache.obtain(gen, cx, cz) : nullptr;
	}

	World *world;
	IChunkProvider *provider;
	Nether1165::Generator &gen;
	ChunkProviderHell::ModernTerrainCache &cache;
	bool valid = false;
	int_t lastCx = 0, lastCz = 0;
	Chunk *chunk = nullptr;
	ChunkProviderHell::ModernTerrainCache::Entry *entry = nullptr;
};
}

// From Mojang 1.16.5 ChunkGenerator.applyBiomeDecoration (NewFeatures worlds
// only): the 1.5.2 Nether decoration (WorldGenHellLava, WorldGenFire,
// glowstone, mushrooms, quartz) is replaced by Nether1165::Decorator, checked
// block by block against the 1.16.5 jar (tools/nether1165, NetherDecorDump).
// The fortress pieces still come first, from the 1.5.2 MapGenNetherBridge.
void ChunkProviderHell::populateModern(IChunkProvider *ichunkprovider, int_t i, int_t j)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
	const int_t missesBefore = modernCache->missCount;
#endif
	BlockSand::fallInstantly = true;
	netherBridgeGenerator->generateStructuresInChunk(worldObj, hellRNG, i, j);
	if (bastionGenerator != nullptr)
		bastionGenerator->generateStructuresInChunk(worldObj, hellRNG, i, j);
	if (ruinedPortalGenerator != nullptr)
		ruinedPortalGenerator->generateStructuresInChunk(worldObj, hellRNG, i, j);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tStruct = System::nanoTime();
#endif
	ModernDecorationLevel level(worldObj, ichunkprovider, *modernGenerator, *modernCache);
	modernDecorator->decorate(level, i, j);
	BlockSand::fallInstantly = false;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tEnd = System::nanoTime();
	noteMainThreadWork(tEnd - t0, 0, 1);
	const long_t totalUs = (tEnd - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		const int_t misses = modernCache->missCount - missesBefore;
		MC_LOG_WARN("nether.pop",
		            "sync (%d,%d) total=%.1fms struct=%.1f dec=%.1f cacheMiss=%d\n",
		            i, j,
		            static_cast<double>(totalUs) / 1000.0,
		            static_cast<double>((tStruct - t0) / 1000LL) / 1000.0,
		            static_cast<double>((tEnd - tStruct) / 1000LL) / 1000.0,
		            misses);
	}
#endif
}

// From Mojang 1.16.5 NoiseBasedChunkGenerator + NetherWorldCarver (NewFeatures
// worlds only): terrain, biome surfaces, bedrock and carvers come from
// Nether1165::Generator, checked column by column against the 1.16.5 jar
// (tools/nether1165). The 1.5.2 replaceHellBlocks and MapGenCavesHell are not
// run: 1.16.5 has neither. Fortresses still use the 1.5.2 MapGenNetherBridge.
Chunk *ChunkProviderHell::provideModernChunk(int_t i, int_t j)
{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t t0 = System::nanoTime();
	long_t biomesNs = 0, noiseNs = 0, surfNs = 0, carvNs = 0;
#endif
	// populate() still reads hellRNG; seed it like the 1.5.2 path does.
	const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(i)) * 0x4f9939f508ULL
	                            + static_cast<ulong_t>(static_cast<long_t>(j)) * 0x1ef1565bd5ULL;
	hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));

	// A neighbour's decoration may already have built (and written into) this
	// chunk's terrain: take it from the cache instead of generating it again.
	ModernTerrainCache::Entry cached;
	const bool fromCache = modernCache->take(i, j, cached);
	std::vector<std::uint8_t> palette;
	std::uint8_t biomes[256];
	if (fromCache)
	{
		palette.swap(cached.blocks);
		std::memcpy(biomes, cached.biomes, sizeof biomes);
	}
	else
	{
		palette.resize(32768);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		// Run bit-identical ChunkTask locally to record per-phase timings on Xbox.
		Nether1165::Generator::ChunkTask timedTask;
		modernGenerator->beginChunk(timedTask, i, j, palette.data(), biomes, true);
		while (!timedTask.isDone())
		{
			const Nether1165::Generator::ChunkTask::Stage st = timedTask.stage;
			const long_t st0 = System::nanoTime();
			modernGenerator->advanceChunk(timedTask);
			const long_t dt = System::nanoTime() - st0;
			switch (st)
			{
			case Nether1165::Generator::ChunkTask::Stage::Biomes: biomesNs += dt; break;
			case Nether1165::Generator::ChunkTask::Stage::NoiseCols:
			case Nether1165::Generator::ChunkTask::Stage::NoiseFill: noiseNs += dt; break;
			case Nether1165::Generator::ChunkTask::Stage::Surface: surfNs += dt; break;
			case Nether1165::Generator::ChunkTask::Stage::Carvers: carvNs += dt; break;
			default: break;
			}
		}
#else
		modernGenerator->generateChunk(i, j, palette.data(), biomes);
#endif
#if XBOX_AUTOPILOT
		autotestLogNetherTerrain("sync", i, j, palette.data(), biomes);
#endif
	}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tAfterTerrain = System::nanoTime();
#endif
	int_t ids[Nether1165::PALETTE_COUNT];
	for (int_t p = 0; p < Nether1165::PALETTE_COUNT; ++p)
		ids[p] = modernBlockId(p);
	const int_t placeholder = Block::netherrack->blockID;

	std::vector<byte_t> abyte0(32768, 0);
	bool hasWideIds = false;
	for (std::size_t n = 0; n < palette.size(); ++n)
	{
		const int_t id = ids[palette[n]];
		if (id > 255)
		{
			abyte0[n] = static_cast<byte_t>(placeholder);
			hasWideIds = true;
		}
		else
			abyte0[n] = static_cast<byte_t>(id);
	}
	netherBridgeGenerator->generate(this, worldObj, i, j, abyte0.data());
	if (bastionGenerator != nullptr)
		bastionGenerator->generate(this, worldObj, i, j, abyte0.data());
	if (ruinedPortalGenerator != nullptr)
		ruinedPortalGenerator->generate(this, worldObj, i, j, abyte0.data());
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tAfterStruct = System::nanoTime();
#endif
	Chunk *chunk = new Chunk(worldObj, abyte0, i, j);
	if (hasWideIds)
	{
		for (std::size_t n = 0; n < palette.size(); ++n)
		{
			const int_t id = ids[palette[n]];
			if (id > 255)
				chunk->replaceBlockIDForPopulation(static_cast<int_t>(n >> 11), static_cast<int_t>(n & 127),
				                                   static_cast<int_t>((n >> 7) & 15), placeholder, id);
		}
	}
	for (const ModernTerrainCache::HighBlock &h : cached.high)
	{
		const int_t id = modernBlockId(h.block);
		if (id > 0)
			chunk->setBlockIDWithMetadata(h.x, h.y + Nether1165::HEIGHT, h.z, id, 0);
	}
	std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
	for (std::size_t index = 0; index < biomeArray.size() && index < 256; ++index)
		biomeArray[index] = static_cast<byte_t>(biomes[index]);
	chunk->resetRelightChecks();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t tEnd = System::nanoTime();
	noteMainThreadWork(tEnd - t0, 1, 0);
	const long_t totalUs = (tEnd - t0) / 1000LL;
	if (totalUs >= 15000LL)
	{
		MC_LOG_WARN("nether.gen",
		            "sync (%d,%d) total=%.1fms cache=%d biomes=%.1f noise=%.1f surf=%.1f carv=%.1f struct=%.1f chunk=%.1f\n",
		            i, j,
		            static_cast<double>(totalUs) / 1000.0,
		            fromCache ? 1 : 0,
		            static_cast<double>(biomesNs / 1000LL) / 1000.0,
		            static_cast<double>(noiseNs / 1000LL) / 1000.0,
		            static_cast<double>(surfNs / 1000LL) / 1000.0,
		            static_cast<double>(carvNs / 1000LL) / 1000.0,
		            static_cast<double>((tAfterStruct - tAfterTerrain) / 1000LL) / 1000.0,
		            static_cast<double>((tEnd - tAfterStruct) / 1000LL) / 1000.0);
	}
#endif
	return chunk;
}

// From erluza 997144c6: generates ancient debris on 16-bit ExtendedBlockStorage
// (blockID >= 512) with its own deterministic RNG so vanilla Nether generation
// is byte-identical when NewFeatures is OFF.
void ChunkProviderHell::generateAncientDebris(Chunk *chunk, int_t chunkX, int_t chunkZ)
{
	if (chunk == nullptr || worldObj == nullptr || Block::ancientDebris == nullptr)
		return;
	if (!NewFeatures::enabledForWorld(worldObj))
		return;

	const ulong_t seedBits =
		static_cast<ulong_t>(static_cast<long_t>(chunkX)) * UINT64_C(341873128712) +
		static_cast<ulong_t>(static_cast<long_t>(chunkZ)) * UINT64_C(132897987541) +
		static_cast<ulong_t>(worldObj->getRandomSeed()) +
		UINT64_C(0x0DEB715);
	Random random(JavaArithmetic::longFromBits(seedBits));

	const int_t largeX = random.nextInt(16);
	const int_t largeZ = random.nextInt(16);
	const int_t largeY = 8 + random.nextInt(9) + random.nextInt(9);
	scatterAncientDebrisInChunk(chunk, random, largeX, largeY, largeZ, 3);

	const int_t smallX = random.nextInt(16);
	const int_t smallZ = random.nextInt(16);
	const int_t smallY = 8 + random.nextInt(112);
	scatterAncientDebrisInChunk(chunk, random, smallX, smallY, smallZ, 2);
}

TerrainNoiseBuffer &ChunkProviderHell::generateNoiseField(TerrainNoiseBuffer &ad,
	int_t i, int_t j, int_t k, int_t l, int_t i1, int_t j1)
{
	if (ad.empty())
	{
		const std::size_t noiseCount = checkedNoiseVolumeSize(l, i1, j1);
		if (noiseCount == 0)
			throw std::length_error("Invalid Nether noise field size");
		ad.resize(noiseCount);
	}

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
			terrain_noise_real_t d3 = (field_4172_f[l1] + static_cast<terrain_noise_real_t>(256.0)) / static_cast<terrain_noise_real_t>(512.0);
			if (d3 > static_cast<terrain_noise_real_t>(1.0)) d3 = static_cast<terrain_noise_real_t>(1.0);
			terrain_noise_real_t d4 = static_cast<terrain_noise_real_t>(0.0);
			terrain_noise_real_t d5 = field_4171_g[l1] / static_cast<terrain_noise_real_t>(8000.0);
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
				terrain_noise_real_t d8 = field_4174_d[k1] / static_cast<terrain_noise_real_t>(512.0);
				terrain_noise_real_t d9 = field_4173_e[k1] / static_cast<terrain_noise_real_t>(512.0);
				terrain_noise_real_t d10 = (field_4175_c[k1] / static_cast<terrain_noise_real_t>(10.0) + static_cast<terrain_noise_real_t>(1.0)) / static_cast<terrain_noise_real_t>(2.0);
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
	return ad;
}

bool ChunkProviderHell::chunkExists(int_t i, int_t j)
{
	return true;
}

void ChunkProviderHell::populate(IChunkProvider *ichunkprovider, int_t i, int_t j)
{
	if (modernGenerator != nullptr)
	{
		populateModern(ichunkprovider, i, j);
		return;
	}
	BlockSand::fallInstantly = true;
	int_t k = JavaArithmetic::intMul(i, 16);
	int_t l = JavaArithmetic::intMul(j, 16);
	netherBridgeGenerator->generateStructuresInChunk(worldObj, hellRNG, i, j);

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

	if (Block::oreNetherQuartz != nullptr && Block::netherrack != nullptr)
	{
		WorldGenMinable quartzGen(Block::oreNetherQuartz->blockID, 13, Block::netherrack->blockID);
		for (int_t i = 0; i < 16; ++i)
		{
			int_t x = JavaArithmetic::intAdd(k, hellRNG.nextInt(16));
			int_t y = hellRNG.nextInt(108) + 10;
			int_t z = JavaArithmetic::intAdd(l, hellRNG.nextInt(16));
			quartzGen.generate(worldObj, hellRNG, x, y, z);
		}
	}

	for (int_t i = 0; i < 16; ++i)
	{
		int_t x = JavaArithmetic::intAdd(k, hellRNG.nextInt(16));
		int_t y = hellRNG.nextInt(108) + 10;
		int_t z = JavaArithmetic::intAdd(l, hellRNG.nextInt(16));
		WorldGenHellLava(Block::lavaMoving->blockID, true).generate(worldObj, hellRNG, x, y, z);
	}

	BlockSand::fallInstantly = false;
}

std::vector<SpawnListEntry> *ChunkProviderHell::getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z)
{
	if (modernGenerator != nullptr)
	{
		// from Mojang 1.16.5 NaturalSpawner.mobsAt + NoiseBasedChunkGenerator.getMobsAt:
		// MONSTER spawns use NetherFortressFeature.FORTRESS_ENEMIES on nether
		// bricks inside a fortress start's bounding box, or anywhere inside one
		// of its pieces; elsewhere the 1.16.5 biome lists. This is the only
		// source of wither skeletons in the NewFeatures Nether (see
		// EntitySkeleton::initCreature); 1.5.2 worlds keep the code below.
		static std::vector<SpawnListEntry> fortressEnemies1165 = {
			SpawnListEntry(std::type_index(typeid(EntityBlaze)), 10, 2, 3),
			SpawnListEntry(std::type_index(typeid(EntityPigZombie)), 5, 4, 4),
			SpawnListEntry(std::type_index(typeid(WitherSkeletonSpawn1165)), 8, 5, 5),
			SpawnListEntry(std::type_index(typeid(EntitySkeleton)), 2, 5, 5),
			SpawnListEntry(std::type_index(typeid(EntityMagmaCube)), 3, 4, 4)};
		if (type.getCreatureTag() == EnumCreatureTypeTag::monster_tag && netherBridgeGenerator != nullptr)
		{
			const bool onBricks = Block::netherBrick != nullptr && worldObj->getBlockId(x, y - 1, z) == Block::netherBrick->blockID &&
			                      netherBridgeGenerator->isInsideStructureStart(x, y, z);
			if (onBricks || netherBridgeGenerator->isInsideStructure(x, y, z))
				return &fortressEnemies1165;
		}
		BiomeGenBase *biome = worldObj->getBiomeGenForCoords(x, z);
		return biome == nullptr ? nullptr : biome->getSpawnableList(type);
	}
	// Java 1.6.4 ChunkProviderHell.getPossibleCreatures: the fortress list
	// inside a piece, as 1.5.2, and also on nether bricks anywhere inside a
	// fortress's overall box (func_142038_b), so blazes and wither skeletons
	// spawn on the bridges between pieces too.
	if (type.getCreatureTag() == EnumCreatureTypeTag::monster_tag && netherBridgeGenerator != nullptr)
	{
		if (netherBridgeGenerator->isInsideStructure(x, y, z))
			return netherBridgeGenerator->getSpawnList();
		if (netherBridgeGenerator->isInsideStructureColumn(x, z) && Block::netherBrick != nullptr &&
		    worldObj->getBlockId(x, y - 1, z) == Block::netherBrick->blockID)
			return netherBridgeGenerator->getSpawnList();
	}

	BiomeGenBase *biome = worldObj->getBiomeGenForCoords(x, z);
	return biome == nullptr ? nullptr : biome->getSpawnableList(type);
}

void ChunkProviderHell::saveStructureData(bool onlyIfLarge)
{
	if (netherBridgeGenerator != nullptr)
		netherBridgeGenerator->saveStructureData(onlyIfLarge);
}

void ChunkProviderHell::recreateStructures(int_t x, int_t z)
{
	if (netherBridgeGenerator != nullptr)
		netherBridgeGenerator->generate(this, worldObj, x, z, nullptr);
	if (bastionGenerator != nullptr)
		bastionGenerator->generate(this, worldObj, x, z, nullptr);
	if (ruinedPortalGenerator != nullptr)
		ruinedPortalGenerator->generate(this, worldObj, x, z, nullptr);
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
		ModernTerrain,
		ModernStructures,
		ModernBuildChunk,
		ClassicTerrain,
		ClassicReplaceAndStructures,
		ClassicBuildChunk,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	bool hasWideIds = false;
	std::uint8_t biomes[256] = {};
	std::vector<std::uint8_t> palette;
	std::vector<byte_t> abyte0;
	std::vector<ModernTerrainCache::HighBlock> high;
	Nether1165::Generator::ChunkTask chunkTask;
	Chunk *resultChunk = nullptr;

	void releaseScratch()
	{
		std::vector<std::uint8_t>().swap(palette);
		std::vector<byte_t>().swap(abyte0);
		high.clear();
		chunkTask.reset();
	}
};

struct ChunkProviderHell::IncrementalPopulateTask
{
	enum class Stage : std::uint8_t
	{
		Idle = 0,
		PrewarmNeighbors,
		Structures,
		Decorate,
		Done
	};

	bool active = false;
	Stage stage = Stage::Idle;
	int_t cx = 0;
	int_t cz = 0;
	int_t neighborIdx = 0;
	bool prewarmActive = false;
	int_t prewarmX = 0;
	int_t prewarmZ = 0;
	std::uint8_t prewarmBiomes[256] = {};
	std::vector<std::uint8_t> prewarmBlocks;
	Nether1165::Generator::ChunkTask prewarmTask;
	Nether1165::Decorator::Task decTask;

	void releaseScratch()
	{
		prewarmActive = false;
		std::vector<std::uint8_t>().swap(prewarmBlocks);
		prewarmTask.reset();
		decTask.reset();
	}
};

void ChunkProviderHell::beginGenerationTask(int_t i, int_t j)
{
	cancelGenerationTask();
	if (genTask == nullptr)
		genTask = new IncrementalGenerationTask();

	genTask->active = true;
	genTask->cx = i;
	genTask->cz = j;
	genTask->hasWideIds = false;
	genTask->resultChunk = nullptr;
	genTask->high.clear();

	if (modernGenerator != nullptr)
	{
		ModernTerrainCache::Entry cached;
		if (modernCache->take(i, j, cached))
		{
			genTask->palette.swap(cached.blocks);
			std::memcpy(genTask->biomes, cached.biomes, sizeof genTask->biomes);
			genTask->high.swap(cached.high);
			genTask->stage = IncrementalGenerationTask::Stage::ModernStructures;
		}
		else
		{
			genTask->palette.resize(32768);
			modernGenerator->beginChunk(genTask->chunkTask, i, j, genTask->palette.data(), genTask->biomes, true);
			genTask->stage = IncrementalGenerationTask::Stage::ModernTerrain;
		}
	}
	else
	{
		genTask->stage = IncrementalGenerationTask::Stage::ClassicTerrain;
	}
}

bool ChunkProviderHell::advanceGenerationTask()
{
	if (genTask == nullptr || !genTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(genTask->stage);
#endif
	bool finished = false;
	switch (genTask->stage)
	{
	case IncrementalGenerationTask::Stage::ModernTerrain:
		if (modernGenerator->advanceChunk(genTask->chunkTask))
		{
#if XBOX_AUTOPILOT
			autotestLogNetherTerrain("slice", genTask->cx, genTask->cz, genTask->palette.data(), genTask->biomes);
#endif
			genTask->stage = IncrementalGenerationTask::Stage::ModernStructures;
		}
		break;

	case IncrementalGenerationTask::Stage::ModernStructures:
	{
		// While this task ran over several frames, a neighbour's decoration may
		// have built this chunk into modernCache and written into it (a basalt
		// column or fungus crossing the border). The cached copy is the same
		// terrain plus those writes: take it, or they are lost and the decoration
		// is cut at the chunk edge. The synchronous path checks the cache too.
		{
			ModernTerrainCache::Entry cached;
			if (modernCache != nullptr && modernCache->take(genTask->cx, genTask->cz, cached))
			{
				genTask->palette.swap(cached.blocks);
				std::memcpy(genTask->biomes, cached.biomes, sizeof genTask->biomes);
				genTask->high.swap(cached.high);
			}
		}
		const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(genTask->cx)) * 0x4f9939f508ULL
		                            + static_cast<ulong_t>(static_cast<long_t>(genTask->cz)) * 0x1ef1565bd5ULL;
		hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));

		int_t ids[Nether1165::PALETTE_COUNT];
		for (int_t p = 0; p < Nether1165::PALETTE_COUNT; ++p)
			ids[p] = modernBlockId(p);
		const int_t placeholder = Block::netherrack->blockID;

		genTask->abyte0.assign(32768, 0);
		genTask->hasWideIds = false;
		for (std::size_t n = 0; n < genTask->palette.size(); ++n)
		{
			const int_t id = ids[genTask->palette[n]];
			if (id > 255)
			{
				genTask->abyte0[n] = static_cast<byte_t>(placeholder);
				genTask->hasWideIds = true;
			}
			else
			{
				genTask->abyte0[n] = static_cast<byte_t>(id);
			}
		}
		netherBridgeGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		if (bastionGenerator != nullptr)
			bastionGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		if (ruinedPortalGenerator != nullptr)
			ruinedPortalGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		genTask->stage = IncrementalGenerationTask::Stage::ModernBuildChunk;
		break;
	}

	case IncrementalGenerationTask::Stage::ModernBuildChunk:
	{
		Chunk *chunk = new Chunk(worldObj, genTask->abyte0, genTask->cx, genTask->cz);
		if (genTask->hasWideIds)
		{
			int_t ids[Nether1165::PALETTE_COUNT];
			for (int_t p = 0; p < Nether1165::PALETTE_COUNT; ++p)
				ids[p] = modernBlockId(p);
			const int_t placeholder = Block::netherrack->blockID;
			for (std::size_t n = 0; n < genTask->palette.size(); ++n)
			{
				const int_t id = ids[genTask->palette[n]];
				if (id > 255)
					chunk->replaceBlockIDForPopulation(static_cast<int_t>(n >> 11), static_cast<int_t>(n & 127),
					                                   static_cast<int_t>((n >> 7) & 15), placeholder, id);
			}
		}
		for (const ModernTerrainCache::HighBlock &h : genTask->high)
		{
			const int_t id = modernBlockId(h.block);
			if (id > 0)
				chunk->setBlockIDWithMetadata(h.x, h.y + Nether1165::HEIGHT, h.z, id, 0);
		}
		std::vector<byte_t> &biomeArray = chunk->getBiomeArray();
		for (std::size_t index = 0; index < biomeArray.size() && index < 256; ++index)
			biomeArray[index] = static_cast<byte_t>(genTask->biomes[index]);
		chunk->resetRelightChecks();
		genTask->resultChunk = chunk;
		genTask->releaseScratch();
		genTask->stage = IncrementalGenerationTask::Stage::Done;
		finished = true;
		break;
	}

	case IncrementalGenerationTask::Stage::ClassicTerrain:
	{
		const ulong_t chunkSeedBits = static_cast<ulong_t>(static_cast<long_t>(genTask->cx)) * 0x4f9939f508ULL
		                            + static_cast<ulong_t>(static_cast<long_t>(genTask->cz)) * 0x1ef1565bd5ULL;
		hellRNG.setSeed(JavaArithmetic::longFromBits(chunkSeedBits));
		genTask->abyte0.assign(32768, 0);
		generateHellTerrain(genTask->cx, genTask->cz, genTask->abyte0.data());
		genTask->stage = IncrementalGenerationTask::Stage::ClassicReplaceAndStructures;
		break;
	}

	case IncrementalGenerationTask::Stage::ClassicReplaceAndStructures:
	{
		replaceHellBlocks(genTask->cx, genTask->cz, genTask->abyte0.data());
		caveGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		netherBridgeGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		if (bastionGenerator != nullptr)
			bastionGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		if (ruinedPortalGenerator != nullptr)
			ruinedPortalGenerator->generate(this, worldObj, genTask->cx, genTask->cz, genTask->abyte0.data());
		genTask->stage = IncrementalGenerationTask::Stage::ClassicBuildChunk;
		break;
	}

	case IncrementalGenerationTask::Stage::ClassicBuildChunk:
	{
		Chunk *chunk = new Chunk(worldObj, genTask->abyte0, genTask->cx, genTask->cz);
		generateAncientDebris(chunk, genTask->cx, genTask->cz);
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
	if (modernGenerator == nullptr || modernDecorator == nullptr || modernCache == nullptr)
		return;
	if (popTask == nullptr)
		popTask = new IncrementalPopulateTask();

	popTask->active = true;
	popTask->cx = i;
	popTask->cz = j;
	popTask->neighborIdx = 0;
	popTask->prewarmActive = false;
	popTask->stage = IncrementalPopulateTask::Stage::PrewarmNeighbors;
}

bool ChunkProviderHell::advancePopulateTask(IChunkProvider *ichunkprovider)
{
	if (popTask == nullptr || !popTask->active)
		return true;

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t sliceT0 = System::nanoTime();
	const int_t stageTag = static_cast<int_t>(popTask->stage);
#endif
	bool finished = false;
	switch (popTask->stage)
	{
	case IncrementalPopulateTask::Stage::PrewarmNeighbors:
	{
		// Prewarm any missing chunks in the 3x3 decoration footprint into modernCache
		// incrementally so ModernDecorationLevel::select() never triggers synchronous
		// generateChunk() misses during decoration (which caused 500-1000 ms spikes).
		if (!popTask->prewarmActive)
		{
			while (popTask->neighborIdx < 9)
			{
				const int_t dx = (popTask->neighborIdx % 3) - 1;
				const int_t dz = (popTask->neighborIdx / 3) - 1;
				const int_t nx = JavaArithmetic::intAdd(popTask->cx, dx);
				const int_t nz = JavaArithmetic::intAdd(popTask->cz, dz);
				Chunk *existing = (ichunkprovider != nullptr && ichunkprovider->chunkExists(nx, nz))
					? ichunkprovider->getChunkIfExists(nx, nz) : nullptr;
				const bool loaded = existing != nullptr && !existing->isEmptyChunk();
				if (!loaded && modernCache->find(nx, nz) == nullptr)
				{
					popTask->prewarmX = nx;
					popTask->prewarmZ = nz;
					popTask->prewarmBlocks.resize(32768);
					modernGenerator->beginChunk(popTask->prewarmTask, nx, nz,
					                            popTask->prewarmBlocks.data(), popTask->prewarmBiomes, true);
					popTask->prewarmActive = true;
					break;
				}
				++popTask->neighborIdx;
			}
			if (!popTask->prewarmActive)
			{
				std::vector<std::uint8_t>().swap(popTask->prewarmBlocks);
				popTask->prewarmTask.reset();
				popTask->stage = IncrementalPopulateTask::Stage::Structures;
				break;
			}
		}
		if (modernGenerator->advanceChunk(popTask->prewarmTask))
		{
#if XBOX_AUTOPILOT
			autotestLogNetherTerrain("prewarm", popTask->prewarmX, popTask->prewarmZ,
			                         popTask->prewarmBlocks.data(), popTask->prewarmBiomes);
#endif
			Chunk *existing = (ichunkprovider != nullptr && ichunkprovider->chunkExists(popTask->prewarmX, popTask->prewarmZ))
				? ichunkprovider->getChunkIfExists(popTask->prewarmX, popTask->prewarmZ) : nullptr;
			if (existing == nullptr || existing->isEmptyChunk())
				modernCache->insertPrewarmed(popTask->prewarmX, popTask->prewarmZ,
				                             popTask->prewarmBlocks, popTask->prewarmBiomes);
			popTask->prewarmActive = false;
			++popTask->neighborIdx;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Structures:
	{
		const bool prevFall = BlockSand::fallInstantly;
		BlockSand::fallInstantly = true;
		netherBridgeGenerator->generateStructuresInChunk(worldObj, hellRNG, popTask->cx, popTask->cz);
		if (bastionGenerator != nullptr)
			bastionGenerator->generateStructuresInChunk(worldObj, hellRNG, popTask->cx, popTask->cz);
		if (ruinedPortalGenerator != nullptr)
			ruinedPortalGenerator->generateStructuresInChunk(worldObj, hellRNG, popTask->cx, popTask->cz);
		BlockSand::fallInstantly = prevFall;

		modernDecorator->beginDecorate(popTask->decTask, popTask->cx, popTask->cz);
		if (popTask->decTask.isDone())
		{
			popTask->releaseScratch();
			popTask->active = false;
			popTask->stage = IncrementalPopulateTask::Stage::Done;
			finished = true;
		}
		else
		{
			popTask->stage = IncrementalPopulateTask::Stage::Decorate;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Decorate:
	{
		const bool prevFall = BlockSand::fallInstantly;
		BlockSand::fallInstantly = true;
		// Fresh ModernDecorationLevel per slice so no Chunk* or cache Entry* can go stale across frames.
		ModernDecorationLevel level(worldObj, ichunkprovider, *modernGenerator, *modernCache);
		const bool done = modernDecorator->advanceDecorate(popTask->decTask, level);
		BlockSand::fallInstantly = prevFall;
		if (done)
		{
			popTask->releaseScratch();
			popTask->active = false;
			popTask->stage = IncrementalPopulateTask::Stage::Done;
			finished = true;
		}
		break;
	}

	case IncrementalPopulateTask::Stage::Done:
	default:
		popTask->active = false;
		finished = true;
		break;
	}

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
	popTask->releaseScratch();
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
