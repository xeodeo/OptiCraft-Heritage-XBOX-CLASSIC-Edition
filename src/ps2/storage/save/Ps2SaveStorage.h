#pragma once

#ifdef PS2_PLATFORM

#include <string>

namespace Ps2SaveStorage
{
    enum class Target
    {
        Disabled,
        MemoryCard,
        MassStorage
    };

    void setTarget(Target target);
    Target target();
    bool enabled();
    std::string root();
    // From erluza e363820a: root for a target without changing the active one.
    // The world importer uses this to place a world on USB before making that
    // device the active save target.
    std::string rootFor(Target target);
    const char* displayRoot();
}

#endif // PS2_PLATFORM
