#pragma once

#include "MapGenStructure.h"
#include "SpawnListEntry.h"
#include <map>
#include <string>
#include <vector>

// net.minecraft.src.MapGenScatteredFeature
class MapGenScatteredFeature : public MapGenStructure
{
public:
	// Java 1.6.4 func_143025_a: saved to data/Temple.dat.
	const char *getStructureName() const override { return "Temple"; }
	MapGenScatteredFeature();
	explicit MapGenScatteredFeature(const std::map<std::string, std::string> &options);
	~MapGenScatteredFeature() override = default;

	std::vector<SpawnListEntry> &getScatteredFeatureSpawnList();
	// Java 1.6.4 MapGenScatteredFeature.func_143030_a: the point is inside a
	// temple start whose first piece is a swamp hut.
	bool isInsideSwampHut(int_t x, int_t y, int_t z) const;

protected:
	bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
	StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
	std::vector<SpawnListEntry> scatteredFeatureSpawnList;
	int_t maxDistanceBetweenScatteredFeatures;
	int_t minDistanceBetweenScatteredFeatures;
};
