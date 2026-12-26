#include "SaveHandler.h"
#include "platform/Log.h"
#include "java/System.h"

#include "platform/PlatformConfig.h"
#include "platform/Storage.h"
#include "ChunkLoader.h"
#include "McRegionChunkLoader.h"
#include "CompressedStreamTools.h"
#include "NBTTagCompound.h"
#include "WorldInfo.h"
#include "WorldProvider.h"
#include "WorldProviderHell.h"
#include "MinecraftException.h"
#include "java/File.h"
#include "java/IOUtil.h"
#include "java/String.h"
#include "IThreadedFileIO.h"
#include "ThreadedFileIOBase.h"

#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <memory>
#include <sstream>
#include <vector>

namespace
{
void mkdirs(const std::string& path)
{
    PlatformStorage::mkdirs(path);
}

bool readWholeFile(const std::string& path, std::string& out)
{
    std::vector<unsigned char> bytes;
    if (!PlatformStorage::readFile(path, bytes))
        return false;
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

bool writeWholeFile(const std::string& path, const std::string& bytes)
{
    return PlatformStorage::writeFile(path, bytes.data(), bytes.size());
}

bool serializeWorldInfo(NBTTagCompound* root, std::string& out)
{
    try
    {
        std::ostringstream stream(std::ios::binary);
        CompressedStreamTools::writeGzippedCompoundToOutputStream(root, stream);
        out = stream.str();
        return !out.empty();
    }
    catch (...)
    {
        out.clear();
        return false;
    }
}

bool commitLevelDat(const std::string& saveDirectory, const std::string& bytes)
{
    const std::string current = PlatformStorage::join(saveDirectory, "level.dat");

    // PS2 Memory Card storage deliberately avoids rename. A single whole-file
    // replace is the native operation there; every other backend keeps the
    // vanilla level.dat_new -> level.dat_old -> level.dat commit sequence.
    if (!PlatformStorage::supportsAtomicRename())
        return writeWholeFile(current, bytes);

    const std::string next = PlatformStorage::join(saveDirectory, "level.dat_new");
    const std::string old = PlatformStorage::join(saveDirectory, "level.dat_old");
    if (!writeWholeFile(next, bytes))
        return false;

    if (PlatformStorage::exists(old))
        PlatformStorage::removeFile(old);
    if (PlatformStorage::exists(current) && !PlatformStorage::renameFile(current, old))
        return false;
    if (!PlatformStorage::renameFile(next, current))
        return false;
    if (PlatformStorage::exists(next))
        PlatformStorage::removeFile(next);
    return true;
}
}

bool SaveHandler::asyncLevelWrites = false;

namespace
{
#if XBOX_ASYNC_CHUNK_IO
// level.dat jobs for the file IO thread (the one that already compresses and
// writes chunks on this build). The NBT tree is built on the game thread --
// it reads the world and the player -- and handed over whole; the IO thread
// only gzips it and commits the file (level.dat_new -> level.dat_old ->
// level.dat). Jobs run in order.
class LevelDatWriter : public IThreadedFileIO
{
public:
    void submit(const std::string &directory, std::unique_ptr<NBTTagCompound> root)
    {
        {
            std::lock_guard<std::mutex> guard(mutex);
            jobs.emplace_back(directory, std::move(root));
            ++pending;
        }
        ThreadedFileIOBase::threadedIOInstance.queueIO(this);
    }

    bool writeNextIO() override
    {
        std::pair<std::string, std::unique_ptr<NBTTagCompound>> job;
        {
            std::lock_guard<std::mutex> guard(mutex);
            if (jobs.empty())
                return false;
            job = std::move(jobs.front());
            jobs.pop_front();
        }
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        const long_t t0 = System::nanoTime();
#endif
        std::string bytes;
        bool ok = false;
        try
        {
            ok = serializeWorldInfo(job.second.get(), bytes) && commitLevelDat(job.first, bytes);
        }
        catch (...)
        {
            // Out of memory here must not end the IO thread (the whole game)
            // nor leave `pending` up, which would hang the next drain(). The
            // previous level.dat stays, as when a synchronous write fails.
        }
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        MC_LOG_INFO("save", "level.dat on IO thread %s, %u bytes, %.1fms\n", ok ? "OK" : "FAIL",
                    (unsigned)bytes.size(), (double)(System::nanoTime() - t0) / 1.0e6);
#else
        (void)ok;
#endif
        job.second.reset();
        std::lock_guard<std::mutex> guard(mutex);
        --pending;
        return !jobs.empty();
    }

    // Game thread: returns once no level.dat job is queued or running.
    void drain()
    {
        while (pending.load() > 0)
            ThreadedFileIOBase::threadedIOInstance.waitForFinish();
    }

private:
    std::mutex mutex;
    std::deque<std::pair<std::string, std::unique_ptr<NBTTagCompound>>> jobs;
    std::atomic<int> pending{0};
};

LevelDatWriter &levelDatWriter()
{
    static LevelDatWriter writer;
    return writer;
}
#endif
}

SaveHandler::SaveHandler(const std::string &baseDir, const std::string &name, bool createPlayers, bool readOnlyValue) :
    saveDirectory(PlatformStorage::join(baseDir, name)),
    saveDirectoryName(name),
    playersDirectory(PlatformStorage::join(PlatformStorage::join(baseDir, name), "players")),
    dataDirectory(PlatformStorage::join(PlatformStorage::join(baseDir, name), "data")),
    readOnly(readOnlyValue)
{
    sessionTime = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (!readOnly)
    {
        mkdirs(saveDirectory);
        mkdirs(dataDirectory);
        if (createPlayers)
            mkdirs(playersDirectory);

        writeSessionLock();
    }
}

void SaveHandler::writeSessionLock()
{
    if (readOnly || !PlatformStorage::supportsSessionLocks())
        return;

    std::ostringstream stream(std::ios::binary);
    IOUtil::writeLong(stream, sessionTime);
    if (!stream.good() || !writeWholeFile(PlatformStorage::join(saveDirectory, "session.lock"), stream.str()))
        throw std::runtime_error("Failed to write session lock, aborting");
}

void SaveHandler::checkSessionLock()
{
    if (readOnly || !PlatformStorage::supportsSessionLocks())
        return;
#if PLATFORM_XBOX
    // Every chunk save used to re-read session.lock on the main thread. On FATX that read
    // waits behind the IO thread's region writes (1.5 s hitch seen on the real console when
    // a modified chunk was unloaded). Nothing else can open the save on a console, so check
    // at most every 30 s.
    const long_t nowMs = System::currentTimeMillis();
    if (lastSessionCheckMs != 0 && nowMs - lastSessionCheckMs >= 0 && nowMs - lastSessionCheckMs < 30000)
        return;
#endif

    try
    {
        std::string bytes;
        if (!readWholeFile(PlatformStorage::join(saveDirectory, "session.lock"), bytes))
            throw MinecraftException("Failed to check session lock, aborting");
        std::istringstream stream(bytes, std::ios::binary);
        const long_t timestamp = IOUtil::readLong(stream);
        if (!stream.good() && !stream.eof())
            throw MinecraftException("Failed to check session lock, aborting");
        if (timestamp != sessionTime)
            throw MinecraftException("The save is being accessed from another location, aborting");
#if PLATFORM_XBOX
        lastSessionCheckMs = System::currentTimeMillis();
#endif
    }
    catch (const MinecraftException&)
    {
        throw;
    }
    catch (...)
    {
        throw MinecraftException("Failed to check session lock, aborting");
    }
}

IChunkLoader* SaveHandler::getChunkLoader(WorldProvider *worldprovider)
{
#if PLATFORM_BOUNDED_WORLD
    if (dynamic_cast<WorldProviderHell*>(worldprovider))
        return new McRegionChunkLoader(PlatformStorage::join(saveDirectory, "DIM-1"));
    return new McRegionChunkLoader(saveDirectory);
#else
    if (dynamic_cast<WorldProviderHell*>(worldprovider))
    {
        const std::string dim1 = PlatformStorage::join(saveDirectory, "DIM-1");
        mkdirs(dim1);
        return new ChunkLoader(File::open(dim1), true);
    }
    return new ChunkLoader(File::open(saveDirectory), true);
#endif
}

WorldInfo* SaveHandler::loadWorldInfo()
{
    for (const std::string& name : { "level.dat", "level.dat_old" })
    {
        std::string bytes;
        if (!readWholeFile(PlatformStorage::join(saveDirectory, name), bytes) || bytes.empty())
            continue;
        try
        {
            std::istringstream stream(bytes, std::ios::binary);
            std::unique_ptr<NBTTagCompound> root(CompressedStreamTools::readGzippedCompound(stream));
            if (!root || !root->hasKey("Data"))
                continue;
            return new WorldInfo(root->getCompoundTag("Data"));
        }
        catch (...)
        {
        }
    }
    return nullptr;
}

void SaveHandler::saveWorldInfoAndPlayer(WorldInfo *worldinfo, const std::vector<EntityPlayer *> &players)
{
    if (readOnly)
        return;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
    const long_t t0 = System::nanoTime();
#endif
    std::unique_ptr<NBTTagCompound> root(new NBTTagCompound());
    root->setTag("Data", worldinfo->getNBTTagCompoundWithPlayer(players));
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
    const long_t t1 = System::nanoTime();
#endif
#if XBOX_ASYNC_CHUNK_IO
    if (asyncLevelWrites)
    {
        levelDatWriter().submit(saveDirectory, std::move(root));
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
        MC_LOG_INFO("save", "level.dat nbt=%.1fms (gzip+write queued to IO thread)\n", (double)(t1 - t0) / 1.0e6);
#endif
        return;
    }
    levelDatWriter().drain();
#endif

    std::string bytes;
    if (!serializeWorldInfo(root.get(), bytes))
        return;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
    const long_t t2 = System::nanoTime();
#endif
    const bool ok = commitLevelDat(saveDirectory, bytes);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
    // Autosave 11-12/25-12: which part of level.dat costs the spike.
    const long_t t3 = System::nanoTime();
    MC_LOG_INFO("save", "level.dat nbt=%.1fms gzip=%.1fms write=%.1fms (%u bytes)\n",
                (double)(t1 - t0) / 1.0e6, (double)(t2 - t1) / 1.0e6, (double)(t3 - t2) / 1.0e6,
                (unsigned)bytes.size());
#endif
    MC_LOG_DEBUG("save", "level.dat (with player) write %s, %u bytes\n",
                 ok ? "OK" : "FAIL", (unsigned)bytes.size());
}

void SaveHandler::saveWorldInfo(WorldInfo *worldinfo)
{
    if (readOnly)
        return;
#if XBOX_ASYNC_CHUNK_IO
    levelDatWriter().drain();
#endif
    NBTTagCompound root;
    root.setTag("Data", worldinfo->getNBTTagCompound());

    std::string bytes;
    if (!serializeWorldInfo(&root, bytes))
        return;
    const bool ok = commitLevelDat(saveDirectory, bytes);
    MC_LOG_DEBUG("save", "level.dat write %s, %u bytes\n",
                 ok ? "OK" : "FAIL", (unsigned)bytes.size());
}

std::string SaveHandler::getMapFile(const jstring &s)
{
    return PlatformStorage::join(dataDirectory, s + ".dat");
}

std::string SaveHandler::getSaveDirectoryName() const
{
    return saveDirectoryName;
}
