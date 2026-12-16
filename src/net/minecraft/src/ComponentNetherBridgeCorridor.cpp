#include "ComponentNetherBridgeCorridor.h"

#include <memory>

#include "Block.h"
#include "ComponentNetherBridgeStartPiece.h"
#include "StructureBoundingBox.h"
#include "World.h"
#include "java/Random.h"

ComponentNetherBridgeCorridor::ComponentNetherBridgeCorridor(
	int_t type, Random &random, const StructureBoundingBox &bounds, int_t direction)
	: ComponentNetherBridgePiece(type)
{
	coordBaseMode = direction;
	boundingBox = std::make_unique<StructureBoundingBox>(bounds);
	hasChest = random.nextInt(3) == 0;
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
	// Java 1.6.4: the chest goes in after the walls and before the roof.
	placeFortressChest(world, random, b, hasChest, 3, 3);
	fillWithBlocks(world, b, 0, 6, 0, 4, 6, 4, brick, brick, false);
	for (int_t x = 0; x <= 4; ++x)
		for (int_t z = 0; z <= 4; ++z)
			fillCurrentPositionBlocksDownwards(world, brick, 0, x, -1, z, b);
	return true;
}
