#pragma once
#ifdef PS2_PLATFORM

// From erluza 574be913: native USB keyboard and mouse for PS2 via ps2kbd.irx /
// ps2mouse.irx and EE-side libkbd / libmouse. Strictly additive to the pad path;
// missing IRX files or unplugged devices degrade silently to pad-only.
namespace Ps2UsbInput
{
    // Spawns a one-shot background thread that waits for Ps2Assets::init() to
    // complete, loads ps2kbd.irx and ps2mouse.irx (and usbd.irx on demand for
    // disc/HDD boots), and binds libkbd/libmouse. Call once from Ps2Input::initialize().
    void initialize();

    // Per-frame poll from Ps2Input::poll(). Non-blocking; no-op until init finishes.
    void poll(bool inMenu, bool specializedMenuNavigation);

    // Last-device-wins menu ownership between USB mouse and pad.
    bool menuPointerActive();
    void notifyMenuPointerActivity();
    void notifyMenuPadActivity();

    // True while a physical USB key press arrived within the last `windowMs` ms.
    // VirtualKeyboard uses this to keep the on-screen panel out of the way.
    bool keyboardTypedWithin(int windowMs);

    // Boot prompts (SavesPromptPS2): translate USB keyboard/mouse presses into
    // PS2_PAD_* bits once the init thread has brought the drivers up.
    unsigned short pollBootButtons();
}

#endif // PS2_PLATFORM
