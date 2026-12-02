#include "platform/world/ChunkLocalDecorationTarget.h"

#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/Material.h"
#include "platform/world/StructureReservation.h"

void ChunkLocalDecorationTarget::bind(int_t chunkX, int_t chunkZ, byte_t *blockIds, byte_t *blockMetadata,
                                      const std::vector<StructureBoundingBox> *reservedStructureBounds)
{
    baseX = chunkX << 4;
    baseZ = chunkZ << 4;
    blocks = blockIds;
    metadata = blockMetadata;
    structureBounds = reservedStructureBounds;
    structureAvoidanceEnabled = false;
}

void ChunkLocalDecorationTarget::reset()
{
    blocks = nullptr;
    metadata = nullptr;
    structureBounds = nullptr;
    structureAvoidanceEnabled = false;
}

bool ChunkLocalDecorationTarget::contains(int_t x, int_t z) const
{
    return blocks != nullptr &&
           x >= baseX && x < baseX + 16 &&
           z >= baseZ && z < baseZ + 16;
}

bool ChunkLocalDecorationTarget::isStructureReserved(int_t x, int_t y, int_t z) const
{
    return structureAvoidanceEnabled && structureBounds != nullptr &&
           StructureReservation::contains(*structureBounds, x, y, z);
}

int_t ChunkLocalDecorationTarget::getBlockId(int_t x, int_t y, int_t z) const
{
    if (y < 0 || y >= BUFFER_HEIGHT || !contains(x, z))
        return 0;
    if (isStructureReserved(x, y, z))
        return Block::stone->blockID;
    return blocks[index(x - baseX, y, z - baseZ)] & 0xff;
}

int_t ChunkLocalDecorationTarget::getBlockMetadata(int_t x, int_t y, int_t z) const
{
    if (y < 0 || y >= BUFFER_HEIGHT || !contains(x, z))
        return 0;
    return metadata[index(x - baseX, y, z - baseZ)] & 0xf;
}

namespace
{
    std::uint64_t spillKey(int_t chunkX, int_t chunkZ)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunkX)) << 32) |
               static_cast<std::uint32_t>(chunkZ);
    }

    // Only what makes a tree whole. Ore/dirt veins also cross borders, but
    // nobody sees a clipped vein, and keeping them would multiply the store.
    // Ids: 17 log, 18 leaves, 99/100 huge mushroom, 106 vine, 127 cocoa.
    bool isTreeBlock(int_t blockId)
    {
        return blockId == 17 || blockId == 18 || blockId == 99 || blockId == 100 ||
               blockId == 106 || blockId == 127;
    }
}

bool ChunkLocalDecorationTarget::spillMayReplace(int_t existingId, int_t newId)
{
    // Same rule the tree generators use: leaves only into air, a log may
    // also take a leaf (two canopies meeting). Never overwrite terrain or a
    // block the player may have placed since.
    return existingId == 0 || (existingId == 18 && newId == 17);
}

void ChunkLocalDecorationTarget::recordSpill(int_t x, int_t y, int_t z, int_t blockId, int_t blockMetadata)
{
    if (!isTreeBlock(blockId) || spillCount >= SPILL_LIMIT)
        return;
    std::vector<std::uint32_t> &list = spills[spillKey(x >> 4, z >> 4)];
    list.push_back(static_cast<std::uint32_t>(x & 0xf) |
                   static_cast<std::uint32_t>(z & 0xf) << 4 |
                   static_cast<std::uint32_t>(y & 0xff) << 8 |
                   static_cast<std::uint32_t>(blockId & 0xff) << 16 |
                   static_cast<std::uint32_t>(blockMetadata & 0xf) << 24);
    ++spillCount;
}

void ChunkLocalDecorationTarget::applySpillsToBuffer()
{
    if (blocks == nullptr)
        return;
    auto found = spills.find(spillKey(baseX >> 4, baseZ >> 4));
    if (found == spills.end())
        return;
    for (std::uint32_t entry : found->second)
    {
        const int_t localX = entry & 0xf;
        const int_t localZ = (entry >> 4) & 0xf;
        const int_t y = (entry >> 8) & 0xff;
        const int_t blockId = (entry >> 16) & 0xff;
        if (y >= BUFFER_HEIGHT)
            continue;
        const std::size_t at = index(localX, y, localZ);
        if (!spillMayReplace(blocks[at] & 0xff, blockId))
            continue;
        blocks[at] = static_cast<byte_t>(blockId);
        metadata[at] = static_cast<byte_t>((entry >> 24) & 0xf);
    }
    spillCount -= found->second.size();
    spills.erase(found);
}

bool ChunkLocalDecorationTarget::takeSpills(int_t chunkX, int_t chunkZ, std::vector<std::uint32_t> &out)
{
    auto found = spills.find(spillKey(chunkX, chunkZ));
    if (found == spills.end())
        return false;
    out.swap(found->second);
    spillCount -= out.size();
    spills.erase(found);
    return true;
}

bool ChunkLocalDecorationTarget::setBlock(int_t x, int_t y, int_t z, int_t blockId, int_t blockMetadata)
{
    if (y >= 0 && y < BUFFER_HEIGHT && blocks != nullptr && !contains(x, z) &&
        blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE)
    {
        recordSpill(x, y, z, blockId, blockMetadata);
        return false;
    }
    if (y < 0 || y >= BUFFER_HEIGHT || !contains(x, z))
        return false;
    if (blockId < 0 || blockId >= Block::BLOCK_REGISTRY_SIZE || isStructureReserved(x, y, z))
        return false;
    const std::size_t at = index(x - baseX, y, z - baseZ);
    blocks[at] = static_cast<byte_t>(blockId);
    metadata[at] = static_cast<byte_t>(blockMetadata & 0xf);
    return true;
}

int_t ChunkLocalDecorationTarget::getHeightValue(int_t x, int_t z) const
{
    if (!contains(x, z))
        return 0;
    const byte_t *column = blocks + index(x - baseX, 0, z - baseZ);
    for (int_t y = BUFFER_HEIGHT - 1; y >= 0; --y)
    {
        const int_t blockId = column[y] & 0xff;
        if (blockId != 0 && Block::lightOpacity[blockId] != 0)
            return y + 1;
    }
    return 0;
}

int_t ChunkLocalDecorationTarget::getTopSolidOrLiquidBlock(int_t x, int_t z) const
{
    if (!contains(x, z))
        return -1;
    const byte_t *column = blocks + index(x - baseX, 0, z - baseZ);
    for (int_t y = BUFFER_HEIGHT - 1; y > 0; --y)
    {
        const int_t blockId = column[y] & 0xff;
        if (blockId <= 0)
            continue;
        Block *block = Block::blocksList[blockId];
        if (block != nullptr && block->blockMaterial->getIsSolid() && block->blockMaterial != Material::leaves)
            return y + 1;
    }
    return -1;
}
