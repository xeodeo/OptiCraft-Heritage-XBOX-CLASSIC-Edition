#pragma once

#ifdef PS2_PLATFORM

namespace Ps2UsbDrivers
{
// Load our own USB mass-storage drivers when the ELF was started from mass:
// but the launcher (OPL APPS) reset the IOP and left no USB driver behind.
void ensureForLaunch(int argc, char **argv);
}

#endif // PS2_PLATFORM
