#include "ItemDye.h"
#include "BlockCocoa.h"
#include "BlockDirectional.h"
#include "java/Arithmetic.h"
#include "ItemStack.h"
#include "World.h"
#include "Block.h"
#include "BlockSapling.h"
#include "BlockCrops.h"
#include "BlockMushroom.h"
#include "BlockStem.h"
#include "BlockGrass.h"
#include "BlockTallGrass.h"
#include "BlockFlower.h"
#include "EntitySheep.h"
#include "BlockCloth.h"
#include "EntityPlayer.h"
#include "EntityLivingBase.h"
#include "MathHelper.h"

const std::string ItemDye::dyeColors[16] = {
    "black", "red", "green", "brown", "blue", "purple", "cyan", "silver",
    "gray", "pink", "lime", "yellow", "lightBlue", "magenta", "orange", "white"
};

const int ItemDye::worldChunkManager[16] = {
    0x1e1b1b, 0xb3312c, 0x3b511a, 0x51301a, 0x253192, 0x7b2fbe, 0x287697, 0xababab,
    0x434343, 0xd88198, 0x41cd34, 0xdecf2a, 0x6689d3, 0xc354cd, 0xeb8844, 0xf0f0f0
};

ItemDye::ItemDye(int i)
    : Item(i) {
    setHasSubtypes(true);
    setMaxDamage(0);
}

int ItemDye::getIconFromDamage(int i) {
    int j = MathHelper::clamp_int(i, 0, 15);
    return iconIndex + (j % 8) * 16 + j / 8;
}

std::string ItemDye::getItemNameIS(ItemStack* itemstack) {
    int damage = MathHelper::clamp_int(itemstack->getItemDamage(), 0, 15);
    return Item::getItemName() + "." + dyeColors[damage];
}

bool ItemDye::onItemUse(ItemStack* itemstack, EntityPlayer* entityplayer, World* world, int i, int j, int k, int l) {
    if (!entityplayer->canPlayerEdit(i, j, k)) {
        return false;
    }
    if (itemstack->getItemDamage() == 3) {
        int blockId = world->getBlockId(i, j, k);
        int metadata = world->getBlockMetadata(i, j, k);
        if (Block::wood != nullptr && blockId == Block::wood->blockID && (metadata & 3) == 3) {
            if (l == 0 || l == 1) return false;
            if (l == 2) --k;
            if (l == 3) ++k;
            if (l == 4) --i;
            if (l == 5) ++i;
            if (world->isAirBlock(i, j, k) && Block::cocoaPlant != nullptr) {
                BlockCocoa *cocoa = dynamic_cast<BlockCocoa *>(Block::cocoaPlant);
                int placeMeta = cocoa != nullptr ? cocoa->onBlockPlaced(world, i, j, k, l, 0.0f, 0.0f, 0.0f, 0) : 0;
                world->setBlockAndMetadataWithNotify(i, j, k, Block::cocoaPlant->blockID, placeMeta);
                if (!entityplayer->capabilities.isCreativeMode) {
                    --itemstack->stackSize;
                }
            }
            return true;
        }
        return false;
    }
    if (itemstack->getItemDamage() == 15) {
        if (applyBonemeal(itemstack, world, i, j, k)) {
            if (!world->multiplayerWorld) {
                world->playAuxSFX(2005, i, j, k, 0);
            }
            return true;
        }
        return false;
    }
    return false;
}

bool ItemDye::applyBonemeal(ItemStack* itemstack, World* world, int i, int j, int k) {
    if (itemstack == nullptr || itemstack->stackSize <= 0 || world == nullptr) {
        return false;
    }

    int blockId = world->getBlockId(i, j, k);
    if (blockId == Block::sapling->blockID) {
        if (!world->multiplayerWorld) {
            // Java 1.5.2 ItemDye.java:112-116 - 45% chance to advance sapling one stage (markOrGrowMarked).
            if ((double)world->rand.nextFloat() < 0.45) {
                static_cast<BlockSapling*>(Block::sapling)->markOrGrowMarked(world, i, j, k, world->rand);
            }
            --itemstack->stackSize;
        }
        return true;
    }
    if (blockId == Block::mushroomBrown->blockID || blockId == Block::mushroomRed->blockID) {
        if (!world->multiplayerWorld) {
            // Java 1.5.2 ItemDye.java:198-202 - 40% chance to grow giant mushroom, bonemeal always consumed.
            if ((double)world->rand.nextFloat() < 0.4) {
                static_cast<BlockMushroom*>(Block::blocksList[blockId])->fertilizeMushroom(world, i, j, k, world->rand);
            }
            --itemstack->stackSize;
        }
        return true;
    }
    if (Block::cocoaPlant != nullptr && blockId == Block::cocoaPlant->blockID) {
        int meta = world->getBlockMetadata(i, j, k);
        int stage = BlockCocoa::func_72219_c(meta);
        if (stage >= 2) {
            return false;
        }
        if (!world->multiplayerWorld) {
            ++stage;
            world->setBlockMetadataWithNotify(i, j, k, (stage << 2) | BlockDirectional::getDirection(meta));
            --itemstack->stackSize;
        }
        return true;
    }
    if (blockId == Block::melonStem->blockID || blockId == Block::pumpkinStem->blockID) {
        if (world->getBlockMetadata(i, j, k) == 7) {
            return false;
        }
        if (!world->multiplayerWorld) {
            static_cast<BlockStem*>(Block::blocksList[blockId])->fertilizeStem(world, i, j, k);
            --itemstack->stackSize;
        }
        return true;
    }
    if (blockId > 0 && dynamic_cast<BlockCrops*>(Block::blocksList[blockId]) != nullptr) {
        if (world->getBlockMetadata(i, j, k) == 7) {
            return false;
        }
        if (!world->multiplayerWorld) {
            static_cast<BlockCrops*>(Block::blocksList[blockId])->fertilize(world, i, j, k);
            --itemstack->stackSize;
        }
        return true;
    }
    // Java 1.7.10 BlockTallGrass.fertilize (IGrowable): grass and fern grow into the two-block
    // tall grass (double plant 2) and large fern (3); the dead bush (meta 0) cannot be fertilized.
    if (Block::tallGrass != nullptr && blockId == Block::tallGrass->blockID && Block::doublePlant != nullptr) {
        const int meta = world->getBlockMetadata(i, j, k);
        if (meta == 0) {
            return false;
        }
        if (!world->multiplayerWorld) {
            if (Block::doublePlant->canPlaceBlockAt(world, i, j, k)) {
                // BlockDoublePlant.func_149889_c: bottom half with the type, top half meta 8.
                world->setBlockAndMetadataWithNotify(i, j, k, Block::doublePlant->blockID, meta == 2 ? 3 : 2);
                world->setBlockAndMetadataWithNotify(i, j + 1, k, Block::doublePlant->blockID, 8);
            }
            --itemstack->stackSize;
        }
        return true;
    }
    // Java 1.7.10 BlockDoublePlant.fertilize: sunflower, lilac, rose bush and peony drop a copy;
    // the double grass and large fern (2, 3) cannot be fertilized.
    if (Block::doublePlant != nullptr && blockId == Block::doublePlant->blockID) {
        int y = j;
        if ((world->getBlockMetadata(i, j, k) & 8) != 0 && world->getBlockId(i, j - 1, k) == blockId) {
            y = j - 1; // func_149885_e reads the type from the bottom half
        }
        const int type = world->getBlockMetadata(i, y, k) & 7;
        if (type == 2 || type == 3) {
            return false;
        }
        if (!world->multiplayerWorld) {
            // dropBlockAsItem with the bare type = one ItemStack(double_plant, 1, type).
            Block::doublePlant->dropBlockAsItem(world, i, j, k, type, 0);
            --itemstack->stackSize;
        }
        return true;
    }
    if (blockId != Block::grass->blockID) {
        return false;
    }

    if (!world->multiplayerWorld) {
        --itemstack->stackSize;
        // Java 1.7.10 BlockGrass.fertilize: 128 tries with the world random; 7 in 8 place grass
        // (only where it can stay), else the biome's flower. BiomeGenBase.func_150572_a gives
        // dandelion 2/3, poppy 1/3; the biome-specific choices (plains, flower forest, swamp)
        // live in Decorate1710 with world generation and are not used here.
        Random &rand = world->rand;
        for (int attempt = 0; attempt < 128; ++attempt) {
            int x = i;
            int y = j + 1;
            int z = k;
            bool valid = true;
            for (int step = 0; step < attempt / 16; ++step) {
                x += rand.nextInt(3) - 1;
                const int yDirection = rand.nextInt(3) - 1;
                y += yDirection * rand.nextInt(3) / 2;
                z += rand.nextInt(3) - 1;
                if (world->getBlockId(x, y - 1, z) != Block::grass->blockID || world->isBlockNormalCube(x, y, z)) {
                    valid = false;
                    break;
                }
            }
            if (!valid || world->getBlockId(x, y, z) != 0) {
                continue;
            }
            if (rand.nextInt(8) != 0) {
                if (Block::tallGrass->canBlockStay(world, x, y, z)) {
                    world->setBlockAndMetadataWithNotify(x, y, z, Block::tallGrass->blockID, 1);
                }
            } else {
                Block *flower = rand.nextInt(3) > 0 ? Block::plantYellow : Block::plantRed;
                if (flower->canBlockStay(world, x, y, z)) {
                    world->setBlockWithNotify(x, y, z, flower->blockID);
                }
            }
        }
    }
    return true;
}

void ItemDye::useItemOnEntity(ItemStack* itemstack, EntityLivingBase* entityliving) {
    EntitySheep* entitysheep = dynamic_cast<EntitySheep*>(entityliving);
    if (entitysheep) {
        int i = BlockCloth::getColorFromDamage(itemstack->getItemDamage());
        if (!entitysheep->getSheared() && entitysheep->getFleeceColor() != i) {
            entitysheep->setFleeceColor(i);
            itemstack->stackSize--;
        }
    }
}

void ItemDye::saddleEntity(ItemStack* itemstack, EntityLivingBase* entityliving) {
    useItemOnEntity(itemstack, entityliving);
}

void ItemDye::getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list) {
    (void)tab;
    for (int i = 0; i < 16; ++i) {
        list.push_back(new ItemStack(id, 1, i));
    }
}
