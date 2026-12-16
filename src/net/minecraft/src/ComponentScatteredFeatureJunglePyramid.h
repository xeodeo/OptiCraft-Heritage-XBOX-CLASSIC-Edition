#pragma once

#include "ComponentScatteredFeature.h"
#include "StructureScatteredFeatureStones.h"

// net.minecraft.src.ComponentScatteredFeatureJunglePyramid
class ComponentScatteredFeatureJunglePyramid : public ComponentScatteredFeature
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	ComponentScatteredFeatureJunglePyramid(Random &random, int_t x, int_t z);
	~ComponentScatteredFeatureJunglePyramid() override = default;

	bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

private:
	bool placedMainChest;
	bool placedHiddenChest;
	bool placedTrap1;
	bool placedTrap2;

	static StructureScatteredFeatureStones junglePyramidsRandomScatteredStones;
};
