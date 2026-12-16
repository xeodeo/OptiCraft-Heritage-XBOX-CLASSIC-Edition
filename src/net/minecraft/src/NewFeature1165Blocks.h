#pragma once

#include "Block.h"

class AxisAlignedBB;
class EntityLivingBase;
class IBlockAccess;
class World;

// Mojang 1.16.5 blocks the 1.16.5 Nether structures need (buzon 166, step 1):
// lantern / soul lantern (Lantern), chain (ChainBlock) and walls (WallBlock).
// They only exist in NewFeatures worlds (ids 516+), so 1.5.2 worlds never
// see them. Waterlogging is not ported: 1.5.2 has no fluid-in-block state.
//
// Shapes and the support tests come from 1.16.5 (Block.box values, VoxelShape
// face slices, SupportType.FULL/CENTER, WallBlock.updateShape). The 1.5.2
// blocks around them keep their own collision boxes: a 1.5.2 fence or pane is
// tested with the box the port collides with, not with the 1.16.5 one.
class StepSound;

// from Mojang 1.16.5 SoundType: LANTERN, CHAIN, LODESTONE and SOUL_SOIL, all
// volume 1 pitch 1, each use a 1.16.5 sound event (StepSound1165).
namespace Mojang1165Sounds
{
StepSound *lantern();
StepSound *chain();
StepSound *lodestone();
StepSound *soulSoil();
}

namespace Mojang1165Shapes
{
// One collision/support box in 1/16 block units (Block.box coordinates).
struct Box
{
    float x0, y0, z0, x1, y1, z1;
};

constexpr int MAX_BOXES = 8;

// getCollisionShape of the block at (x, y, z), as boxes. Returns the count.
int collisionBoxes(IBlockAccess *access, int_t x, int_t y, int_t z, Box *out);
// getBlockSupportShape: the collision shape except LeavesBlock (empty),
// SoulSandBlock (full block) and SnowLayerBlock (layers * 2 high).
int supportBoxes(IBlockAccess *access, int_t x, int_t y, int_t z, Box *out);
// VoxelShape.getFaceShape(dir) covers the rectangle [a0,a1]x[b0,b1] of the
// face plane (dir 0 down, 1 up: x/z; 2 north, 3 south: x/y; 4 west, 5 east: z/y).
bool faceCovers(const Box *boxes, int count, int dir, float a0, float b0, float a1, float b1);
// BlockState.isFaceSturdy(level, pos, dir) with SupportType.FULL.
bool isFaceSturdy(IBlockAccess *access, int_t x, int_t y, int_t z, int dir);
// Block.canSupportCenter(level, pos, dir).
bool canSupportCenter(IBlockAccess *access, int_t x, int_t y, int_t z, int dir);

// WallBlock state, derived from the neighbours the way WallBlock.updateShape
// keeps it (1.5.2 metadata has no room for up + four three-valued sides).
struct WallState
{
    bool up;
    unsigned char north, east, south, west; // 0 none, 1 low, 2 tall
};
bool isWallBlock(int_t blockId);
WallState wallState(IBlockAccess *access, int_t x, int_t y, int_t z);
}

// Render types of the 1.16.5 model blocks (RenderBlocks::renderBlockByRenderType).
constexpr int_t RENDER_TYPE_LANTERN_1165 = 60;
constexpr int_t RENDER_TYPE_CHAIN_1165 = 61;
constexpr int_t RENDER_TYPE_WALL_1165 = 62;

// One element of a 1.16.5 block model json (from/to, per-face uv, an optional
// 45 degree y rotation around 8,8,8 without rescale, and the shade flag).
struct ModelElement1165
{
    float from[3];
    float to[3];
    bool rotateY45;
    bool shade;
    bool hasFace[6]; // down, up, north, south, west, east
    float uv[6][4];
};

// Mojang 1.16.5 Lantern (lantern and soul_lantern). Metadata bit 0 = HANGING.
class NewFeatureLantern : public Block
{
public:
    NewFeatureLantern(int_t id, int_t textureIndex, const char *name, float hardness,
                      float resistance, float light, const char *textureFile, int_t itemIcon);

    bool isOpaqueCube() override { return false; }
    bool renderAsNormalBlock() override { return false; }
    int_t getRenderType() override { return RENDER_TYPE_LANTERN_1165; }
    const char *getTextureFile() const override { return textureFile; }
    const char *getItemIconName() const override { return "newfeatures:lantern"; }
    int_t getMobilityFlag() override { return 1; } // PushReaction.DESTROY
    bool canPlaceBlockAt(World *world, int_t x, int_t y, int_t z) override;
    void onBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t face) override;
    void onBlockPlacedBy(World *world, int_t x, int_t y, int_t z, EntityLivingBase *placer) override;
    void onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t neighborId) override;
    void setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z) override;
    void setBlockBoundsForItemRender() override;
    void getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *mask,
                                   std::vector<AxisAlignedBB *> &list) override;

    static bool canSurvive(IBlockAccess *access, int_t x, int_t y, int_t z, bool hanging);
    static const ModelElement1165 *model(bool hanging, int &count);
    int_t itemIcon;

private:
    const char *textureFile;
    int_t placedFace = -1;
};

// Mojang 1.16.5 ChainBlock. Metadata = AXIS (0 y, 1 x, 2 z).
class NewFeatureChain : public Block
{
public:
    NewFeatureChain(int_t id, int_t textureIndex, const char *name, float hardness,
                    float resistance, const char *textureFile, int_t itemIcon);

    bool isOpaqueCube() override { return false; }
    bool renderAsNormalBlock() override { return false; }
    int_t getRenderType() override { return RENDER_TYPE_CHAIN_1165; }
    const char *getTextureFile() const override { return textureFile; }
    const char *getItemIconName() const override { return "newfeatures:chain"; }
    void onBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t face) override;
    void setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z) override;
    void setBlockBoundsForItemRender() override;
    AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z) override;

    static const ModelElement1165 *model(int &count);
    int_t itemIcon;

private:
    const char *textureFile;
};

// Mojang 1.16.5 WallBlock (blackstone_wall, stone_brick_wall). Every face uses
// the base block's texture, as the 1.16.5 wall models do (#wall).
class NewFeatureWall : public Block
{
public:
    NewFeatureWall(int_t id, Block *baseBlock, const char *name, float hardness, float resistance);

    bool isOpaqueCube() override { return false; }
    bool renderAsNormalBlock() override { return false; }
    int_t getRenderType() override { return RENDER_TYPE_WALL_1165; }
    const char *getTextureFile() const override;
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    bool getBlocksMovement(IBlockAccess *, int_t, int_t, int_t) override { return false; }
    bool shouldSideBeRendered(IBlockAccess *access, int_t x, int_t y, int_t z, int_t side) override;
    bool usesDefaultFaceCulling() const override { return false; }
    void setBlockBoundsBasedOnState(IBlockAccess *access, int_t x, int_t y, int_t z) override;
    void setBlockBoundsForItemRender() override;
    void getCollidingBoundingBoxes(World *world, int_t x, int_t y, int_t z, AxisAlignedBB *mask,
                                   std::vector<AxisAlignedBB *> &list) override;

    Block *baseBlock;
};
