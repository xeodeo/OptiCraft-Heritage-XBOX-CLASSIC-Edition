// From erluza 997144c6 (AuthBackend_PS2.cpp): EE entropy & millisecond clock
// hooks for Mbed TLS 3.6.2 on PS2 (non-remote-debug ps2ip builds).
#if defined(PS2_PLATFORM) && defined(PS2_ENABLE_NETWORK) && !defined(PS2_REMOTE_DEBUG)

#include <kernel.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "java/System.h"
#include "ps2/network/Ps2Network.h"

namespace
{
inline void mixEntropy(std::uint64_t sample, std::uint64_t &state)
{
    state ^= sample + 0x9E3779B97F4A7C15ULL + (state << 6) + (state >> 2);
}
}

extern "C" int mbedtls_hardware_poll(void *data, unsigned char *output, size_t length,
                                     size_t *outputLength)
{
    (void)data;
    std::uint64_t state = static_cast<std::uint64_t>(System::nanoTime());
    for (int round = 0; round < 16; ++round)
    {
        const std::uint64_t before = static_cast<std::uint64_t>(System::nanoTime());
        for (volatile unsigned spin = (static_cast<unsigned>(before) & 63u) + 1u; spin > 0u; --spin)
        {
        }
        mixEntropy(before ^ (static_cast<std::uint64_t>(System::nanoTime()) << 3), state);
    }
    mixEntropy(static_cast<std::uint64_t>(::time(nullptr)), state);
    mixEntropy(static_cast<std::uint64_t>(std::clock()), state);
    mixEntropy(static_cast<std::uint64_t>(GetThreadId()), state);
    {
        std::uint32_t localAddress = 0;
        if (Ps2Network::localAddressNetworkOrder(localAddress))
            mixEntropy(static_cast<std::uint64_t>(localAddress), state);
    }
    void *heapSlot = std::malloc(16);
    mixEntropy(reinterpret_cast<std::uintptr_t>(heapSlot), state);
    mixEntropy(reinterpret_cast<std::uintptr_t>(&state), state);
    if (heapSlot != nullptr)
        std::free(heapSlot);
    for (std::size_t offset = 0; offset < length; offset += 8)
    {
        mixEntropy(static_cast<std::uint64_t>(System::nanoTime()), state);
        state *= 0x9E3779B97F4A7C15ULL;
        unsigned char block[8];
        std::memcpy(block, &state, 8);
        const std::size_t take = length - offset < 8 ? length - offset : 8;
        std::memcpy(output + offset, block, take);
    }
    *outputLength = length;
    return 0;
}

#endif
