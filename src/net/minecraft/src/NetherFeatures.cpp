#include "NetherFeatures.h"

#include <algorithm>
#include <cmath>

#include "Block.h"
#include "Item.h"
#include "ItemStack.h"
#include "Material.h"
#include "TileEntityChest.h"
#include "World.h"
#include "java/Random.h"

// From erluza 8087fd86 (NetherFeatures). OptiCraft changes: no per-chunk
// margin test (the populate window replaces it, see NetherFeatures.h).
namespace
{
bool isAirOrPlant(World *world, int_t x, int_t y, int_t z)
{
    if (world->isAirBlock(x, y, z))
        return true;
    const int_t id = world->getBlockId(x, y, z);
    return (Block::crimsonFungus != nullptr && id == Block::crimsonFungus->blockID) ||
           (Block::warpedFungus != nullptr && id == Block::warpedFungus->blockID) ||
           (Block::crimsonRoots != nullptr && id == Block::crimsonRoots->blockID) ||
           (Block::warpedRoots != nullptr && id == Block::warpedRoots->blockID) ||
           (Block::netherSprouts != nullptr && id == Block::netherSprouts->blockID) ||
           (Block::weepingVines != nullptr && id == Block::weepingVines->blockID) ||
           (Block::twistingVines != nullptr && id == Block::twistingVines->blockID);
}

bool isNetherTerrain(int_t id)
{
    if (id == 0)
        return false;
    if (id == Block::netherrack->blockID || id == Block::slowSand->blockID)
        return true;
    return (Block::soulSoil != nullptr && id == Block::soulSoil->blockID) ||
           (Block::blackstone != nullptr && id == Block::blackstone->blockID) ||
           (Block::basalt != nullptr && id == Block::basalt->blockID) ||
           (Block::magmaBlock != nullptr && id == Block::magmaBlock->blockID) ||
           (Block::crimsonNylium != nullptr && id == Block::crimsonNylium->blockID) ||
           (Block::warpedNylium != nullptr && id == Block::warpedNylium->blockID);
}

bool isNylium(int_t id)
{
    return (Block::crimsonNylium != nullptr && id == Block::crimsonNylium->blockID) ||
           (Block::warpedNylium != nullptr && id == Block::warpedNylium->blockID);
}

int_t findGround(World *world, int_t x, int_t z, int_t startY)
{
    int_t y = std::min<int_t>(startY, 120);
    for (int_t i = 0; i < 48 && y > 1; ++i, --y)
    {
        const int_t id = world->getBlockId(x, y, z);
        if (isNetherTerrain(id) && world->isAirBlock(x, y + 1, z))
            return y + 1;
    }
    return -1;
}

void setStructureBlock(World *world, int_t x, int_t y, int_t z, int_t id, int_t meta = 0)
{
    if (y < 1 || y > 126 || id <= 0)
        return;
    if (!isAirOrPlant(world, x, y, z) && !isNetherTerrain(world->getBlockId(x, y, z)))
        return;
    world->setBlockAndMetadataWithNotify(x, y, z, id, meta);
}

void fillChest(World *world, Random &random, int_t x, int_t y, int_t z, bool treasure)
{
    if (Block::chest == nullptr)
        return;
    world->setBlockWithNotify(x, y, z, Block::chest->blockID);
    TileEntityChest *chest = dynamic_cast<TileEntityChest *>(world->getBlockTileEntity(x, y, z));
    if (chest == nullptr)
        return;

    const int_t count = 4 + random.nextInt(4);
    for (int_t i = 0; i < count; ++i)
    {
        Item *item = nullptr;
        int_t stack = 1;
        const int_t pick = random.nextInt(treasure ? 7 : 10);
        if (pick == 0) { item = Item::ingotGold; stack = 1 + random.nextInt(3); }
        else if (pick == 1) { item = Item::ingotIron; stack = 1 + random.nextInt(4); }
        else if (pick == 2) { item = Item::diamond; stack = 1 + random.nextInt(2); }
        else if (pick == 3) { item = Item::coal; stack = 2 + random.nextInt(6); }
        else if (pick == 4) { item = Item::bread; stack = 1 + random.nextInt(3); }
        else if (pick == 5) { item = Item::arrow; stack = 4 + random.nextInt(12); }
        else if (pick == 6) { item = Item::saddle; }
        else if (pick == 7) { item = Item::redstone; stack = 2 + random.nextInt(6); }
        else if (pick == 8) { item = Item::gunpowder; stack = 1 + random.nextInt(4); }
        else { item = Item::dyePowder; stack = 2 + random.nextInt(4); }
        if (item != nullptr)
            chest->setInventorySlotContents(random.nextInt(chest->getSizeInventory()), new ItemStack(item, stack));
    }
}
}

namespace NetherFeatures
{
void generateHugeFungus(World *world, Random &random, int_t x, int_t y, int_t z, bool warped)
{
    Block *stem = warped ? Block::warpedStem : Block::crimsonStem;
    Block *wart = warped ? Block::warpedWartBlock : Block::netherWartBlock;
    if (stem == nullptr || wart == nullptr)
        return;

    const int_t ground = findGround(world, x, z, y + 4);
    if (ground < 0)
        return;
    const int_t height = 4 + random.nextInt(4);
    if (ground + height + 4 >= 126)
        return;

    // Keep the footprint clear enough that the cap does not grow through a
    // ceiling; the PS2 budget cannot afford a full 26.3 huge-fungus search.
    for (int_t dy = 0; dy <= height + 1; ++dy)
        for (int_t dx = -2; dx <= 2; ++dx)
            for (int_t dz = -2; dz <= 2; ++dz)
                if (!isAirOrPlant(world, x + dx, ground + dy, z + dz) && dy > 0)
                    return;

    for (int_t i = 0; i < height; ++i)
        setStructureBlock(world, x, ground + i, z, stem->blockID);

    const int_t capY = ground + height;
    for (int_t dx = -2; dx <= 2; ++dx)
    {
        for (int_t dz = -2; dz <= 2; ++dz)
        {
            const int_t distance = std::abs(dx) + std::abs(dz);
            if (distance <= 2 || (distance == 3 && random.nextBoolean()))
                setStructureBlock(world, x + dx, capY, z + dz, wart->blockID);
            if (distance <= 1 && random.nextInt(3) != 0)
                setStructureBlock(world, x + dx, capY + 1, z + dz, wart->blockID);
        }
    }
    if (Block::shroomlight != nullptr)
        setStructureBlock(world, x + 1, capY - 1, z, Block::shroomlight->blockID);
}

void generatePlants(World *world, Random &random, int_t x, int_t y, int_t z, int_t type)
{
    Block *plant = nullptr;
    if (type == 1)
    {
        const int_t pick = random.nextInt(3);
        plant = pick == 0 ? Block::warpedFungus : pick == 1 ? Block::warpedRoots : Block::netherSprouts;
    }
    else if (type == 2)
    {
        plant = Block::crimsonRoots;
    }
    else if (type == 3)
    {
        plant = Block::soulFire;
    }
    else
    {
        plant = random.nextBoolean() ? Block::crimsonFungus : Block::crimsonRoots;
    }
    if (plant == nullptr)
        return;

    const int_t count = 5 + random.nextInt(6);
    for (int_t i = 0; i < count; ++i)
    {
        const int_t px = x + random.nextInt(7) - 3;
        const int_t pz = z + random.nextInt(7) - 3;
        const int_t ground = findGround(world, px, pz, y + 3);
        if (ground < 0 || !world->isAirBlock(px, ground, pz))
            continue;
        const int_t below = world->getBlockId(px, ground - 1, pz);
        if (!isNylium(below) && below != Block::slowSand->blockID &&
            (Block::soulSoil == nullptr || below != Block::soulSoil->blockID))
            continue;
        world->setBlockWithNotify(px, ground, pz, plant->blockID);
    }
}

void generateVines(World *world, Random &random, int_t x, int_t y, int_t z, bool weeping)
{
    Block *vine = weeping ? Block::weepingVines : Block::twistingVines;
    if (vine == nullptr)
        return;

    const int_t attempts = 3 + random.nextInt(4);
    for (int_t a = 0; a < attempts; ++a)
    {
        const int_t px = x + random.nextInt(13) - 6;
        const int_t pz = z + random.nextInt(13) - 6;
        int_t startY = -1;
        if (weeping)
        {
            for (int_t sy = std::min<int_t>(y + 10, 120); sy > 8; --sy)
            {
                if (world->isAirBlock(px, sy, pz) && isNetherTerrain(world->getBlockId(px, sy + 1, pz)))
                {
                    startY = sy;
                    break;
                }
            }
        }
        else
        {
            startY = findGround(world, px, pz, y + 3);
        }
        if (startY < 0)
            continue;
        const int_t length = 2 + random.nextInt(5);
        for (int_t i = 0; i < length; ++i)
        {
            const int_t vy = weeping ? startY - i : startY + i;
            if (vy < 2 || vy > 124 || !world->isAirBlock(px, vy, pz))
                break;
            world->setBlockWithNotify(px, vy, pz, vine->blockID);
        }
    }
}

void generateBasaltColumns(World *world, Random &random, int_t x, int_t y, int_t z)
{
    Block *basalt = Block::basalt;
    Block *blackstone = Block::blackstone;
    if (basalt == nullptr)
        return;

    const int_t count = 2 + random.nextInt(2);
    for (int_t c = 0; c < count; ++c)
    {
        const int_t px = x + random.nextInt(9) - 4;
        const int_t pz = z + random.nextInt(9) - 4;
        const int_t ground = findGround(world, px, pz, y + 6);
        if (ground < 0)
            continue;
        const int_t height = 3 + random.nextInt(6);
        const int_t radius = random.nextInt(5) == 0 ? 1 : 0;
        for (int_t i = 0; i < height; ++i)
        {
            for (int_t dx = -radius; dx <= radius; ++dx)
                for (int_t dz = -radius; dz <= radius; ++dz)
                    if (i > 0 || (dx == 0 && dz == 0))
                        setStructureBlock(world, px + dx, ground + i, pz + dz,
                                          blackstone != nullptr && i >= height - 1 ? blackstone->blockID : basalt->blockID);
        }
    }
}

void generateDelta(World *world, Random &random, int_t x, int_t y, int_t z)
{
    if (Block::blackstone == nullptr)
        return;
    const int_t radius = 2 + random.nextInt(3);
    const int_t ground = findGround(world, x, z, y + 4);
    if (ground < 0)
        return;

    for (int_t dx = -radius; dx <= radius; ++dx)
    {
        for (int_t dz = -radius; dz <= radius; ++dz)
        {
            if (dx * dx + dz * dz > radius * radius + 1)
                continue;
            const int_t gy = findGround(world, x + dx, z + dz, ground + 1);
            if (gy < 0)
                continue;
            const int_t roll = random.nextInt(10);
            int_t id = Block::blackstone->blockID;
            if (roll == 0 && Block::magmaBlock != nullptr)
                id = Block::magmaBlock->blockID;
            else if (roll == 1 && Block::lavaStill != nullptr)
                id = Block::lavaStill->blockID;
            setStructureBlock(world, x + dx, gy - 1, z + dz, id);
        }
    }
}

void generateOre(World *world, Random &random, int_t x, int_t y, int_t z, int_t blockId, int_t size)
{
    if (blockId <= 0)
        return;
    for (int_t i = 0; i < size; ++i)
    {
        const int_t px = x + random.nextInt(5) - 2;
        const int_t py = y + random.nextInt(5) - 2;
        const int_t pz = z + random.nextInt(5) - 2;
        if (py < 2 || py > 124)
            continue;
        const int_t current = world->getBlockId(px, py, pz);
        if (current != Block::netherrack->blockID &&
            (Block::blackstone == nullptr || current != Block::blackstone->blockID) &&
            (Block::basalt == nullptr || current != Block::basalt->blockID))
            continue;
        world->setBlockWithNotify(px, py, pz, blockId);
    }
}

void generateFossil(World *world, Random &random, int_t x, int_t y, int_t z)
{
    Block *bone = Block::boneBlock;
    if (bone == nullptr)
        return;
    const int_t ground = findGround(world, x, z, y + 4);
    if (ground < 0)
        return;

    const bool alongX = random.nextBoolean();
    const int_t ribs = 2 + random.nextInt(3);
    const int_t length = 4 + random.nextInt(4);
    for (int_t r = 0; r < ribs; ++r)
    {
        const int_t offset = r * 2 - ribs;
        for (int_t i = 0; i < length; ++i)
        {
            const int_t px = x + (alongX ? i - length / 2 : offset);
            const int_t pz = z + (alongX ? offset : i - length / 2);
            setStructureBlock(world, px, ground, pz, bone->blockID);
            if (i % 2 == 0)
                setStructureBlock(world, px, ground + 1, pz, bone->blockID);
        }
    }
}

void generateRuinedPortal(World *world, Random &random, int_t x, int_t y, int_t z)
{
    if (Block::obsidian == nullptr)
        return;
    const int_t ground = findGround(world, x, z, y + 4);
    if (ground < 0 || ground + 6 >= 126)
        return;

    const bool alongX = random.nextBoolean();
    const int_t width = 4;
    const int_t height = 5;
    for (int_t i = 0; i <= width; ++i)
    {
        for (int_t j = 0; j <= height; ++j)
        {
            if (i != 0 && i != width && j != 0 && j != height)
                continue;
            if (random.nextInt(5) == 0)
                continue;
            const int_t px = x + (alongX ? i : 0);
            const int_t pz = z + (alongX ? 0 : i);
            const int_t id = random.nextInt(8) == 0 && Block::cryingObsidian != nullptr
                ? Block::cryingObsidian->blockID : Block::obsidian->blockID;
            setStructureBlock(world, px, ground + j, pz, id);
        }
    }

    for (int_t i = 1; i < width; ++i)
        for (int_t j = 1; j < height; ++j)
        {
            const int_t px = x + (alongX ? i : 0);
            const int_t pz = z + (alongX ? 0 : i);
            world->setBlockWithNotify(px, ground + j, pz, 0);
        }

    // A little blackstone/netherrack footing makes the frame read as a ruin.
    if (Block::blackstone != nullptr)
    {
        for (int_t i = -1; i <= width + 1; ++i)
            for (int_t j = -1; j <= 1; ++j)
                setStructureBlock(world, x + (alongX ? i : j), ground - 1, z + (alongX ? j : i),
                                  Block::blackstone->blockID);
    }
    if (random.nextInt(3) == 0)
        fillChest(world, random, x + (alongX ? 2 : -1), ground + 1, z + (alongX ? -1 : 2), false);
}

void generateBastion(World *world, Random &random, int_t x, int_t y, int_t z)
{
    Block *blackstone = Block::blackstone;
    Block *polished = Block::polishedBlackstone;
    Block *basalt = Block::basalt;
    if (blackstone == nullptr)
        return;
    const int_t ground = findGround(world, x, z, y + 6);
    if (ground < 0 || ground + 14 >= 126)
        return;

    const int_t variant = random.nextInt(3);
    const int_t radius = 4;
    if (variant == 0)
    {
        // Bridge module: a blackstone deck on basalt legs.
        for (int_t dx = -radius; dx <= radius; ++dx)
        {
            for (int_t dz = -1; dz <= 1; ++dz)
            {
                setStructureBlock(world, x + dx, ground, z + dz, blackstone->blockID);
                if (std::abs(dx) == radius && basalt != nullptr)
                {
                    for (int_t leg = 1; leg <= 6; ++leg)
                        setStructureBlock(world, x + dx, ground - leg, z + dz, basalt->blockID);
                }
            }
        }
        for (int_t dx = -radius; dx <= radius; dx += 2)
            setStructureBlock(world, x + dx, ground + 2, z, blackstone->blockID);
    }
    else
    {
        // Housing/treasure module: a compact blackstone room with a gold
        // centre and a chest. The 26.3 NBT bastion is intentionally not
        // reproduced; its 248 templates do not fit the console budget.
        for (int_t dx = -radius; dx <= radius; ++dx)
        {
            for (int_t dz = -radius; dz <= radius; ++dz)
            {
                for (int_t dy = 0; dy <= 5; ++dy)
                {
                    const bool wall = std::abs(dx) == radius || std::abs(dz) == radius;
                    if (dy == 0 || dy == 5 || wall)
                        setStructureBlock(world, x + dx, ground + dy, z + dz, blackstone->blockID);
                    else
                        world->setBlockWithNotify(x + dx, ground + dy, z + dz, 0);
                }
            }
        }
        if (polished != nullptr)
        {
            for (int_t dx = -2; dx <= 2; ++dx)
                for (int_t dz = -2; dz <= 2; ++dz)
                    if (std::abs(dx) == 2 || std::abs(dz) == 2)
                        setStructureBlock(world, x + dx, ground + 1, z + dz, polished->blockID);
        }
        if (Block::blockGold != nullptr)
            setStructureBlock(world, x, ground + 1, z, Block::blockGold->blockID);
        if (Block::gildedBlackstone != nullptr)
            for (int_t i = 0; i < 4; ++i)
                setStructureBlock(world, x + (i % 2 == 0 ? radius : -radius), ground + 2,
                                  z + (i < 2 ? radius : -radius), Block::gildedBlackstone->blockID);
        if (variant == 2)
            fillChest(world, random, x + 2, ground + 1, z + 2, true);
    }
}
}
