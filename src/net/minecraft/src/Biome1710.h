#pragma once

#include "java/Type.h"

// Java 1.7.10 biome registry as plain data (net/minecraft/world/biome/BiomeGenBase.java:59-229 and
// the createMutation() calls at :537-557). The GenLayer chain and the terrain noise only need ids,
// heights, temperatures and class identity, so they read this table instead of BiomeGenBase: that
// keeps them free of the engine and lets tools/gen1710 build them on the PC and compare them bit
// for bit with the jar. Values come from Biome1710Table.inc, generated from the jar itself.
namespace Biome1710
{
enum Id : int_t
{
	OCEAN = 0, PLAINS = 1, DESERT = 2, EXTREME_HILLS = 3, FOREST = 4, TAIGA = 5, SWAMPLAND = 6, RIVER = 7,
	HELL = 8, SKY = 9, FROZEN_OCEAN = 10, FROZEN_RIVER = 11, ICE_PLAINS = 12, ICE_MOUNTAINS = 13,
	MUSHROOM_ISLAND = 14, MUSHROOM_ISLAND_SHORE = 15, BEACH = 16, DESERT_HILLS = 17, FOREST_HILLS = 18,
	TAIGA_HILLS = 19, EXTREME_HILLS_EDGE = 20, JUNGLE = 21, JUNGLE_HILLS = 22, JUNGLE_EDGE = 23,
	DEEP_OCEAN = 24, STONE_BEACH = 25, COLD_BEACH = 26, BIRCH_FOREST = 27, BIRCH_FOREST_HILLS = 28,
	ROOFED_FOREST = 29, COLD_TAIGA = 30, COLD_TAIGA_HILLS = 31, MEGA_TAIGA = 32, MEGA_TAIGA_HILLS = 33,
	EXTREME_HILLS_PLUS = 34, SAVANNA = 35, SAVANNA_PLATEAU = 36, MESA = 37, MESA_PLATEAU_F = 38,
	MESA_PLATEAU = 39,
	MUTATION_OFFSET = 128
};

// BiomeGenBase$TempCategory ordinal.
enum TempCategory : int_t { TEMP_OCEAN = 0, TEMP_COLD = 1, TEMP_MEDIUM = 2, TEMP_WARM = 3 };

struct Info
{
	int_t id;
	int_t base;      // BiomeGenMutated.baseBiome id, -1 if not a BiomeGenMutated
	int_t classId;   // getBiomeClass() identity, for isEqualTo()
	const char *name;
	int_t color;
	float temperature;
	float rainfall;
	float minHeight; // BiomeGenBase.minHeight (Height.rootHeight)
	float maxHeight; // BiomeGenBase.maxHeight (Height.variation)
	int_t tempCategory;
	bool enableSnow;
	bool enableRain;
	int_t topBlock;
	int_t topMeta;
	int_t fillerBlock;
	int_t foliageColor; // Java field fillerBlockMetadata (MCP misname)
	int_t waterColor;
	const char *instanceClass;
};

// BiomeGenBase.getBiome(id): nullptr where the Java array holds null.
const Info *get(int_t id);

// The biome byte a chunk stores for a GenLayer id. BiomeGenBase.java:557 puts the Mega Spruce
// Taiga object (biomeID 160) in slot 161 too, and provideChunk writes object.biomeID, so Java
// saves 161 columns as 160.
inline int_t chunkBiomeId(int_t id) { return id == 161 ? 160 : id; }

// GenLayer.isBiomeOceanic (GenLayer.java:151-153).
inline bool isOceanic(int_t id) { return id == OCEAN || id == DEEP_OCEAN || id == FROZEN_OCEAN; }

// BiomeGenBase.isEqualTo: same object or same getBiomeClass().
bool isEqualTo(int_t a, int_t b);

// GenLayer.biomesEqualOrMesaPlateau (GenLayer.java:131-148).
bool biomesEqualOrMesaPlateau(int_t a, int_t b);

bool isJungleClass(int_t id); // getBiomeClass() == BiomeGenJungle.class
bool isMesaInstance(int_t id); // instanceof BiomeGenMesa
}
