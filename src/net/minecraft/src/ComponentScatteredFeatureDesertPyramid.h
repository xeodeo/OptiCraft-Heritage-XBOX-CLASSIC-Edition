#pragma once

#include "ComponentScatteredFeature.h"

// net.minecraft.src.ComponentScatteredFeatureDesertPyramid
class ComponentScatteredFeatureDesertPyramid : public ComponentScatteredFeature
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	ComponentScatteredFeatureDesertPyramid(Random &random, int_t x, int_t z);
	~ComponentScatteredFeatureDesertPyramid() override = default;

	bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

private:
	bool chestsPlaced[4];
};
