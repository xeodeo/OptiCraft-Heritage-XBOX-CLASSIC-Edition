#include "NewFeature1165Blocks.h"

#include "AxisAlignedBB.h"
#include "BlockBasePressurePlate.h"
#include "BlockFence.h"
#include "BlockHalfSlab.h"
#include "BlockLeavesBase.h"
#include "BlockPane.h"
#include "BlockSign.h"
#include "BlockWall.h"
#include "EntityLivingBase.h"
#include "IBlockAccess.h"
#include "Material.h"
#include "MathHelper.h"
#include "RenderBlocks.h"
#include "StepSound.h"
#include "World.h"

#include <algorithm>
#include <cstring>

namespace
{
Block *blockAt(IBlockAccess *access, int_t x, int_t y, int_t z)
{
    if (y < 0 || y >= 256)
        return nullptr;
    const int_t id = access->getBlockId(x, y, z);
    return id > 0 && id < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[id] : nullptr;
}

bool is(Block *block, Block *other)
{
    return block != nullptr && other != nullptr && block == other;
}

int addBox(Mojang1165Shapes::Box *out, int n, float x0, float y0, float z0, float x1, float y1, float z1)
{
    if (n < Mojang1165Shapes::MAX_BOXES)
        out[n++] = {x0, y0, z0, x1, y1, z1};
    return n;
}

// The 1.5.2 blocks without a collision box (getCollisionBoundingBoxFromPool
// returns null in the port): no-movement materials, signs, pressure plates,
// cobweb.
bool hasNoCollision152(Block *block)
{
    if (block->blockMaterial != nullptr && !block->blockMaterial->blocksMovement())
        return true;
    return dynamic_cast<BlockSign *>(block) != nullptr ||
           dynamic_cast<BlockBasePressurePlate *>(block) != nullptr ||
           is(block, Block::web);
}

bool fenceConnects152(IBlockAccess *access, BlockFence *fence, int_t x, int_t y, int_t z)
{
    return fence->canConnectFenceTo(access, x, y, z);
}

// WallBlock.makeShapes(4, 3, h, 0, h, h) with the collision heights (24).
int wallBoxes(const Mojang1165Shapes::WallState &s, Mojang1165Shapes::Box *out, int n, float post, float low, float tall)
{
    if (s.up)
        n = addBox(out, n, 4, 0, 4, 12, post, 12);
    if (s.north) n = addBox(out, n, 5, 0, 0, 11, s.north == 2 ? tall : low, 11);
    if (s.south) n = addBox(out, n, 5, 0, 5, 11, s.south == 2 ? tall : low, 16);
    if (s.west)  n = addBox(out, n, 0, 0, 5, 11, s.west == 2 ? tall : low, 11);
    if (s.east)  n = addBox(out, n, 5, 0, 5, 16, s.east == 2 ? tall : low, 11);
    return n;
}
}

namespace Mojang1165Sounds
{
StepSound *lantern()
{
    static StepSound1165 sound("block.lantern", 1.0f, 1.0f);
    return &sound;
}

StepSound *chain()
{
    static StepSound1165 sound("block.chain", 1.0f, 1.0f);
    return &sound;
}

StepSound *lodestone()
{
    static StepSound1165 sound("block.lodestone", 1.0f, 1.0f);
    return &sound;
}

StepSound *soulSoil()
{
    static StepSound1165 sound("block.soul_soil", 1.0f, 1.0f);
    return &sound;
}
}

namespace Mojang1165Shapes
{
bool isWallBlock(int_t blockId)
{
    if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE || Block::blocksList[blockId] == nullptr)
        return false;
    // BlockTags.WALLS: every *_wall, the 1.5.2 cobblestone/mossy wall included.
    return dynamic_cast<NewFeatureWall *>(Block::blocksList[blockId]) != nullptr ||
           dynamic_cast<BlockWall *>(Block::blocksList[blockId]) != nullptr;
}

int collisionBoxes(IBlockAccess *access, int_t x, int_t y, int_t z, Box *out)
{
    Block *block = blockAt(access, x, y, z);
    if (block == nullptr)
        return 0;
    const int_t meta = access->getBlockMetadata(x, y, z);

    // 1.16.5 shapes of the 1.16.5 blocks.
    if (dynamic_cast<NewFeatureWall *>(block) != nullptr)
        return wallBoxes(wallState(access, x, y, z), out, 0, 24, 24, 24);
    if (dynamic_cast<NewFeatureLantern *>(block) != nullptr)
    {
        if (meta & 1)
            return addBox(out, addBox(out, 0, 5, 1, 5, 11, 8, 11), 6, 8, 6, 10, 10, 10);
        return addBox(out, addBox(out, 0, 5, 0, 5, 11, 7, 11), 6, 7, 6, 10, 9, 10);
    }
    if (dynamic_cast<NewFeatureChain *>(block) != nullptr)
    {
        if (meta == 1) return addBox(out, 0, 0, 6.5f, 6.5f, 16, 9.5f, 9.5f);
        if (meta == 2) return addBox(out, 0, 6.5f, 6.5f, 0, 9.5f, 9.5f, 16);
        return addBox(out, 0, 6.5f, 0, 6.5f, 9.5f, 16, 9.5f);
    }

    // 1.5.2 blocks: the box the port collides with.
    if (block->isOpaqueCube())
        return addBox(out, 0, 0, 0, 0, 16, 16, 16);
    if (is(block, Block::snow))
    {
        // BlockSnow: no collision below 3 layers, else half a block.
        return (meta & 7) >= 3 ? addBox(out, 0, 0, 0, 0, 16, 8, 16) : 0;
    }
    if (hasNoCollision152(block))
        return 0;
    if (BlockFence *fence = dynamic_cast<BlockFence *>(block))
    {
        const float x0 = fenceConnects152(access, fence, x - 1, y, z) ? 0 : 6;
        const float x1 = fenceConnects152(access, fence, x + 1, y, z) ? 16 : 10;
        const float z0 = fenceConnects152(access, fence, x, y, z - 1) ? 0 : 6;
        const float z1 = fenceConnects152(access, fence, x, y, z + 1) ? 16 : 10;
        return addBox(out, 0, x0, 0, z0, x1, 24, z1);
    }
    if (BlockPane *pane = dynamic_cast<BlockPane *>(block))
    {
        // BlockPane::getCollidingBoundingBoxes.
        const bool north = pane->canThisPaneConnectToThisBlockID(access->getBlockId(x, y, z - 1));
        const bool south = pane->canThisPaneConnectToThisBlockID(access->getBlockId(x, y, z + 1));
        const bool west = pane->canThisPaneConnectToThisBlockID(access->getBlockId(x - 1, y, z));
        const bool east = pane->canThisPaneConnectToThisBlockID(access->getBlockId(x + 1, y, z));
        int n = 0;
        if ((!west || !east) && (west || east || north || south))
        {
            if (west && !east) n = addBox(out, n, 0, 0, 7, 8, 16, 9);
            else if (!west && east) n = addBox(out, n, 8, 0, 7, 16, 16, 9);
        }
        else
            n = addBox(out, n, 0, 0, 7, 16, 16, 9);
        if ((!north || !south) && (west || east || north || south))
        {
            if (north && !south) n = addBox(out, n, 7, 0, 0, 9, 16, 8);
            else if (!north && south) n = addBox(out, n, 7, 0, 8, 9, 16, 16);
        }
        else
            n = addBox(out, n, 7, 0, 0, 9, 16, 16);
        return n;
    }
    if (block->getRenderType() == 21)
    {
        // BlockFenceGate: open gates do not collide.
        if (meta & 4)
            return 0;
        return (meta & 3) == 2 || (meta & 3) == 0 ? addBox(out, 0, 0, 0, 6, 16, 24, 10)
                                                    : addBox(out, 0, 6, 0, 0, 10, 24, 16);
    }
    if (block->getRenderType() == 10)
    {
        // BlockStairs::getCollidingBoundingBoxes (the port's stairs are straight).
        const bool top = (meta & 4) != 0;
        const float ly0 = top ? 8 : 0, ly1 = top ? 16 : 8, uy0 = top ? 0 : 8, uy1 = top ? 8 : 16;
        int n = addBox(out, 0, 0, ly0, 0, 16, ly1, 16);
        switch (meta & 3)
        {
        case 0: n = addBox(out, n, 8, uy0, 0, 16, uy1, 16); break;
        case 1: n = addBox(out, n, 0, uy0, 0, 8, uy1, 16); break;
        case 2: n = addBox(out, n, 0, uy0, 8, 16, uy1, 16); break;
        default: n = addBox(out, n, 0, uy0, 0, 16, uy1, 8); break;
        }
        return n;
    }
    if (block->getRenderType() == 32)
    {
        // 1.5.2 BlockWall: its bounds, 1.5 blocks high.
        block->setBlockBoundsBasedOnState(access, x, y, z);
        return addBox(out, 0, (float)block->minX * 16, 0, (float)block->minZ * 16,
                      (float)block->maxX * 16, 24, (float)block->maxZ * 16);
    }
    block->setBlockBoundsBasedOnState(access, x, y, z);
    return addBox(out, 0, (float)block->minX * 16, (float)block->minY * 16, (float)block->minZ * 16,
                  (float)block->maxX * 16, (float)block->maxY * 16, (float)block->maxZ * 16);
}

int supportBoxes(IBlockAccess *access, int_t x, int_t y, int_t z, Box *out)
{
    Block *block = blockAt(access, x, y, z);
    if (block == nullptr)
        return 0;
    // LeavesBlock.getBlockSupportShape = Shapes.empty().
    if (dynamic_cast<BlockLeavesBase *>(block) != nullptr || block->blockMaterial == Material::leaves)
        return 0;
    // SoulSandBlock.getBlockSupportShape = Shapes.block().
    if (is(block, Block::slowSand))
        return addBox(out, 0, 0, 0, 0, 16, 16, 16);
    // SnowLayerBlock.getBlockSupportShape = SHAPE_BY_LAYER[layers] (layers * 2).
    if (is(block, Block::snow))
        return addBox(out, 0, 0, 0, 0, 16, (float)(((access->getBlockMetadata(x, y, z) & 7) + 1) * 2), 16);
    return collisionBoxes(access, x, y, z, out);
}

bool faceCovers(const Box *boxes, int count, int dir, float a0, float b0, float a1, float b1)
{
    // VoxelShape.getFaceShape slices just inside the face (1e-7 / 0.9999999),
    // so a box counts if it spans that plane. The rectangles here all lie on
    // the 1/4 grid, so testing the centre of every 1/4 cell is exact.
    const float step = 0.25f;
    for (float a = a0 + step * 0.5f; a < a1; a += step)
    {
        for (float b = b0 + step * 0.5f; b < b1; b += step)
        {
            bool inside = false;
            for (int i = 0; i < count && !inside; ++i)
            {
                const Box &s = boxes[i];
                float p0, p1, q0, q1, c0, c1, plane;
                if (dir <= 1) { p0 = s.x0; p1 = s.x1; q0 = s.z0; q1 = s.z1; c0 = s.y0; c1 = s.y1; }
                else if (dir <= 3) { p0 = s.x0; p1 = s.x1; q0 = s.y0; q1 = s.y1; c0 = s.z0; c1 = s.z1; }
                else { p0 = s.z0; p1 = s.z1; q0 = s.y0; q1 = s.y1; c0 = s.x0; c1 = s.x1; }
                plane = (dir & 1) ? 15.999998f : 0.0000016f;
                if (c0 <= plane && plane < c1 && a > p0 && a < p1 && b > q0 && b < q1)
                    inside = true;
            }
            if (!inside)
                return false;
        }
    }
    return true;
}

bool isFaceSturdy(IBlockAccess *access, int_t x, int_t y, int_t z, int dir)
{
    Box boxes[MAX_BOXES];
    const int n = supportBoxes(access, x, y, z, boxes);
    return n > 0 && faceCovers(boxes, n, dir, 0, 0, 16, 16);
}

bool canSupportCenter(IBlockAccess *access, int_t x, int_t y, int_t z, int dir)
{
    // BlockTags.UNSTABLE_BOTTOM_CENTER = fence gates.
    Block *block = blockAt(access, x, y, z);
    if (dir == 0 && block != nullptr && block->getRenderType() == 21)
        return false;
    Box boxes[MAX_BOXES];
    const int n = supportBoxes(access, x, y, z, boxes);
    // SupportType.CENTER: Block.box(7, 0, 7, 9, 10, 9) seen on the face plane.
    if (dir <= 1)
        return n > 0 && faceCovers(boxes, n, dir, 7, 7, 9, 9);
    return n > 0 && faceCovers(boxes, n, dir, 7, 0, 9, 10);
}

namespace
{
// Block.isExceptionForConnection: leaves, barrier, carved pumpkin, jack o'lantern,
// melon, pumpkin, shulker boxes.
bool isExceptionForConnection(Block *block)
{
    return dynamic_cast<BlockLeavesBase *>(block) != nullptr || block->blockMaterial == Material::leaves ||
           is(block, Block::pumpkin) || is(block, Block::pumpkinLantern) || is(block, Block::melon);
}

// WallBlock.connectsTo(state, sturdy, direction); dir is the neighbour's face
// toward the wall.
bool connectsTo(IBlockAccess *access, int_t x, int_t y, int_t z, int dir)
{
    Block *block = blockAt(access, x, y, z);
    if (block == nullptr)
        return false;
    if (isWallBlock(block->blockID))
        return true;
    // IronBarsBlock: iron bars and glass panes.
    if (dynamic_cast<BlockPane *>(block) != nullptr)
        return true;
    if (block->getRenderType() == 21)
    {
        // FenceGateBlock.connectsToDirection: FACING axis == dir.getClockWise() axis.
        // 1.5.2 gate direction 0/2 (south/north) lies along x.
        const int_t facing = access->getBlockMetadata(x, y, z) & 3;
        const bool facingAlongZ = facing == 0 || facing == 2;
        const bool dirAlongZ = dir == 2 || dir == 3;
        // clockwise of a z direction lies on x and vice versa.
        if (facingAlongZ != dirAlongZ)
            return true;
    }
    return !isExceptionForConnection(block) && isFaceSturdy(access, x, y, z, dir);
}

bool isWallPostOverride(Block *block)
{
    // BlockTags.WALL_POST_OVERRIDE: torches, soul torch, redstone torches,
    // tripwire, signs, banners, pressure plates.
    return is(block, Block::torchWood) || is(block, Block::soulTorch) ||
           is(block, Block::torchRedstoneIdle) || is(block, Block::torchRedstoneActive) ||
           is(block, Block::tripWire) || dynamic_cast<BlockSign *>(block) != nullptr ||
           dynamic_cast<BlockBasePressurePlate *>(block) != nullptr;
}

unsigned char sideState(bool connected, const Box *above, int count, float a0, float b0, float a1, float b1)
{
    if (!connected)
        return 0;
    return faceCovers(above, count, 0, a0, b0, a1, b1) ? 2 : 1;
}
}

WallState wallState(IBlockAccess *access, int_t x, int_t y, int_t z)
{
    WallState s{};
    const bool north = connectsTo(access, x, y, z - 1, 3);
    const bool east = connectsTo(access, x + 1, y, z, 4);
    const bool south = connectsTo(access, x, y, z + 1, 2);
    const bool west = connectsTo(access, x - 1, y, z, 5);

    // WallBlock.updateShape: the above block's collision shape, DOWN face. A
    // wall above is evaluated once and reused for shouldRaisePost, so a tall
    // stack of walls costs one pass per block, not two.
    Block *aboveBlock = blockAt(access, x, y + 1, z);
    Box above[MAX_BOXES];
    int count;
    bool aboveWallUp = false;
    if (aboveBlock != nullptr && dynamic_cast<NewFeatureWall *>(aboveBlock) != nullptr)
    {
        const WallState aboveState = wallState(access, x, y + 1, z);
        aboveWallUp = aboveState.up;
        count = wallBoxes(aboveState, above, 0, 24, 24, 24);
    }
    else
    {
        count = collisionBoxes(access, x, y + 1, z, above);
        if (BlockWall *oldWall = aboveBlock != nullptr ? dynamic_cast<BlockWall *>(aboveBlock) : nullptr)
        {
            // A 1.5.2 wall draws its post unless it is a straight run under
            // air (RenderBlocks::renderBlockWall).
            const bool w = oldWall->canConnectWallTo(access, x - 1, y + 1, z);
            const bool e = oldWall->canConnectWallTo(access, x + 1, y + 1, z);
            const bool n = oldWall->canConnectWallTo(access, x, y + 1, z - 1);
            const bool so = oldWall->canConnectWallTo(access, x, y + 1, z + 1);
            const bool straight = (n && so && !w && !e) || (!n && !so && w && e);
            aboveWallUp = !(straight && access->isAirBlock(x, y + 2, z));
        }
    }
    s.north = sideState(north, above, count, 7, 0, 9, 9);   // NORTH_TEST
    s.east = sideState(east, above, count, 7, 7, 16, 9);    // EAST_TEST
    s.south = sideState(south, above, count, 7, 7, 9, 16);  // SOUTH_TEST
    s.west = sideState(west, above, count, 0, 7, 9, 9);     // WEST_TEST

    // WallBlock.shouldRaisePost.
    if (aboveWallUp)
    {
        s.up = true;
        return s;
    }
    const bool noN = s.north == 0, noS = s.south == 0, noE = s.east == 0, noW = s.west == 0;
    if ((noN && noS && noW && noE) || noN != noS || noW != noE)
    {
        s.up = true;
        return s;
    }
    if ((s.north == 2 && s.south == 2) || (s.east == 2 && s.west == 2))
    {
        s.up = false;
        return s;
    }
    s.up = (aboveBlock != nullptr && isWallPostOverride(aboveBlock)) ||
           faceCovers(above, count, 0, 7, 7, 9, 9); // POST_TEST
    return s;
}
}

// ---------------------------------------------------------------------------
// Lantern
// ---------------------------------------------------------------------------

namespace
{
// models/block/template_lantern.json and template_hanging_lantern.json.
const ModelElement1165 kLantern[4] = {
    {{5, 0, 5}, {11, 7, 11}, false, true, {true, true, true, true, true, true},
     {{0, 9, 6, 15}, {0, 9, 6, 15}, {0, 2, 6, 9}, {0, 2, 6, 9}, {0, 2, 6, 9}, {0, 2, 6, 9}}},
    {{6, 7, 6}, {10, 9, 10}, false, true, {false, true, true, true, true, true},
     {{0, 0, 0, 0}, {1, 10, 5, 14}, {1, 0, 5, 2}, {1, 0, 5, 2}, {1, 0, 5, 2}, {1, 0, 5, 2}}},
    {{6.5f, 9, 8}, {9.5f, 11, 8}, true, false, {false, false, true, true, false, false},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {11, 1, 14, 3}, {11, 1, 14, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}}},
    {{8, 9, 6.5f}, {8, 11, 9.5f}, true, false, {false, false, false, false, true, true},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {11, 10, 14, 12}, {11, 10, 14, 12}}},
};
const ModelElement1165 kLanternHanging[4] = {
    {{5, 1, 5}, {11, 8, 11}, false, true, {true, true, true, true, true, true},
     {{0, 9, 6, 15}, {0, 9, 6, 15}, {0, 2, 6, 9}, {0, 2, 6, 9}, {0, 2, 6, 9}, {0, 2, 6, 9}}},
    {{6, 8, 6}, {10, 10, 10}, false, true, {true, true, true, true, true, true},
     {{1, 10, 5, 14}, {1, 10, 5, 14}, {1, 0, 5, 2}, {1, 0, 5, 2}, {1, 0, 5, 2}, {1, 0, 5, 2}}},
    {{6.5f, 11, 8}, {9.5f, 15, 8}, true, false, {false, false, true, true, false, false},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {11, 1, 14, 5}, {11, 1, 14, 5}, {0, 0, 0, 0}, {0, 0, 0, 0}}},
    {{8, 10, 6.5f}, {8, 16, 9.5f}, true, false, {false, false, false, false, true, true},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {11, 6, 14, 12}, {11, 6, 14, 12}}},
};
// models/block/chain.json (axis=y; the x/z variants rotate it, see RenderBlocks).
const ModelElement1165 kChain[2] = {
    {{6.5f, 0, 8}, {9.5f, 16, 8}, true, false, {false, false, true, true, false, false},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 3, 16}, {0, 0, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}}},
    {{8, 0, 6.5f}, {8, 16, 9.5f}, true, false, {false, false, false, false, true, true},
     {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {3, 0, 6, 16}, {3, 0, 6, 16}}},
};

// Direction.orderedByNearest(entity): the first vertical direction it lists.
bool looksUpFirst(EntityLivingBase *entity)
{
    // sin(xRot) < 0, i.e. the player looks above the horizon.
    return entity != nullptr && MathHelper::sin(entity->rotationPitch * 3.14159265f / 180.0f) < 0.0f;
}
}

NewFeatureLantern::NewFeatureLantern(int_t id, int_t textureIndex, const char *name, float hardness,
                                     float resistance, float light, const char *textureFile_, int_t itemIcon_)
    : Block(id, textureIndex, Material::iron)
    , itemIcon(itemIcon_)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    // from Mojang 1.16.5 Blocks: LANTERN / SOUL_LANTERN use SoundType.LANTERN.
    setStepSound(Mojang1165Sounds::lantern());
    setBlockName(name);
    setLightValue(light);
    setLightOpacity(0);
    setBlockBounds(5.0f / 16, 0.0f, 5.0f / 16, 11.0f / 16, 9.0f / 16, 11.0f / 16);
}

const ModelElement1165 *NewFeatureLantern::model(bool hanging, int &count)
{
    count = 4;
    return hanging ? kLanternHanging : kLantern;
}

bool NewFeatureLantern::canSurvive(IBlockAccess *access, int_t x, int_t y, int_t z, bool hanging)
{
    // Lantern.canSurvive: hanging needs the block above to support its centre
    // from below, standing needs the block below to support it from above.
    if (hanging)
        return Mojang1165Shapes::canSupportCenter(access, x, y + 1, z, 0);
    return Mojang1165Shapes::canSupportCenter(access, x, y - 1, z, 1);
}

bool NewFeatureLantern::canPlaceBlockAt(World *world, int_t x, int_t y, int_t z)
{
    // getStateForPlacement returns null when neither vertical state survives.
    return Block::canPlaceBlockAt(world, x, y, z) &&
           (canSurvive(world, x, y, z, true) || canSurvive(world, x, y, z, false));
}

void NewFeatureLantern::onBlockPlaced(World *, int_t, int_t, int_t, int_t face)
{
    placedFace = face;
}

void NewFeatureLantern::onBlockPlacedBy(World *world, int_t x, int_t y, int_t z, EntityLivingBase *placer)
{
    // Lantern.getStateForPlacement walks BlockPlaceContext.getNearestLookingDirections:
    // the clicked face's opposite first, then Direction.orderedByNearest(player).
    // Only the vertical ones matter: UP means hanging.
    bool hangingFirst = looksUpFirst(placer);
    if (placedFace == 0)
        hangingFirst = true;   // clicked the underside: opposite is UP
    else if (placedFace == 1)
        hangingFirst = false;  // clicked a top face: opposite is DOWN
    placedFace = -1;
    const bool order[2] = {hangingFirst, !hangingFirst};
    for (bool hanging : order)
    {
        if (canSurvive(world, x, y, z, hanging))
        {
            world->setBlockMetadataWithNotify(x, y, z, hanging ? 1 : 0);
            return;
        }
    }
}

void NewFeatureLantern::onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t)
{
    // Lantern.updateShape: the lantern breaks when its support goes.
    const bool hanging = (world->getBlockMetadata(x, y, z) & 1) != 0;
    if (!canSurvive(world, x, y, z, hanging))
    {
        dropBlockAsItem(world, x, y, z, world->getBlockMetadata(x, y, z), 0);
        world->setBlockWithNotify(x, y, z, 0);
    }
}

void NewFeatureLantern::setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z)
{
    // Outline of Lantern.AABB / HANGING_AABB.
    if (access->getBlockMetadata(x, y, z) & 1)
        setBlockBounds(5.0f / 16, 1.0f / 16, 5.0f / 16, 11.0f / 16, 10.0f / 16, 11.0f / 16);
    else
        setBlockBounds(5.0f / 16, 0.0f, 5.0f / 16, 11.0f / 16, 9.0f / 16, 11.0f / 16);
}

void NewFeatureLantern::setBlockBoundsForItemRender()
{
    setBlockBounds(5.0f / 16, 0.0f, 5.0f / 16, 11.0f / 16, 9.0f / 16, 11.0f / 16);
}

void NewFeatureLantern::getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *mask,
                                                  std::vector<AxisAlignedBB *> &list)
{
    Mojang1165Shapes::Box boxes[Mojang1165Shapes::MAX_BOXES];
    const int n = Mojang1165Shapes::collisionBoxes(world, x, y, z, boxes);
    for (int i = 0; i < n; ++i)
    {
        setBlockBounds(boxes[i].x0 / 16, boxes[i].y0 / 16, boxes[i].z0 / 16,
                       boxes[i].x1 / 16, boxes[i].y1 / 16, boxes[i].z1 / 16);
        Block::getCollidingBoundingBoxes(world, x, y, z, mask, list);
    }
    setBlockBoundsBasedOnState(world, x, y, z);
}

// ---------------------------------------------------------------------------
// Chain
// ---------------------------------------------------------------------------

NewFeatureChain::NewFeatureChain(int_t id, int_t textureIndex, const char *name, float hardness,
                                 float resistance, const char *textureFile_, int_t itemIcon_)
    : Block(id, textureIndex, Material::iron)
    , itemIcon(itemIcon_)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    // from Mojang 1.16.5 Blocks: CHAIN uses SoundType.CHAIN.
    setStepSound(Mojang1165Sounds::chain());
    setBlockName(name);
    setLightOpacity(0);
    setBlockBounds(6.5f / 16, 0.0f, 6.5f / 16, 9.5f / 16, 1.0f, 9.5f / 16);
}

const ModelElement1165 *NewFeatureChain::model(int &count)
{
    count = 2;
    return kChain;
}

void NewFeatureChain::onBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t face)
{
    // RotatedPillarBlock.getStateForPlacement: AXIS = clicked face's axis.
    const int_t axis = face <= 1 ? 0 : face <= 3 ? 2 : 1;
    world->setBlockMetadataWithNotify(x, y, z, axis);
}

void NewFeatureChain::setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z)
{
    const int_t axis = access->getBlockMetadata(x, y, z);
    if (axis == 1)
        setBlockBounds(0.0f, 6.5f / 16, 6.5f / 16, 1.0f, 9.5f / 16, 9.5f / 16);
    else if (axis == 2)
        setBlockBounds(6.5f / 16, 6.5f / 16, 0.0f, 9.5f / 16, 9.5f / 16, 1.0f);
    else
        setBlockBounds(6.5f / 16, 0.0f, 6.5f / 16, 9.5f / 16, 1.0f, 9.5f / 16);
}

void NewFeatureChain::setBlockBoundsForItemRender()
{
    setBlockBounds(6.5f / 16, 0.0f, 6.5f / 16, 9.5f / 16, 1.0f, 9.5f / 16);
}

AxisAlignedBB *NewFeatureChain::getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z)
{
    setBlockBoundsBasedOnState(world, x, y, z);
    return Block::getCollisionBoundingBoxFromPool(world, x, y, z);
}

// ---------------------------------------------------------------------------
// Wall
// ---------------------------------------------------------------------------

NewFeatureWall::NewFeatureWall(int_t id, Block *baseBlock_, const char *name, float hardness, float resistance)
    : Block(id, baseBlock_ != nullptr ? baseBlock_->blockIndexInTexture : 0,
            baseBlock_ != nullptr ? baseBlock_->blockMaterial : Material::rock)
    , baseBlock(baseBlock_)
{
    // BlockBehaviour.Properties.copy(base): same strength and sound.
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(baseBlock_ != nullptr ? baseBlock_->stepSound : Block::soundStoneFootstep);
    setBlockName(name);
    setLightOpacity(0);
}

const char *NewFeatureWall::getTextureFile() const
{
    return baseBlock != nullptr ? baseBlock->getTextureFile() : "/terrain.png";
}

int_t NewFeatureWall::getBlockTextureFromSideAndMetadata(int_t, int_t)
{
    // The 1.16.5 wall models use #wall (the base block's side texture) on every face.
    return baseBlock != nullptr ? baseBlock->getBlockTextureFromSideAndMetadata(2, 0) : blockIndexInTexture;
}

bool NewFeatureWall::shouldSideBeRendered(IBlockAccess *access, int_t x, int_t y, int_t z, int_t side)
{
    // Only the down face has a cullface in template_wall_post/side.
    return side == 0 ? Block::shouldSideBeRendered(access, x, y, z, side) : true;
}

void NewFeatureWall::setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z)
{
    // Outline = WallBlock.shapeByIndex (post 16, low side 14, tall side 16).
    Mojang1165Shapes::Box boxes[Mojang1165Shapes::MAX_BOXES];
    const int n = wallBoxes(Mojang1165Shapes::wallState(access, x, y, z), boxes, 0, 16, 14, 16);
    if (n == 0)
    {
        setBlockBounds(0.25f, 0.0f, 0.25f, 0.75f, 1.0f, 0.75f);
        return;
    }
    Mojang1165Shapes::Box u = boxes[0];
    for (int i = 1; i < n; ++i)
    {
        u.x0 = std::min(u.x0, boxes[i].x0); u.y0 = std::min(u.y0, boxes[i].y0); u.z0 = std::min(u.z0, boxes[i].z0);
        u.x1 = std::max(u.x1, boxes[i].x1); u.y1 = std::max(u.y1, boxes[i].y1); u.z1 = std::max(u.z1, boxes[i].z1);
    }
    setBlockBounds(u.x0 / 16, u.y0 / 16, u.z0 / 16, u.x1 / 16, u.y1 / 16, u.z1 / 16);
}

void NewFeatureWall::setBlockBoundsForItemRender()
{
    setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

void NewFeatureWall::getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *mask,
                                               std::vector<AxisAlignedBB *> &list)
{
    Mojang1165Shapes::Box boxes[Mojang1165Shapes::MAX_BOXES];
    const int n = Mojang1165Shapes::collisionBoxes(world, x, y, z, boxes);
    for (int i = 0; i < n; ++i)
    {
        setBlockBounds(boxes[i].x0 / 16, boxes[i].y0 / 16, boxes[i].z0 / 16,
                       boxes[i].x1 / 16, boxes[i].y1 / 16, boxes[i].z1 / 16);
        Block::getCollidingBoundingBoxes(world, x, y, z, mask, list);
    }
    setBlockBoundsBasedOnState(world, x, y, z);
}
