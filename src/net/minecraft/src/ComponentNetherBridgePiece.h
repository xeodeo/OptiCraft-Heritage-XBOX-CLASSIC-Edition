#pragma once

#include <vector>

#include "StructureComponent.h"

class ComponentNetherBridgeStartPiece;
class Random;
class StructureNetherBridgePieceWeight;

// net.minecraft.src.ComponentNetherBridgePiece
class ComponentNetherBridgePiece : public StructureComponent
{
public:
	explicit ComponentNetherBridgePiece(int_t componentType);

protected:
	StructureComponent *getNextComponentNormal(ComponentNetherBridgeStartPiece *start,
	                                           std::vector<StructureComponent *> &components,
	                                           Random &random, int_t xOffset, int_t yOffset,
	                                           bool secondary);
	StructureComponent *getNextComponentX(ComponentNetherBridgeStartPiece *start,
	                                      std::vector<StructureComponent *> &components,
	                                      Random &random, int_t yOffset, int_t zOffset,
	                                      bool secondary);
	StructureComponent *getNextComponentZ(ComponentNetherBridgeStartPiece *start,
	                                      std::vector<StructureComponent *> &components,
	                                      Random &random, int_t yOffset, int_t xOffset,
	                                      bool secondary);

	static bool isAboveGround(const StructureBoundingBox *bounds);
	// Java 1.6.4 ComponentNetherBridgePiece.field_111019_a: the loot of the
	// corridor chests fortresses gained in 1.6 (with saddles and horse armour).
	static const std::vector<WeightedRandomChestContent> &fortressChestLoot();
	// Java 1.6.4 ComponentNetherBridgeCorridor/Corridor2: one shared body for the
	// chest both side corridors may hold; x/z are the piece-local chest cell.
	void placeFortressChest(World *world, Random &random, const StructureBoundingBox &chunkBounds,
	                        bool &hasChest, int_t x, int_t z) const;

private:
	static int_t getTotalWeight(const std::vector<StructureNetherBridgePieceWeight *> &weights);
	ComponentNetherBridgePiece *getNextWeightedComponent(
		ComponentNetherBridgeStartPiece *start,
		std::vector<StructureNetherBridgePieceWeight *> &weights,
		std::vector<StructureComponent *> &components,
		Random &random, int_t x, int_t y, int_t z, int_t direction, int_t depth);
	StructureComponent *getNextComponent(ComponentNetherBridgeStartPiece *start,
	                                     std::vector<StructureComponent *> &components,
	                                     Random &random, int_t x, int_t y, int_t z,
	                                     int_t direction, int_t depth, bool secondary);
};
