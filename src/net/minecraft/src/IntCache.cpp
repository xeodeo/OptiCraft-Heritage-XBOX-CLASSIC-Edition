#include "IntCache.h"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

#if PLATFORM_WII || PLATFORM_XBOX
#include <atomic>

#include "platform/Thread.h"
#endif

#if PLATFORM_WII || PLATFORM_XBOX
namespace
{

// Two storage slots rather than one per thread.
//
// The Wii runs PLATFORM_ASYNC_CHUNK_GENERATION, so the generation worker walks
// the whole GenLayer chain -- every layer of which allocates through
// getIntCache() -- while the main thread does the same for the sky/fog colour
// in EntityRenderer, for mob spawning and for every getBiomeGenAt() call in
// World and Chunk. On one shared free list that is a data race with teeth:
// resetIntCache() moves arrays from the in-use lists back to the free lists, so
// a reset on one thread hands the other thread's live array to the next
// caller, and both then write the same biome buffer. The std::vector bookkeeping
// underneath races too, which is heap corruption rather than a wrong biome.
//
// PLATFORM_PC_LEGACY solves this with thread_local. The Wii cannot: devkitPPC
// miscompiles it, because libogc's linker script declares no .tdata/.tbss output
// section and every thread_local ends up aliasing the same word (the full
// diagnosis is in external/stb_image.cpp, and cmake/wii_check_no_tls.cmake fails
// the link if any .tbss reappears).
//
// So the slot is selected by thread identity instead. Only two threads ever
// reach this cache and only the worker registers itself, which is why a single
// registered id is enough -- a third generating thread would need a real map.
// The cost is one duplicated set of scratch arrays.
std::atomic<bool> generationThreadBound{false};
std::atomic<std::uintptr_t> generationThreadId{0};

} // namespace
#endif

#if PLATFORM_WII || PLATFORM_XBOX
IntCache::Storage &IntCache::generationStorageSlot()
{
    static Storage generationStorage;
    return generationStorage;
}
#endif

IntCache::Storage &IntCache::storage()
{
#if PLATFORM_WII || PLATFORM_XBOX
    static Storage mainStorage;
    Storage &generationStorage = generationStorageSlot();

    // The bound flag is separate from the id because no platform promises that
    // a valid thread id is non-zero, so the id alone has no free sentinel.
    if (generationThreadBound.load(std::memory_order_acquire) &&
        PlatformThread::currentId() == generationThreadId.load(std::memory_order_relaxed))
        return generationStorage;
    return mainStorage;
#elif PLATFORM_PC_LEGACY
    static thread_local Storage perThread;
    return perThread;
#else
    static Storage shared;
    return shared;
#endif
}

#if PLATFORM_WII || PLATFORM_XBOX
void IntCache::bindGenerationThread()
{
    generationThreadId.store(PlatformThread::currentId(), std::memory_order_relaxed);
    generationThreadBound.store(true, std::memory_order_release);
}

void IntCache::unbindGenerationThread()
{
    generationThreadBound.store(false, std::memory_order_release);
}
#endif

IntCache::Array &IntCache::acquire(std::vector<OwnedArray> &freeArrays,
                                   std::vector<OwnedArray> &inUseArrays,
                                   int_t size)
{
    OwnedArray array;
    if (freeArrays.empty())
        array = std::make_unique<Array>(static_cast<std::size_t>(size), 0);
    else
    {
        array = std::move(freeArrays.back());
        freeArrays.pop_back();
        if (array->size() < static_cast<std::size_t>(size))
            array->resize(static_cast<std::size_t>(size));
    }

    inUseArrays.push_back(std::move(array));
    return *inUseArrays.back();
}

int_t IntCache::checkedAreaSize(int_t width, int_t height)
{
    if (width < 0 || height < 0)
        throw std::length_error("IntCache: negative area dimension");

    const std::uint64_t area = static_cast<std::uint64_t>(width) *
                               static_cast<std::uint64_t>(height);
    if (area > static_cast<std::uint64_t>(std::numeric_limits<int_t>::max()))
        throw std::length_error("IntCache: area exceeds Java array range");
    return static_cast<int_t>(area);
}

namespace
{
// What a reset keeps for the next query. Java keeps every array it ever made
// (minus one per reset), all of them intCacheSize long; that is fine on a PC
// and was the 1.7.10 Xbox "out of memory" (buzon 239). One spawn search grew
// intCacheSize to 17956 ints (70 KB), and the stronghold search right after it
// runs the 1.7.10 chain -- far deeper and more branched than 1.6.4's -- through
// 217 large arrays, every one made 70 KB long although most layers asked for
// a few thousand ints: 12.6 MB in 66 ms on the first chunk of a new world,
// held for good in a static pool. Arrays are now made at the size asked for
// (that search then costs ~0.6 MB), reused best-fit, and a reset frees
// whatever exceeds this budget, which a normal chunk's chain stays under so
// generation does not churn the heap. The values the layers write are the
// same, so no seed changes.
constexpr std::size_t kRetainLargeInts = 512u * 1024u;   // 2 MB
constexpr std::size_t kRetainSmallArrays = 256u;         // 256 KB
}

IntCache::Array &IntCache::getIntCache(int_t requestedSize)
{
    if (requestedSize < 0)
        throw std::length_error("IntCache: negative array size");

    Storage &store = storage();

    if (requestedSize <= 256)
        return acquire(store.freeSmallArrays, store.inUseSmallArrays, 256);

    const std::size_t wanted = static_cast<std::size_t>(requestedSize);
    std::size_t best = store.freeLargeArrays.size();
    for (std::size_t i = 0; i < store.freeLargeArrays.size(); ++i)
    {
        const std::size_t have = store.freeLargeArrays[i]->size();
        if (have >= wanted && (best == store.freeLargeArrays.size() ||
                               have < store.freeLargeArrays[best]->size()))
        {
            best = i;
            if (have == wanted)
                break;
        }
    }

    OwnedArray array;
    if (best < store.freeLargeArrays.size())
    {
        store.freeLargeInts -= store.freeLargeArrays[best]->size();
        array = std::move(store.freeLargeArrays[best]);
        store.freeLargeArrays[best] = std::move(store.freeLargeArrays.back());
        store.freeLargeArrays.pop_back();
    }
    else
        array = std::make_unique<Array>(wanted, 0);

    store.inUseLargeArrays.push_back(std::move(array));
    return *store.inUseLargeArrays.back();
}

void IntCache::resetIntCache()
{
    Storage &store = storage();

    for (OwnedArray &array : store.inUseLargeArrays)
    {
        store.freeLargeInts += array->size();
        store.freeLargeArrays.push_back(std::move(array));
    }
    for (OwnedArray &array : store.inUseSmallArrays)
        store.freeSmallArrays.push_back(std::move(array));

    store.inUseLargeArrays.clear();
    store.inUseSmallArrays.clear();

    // Over budget only after an unusually big query (spawn or structure
    // search): drop the largest arrays first, they are the ones a normal chunk
    // never needs again.
    while (store.freeLargeInts > kRetainLargeInts && !store.freeLargeArrays.empty())
    {
        std::size_t largest = 0;
        for (std::size_t i = 1; i < store.freeLargeArrays.size(); ++i)
            if (store.freeLargeArrays[i]->size() > store.freeLargeArrays[largest]->size())
                largest = i;
        store.freeLargeInts -= store.freeLargeArrays[largest]->size();
        store.freeLargeArrays[largest] = std::move(store.freeLargeArrays.back());
        store.freeLargeArrays.pop_back();
    }
    if (store.freeSmallArrays.size() > kRetainSmallArrays)
        store.freeSmallArrays.resize(kRetainSmallArrays);
}

void IntCache::releaseStorage(Storage &store)
{
    store.freeSmallArrays.clear();
    store.freeSmallArrays.shrink_to_fit();
    store.inUseSmallArrays.clear();
    store.inUseSmallArrays.shrink_to_fit();
    store.freeLargeArrays.clear();
    store.freeLargeArrays.shrink_to_fit();
    store.inUseLargeArrays.clear();
    store.inUseLargeArrays.shrink_to_fit();
    store.freeLargeInts = 0;
}

void IntCache::releaseAll()
{
    releaseStorage(storage());
#if PLATFORM_WII || PLATFORM_XBOX
    // The worker's slot too, but only while no worker owns it: it is the
    // worker's scratch memory and the worker does not lock it.
    if (!generationThreadBound.load(std::memory_order_acquire))
        releaseStorage(generationStorageSlot());
#endif
}

