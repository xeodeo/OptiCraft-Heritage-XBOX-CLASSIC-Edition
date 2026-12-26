#include "platform/WorkProfiler.h"
#include "platform/ExtendedProfiler.h"
#include "AnvilChunkLoader.h"
#include "NewFeatures.h"

#include <algorithm>
#include <memory>
#include <streambuf>
#include <stdexcept>
#include <utility>

#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "java/System.h"
#include "java/IOUtil.h"
#include "platform/chunks/ChunkMemoryPolicy.h"
#include "Block.h"
#include "AnvilChunkLoaderPending.h"
#include "Chunk.h"
#include "CompressedStreamTools.h"
#include "Entity.h"
#include "EntityList.h"
#include "ExtendedBlockStorage.h"
#include "IMob.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "Nether1165Generator.h"
#include "NextTickListEntry.h"
#include "RegionFile.h"
#include "RegionFileCache.h"
#include "TileEntity.h"
#include "ThreadedFileIOBase.h"
#include "World.h"
#include "WorldHeight.h"
#include "java/Arithmetic.h"
#include "WorldInfo.h"
#include "WorldProvider.h"
#include "mods/ModManager.h"
#ifdef PS2_PLATFORM
#include "ps2/storage/save/Ps2SaveFileSystem.h"

#endif

#if PLATFORM_XBOX || PLATFORM_PS2
// Where a slow chunk save spends its time (user 26-11: ~80 chunks at 80-146 ms each froze the
// game ~8 s on every trip through a Nether portal). Filled by writeChunkToLevel, printed by
// the "slow chunk save" line.
static double s_saveSectionsMs, s_saveEntitiesMs, s_saveTilesMs, s_saveTicksMs;
static int s_saveEntityCount, s_saveTileCount, s_saveTickCount;
#endif

namespace
{
static bool isStorageDisabledPath(const std::string &path)
{
#ifdef PS2_PLATFORM
    return Ps2SaveFileSystem::isDisabledPath(path);
#else
    (void)path;
    return false;
#endif
}

class VectorInputBuffer : public std::streambuf
{
public:
    explicit VectorInputBuffer(std::vector<byte_t> &bytes)
    {
        char *begin = reinterpret_cast<char *>(bytes.data());
        setg(begin, begin, begin + bytes.size());
    }
};

class VectorInputStream : public std::istream
{
public:
    explicit VectorInputStream(std::vector<byte_t> &bytes)
        : std::istream(nullptr), buffer(bytes)
    {
        rdbuf(&buffer);
    }
private:
    VectorInputBuffer buffer;
};

class VectorOutputBuffer : public std::streambuf
{
public:
    explicit VectorOutputBuffer(std::vector<byte_t> &bytes) : bytes(bytes)
    {
        bytes.clear();
    }

protected:
    int_type overflow(int_type ch) override
    {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        bytes.push_back((byte_t)ch);
        return ch;
    }

    std::streamsize xsputn(const char *src, std::streamsize count) override
    {
        if (count > 0)
        {
            bytes.insert(bytes.end(), reinterpret_cast<const byte_t *>(src),
                         reinterpret_cast<const byte_t *>(src) + count);
        }
        return count;
    }

private:
    std::vector<byte_t> &bytes;
};

class VectorOutputStream : public std::ostream
{
public:
    explicit VectorOutputStream(std::vector<byte_t> &bytes)
        : std::ostream(nullptr), buffer(bytes)
    {
        rdbuf(&buffer);
    }
private:
    VectorOutputBuffer buffer;
};
}

AnvilChunkLoader::AnvilChunkLoader(const std::string &worldDir, bool readOnlyValue)
    : worldDir(worldDir), storageDisabled(isStorageDisabledPath(worldDir)), readOnly(readOnlyValue)
{
}

AnvilChunkLoader::~AnvilChunkLoader()
{
    ThreadedFileIOBase::threadedIOInstance.cancelTask(this);
    std::lock_guard<std::mutex> guard(pendingMutex);
    for (AnvilChunkLoaderPending *pending : pendingSaves)
        delete pending;
    pendingSaves.clear();
    pendingCoordinates.clear();
}

Chunk *AnvilChunkLoader::loadChunk(World *world, int_t x, int_t z, ChunkLoadStatus *status)
{
    if (status != nullptr)
        *status = ChunkLoadStatus::Missing;

    try
    {
        const ChunkCoordIntPair position(x, z);
        std::vector<byte_t> pendingBytes;
        if (copyPendingChunkData(position, pendingBytes))
        {
            VectorInputStream pendingStream(pendingBytes);
            std::unique_ptr<NBTTagCompound> pending;
            {
                PlatformLoadWorkScope nbtWork(PlatformLoadWork::Nbt);
                pending.reset(CompressedStreamTools::readCompound(pendingStream));
            }
            return loadChunkFromCompound(world, x, z, pending.get(), status);
        }

        if (storageDisabled)
            return nullptr;

        std::shared_ptr<RegionFile> region = RegionFileCache::acquireRegionFile(
            worldDir, x, z, RegionFileCache::Format::Anvil, readOnly);
        RegionFile::ReadStatus readStatus = RegionFile::ReadStatus::Missing;
        if (!region->getChunkData(x & 31, z & 31, readScratch, &readStatus))
        {
            if (status != nullptr && readStatus != RegionFile::ReadStatus::Missing)
                *status = ChunkLoadStatus::ReadError;
            return nullptr;
        }

        VectorInputStream stream(readScratch);
        std::unique_ptr<NBTTagCompound> root;
        {
            PlatformLoadWorkScope nbtWork(PlatformLoadWork::Nbt);
            root.reset(CompressedStreamTools::readCompound(stream));
        }
        return loadChunkFromCompound(world, x, z, root.get(), status);
    }
    catch (const std::exception &e)
    {
        MC_LOG_ERROR("chunk", "Invalid Anvil chunk %d,%d: %s\n", x, z, e.what());
        if (status != nullptr)
            *status = ChunkLoadStatus::ReadError;
        return nullptr;
    }
    catch (...)
    {
        MC_LOG_ERROR("chunk", "Invalid Anvil chunk %d,%d\n", x, z);
        if (status != nullptr)
            *status = ChunkLoadStatus::ReadError;
        return nullptr;
    }
}

bool AnvilChunkLoader::isChunkSaved(int_t x, int_t z)
{
    {
        std::lock_guard<std::mutex> guard(pendingMutex);
        if (pendingCoordinates.find(ChunkCoordIntPair(x, z)) != pendingCoordinates.end())
            return true;
    }
    if (storageDisabled)
        return false;

    // Same acquisition as loadChunk(), so this reads the header of the
    // RegionFile the writer updates rather than a second, stale instance.
    std::shared_ptr<RegionFile> region = RegionFileCache::acquireRegionFile(
        worldDir, x, z, RegionFileCache::Format::Anvil, readOnly);
    return region != nullptr && region->hasChunk(x & 31, z & 31);
}

Chunk *AnvilChunkLoader::loadChunkFromCompound(World *world, int_t expectedX, int_t expectedZ,
                                                NBTTagCompound *root, ChunkLoadStatus *status)
{
    PlatformLoadWorkScope decodeWork(PlatformLoadWork::ChunkDecode);
    if (root == nullptr || !root->hasKey("Level"))
        return nullptr;

    NBTTagCompound *level = root->getCompoundTag("Level");
    if (level == nullptr || !level->hasKey("Sections"))
        return nullptr;

    if (readOnly)
    {
        const int_t storedX = level->getInteger("xPos");
        const int_t storedZ = level->getInteger("zPos");
        if (storedX != expectedX || storedZ != expectedZ)
        {
            MC_LOG_WARN("chunk", "Anvil chunk %d,%d belongs to %d,%d; relocating chunk coordinates\n",
                        expectedX, expectedZ, storedX, storedZ);
            level->setInteger("xPos", expectedX);
            level->setInteger("zPos", expectedZ);
        }
    }

    Chunk *chunk = readChunkFromLevel(world, level);
    if (chunk == nullptr)
        return nullptr;

    if (!readOnly && !chunk->isAtLocation(expectedX, expectedZ))
    {
        MC_LOG_WARN("chunk", "Anvil chunk %d,%d belongs to %d,%d; relocating chunk coordinates\n",
                    expectedX, expectedZ, chunk->xPosition, chunk->zPosition);
        level->setInteger("xPos", expectedX);
        level->setInteger("zPos", expectedZ);
        delete chunk;
        chunk = readChunkFromLevel(world, level);
        if (chunk == nullptr)
        {
            if (status != nullptr)
                *status = ChunkLoadStatus::ReadError;
            return nullptr;
        }
    }

    chunk->removeUnknownBlocks();
    if (status != nullptr)
        *status = ChunkLoadStatus::Loaded;
    return chunk;
}

void AnvilChunkLoader::saveChunk(World *world, Chunk *chunk)
{
    if (world == nullptr || chunk == nullptr || storageDisabled || readOnly)
        return;

#if PLATFORM_XBOX
    const long freeKb = platformHeapFreeKb();
    if (freeKb >= 0 && freeKb < 1536)
    {
        MC_LOG_WARN("chunk", "Skipping Anvil chunk save %d,%d under critical memory (%ldKB free)\n",
                    chunk->xPosition, chunk->zPosition, freeKb);
        return;
    }
#endif

#if PLATFORM_XBOX || PLATFORM_PS2
    const long_t saveT0 = System::nanoTime();
#endif
    world->checkSessionLock();
#if PLATFORM_XBOX || PLATFORM_PS2
    const long_t saveT1 = System::nanoTime();
#endif

    try
    {
        std::unique_ptr<NBTTagCompound> root(new NBTTagCompound());
        NBTTagCompound *level = new NBTTagCompound();
        root->setTag("Level", level);
        writeChunkToLevel(chunk, world, level);
#if PLATFORM_XBOX || PLATFORM_PS2
        const long_t saveT2 = System::nanoTime();
        struct SaveTrace
        {
            long_t t0, t1, t2; int_t x, z;
            ~SaveTrace()
            {
                const long_t t3 = System::nanoTime();
                // PS2: lower bar, a 15 ms stall is already a visible hitch at 30 fps
                // (user 02-12-2026: lag only when the world saves to the memory card).
#if XBOX_AUTOPILOT
                const long_t slowSaveNs = 0LL;   // test builds log every save, for the split of a normal one
#else
                const long_t slowSaveNs = PLATFORM_PS2 ? 15000000LL : 50000000LL;
#endif
                if (t3 - t0 > slowSaveNs)
                    MC_LOG_WARN("chunk", "slow chunk save %d,%d: lock=%.1fms nbt=%.1fms queue/compress=%.1fms"
                                " [sections=%.1f entities=%.1f(%d) tiles=%.1f(%d) ticks=%.1f(%d) freeKB=%ld]\n", x, z,
                                (t1 - t0) / 1e6, (t2 - t1) / 1e6, (t3 - t2) / 1e6, s_saveSectionsMs, s_saveEntitiesMs,
                                s_saveEntityCount, s_saveTilesMs, s_saveTileCount, s_saveTicksMs, s_saveTickCount,
                                platformHeapFreeKb());
            }
        } saveTrace{saveT0, saveT1, saveT2, chunk->xPosition, chunk->zPosition};
#endif

#if XBOX_ASYNC_CHUNK_IO
        queueChunkToSaveNBT(ChunkCoordIntPair(chunk->xPosition, chunk->zPosition), std::move(root));
#else
        std::vector<byte_t> serialized;
#ifdef PS2_PLATFORM
        serialized.reserve(64 * 1024);
#endif
        VectorOutputStream stream(serialized);
        CompressedStreamTools::writeCompound(root.get(), stream);
        if (!stream.good())
            throw std::runtime_error("Failed to serialize Anvil chunk");

        // Drop the NBT object graph before the save waits in the worker queue.
        // A queued chunk now owns one contiguous byte vector instead of dozens
        // of separately allocated tag/list/array objects, which matters on the
        // PS2's fragmentation-sensitive heap while terrain is streaming.
        root.reset();
        queueChunkToSave(ChunkCoordIntPair(chunk->xPosition, chunk->zPosition), std::move(serialized));
#endif
    }
    catch (const std::exception &e)
    {
        MC_LOG_ERROR("chunk", "Failed to queue Anvil chunk %d,%d: %s\n",
                     chunk->xPosition, chunk->zPosition, e.what());
    }
    catch (...)
    {
        MC_LOG_ERROR("chunk", "Failed to queue Anvil chunk %d,%d: unknown exception\n",
                     chunk->xPosition, chunk->zPosition);
    }
}


namespace
{
// Console log 09-12-2026: saving a chunk next to flowing lava took 60-200 ms,
// almost all of it in "ticks" (192 ms for 607 pending ticks). Each tick was an
// NBTTagCompound with six named NBTTagInts: ~20 small allocations per tick on
// the Xbox heap, on the game thread. This tag keeps the six ints packed and
// writes the exact bytes NBTTagList-of-compounds would (Java 1.5.2 TileTicks:
// i, x, y, z, t, p), so the region file is unchanged. Reading back goes
// through the normal NBT reader, which builds a plain NBTTagList; the pending
// save path re-serializes through writeTagContents, so it sees the same bytes.
class PackedTileTicksTag : public NBTBase
{
public:
    struct Tick { int_t i, x, y, z, t, p; };
    std::vector<Tick> ticks;

    void writeTagContents(std::ostream &out) override
    {
        static const jstring kKeys[6] = { jstring("i"), jstring("x"), jstring("y"), jstring("z"), jstring("t"), jstring("p") };
        IOUtil::writeByte(out, ticks.empty() ? 1 : 10);   // NBTTagList: element type (1 when empty, as NBTTagList)
        IOUtil::writeInt(out, static_cast<int_t>(ticks.size()));
        for (const Tick &tick : ticks)
        {
            const int_t values[6] = { tick.i, tick.x, tick.y, tick.z, tick.t, tick.p };
            for (int k = 0; k < 6; ++k)
            {
                IOUtil::writeByte(out, 3);                // NBTTagInt
                IOUtil::writeUTF(out, kKeys[k]);
                IOUtil::writeInt(out, values[k]);
            }
            IOUtil::writeByte(out, 0);                    // end of compound
        }
    }
    void readTagContents(std::istream &) override
    {
        throw std::runtime_error("PackedTileTicksTag is write-only");
    }
    byte_t getType() override { return 9; }
    NBTBase *copy() override
    {
        PackedTileTicksTag *copy = new PackedTileTicksTag();
        copy->setKey(getKey());
        copy->ticks = ticks;
        return copy;
    }
};
}

void AnvilChunkLoader::writeChunkToLevel(Chunk *chunk, World *world, NBTTagCompound *level)
{
#if PLATFORM_XBOX || PLATFORM_PS2
    long_t stageT = System::nanoTime();
    s_saveEntityCount = s_saveTileCount = s_saveTickCount = 0;
#endif
    level->setInteger("xPos", chunk->xPosition);
    level->setInteger("zPos", chunk->zPosition);
    level->setLong("LastUpdate", world->getTotalWorldTime());
    level->setIntArray("HeightMap", std::vector<int_t>(chunk->heightMap, chunk->heightMap + 256));
    level->setBoolean("TerrainPopulated", chunk->isTerrainPopulated);
    level->setLong("InhabitedTime", chunk->inhabitedTime); // Java 1.6.4 AnvilChunkLoader

    NBTTagList *sections = new NBTTagList();
    ExtendedBlockStorage **storage = chunk->getBlockStorageArray();
    for (int_t sectionIndex = 0; sectionIndex < Chunk::SECTION_COUNT; ++sectionIndex)
    {
        ExtendedBlockStorage *section = storage[sectionIndex];
        if (section == nullptr || section->func_48700_f() == 0)
            continue;

        NBTTagCompound *tag = new NBTTagCompound();
        tag->setByte("Y", (byte_t)(section->getYLocation() >> 4));
        tag->setByteArray("Blocks", section->func_48692_g());
        if (const NibbleArray *add = section->getBlockMSBArray())
            tag->setByteArray("Add", add->data);
        tag->setByteArray("Data", section->func_48697_j().data);
        tag->setByteArray("SkyLight", section->getSkylightArray().data);
        tag->setByteArray("BlockLight", section->getBlocklightArray().data);
        sections->appendTag(tag);
    }
    level->setTag("Sections", sections);
#if PLATFORM_XBOX || PLATFORM_PS2
    { const long_t now = System::nanoTime(); s_saveSectionsMs = (now - stageT) / 1e6; stageT = now; }
#endif
    level->setByteArray("Biomes", chunk->getBiomeArray());

    chunk->hasEntities = false;
    NBTTagList *entitiesTag = new NBTTagList();
    for (int_t sectionIndex = 0; sectionIndex < Chunk::SECTION_COUNT; ++sectionIndex)
    {
        for (Entity *entity : chunk->entities[sectionIndex])
        {
            if (entity == nullptr)
                continue;

            // Chunk entity buckets are non-owning indexes. Java's GC made a stale
            // reference survivable; in C++ it is a use-after-free as soon as the
            // save path calls a virtual method on it. Validate the raw address
            // against World's authoritative live list before dereferencing it.
            if (!world->isLoadedEntityPointer(entity))
            {
                MC_LOG_ERROR("chunk",
                    "Skipping stale entity pointer while saving chunk %d,%d section=%d ptr=%p\n",
                    chunk->xPosition, chunk->zPosition, sectionIndex, (void *)entity);
                continue;
            }

            // A live entity indexed in the wrong chunk/section is also evidence
            // of a stale duplicate. Serialize only the authoritative bucket.
            if (!entity->addedToChunk || entity->chunkCoordX != chunk->xPosition ||
                entity->chunkCoordZ != chunk->zPosition || entity->chunkCoordY != sectionIndex)
            {
                MC_LOG_WARN("chunk",
                    "Skipping misindexed entity id=%d saveChunk=%d,%d/%d entityChunk=%d,%d/%d added=%d\n",
                    entity->entityId, chunk->xPosition, chunk->zPosition, sectionIndex,
                    entity->chunkCoordX, entity->chunkCoordZ, entity->chunkCoordY,
                    entity->addedToChunk ? 1 : 0);
                continue;
            }

            chunk->hasEntities = true;
            NBTTagCompound *entityTag = new NBTTagCompound();
            if (entity->addEntityID(entityTag))
                entitiesTag->appendTag(entityTag);
            else
                delete entityTag;
        }
    }
    // Preserve dormant entities belonging to currently disabled mods verbatim.
    for (NBTTagCompound *dormant : chunk->dormantModEntities)
    {
        if (dormant == nullptr)
            continue;
        NBTTagCompound *copy = dynamic_cast<NBTTagCompound *>(dormant->copy());
        if (copy != nullptr)
        {
            entitiesTag->appendTag(copy);
            chunk->hasEntities = true;
        }
    }
    level->setTag("Entities", entitiesTag);
#if PLATFORM_XBOX || PLATFORM_PS2
    { const long_t now = System::nanoTime(); s_saveEntitiesMs = (now - stageT) / 1e6; stageT = now;
      s_saveEntityCount = static_cast<int>(entitiesTag->tagCount()); }
#endif

    NBTTagList *tileEntitiesTag = new NBTTagList();
    for (const ChunkPosition &position : chunk->chunkTileEntityOrder.valuesInIterationOrder())
    {
        auto it = chunk->chunkTileEntityMap.find(position);
        if (it == chunk->chunkTileEntityMap.end() || it->second == nullptr)
            continue;
        TileEntity *tileEntity = it->second;
        if (!world->isLoadedTileEntityPointer(tileEntity))
        {
            MC_LOG_ERROR("chunk",
                "Skipping stale tile entity pointer while saving chunk %d,%d ptr=%p\n",
                chunk->xPosition, chunk->zPosition, (void *)tileEntity);
            continue;
        }
        if (JavaArithmetic::intShr(tileEntity->xCoord, 4) != chunk->xPosition ||
            JavaArithmetic::intShr(tileEntity->zCoord, 4) != chunk->zPosition ||
            tileEntity->yCoord < 0 || tileEntity->yCoord >= WorldHeight::HEIGHT)
        {
            MC_LOG_WARN("chunk",
                "Skipping misindexed tile entity saveChunk=%d,%d tile=%d,%d,%d ptr=%p\n",
                chunk->xPosition, chunk->zPosition, tileEntity->xCoord, tileEntity->yCoord,
                tileEntity->zCoord, (void *)tileEntity);
            continue;
        }
        NBTTagCompound *tileTag = new NBTTagCompound();
        tileEntity->writeToNBT(tileTag);
        tileEntitiesTag->appendTag(tileTag);
    }
    level->setTag("TileEntities", tileEntitiesTag);
#if PLATFORM_XBOX || PLATFORM_PS2
    { const long_t now = System::nanoTime(); s_saveTilesMs = (now - stageT) / 1e6; stageT = now;
      s_saveTileCount = static_cast<int>(tileEntitiesTag->tagCount()); }
    s_saveTicksMs = 0.0;
#endif

    std::vector<NextTickListEntry *> pending = world->getPendingBlockUpdates(chunk, false);
    if (!pending.empty())
    {
        const long_t now = world->getTotalWorldTime();
        PackedTileTicksTag *ticks = new PackedTileTicksTag();
        ticks->ticks.reserve(pending.size());
        for (NextTickListEntry *entry : pending)
        {
            if (entry == nullptr)
                continue;
            ticks->ticks.push_back({ entry->blockID, entry->xCoord, entry->yCoord, entry->zCoord,
                                     JavaArithmetic::longToInt(JavaArithmetic::longSub(entry->scheduledTime, now)),
                                     entry->priority });
        }
        level->setTag("TileTicks", ticks);
#if PLATFORM_XBOX || PLATFORM_PS2
        s_saveTicksMs = (System::nanoTime() - stageT) / 1e6;
        s_saveTickCount = static_cast<int>(ticks->ticks.size());
#endif
    }
}

Chunk *AnvilChunkLoader::readChunkFromLevel(World *world, NBTTagCompound *level)
{
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    const std::uint32_t blocksStart = platformProfileRenderPhaseBegin();
#endif
    const int_t x = level->getInteger("xPos");
    const int_t z = level->getInteger("zPos");
    std::unique_ptr<Chunk> chunk(new Chunk(world, x, z));
    chunk->isTerrainPopulated = level->getBoolean("TerrainPopulated");
    chunk->inhabitedTime = level->getLong("InhabitedTime");

    std::vector<int_t> heightMap = level->getIntArray("HeightMap");
    if (heightMap.size() == 256)
        std::copy(heightMap.begin(), heightMap.end(), chunk->heightMap);

    NBTTagList *sections = level->getTagList("Sections");
    ExtendedBlockStorage **storage = chunk->getBlockStorageArray();
    for (int_t index = 0; index < sections->tagCount(); ++index)
    {
        NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(sections->tagAt(index));
        if (tag == nullptr)
            continue;

        const int_t sectionY = ((int_t)tag->getByte("Y")) & 0xff;
        if (sectionY < 0 || sectionY >= Chunk::SECTION_COUNT)
            continue;

        auto readSectionArray = [this, tag](const jstring &name)
        {
            return readOnly ? tag->takeByteArray(name) : tag->getByteArray(name);
        };

        std::vector<byte_t> blocks = readSectionArray("Blocks");
        std::unique_ptr<NibbleArray> add;
        if (tag->hasKey("Add"))
            add.reset(new NibbleArray(readSectionArray("Add"), 4));

        NibbleArray metadata(readSectionArray("Data"), 4);
        // 1.6.4: worlds shared with the 1.5.2 build may hold NewFeatures
        // terracotta / hay / coal block ids; turn them into the Java 1.6.4
        // blocks. Ids above 255 need the Add array, so plain sections skip this.
        if (add && add->data.size() * 2 >= blocks.size() && metadata.data.size() * 2 >= blocks.size())
            NewFeatures::remapSectionToJava164(blocks, add->data, metadata.data);
        NibbleArray blockLight(readSectionArray("BlockLight"), 4);
        NibbleArray skyLight(readSectionArray("SkyLight"), 4);

        std::unique_ptr<ExtendedBlockStorage> section(new ExtendedBlockStorage(
            sectionY << 4, std::move(blocks), std::move(add), std::move(metadata),
            std::move(blockLight), std::move(skyLight)));
        section->func_48708_d();

        const bool hasSky = world == nullptr || world->worldProvider == nullptr || !world->worldProvider->hasNoSky;
        if (readOnly && ChunkMemoryPolicy::canDiscardEmptyAnvilSection(
                section->func_48700_f(), hasSky,
                section->getBlocklightArray().data, section->getSkylightArray().data))
        {
            delete storage[sectionY];
            storage[sectionY] = nullptr;
            continue;
        }

        delete storage[sectionY];
        storage[sectionY] = section.release();
    }

    if (level->hasKey("Biomes"))
    {
        std::vector<byte_t> biomes = level->getByteArray("Biomes");
        // 1.7.10: Nether chunks saved by the 1.6.4 build hold the 1.16.5 Nether biomes as
        // 23..27, which 1.7.10 gives to overworld biomes (BiomeGenBase.java:156-173). Those
        // ids never appear in a 1.7.10 Nether, so any of them there is an old chunk: move it
        // to the new base. Safe to run again on an already converted chunk.
        if (world != nullptr && world->worldProvider != nullptr && world->worldProvider->isHellWorld)
        {
            for (byte_t &b : biomes)
            {
                const int_t id = b & 0xff;
                if (id >= Nether1165::OLD_BIOME_ID_BASE_164 &&
                    id < Nether1165::OLD_BIOME_ID_BASE_164 + Nether1165::BIOME_COUNT)
                    b = static_cast<byte_t>(id - Nether1165::OLD_BIOME_ID_BASE_164 + Nether1165::BIOME_ID_BASE);
            }
        }
        chunk->setBiomeArray(std::move(biomes));
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    platformProfileChunkDecode(blocksStart, PlatformChunkDecodeStage::Blocks);
#endif

    if (heightMap.size() != 256)
    {
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        const std::uint32_t lightingStart = platformProfileRenderPhaseBegin();
#endif
        chunk->generateSkylightMap();
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
        platformProfileChunkDecode(lightingStart, PlatformChunkDecodeStage::Lighting);
#endif
    }

#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    const std::uint32_t entityDecodeStart = platformProfileRenderPhaseBegin();
#endif
    if (level->hasKey("Entities"))
    {
        NBTTagList *entities = level->getTagList("Entities");
        for (int_t index = 0; index < entities->tagCount(); ++index)
        {
            NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(entities->tagAt(index));
            if (tag == nullptr)
                continue;
            const std::string entId = tag->getString("id");
            if (!ModManager::isEntityIdAllowed(entId))
            {
                NBTTagCompound *copy = dynamic_cast<NBTTagCompound *>(tag->copy());
                if (copy != nullptr)
                    chunk->addDormantModEntity(copy);
                continue;
            }
            Entity *entity = EntityList::createEntityFromNBT(tag, world);
            if (entity == nullptr)
                continue;

            chunk->addEntity(entity);
            chunk->hasEntities = true;
        }
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    platformProfileChunkDecode(entityDecodeStart, PlatformChunkDecodeStage::Entities);
    const std::uint32_t tileEntityDecodeStart = platformProfileRenderPhaseBegin();
#endif

    if (level->hasKey("TileEntities"))
    {
        NBTTagList *tileEntities = level->getTagList("TileEntities");
        for (int_t index = 0; index < tileEntities->tagCount(); ++index)
        {
            NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(tileEntities->tagAt(index));
            if (tag == nullptr)
                continue;
            TileEntity *tile = TileEntity::createAndLoadEntity(tag);
            if (tile != nullptr)
                chunk->addTileEntity(tile);
        }
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    platformProfileChunkDecode(tileEntityDecodeStart, PlatformChunkDecodeStage::TileEntities);
    const std::uint32_t tileTickDecodeStart = platformProfileRenderPhaseBegin();
#endif

    if (level->hasKey("TileTicks"))
    {
        NBTTagList *ticks = level->getTagList("TileTicks");
        for (int_t index = 0; index < ticks->tagCount(); ++index)
        {
            NBTTagCompound *tag = dynamic_cast<NBTTagCompound *>(ticks->tagAt(index));
            if (tag == nullptr)
                continue;
            world->scheduleBlockUpdateFromLoad(
                tag->getInteger("x"), tag->getInteger("y"), tag->getInteger("z"),
                tag->getInteger("i"), tag->getInteger("t"), tag->getInteger("p"));
        }
    }
#if PLATFORM_PS2 && MC_LOG_LEVEL > 2
    platformProfileChunkDecode(tileTickDecodeStart, PlatformChunkDecodeStage::TileTicks);
#endif

    return chunk.release();
}

void AnvilChunkLoader::saveExtraChunkData(World *world, Chunk *chunk)
{
    (void)world;
    (void)chunk;
}

void AnvilChunkLoader::addRandomArmor()
{
    chunkTick();
}

void AnvilChunkLoader::chunkTick()
{
}

bool AnvilChunkLoader::copyPendingChunkData(const ChunkCoordIntPair &position, std::vector<byte_t> &out)
{
    std::unique_lock<std::mutex> guard(pendingMutex);
    if (pendingCoordinates.find(position) == pendingCoordinates.end())
        return false;

    // A queued (newer) save wins. Otherwise the only copy is the one the IO
    // thread is writing: wait until it reaches the region file, which the
    // caller then reads.
    bool queued = false;
    for (AnvilChunkLoaderPending *pending : pendingSaves)
    {
        if (pending != nullptr && pending->chunkPosition == position)
        {
            queued = true;
            break;
        }
    }
    if (!queued)
    {
        writingDone.wait(guard, [this, &position]
        {
            return writingPending == nullptr || !(writingPending->chunkPosition == position);
        });
        return false;
    }

    for (AnvilChunkLoaderPending *pending : pendingSaves)
    {
        if (pending != nullptr && pending->chunkPosition == position)
        {
            if (pending->nbtRoot != nullptr)
            {
                std::vector<byte_t> serialized;
                VectorOutputStream stream(serialized);
                CompressedStreamTools::writeCompound(pending->nbtRoot.get(), stream);
                pending->serializedData = std::move(serialized);
                pending->nbtRoot.reset();
            }
            if (!pending->serializedData.empty())
            {
                out = pending->serializedData;
                return true;
            }
        }
    }
    return false;
}

void AnvilChunkLoader::queueChunkToSave(const ChunkCoordIntPair &position, std::vector<byte_t> serialized)
{
    if (serialized.empty() || storageDisabled || readOnly)
        return;

    bool queueWorker = false;
    {
        std::lock_guard<std::mutex> guard(pendingMutex);
        if (pendingCoordinates.find(position) != pendingCoordinates.end())
        {
            for (AnvilChunkLoaderPending *pending : pendingSaves)
            {
                if (pending != nullptr && pending->chunkPosition == position)
                {
                    if (pending->serializedData.capacity() >= serialized.size())
                    {
                        pending->serializedData.assign(serialized.begin(), serialized.end());
                    }
                    else
                    {
                        pending->serializedData.swap(serialized);
                    }
                    return;
                }
            }
        }

        pendingSaves.push_back(new AnvilChunkLoaderPending(position, std::move(serialized)));
        pendingCoordinates.insert(position);
        queueWorker = true;
    }

    if (queueWorker)
        ThreadedFileIOBase::threadedIOInstance.queueIO(this);
}

void AnvilChunkLoader::queueChunkToSaveNBT(const ChunkCoordIntPair &position, std::unique_ptr<NBTTagCompound> nbt)
{
    if (nbt == nullptr || storageDisabled || readOnly)
        return;

    bool queueWorker = false;
    {
        std::lock_guard<std::mutex> guard(pendingMutex);
        if (pendingCoordinates.find(position) != pendingCoordinates.end())
        {
            for (AnvilChunkLoaderPending *pending : pendingSaves)
            {
                if (pending != nullptr && pending->chunkPosition == position)
                {
                    pending->nbtRoot = std::move(nbt);
                    pending->serializedData.clear();
                    return;
                }
            }
        }

        pendingSaves.push_back(new AnvilChunkLoaderPending(position, std::move(nbt)));
        pendingCoordinates.insert(position);
        queueWorker = true;
    }

    if (queueWorker)
        ThreadedFileIOBase::threadedIOInstance.queueIO(this);
}

void AnvilChunkLoader::writePendingChunk(AnvilChunkLoaderPending *pending)
{
    if (pending == nullptr || pending->serializedData.empty() || storageDisabled || readOnly)
        return;

    std::shared_ptr<RegionFile> region = RegionFileCache::acquireRegionFile(
        worldDir, pending->chunkPosition.chunkXPos, pending->chunkPosition.chunkZPos,
        RegionFileCache::Format::Anvil);
#if PLATFORM_PS2
    const long_t writeT0 = System::nanoTime();
#endif
    region->write(pending->chunkPosition.chunkXPos & 31, pending->chunkPosition.chunkZPos & 31,
                  pending->serializedData.data(), (int_t)pending->serializedData.size());
#if PLATFORM_PS2
    // Worker side of the memory-card lag hunt: how long one region write holds
    // the card (and its mutex, which a main-thread chunk read would wait on).
    const long_t writeNs = System::nanoTime() - writeT0;
    if (writeNs > 20000000LL)
        MC_LOG_WARN("chunk", "slow region write %d,%d: %.1fms bytes=%u\n",
                    pending->chunkPosition.chunkXPos, pending->chunkPosition.chunkZPos, writeNs / 1e6,
                    (unsigned)pending->serializedData.size());
#endif
}

bool AnvilChunkLoader::writeNextIO()
{
    AnvilChunkLoaderPending *pending = nullptr;
    {
        std::lock_guard<std::mutex> guard(pendingMutex);
        if (pendingSaves.empty())
            return false;
        pending = pendingSaves.front();
        pendingSaves.erase(pendingSaves.begin());
        writingPending = pending;
    }

    std::unique_ptr<AnvilChunkLoaderPending> ownedPending(pending);
    // Once written, the coordinate stops being pending unless a newer save of
    // the same chunk was queued meanwhile; a waiting load is then released.
    struct WriteDone
    {
        AnvilChunkLoader *loader;
        AnvilChunkLoaderPending *pending;
        ~WriteDone()
        {
            {
                std::lock_guard<std::mutex> guard(loader->pendingMutex);
                if (pending != nullptr)
                {
                    bool newer = false;
                    for (AnvilChunkLoaderPending *queued : loader->pendingSaves)
                    {
                        if (queued != nullptr && queued->chunkPosition == pending->chunkPosition)
                        {
                            newer = true;
                            break;
                        }
                    }
                    if (!newer)
                        loader->pendingCoordinates.erase(pending->chunkPosition);
                }
                loader->writingPending = nullptr;
            }
            loader->writingDone.notify_all();
        }
    } writeDone{this, pending};
    try
    {
        if (ownedPending != nullptr && ownedPending->nbtRoot != nullptr)
        {
            std::vector<byte_t> serialized;
#ifdef PS2_PLATFORM
            serialized.reserve(64 * 1024);
#endif
            VectorOutputStream stream(serialized);
            CompressedStreamTools::writeCompound(ownedPending->nbtRoot.get(), stream);
            ownedPending->serializedData = std::move(serialized);
            ownedPending->nbtRoot.reset();
        }
        writePendingChunk(ownedPending.get());
    }
    catch (const std::exception &e)
    {
        if (pending != nullptr)
        {
            MC_LOG_ERROR("chunk", "Failed to save queued Anvil chunk %d,%d: %s\n",
                         pending->chunkPosition.chunkXPos, pending->chunkPosition.chunkZPos, e.what());
        }
        else
        {
            MC_LOG_ERROR("chunk", "Failed to save queued Anvil chunk: %s\n", e.what());
        }
    }
    return true;
}

void AnvilChunkLoader::saveExtraData()
{
    ThreadedFileIOBase::threadedIOInstance.waitForFinish();
    RegionFileCache::clearCache();
}
