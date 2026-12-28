#pragma once

#include <memory>
#include <vector>

#include "java/Type.h"
#include "platform/PlatformConfig.h"

// net.minecraft.src.IntCache
class IntCache
{
public:
    using Array = std::vector<int_t>;

    static Array &getIntCache(int_t requestedSize);
    static int_t checkedAreaSize(int_t width, int_t height);
    static void resetIntCache();
    // Frees every pooled array (calling thread's slot, and the worker's while
    // no worker is bound). For leaving a world and for the OOM path: nothing
    // may hold an array from getIntCache() across this call.
    static void releaseAll();

#if PLATFORM_WII || PLATFORM_XBOX
    // Claims the second storage slot for the calling thread, which the async
    // chunk generator does for its worker. See IntCache.cpp for why the Wii
    // cannot express this as thread_local.
    static void bindGenerationThread();
    static void unbindGenerationThread();
#endif

private:
    using OwnedArray = std::unique_ptr<Array>;

    struct Storage
    {
        std::vector<OwnedArray> freeSmallArrays;
        std::vector<OwnedArray> inUseSmallArrays;
        std::vector<OwnedArray> freeLargeArrays;
        std::vector<OwnedArray> inUseLargeArrays;
        std::size_t freeLargeInts = 0;   // ints held by freeLargeArrays
    };

    // The only part that differs per platform: which Storage the calling thread
    // owns. Everything above operates on whatever this returns.
    static Storage &storage();
#if PLATFORM_WII || PLATFORM_XBOX
    static Storage &generationStorageSlot();
#endif
    static void releaseStorage(Storage &store);

    static Array &acquire(std::vector<OwnedArray> &freeArrays,
                          std::vector<OwnedArray> &inUseArrays,
                          int_t size);
};
