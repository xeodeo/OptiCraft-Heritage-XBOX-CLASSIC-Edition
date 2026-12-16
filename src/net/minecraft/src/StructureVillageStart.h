#pragma once

#include "StructureStart.h"

class Random;
class World;

// net.minecraft.src.StructureVillageStart
class StructureVillageStart : public StructureStart
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	StructureVillageStart(World *world, Random &random,
	                      int_t chunkX, int_t chunkZ, int_t terrainType);
	bool isSizeableStructure() const override;

private:
	bool hasMoreThanTwoComponents;
};
