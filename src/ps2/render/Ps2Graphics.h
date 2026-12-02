#pragma once

#ifdef PS2_PLATFORM

#include <gsKit.h>

// Renderer internals still use this context directly. Platform/bootstrap code
// should use the Ps2Graphics accessors instead.
extern GSGLOBAL* gsGlobal;

namespace Ps2Graphics
{
    void initialize();
    GSGLOBAL* context();
    int width();
    int height();
    bool isPal();

    // 480i/480p choice (user 02-12-2026: "se ejecuta a 480i y no p, que se
    // pueda cambiar"). Boot always starts in the safe SD interlaced mode,
    // which every cable shows; applyVideoPreference() then switches to 480p
    // when <install dir>/video480p.txt exists. Only component/D-terminal
    // shows 480p, so the escape hatch for a black screen is deleting that
    // file from the USB on a PC.
    bool progressive();
    void applyVideoPreference(const char* installDir);
    bool setProgressivePreference(bool enabled);
    bool progressivePreference();
}

extern "C" long ps2_dbg_gs_queue_ram_bytes();

#endif // PS2_PLATFORM
