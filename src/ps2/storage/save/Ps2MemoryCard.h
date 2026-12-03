#pragma once

#ifdef PS2_PLATFORM

#include <cstdint>

namespace Ps2MemoryCard
{
    bool initialize();
    bool probeWritable();
    bool isFormatted();
    // From erluza 574be913: query free space on the active Memory Card slot.
    std::int64_t getFreeBytes();

    // Which slot saves go to: 0 = MEMORY CARD 1 (mc0:), 1 = MEMORY CARD 2
    // (mc1:). Chosen on the save-location screen; every libmc call uses it.
    int port();
    void setPort(int port);
    // "mc0:" or "mc1:" for the active slot.
    const char* rootPath();
    // Fills present[0..1] with whether a card sits in each slot (formatted or
    // not). Loads the memory card modules on first use.
    void detectCards(bool present[2]);
}

#endif // PS2_PLATFORM
