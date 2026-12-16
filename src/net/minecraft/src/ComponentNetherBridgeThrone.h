#pragma once

#include "ComponentNetherBridgePiece.h"

// net.minecraft.src.ComponentNetherBridgeThrone
class ComponentNetherBridgeThrone : public ComponentNetherBridgePiece
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	ComponentNetherBridgeThrone(int_t componentType, Random &random,
	                           const StructureBoundingBox &bounds, int_t direction);
	void buildComponent(StructureComponent *parent, std::vector<StructureComponent *> &components,
	                    Random &random) override;
	bool addComponentParts(World *world, Random &random,
	                       const StructureBoundingBox &chunkBounds) override;
	static ComponentNetherBridgeThrone *createValidComponent(
		std::vector<StructureComponent *> &components, Random &random,
		int_t x, int_t y, int_t z, int_t direction, int_t depth);

private:
	bool hasSpawner;
};
