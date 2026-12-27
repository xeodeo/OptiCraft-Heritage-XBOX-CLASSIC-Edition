#include "ThreadPollServers.h"

#include <chrono>
#include <thread>

#include "GuiMultiplayer.h"
#include "ServerNBTStorage.h"
#include "java/System.h"
#include "platform/NetCodeSection.h"

void ThreadPollServers::start(const std::shared_ptr<ServerNBTStorage> &server)
{
// WHY not PS2: the inline ping froze the PS2 for 19 s per dead server (real console 03-12); lwIP on
// libcglue ignores O_NONBLOCK for connect, so the only fix is to keep that wait off the main thread.
#if defined(WII_PLATFORM)
    run(server);
#else
    std::thread(&ThreadPollServers::run, server).detach();
#endif
}

void ThreadPollServers::run(std::shared_ptr<ServerNBTStorage> server)
{
    if (server == nullptr)
    {
        GuiMultiplayer::decrementThreadsPending();
        return;
    }

    // pollServerUnified lives in the OCPROTO section (platform/NetCodeSection.h).
    // Out of memory to load it: show the server as unreachable.
    if (!NetCodeSection::acquire())
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        server->lag = -1;
        server->motd = "\xC2\xA7" "4Can't reach server";
        GuiMultiplayer::decrementThreadsPending();
        return;
    }
    try
    {
        const auto startTime = std::chrono::steady_clock::now();
        GuiMultiplayer::pollServer(server);
        const auto endTime = std::chrono::steady_clock::now();
        const long_t latency = (long_t)std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
        std::lock_guard<std::mutex> guard(server->stateMutex);
#ifdef PS2_PLATFORM
        if (server->lag == -1)
        {
            if (server->pollRetryCount < 1) // WHY 1: each failed ping blocks the PS2 main thread up to 1.5 s
            {
                ++server->pollRetryCount;
                server->nextPollTime = System::currentTimeMillis() + 5000;
            }
            else
                server->nextPollTime = 0;
        }
        else
        {
            server->lag = latency;
            server->nextPollTime = 0;
            server->pollRetryCount = 0;
        }
#else
        if (server->lag != -1)
            server->lag = latency;
#endif
        server->activity.push_back({ System::currentTimeMillis(), server->lag, server->playerCount });
        if (server->activity.size() > ServerNBTStorage::kMaxActivityEntries)
            server->activity.erase(server->activity.begin());
    }
    catch (...)
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        server->lag = -1;
        server->motd = "\xC2\xA7" "4Can't reach server";
        server->playerCount.clear();
        server->activity.push_back({ System::currentTimeMillis(), -1, "" });
        if (server->activity.size() > ServerNBTStorage::kMaxActivityEntries)
            server->activity.erase(server->activity.begin());
#ifdef PS2_PLATFORM
        if (server->pollRetryCount < 1) // WHY 1: each failed ping blocks the PS2 main thread up to 1.5 s
        {
            ++server->pollRetryCount;
            server->nextPollTime = System::currentTimeMillis() + 5000;
        }
        else
            server->nextPollTime = 0;
#endif
    }

    NetCodeSection::release();
    GuiMultiplayer::decrementThreadsPending();
}
