#pragma once

#include "ComponentScatteredFeature.h"

// net.minecraft.src.ComponentScatteredFeatureSwampHut
class ComponentScatteredFeatureSwampHut : public ComponentScatteredFeature
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	ComponentScatteredFeatureSwampHut(Random &random, int_t x, int_t z);
	~ComponentScatteredFeatureSwampHut() override = default;

	bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

private:
	bool hasWitch;
};
