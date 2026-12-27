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
#endif
        if (XLoadSection(kSection) == nullptr)
        {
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

int refCount()
{
    Lock lock;
    return s_refs;
}
} // namespace NetCodeSection
