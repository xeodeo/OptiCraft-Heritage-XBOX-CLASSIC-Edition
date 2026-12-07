#include "NewFeaturePlant.h"

#include "AxisAlignedBB.h"
#include "Block.h"
#include "Material.h"
#include "World.h"
#include "java/Random.h"

// From erluza 8087fd86 (NewFeaturePlant). OptiCraft 1.5.2 changes, see hasSupport().
NewFeaturePlant::NewFeaturePlant(int_t id, int_t textureIndex, Material *material, const char *name,
                                 float hardness, float resistance, float light,
                                 const char *textureFile_, int_t variant_)
    : Block(id, textureIndex, material)
    , textureFile(textureFile_)
    , variant(variant_)
{
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(Block::soundGrassFootstep);
    setBlockName(name);
    if (light > 0.0f)
        setLightValue(light);
    const float f = 0.2f;
    setBlockBounds(0.5f - f, 0.0f, 0.5f - f, 0.5f + f, f * 3.0f, 0.5f + f);
}

bool NewFeaturePlant::isNetherGround(int_t blockId) const
{
    return blockId == Block::netherrack->blockID ||
           blockId == Block::slowSand->blockID ||
           blockId == Block::netherBrick->blockID ||
           (Block::soulSoil != nullptr && blockId == Block::soulSoil->blockID) ||
           (Block::crimsonNylium != nullptr && blockId == Block::crimsonNylium->blockID) ||
           (Block::warpedNylium != nullptr && blockId == Block::warpedNylium->blockID) ||
           (Block::magmaBlock != nullptr && blockId == Block::magmaBlock->blockID) ||
           (Block::blackstone != nullptr && blockId == Block::blackstone->blockID) ||
           (Block::basalt != nullptr && blockId == Block::basalt->blockID);
}

bool NewFeaturePlant::isVineBlock(int_t blockId)
{
    const Block *vines[4] = {Block::weepingVines, Block::weepingVinesPlant, Block::twistingVines, Block::twistingVinesPlant};
    for (const Block *vine : vines)
        if (vine != nullptr && vine->blockID == blockId)
            return true;
    return false;
}

bool NewFeaturePlant::hasSupport(World *world, int_t x, int_t y, int_t z) const
{
    const int_t below = world->getBlockId(x, y - 1, z);
    if (variant == 1)
    {
        // Upstream only accepted "vine above" or "ground below", so the top of a
        // twisting vine (vine below, air above) broke on the first neighbour
        // update and the whole column cascaded. A vine below is support too.
        // Since the 1.16.5 Nether generation each vine is a head block plus a
        // *_vines_plant body block (two ids), so any vine block counts.
        // Mojang 1.16.5 GrowingPlantBlock.canSurvive: the block on the side it
        // grows from must be the same plant (head or body) or a sturdy face.
        // Weeping vines hang from above, twisting vines grow from below. Before
        // (user 07-12) any vine on either side counted, so a column stayed
        // floating after breaking the block that held it.
        const bool weeping = this == Block::weepingVines || this == Block::weepingVinesPlant;
        const int_t from = weeping ? world->getBlockId(x, y + 1, z) : below;
        const Block *head = weeping ? Block::weepingVines : Block::twistingVines;
        const Block *body = weeping ? Block::weepingVinesPlant : Block::twistingVinesPlant;
        if ((head != nullptr && from == head->blockID) || (body != nullptr && from == body->blockID))
            return true;
        return Block::isNormalCube(from);
    }
    if (variant == 2)
    {
        // Soul torch/lantern/fire: any solid floor, like the vanilla torch,
        // not only Nether ground (upstream refused them on stone or planks).
        return isNetherGround(below) || Block::isNormalCube(below);
    }
    return isNetherGround(below);
}

bool NewFeaturePlant::canPlaceBlockAt(World *world, int_t x, int_t y, int_t z)
{
    if (!Block::canPlaceBlockAt(world, x, y, z))
        return false;
    return hasSupport(world, x, y, z);
}

bool NewFeaturePlant::canBlockStay(World *world, int_t x, int_t y, int_t z)
{
    return hasSupport(world, x, y, z);
}

void NewFeaturePlant::onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t)
{
    if (!canBlockStay(world, x, y, z))
    {
        dropBlockAsItem(world, x, y, z, world->getBlockMetadata(x, y, z), 0);
        world->setBlockWithNotify(x, y, z, 0);
    }
}

AxisAlignedBB *NewFeaturePlant::getCollisionBoundingBoxFromPool(World *, int_t, int_t, int_t)
{
    return nullptr;
}

bool NewFeaturePlant::isOpaqueCube()
{
    return false;
}

bool NewFeaturePlant::renderAsNormalBlock()
{
    return false;
}

int_t NewFeaturePlant::getRenderType()
{
    return 1;
}

int_t NewFeaturePlant::idDropped(int_t, Random &)
{
    // A vine body block drops its head (1.16.5 has no item for the body).
    if (this == Block::weepingVinesPlant && Block::weepingVines != nullptr)
        return Block::weepingVines->blockID;
    if (this == Block::twistingVinesPlant && Block::twistingVines != nullptr)
        return Block::twistingVines->blockID;
    return blockID;
}

int_t NewFeaturePlant::quantityDropped(Random &)
{
    // Soul fire is a fire, not an item: nothing drops (26.3 behaviour).
    return variant == 2 && blockMaterial == Material::vine ? 0 : 1;
}
