#pragma once

#include <vector>

#include "MapGenStructure.h"
#include "SpawnListEntry.h"

// net.minecraft.src.MapGenNetherBridge
class MapGenNetherBridge : public MapGenStructure
{
public:
	// Java 1.6.4 func_143025_a: saved to data/Fortress.dat.
	const char *getStructureName() const override { return "Fortress"; }
	MapGenNetherBridge();

	std::vector<SpawnListEntry> *getSpawnList();

protected:
	bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
	StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
	std::vector<SpawnListEntry> spawnList;
};
