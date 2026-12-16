#pragma once

#include "ComponentNetherBridgePiece.h"

// net.minecraft.src.ComponentNetherBridgeCorridor2
class ComponentNetherBridgeCorridor2 : public ComponentNetherBridgePiece
{
public:
	ComponentNetherBridgeCorridor2(int_t componentType, Random &random, const StructureBoundingBox &bounds, int_t direction);

	void buildComponent(StructureComponent *parent, std::vector<StructureComponent *> &components, Random &random) override;
	bool addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds) override;

	static ComponentNetherBridgeCorridor2 *createValidComponent(std::vector<StructureComponent *> &components, Random &random,
	                                      int_t x, int_t y, int_t z, int_t direction, int_t depth);

	// Java 1.6.4 field_11102x_b ("Chest" in the structure NBT): a 1 in 3 chance,
	// drawn in the constructor from the structure Random. That draw is new in
	// 1.6 and shifts the layout of every fortress built after it, so it must
	// stay even though it only decides a chest.
	bool hasChest = false;
};
