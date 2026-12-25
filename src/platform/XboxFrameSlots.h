// XboxFrameSlots.h — per-frame timing slots and the GPU probe for the Xbox
// frame report (Profiler_XBOX.cpp). Slot numbers are listed there.
// Other platforms compile the macros away.
#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_XBOX
#include <intrin.h>
extern "C" void xboxProfileFrameSlot(int slot, unsigned long long cycles);   // Profiler_XBOX.cpp
extern "C" bool xboxGpuProbeArm(bool wanted);                                // Profiler_XBOX.cpp
extern "C" bool xboxGpuProbeArmed();                                         // Profiler_XBOX.cpp
extern "C" void xboxGpuProbeResult(int which, double ms, double backlogMs);  // Profiler_XBOX.cpp
extern "C" double xboxGpuDrainMs();                                          // RenderAPI_D3D8_XBOX.cpp
#define XBOX_FRAME_SLOT_BEGIN(var) const unsigned long long var = __rdtsc()
#define XBOX_FRAME_SLOT_END(slot, var) xboxProfileFrameSlot(slot, __rdtsc() - (var))
#else
#define XBOX_FRAME_SLOT_BEGIN(var) ((void)0)
#define XBOX_FRAME_SLOT_END(slot, var) ((void)0)
#endif
