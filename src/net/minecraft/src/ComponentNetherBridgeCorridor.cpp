#include "ComponentNetherBridgeCorridor.h"

#include <memory>
#include <vector>

#include "Block.h"
#include "ComponentNetherBridgeStartPiece.h"
#include "Item.h"
#include "NewFeatures.h"
#include "StructureBoundingBox.h"
#include "StructurePieceTreasure.h"
#include "World.h"
#include "java/Random.h"

namespace
{
// From erluza 8087fd86: fortress corridor loot (NewFeatures worlds only; 1.5.2
// fortresses have no chests).
const std::vector<StructurePieceTreasure> &netherFortressLoot()
{
	static const std::vector<StructurePieceTreasure> loot = {
		{ Item::diamond->shiftedIndex, 0, 1, 2, 5 },
		{ Item::ingotGold->shiftedIndex, 0, 1, 4, 10 },
		{ Item::ingotIron->shiftedIndex, 0, 1, 5, 12 },
		{ Item::bread->shiftedIndex, 0, 1, 3, 12 },
		{ Item::coal->shiftedIndex, 0, 2, 6, 10 },
		{ Item::arrow->shiftedIndex, 0, 4, 12, 8 },
		{ Item::saddle->shiftedIndex, 0, 1, 1, 3 },
		{ Block::obsidian->blockID, 0, 2, 5, 6 },
		{ Block::netherBrick->blockID, 0, 2, 6, 8 },
	};
	return loot;
}
}

ComponentNetherBridgeCorridor::ComponentNetherBridgeCorridor(
	int_t type, Random &, const StructureBoundingBox &bounds, int_t direction)
	: ComponentNetherBridgePiece(type)
{
	coordBaseMode = direction;
	boundingBox = std::make_unique<StructureBoundingBox>(bounds);
}

void ComponentNetherBridgeCorridor::buildComponent(
	StructureComponent *parent, std::vector<StructureComponent *> &components, Random &random)
{
	getNextComponentX(static_cast<ComponentNetherBridgeStartPiece *>(parent), components, random, 0, 1, true);
}

ComponentNetherBridgeCorridor *ComponentNetherBridgeCorridor::createValidComponent(
	std::vector<StructureComponent *> &components, Random &random,
	int_t x, int_t y, int_t z, int_t direction, int_t depth)
{
	const StructureBoundingBox bounds = StructureBoundingBox::getComponentToAddBoundingBox(
		x, y, z, -1, 0, 0, 5, 7, 5, direction);
	return isAboveGround(&bounds) && StructureComponent::findIntersecting(components, bounds) == nullptr
		? new ComponentNetherBridgeCorridor(depth, random, bounds, direction)
		: nullptr;
}

bool ComponentNetherBridgeCorridor::addComponentParts(
	World *world, Random &random, const StructureBoundingBox &b)
{
	const int_t brick = Block::netherBrick->blockID;
	const int_t fence = Block::netherFence->blockID;
	fillWithBlocks(world, b, 0, 0, 0, 4, 1, 4, brick, brick, false);
	fillWithBlocks(world, b, 0, 2, 0, 4, 5, 4, 0, 0, false);
	fillWithBlocks(world, b, 4, 2, 0, 4, 5, 4, brick, brick, false);
	fillWithBlocks(world, b, 4, 3, 1, 4, 4, 1, fence, fence, false);
	fillWithBlocks(world, b, 4, 3, 3, 4, 4, 3, fence, fence, false);
	fillWithBlocks(world, b, 0, 2, 0, 0, 5, 0, brick, brick, false);
	fillWithBlocks(world, b, 0, 2, 4, 3, 5, 4, brick, brick, false);
	fillWithBlocks(world, b, 1, 3, 4, 1, 4, 4, fence, brick, false);
	fillWithBlocks(world, b, 3, 3, 4, 3, 4, 4, fence, brick, false);
	fillWithBlocks(world, b, 0, 6, 0, 4, 6, 4, brick, brick, false);
	for (int_t x = 0; x <= 4; ++x)
		for (int_t z = 0; z <= 4; ++z)
			fillCurrentPositionBlocksDownwards(world, brick, 0, x, -1, z, b);
	// The gate comes first so worlds without NewFeatures never draw from the
	// structure RNG here and keep their fortresses byte-identical.
	if (NewFeatures::enabledForWorld(world) && random.nextInt(3) == 0)
		createTreasureChestAtCurrentPosition(world, b, random, 2, 1, 2,
			netherFortressLoot(), 3 + random.nextInt(4));
	return true;
}
