#include "BlockSoulFire1165.h"

#include "DamageSource.h"
#include "Entity.h"
#include "Material.h"
#include "World.h"
#include "java/Random.h"

BlockSoulFire1165::BlockSoulFire1165(int_t id, int_t textureIndex, const char *name, float light)
    : Block(id, textureIndex, Material::fire)
{
    // 1.16.5 Blocks.SOUL_FIRE: instabreak, lightLevel 10, no collision, no drops.
    setHardness(0.0f);
    setResistance(0.0f);
    setStepSound(Block::soundWoodFootstep);
    setBlockName(name);
    if (light > 0.0f)
        setLightValue(light);
    disableStats();
}

bool BlockSoulFire1165::isSoulFireBase(int_t blockId)
{
    // 1.16.5 tag soul_fire_base_blocks: soul_sand, soul_soil.
    return (Block::slowSand != nullptr && blockId == Block::slowSand->blockID) ||
           (Block::soulSoil != nullptr && blockId == Block::soulSoil->blockID);
}

bool BlockSoulFire1165::canPlaceBlockAt(World *world, int_t x, int_t y, int_t z)
{
    return canBlockStay(world, x, y, z);
}

bool BlockSoulFire1165::canBlockStay(World *world, int_t x, int_t y, int_t z)
{
    // SoulFireBlock.canSurvive -> canSurviveOnBlock(state below).
    return isSoulFireBase(world->getBlockId(x, y - 1, z));
}

void BlockSoulFire1165::onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t)
{
    // SoulFireBlock.updateShape: becomes air (no drop) when the base goes.
    if (!canBlockStay(world, x, y, z))
        world->setBlockWithNotify(x, y, z, 0);
}

void BlockSoulFire1165::onBlockAdded(World *world, int_t x, int_t y, int_t z)
{
    if (!canBlockStay(world, x, y, z))
        world->setBlockWithNotify(x, y, z, 0);
}

void BlockSoulFire1165::onEntityCollidedWithBlock(World *world, int_t, int_t, int_t, Entity *entity)
{
    // BaseFireBlock.entityInside: set on fire for 8 s and hurt with IN_FIRE for
    // fireDamage (2.0 for soul fire). The 1.5.2 engine also burns anything in
    // Material::fire for 1 (Entity::dealFireDamage); the stronger hit wins in
    // the hurt-resistance window, as in 1.16.5. Our health is int: 2.0 = 2.
    if (entity == nullptr || world == nullptr || world->multiplayerWorld)
        return;
    if (!entity->isImmuneToFire())
    {
        entity->setFire(8);
        entity->attackEntityFrom(DamageSource::inFire, 2);
    }
}

void BlockSoulFire1165::randomDisplayTick(World *world, int_t x, int_t y, int_t z, Random &random)
{
    // BaseFireBlock.animateTick: ambient fire sound 1/24 and, over a sturdy
    // base (soul sand / soil always are), three large smoke particles.
    if (random.nextInt(24) == 0)
    {
        const float volume = 1.0f + random.nextFloat();
        const float pitch = random.nextFloat() * 0.7f + 0.3f;
        world->playSoundEffect((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f, "fire.fire", volume, pitch);
    }
    for (int_t i = 0; i < 3; ++i)
    {
        const float px = (float)x + random.nextFloat();
        const float py = (float)y + random.nextFloat() * 0.5f + 0.5f;
        const float pz = (float)z + random.nextFloat();
        world->spawnParticle("largesmoke", px, py, pz, 0.0, 0.0, 0.0);
    }
}

AxisAlignedBB *BlockSoulFire1165::getCollisionBoundingBoxFromPool(World *, int_t, int_t, int_t)
{
    return nullptr;
}

bool BlockSoulFire1165::isOpaqueCube()
{
    return false;
}

bool BlockSoulFire1165::renderAsNormalBlock()
{
    return false;
}

bool BlockSoulFire1165::isCollidable()
{
    return false;
}

int_t BlockSoulFire1165::getRenderType()
{
    return 3;   // the fire model (RenderBlocks::renderBlockFire)
}

int_t BlockSoulFire1165::quantityDropped(Random &)
{
    return 0;
}
