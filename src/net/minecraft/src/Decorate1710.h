#pragma once
// Java 1.7.10 biome decoration: BiomeDecorator.genDecorations plus every biome's decorate(),
// tree choice (func_150567_a), grass choice (getRandomWorldGenForGrass) and flower choice
// (func_150572_a), keyed by the 1.7.10 biome id. The engine's BiomeGenBase objects for the
// 1.7.10 ids are stand-ins (Biome1710 holds the real numbers), so the behaviour lives here in
// one place instead of in thirty biome subclasses.
#include "java/Type.h"

class Random;
class World;

namespace Decorate1710
{
// BiomeGenBase.decorate for the biome at (blockX + 16, blockZ + 16), as ChunkProviderGenerate
// 1.7.10:332 calls it. blockX/blockZ are the chunk's block origin.
void decorate(World *world, Random &random, int_t biomeId, int_t blockX, int_t blockZ);

// BiomeGenBase.getFloatTemperature(x, y, z): colder above y 64 (BiomeGenBase.java 1.7.10:401-408).
float temperatureAt(int_t biomeId, int_t x, int_t y, int_t z);
// BiomeGenBase.plantNoise (Perlin, Random(2345)), for the swamp grass colour.
double plantNoiseAt(double x, double z);
// Builds the temperature/plant noises; BiomeGenBase::register1710Biomes calls it at start-up.
void initNoise();

// World.isBlockFreezable / canSnowAt(x, y, z, true) with the 1.7.10 height-aware temperature,
// for the snow pass at the end of populate (ChunkProviderGenerate 1.7.10:337-348).
bool isBlockFreezable(World *world, int_t x, int_t y, int_t z);
bool canSnowAt(World *world, int_t x, int_t y, int_t z);
}
