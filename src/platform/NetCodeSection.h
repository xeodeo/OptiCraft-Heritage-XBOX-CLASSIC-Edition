#pragma once

// Server-protocol code (modern Java adapters, 1.8.9/1.12.2 translators,
// Bedrock, RakNet, Netty pipeline) that only runs while a server is being
// pinged or played on. On the Xbox it is compiled into its own XBE section,
// OCPROTO, so the ~450 KB of code can be dropped from RAM in single player and
// in the menu (buzon 244). Every entry into that code goes through a Ref, which
// keeps the section loaded; the last release frees it again.
//
// The section is left preloaded at launch (its files have static
// constructors that install hooks, and the CRT runs those before main), and
// dropBootReference() frees it once the game is up.
//
// Elsewhere these are no-ops.

#include <stdexcept>

#include "platform/PlatformConfig.h"

namespace NetCodeSection
{
#if PLATFORM_XBOX
// Loads the section if needed and takes a reference. False if it could not be
// loaded (out of memory): the caller must then not call into it.
bool acquire();
void release();
// Takes a reference only if the section is already loaded; never loads it.
// For callers that only need it when a server connection already has it.
bool tryAddRef();
// Drops the launch-time reference. Main thread, once, after startup.
void dropBootReference();
// Call right before exit(). Loads the section again and keeps it: statics of the
// section's files have their destructors inside it, and exit() runs them (crash on
// the console 28-12 leaving from the menu: g_horseKinds of
// ProtocolTranslator340Packets.cpp, called with the section freed). False if it
// could not be loaded: leave with _exit() then, which skips the destructors.
bool holdForExit();
// Current reference count, for test logs.
int refCount();
#if XBOX_AUTOPILOT
// Test builds: fill memory before the next loads so XLoadSection really fails.
void setTestHog(bool on);
#endif
#else
inline bool acquire() { return true; }
inline void release() {}
inline bool tryAddRef() { return true; }
inline void dropBootReference() {}
inline bool holdForExit() { return true; }
#endif

// Holds the section for its lifetime. Throws if it cannot be loaded, so a
// connection fails with an error instead of jumping into missing code.
class Ref
{
public:
    Ref()
    {
        if (!acquire())
            throw std::runtime_error("Not enough memory for the network code");
    }
    ~Ref() { release(); }
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
};
} // namespace NetCodeSection
