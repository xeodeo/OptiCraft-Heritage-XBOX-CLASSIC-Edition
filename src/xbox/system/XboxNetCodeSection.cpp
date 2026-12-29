#include "platform/NetCodeSection.h"

#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "xbox/XboxXtl.h"

#include <cstdio>

// Buzon 244: see platform/NetCodeSection.h. The count and XLoadSection /
// XFreeSection are kept under one lock because ping threads, the connect
// thread and the main thread all take and drop references.
namespace
{
const char kSection[] = "OCPROTO";

CRITICAL_SECTION &lockObject()
{
    static CRITICAL_SECTION cs;
    static bool ready = false;
    if (!ready)
    {
        // First use is on the main thread during startup (dropBootReference),
        // before any network thread exists.
        InitializeCriticalSection(&cs);
        ready = true;
    }
    return cs;
}

// Starts at 1: the section is preloaded with the image.
int s_refs = 1;
bool s_bootDropped = false;
#if XBOX_AUTOPILOT
// Test builds only (buzon 244): D:\failsection.txt makes every load fail, to
// check the error paths; D:\keepsection.txt keeps the section resident, to
// measure free memory without the change in the same build.
bool s_failLoads = false;
// D:\hogsection.txt: fill free memory right before XLoadSection so the real
// call runs out of memory, then give the memory back.
bool s_hogBeforeLoad = false;

void *hogMemory(void **blocks, int maxBlocks, int &count)
{
    count = 0;
    // 64 KB blocks until less than 128 KB is left (the section needs ~400 KB).
    while (count < maxBlocks && platformHeapFreeKb() > 128)
    {
        void *b = VirtualAlloc(nullptr, 64 * 1024, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (b == nullptr)
            break;
        blocks[count++] = b;
    }
    // Then 4 KB pages, so even page-sized leftovers are gone.
    while (count < maxBlocks && platformHeapFreeKb() > 128)
    {
        void *b = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (b == nullptr)
            break;
        blocks[count++] = b;
    }
    return nullptr;
}
#endif

struct Lock
{
    Lock() { EnterCriticalSection(&lockObject()); }
    ~Lock() { LeaveCriticalSection(&lockObject()); }
};
} // namespace

namespace NetCodeSection
{
bool acquire()
{
    Lock lock;
    if (s_refs == 0)
    {
#if XBOX_AUTOPILOT
        if (s_failLoads)
        {
            MC_LOG_ERROR("memory", "network code section load refused (test), free=%ldKB\n", platformHeapFreeKb());
            return false;
        }
        void *hog[1024];
        int hogCount = 0;
        if (s_hogBeforeLoad)
        {
            hogMemory(hog, 1024, hogCount);
            MC_LOG_INFO("memory", "network code section: memory filled for the test (%d blocks), free=%ldKB\n",
                        hogCount, platformHeapFreeKb());
        }
        void *loaded = XLoadSection(kSection);
        const DWORD loadError = GetLastError();
        for (int i = 0; i < hogCount; ++i)
            VirtualFree(hog[i], 0, MEM_RELEASE);
        if (loaded == nullptr)
        {
            SetLastError(loadError);
#else
        if (XLoadSection(kSection) == nullptr)
        {
#endif
            MC_LOG_ERROR("memory", "network code section %s failed to load (error %lu, free=%ldKB)\n",
                         kSection, (unsigned long)GetLastError(), platformHeapFreeKb());
            return false;
        }
        MC_LOG_INFO("memory", "network code section loaded, free=%ldKB\n", platformHeapFreeKb());
    }
    ++s_refs;
    return true;
}

bool tryAddRef()
{
    Lock lock;
    if (s_refs == 0)
        return false;
    ++s_refs;
    return true;
}

void release()
{
    Lock lock;
    if (s_refs <= 0)
        return;
    if (--s_refs == 0)
    {
        XFreeSection(kSection);
        MC_LOG_INFO("memory", "network code section freed, free=%ldKB\n", platformHeapFreeKb());
    }
}

void dropBootReference()
{
    {
        Lock lock;
        if (s_bootDropped)
            return;
        s_bootDropped = true;
    }
#if XBOX_AUTOPILOT
    if (FILE *f = std::fopen("D:\\failsection.txt", "r"))
    {
        std::fclose(f);
        s_failLoads = true;
    }
    if (FILE *f = std::fopen("D:\\hogsection.txt", "r"))
    {
        std::fclose(f);
        s_hogBeforeLoad = true;
    }
    if (FILE *f = std::fopen("D:\\keepsection.txt", "r"))
    {
        std::fclose(f);
        MC_LOG_INFO("memory", "network code section kept loaded (test), free=%ldKB\n", platformHeapFreeKb());
        return;
    }
#endif
    MC_LOG_INFO("memory", "network code section: dropping launch reference, free=%ldKB\n", platformHeapFreeKb());
    release();
}

bool holdForExit()
{
    // Never released: every later release() leaves at least this reference.
    const bool held = acquire();
    MC_LOG_INFO("memory", "network code section %s for exit, free=%ldKB\n", held ? "held" : "NOT held", platformHeapFreeKb());
    return held;
}

#if XBOX_AUTOPILOT
void setTestHog(bool on)
{
    Lock lock;
    s_hogBeforeLoad = on;
}
#endif

int refCount()
{
    Lock lock;
    return s_refs;
}
} // namespace NetCodeSection
