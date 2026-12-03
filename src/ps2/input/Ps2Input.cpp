#ifdef PS2_PLATFORM

#include "ps2/input/Ps2Input.h"
#include "ps2/input/Ps2PadRuntime.h"
#include "ps2/input/Ps2InputMapper.h"
#include "ps2/input/Ps2Pointer.h"
#include "ps2/input/Ps2UsbInput.h"

namespace Ps2Input {
void initialize()
{
    Ps2PadRuntime::initialize();
    // From erluza 574be913: USB keyboard/mouse initialize asynchronously on
    // their own thread so pad boot never blocks on them.
    Ps2UsbInput::initialize();
}
bool waitUntilReady() { return Ps2PadRuntime::waitUntilReady(); }
void poll(bool inMenu, bool specializedMenuNavigation)
{
    Ps2PadRuntime::poll();
    // Poll USB HID devices before the mapper so events and virtual-pad latches
    // land in the same frame as pad input.
    Ps2UsbInput::poll(inMenu, specializedMenuNavigation);
    Ps2InputMapper::update(inMenu, specializedMenuNavigation);
}
void setMenuCursor(int x, int y) { Ps2Pointer::setPosition(x, y); }
}

#endif
