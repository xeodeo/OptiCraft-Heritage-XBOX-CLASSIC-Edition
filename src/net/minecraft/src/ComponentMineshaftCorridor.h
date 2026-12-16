#pragma once

#include <memory>
#include <vector>

#include "StructureComponent.h"

class Random;
class StructureBoundingBox;

// net.minecraft.src.ComponentMineshaftCorridor
class ComponentMineshaftCorridor : public StructureComponent
{
	// Reads and writes the Java 1.6.4 structure NBT (data/<Structure>.dat).
	friend class MapGenStructureIO;
public:
	ComponentMineshaftCorridor(int_t componentType, Random &random,
	                           std::unique_ptr<StructureBoundingBox> bounds,
	                           int_t direction);

	static std::unique_ptr<StructureBoundingBox> findValidPlacement(
		const std::vector<StructureComponent *> &components, Random &random,
		int_t x, int_t y, int_t z, int_t direction);

	void buildComponent(StructureComponent *parent,
	                    std::vector<StructureComponent *> &components,
	                    Random &random) override;
	bool addComponentParts(World *world, Random &random,
	                       const StructureBoundingBox &chunkBounds) override;

protected:
	// Java 1.5.2 ComponentMineshaftCorridor.java:147 - mineshaft corridors spawn EntityMinecartChest on rail instead of a chest block.
	bool generateStructureChestContents(World *world, const StructureBoundingBox &chunkBounds, Random &random,
	                                    int_t x, int_t y, int_t z,
	                                    const WeightedRandomChestContent *loot, std::size_t lootCount,
	                                    int_t rolls) const override;

private:
	bool hasRails;
	bool hasSpiders;
	bool spawnerPlaced = false;
	int_t sectionCount = 0;
};
