#include "BlockDeadBush.h"
#include "Block.h"
#include "EntityPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "StatList.h"
#include "World.h"

BlockDeadBush::BlockDeadBush(int_t i, int_t j) : BlockFlower(i, j, Material::vine)
{
    float f = 0.4f;
    setBlockBounds(0.5f - f, 0.0f, 0.5f - f, 0.5f + f, 0.8f, 0.5f + f);
}

bool BlockDeadBush::canThisPlantGrowOnThisBlockID(int_t i)
{
    // 1.7.10: also hardened clay (172), stained clay (159) and dirt (BlockDeadBush.java 1.7.10:21-23),
    // which is what puts dead bushes on Mesa terracotta.
    return i == Block::sand->blockID || i == 172 || i == 159 || i == Block::dirt->blockID;
}

int_t BlockDeadBush::getBlockTextureFromSideAndMetadata(int_t i, int_t j)
{
    return blockIndexInTexture;
}

int_t BlockDeadBush::idDropped(int_t i, Random &random)
{
    return -1;
}

void BlockDeadBush::harvestBlock(World *world, EntityPlayer *entityplayer, int_t i, int_t j, int_t k, int_t l)
{
    if (!world->multiplayerWorld && entityplayer->getCurrentEquippedItem() != nullptr &&
        entityplayer->getCurrentEquippedItem()->itemID == Item::shears->shiftedIndex)
    {
        entityplayer->addStat(StatList::mineBlockStatArray[blockID], 1);
        dropBlockAsItem_do(world, i, j, k, new ItemStack(Block::deadBush, 1, l));
    }
    else
    {
        BlockFlower::harvestBlock(world, entityplayer, i, j, k, l);
    }
}
