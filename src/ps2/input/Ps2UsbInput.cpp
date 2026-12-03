#ifdef PS2_PLATFORM

// From erluza 574be913: native USB keyboard and mouse input on PS2.
#include "ps2/input/Ps2UsbInput.h"

#include "platform/ConsoleInputClock.h"
#include "platform/Input.h"
#include "platform/Log.h"
#include "ps2/input/Ps2InputMapper.h"
#include "ps2/input/Ps2PadState.h"
#include "ps2/input/Ps2Pointer.h"
#include "ps2/storage/assets/Ps2Assets.h"
#include "ps2/system/Ps2IrxLoader.h"
#include "ps2/system/Ps2ThreadPriority.h"
#include "lwjgl/Keyboard.h"
#include "lwjgl/Mouse.h"

#include "client/Minecraft.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/KeyBinding.h"

#include <delaythread.h>
#include <kernel.h>
#include <libkbd.h>
#include <libmouse.h>
#include <tamtypes.h>

namespace {

volatile bool s_kbdReady = false;
volatile bool s_mouseReady = false;

u8 s_initStack[8192] __attribute__((aligned(16)));

int s_lastKeyDownMs = -1;
int s_prevButtons = 0;
bool s_specializedMenu = false;
bool s_menuPointerActive = false;

struct HidKey
{
    u8  hid;
    int lwjglKey;
    char plain;
    char shifted;
};

const HidKey kHidKeys[] = {
    // Letters (Caps Lock applies).
    {0x04, lwjgl::Keyboard::KEY_A, 'a', 'A'},
    {0x05, lwjgl::Keyboard::KEY_B, 'b', 'B'},
    {0x06, lwjgl::Keyboard::KEY_C, 'c', 'C'},
    {0x07, lwjgl::Keyboard::KEY_D, 'd', 'D'},
    {0x08, lwjgl::Keyboard::KEY_E, 'e', 'E'},
    {0x09, lwjgl::Keyboard::KEY_F, 'f', 'F'},
    {0x0A, lwjgl::Keyboard::KEY_G, 'g', 'G'},
    {0x0B, lwjgl::Keyboard::KEY_H, 'h', 'H'},
    {0x0C, lwjgl::Keyboard::KEY_I, 'i', 'I'},
    {0x0D, lwjgl::Keyboard::KEY_J, 'j', 'J'},
    {0x0E, lwjgl::Keyboard::KEY_K, 'k', 'K'},
    {0x0F, lwjgl::Keyboard::KEY_L, 'l', 'L'},
    {0x10, lwjgl::Keyboard::KEY_M, 'm', 'M'},
    {0x11, lwjgl::Keyboard::KEY_N, 'n', 'N'},
    {0x12, lwjgl::Keyboard::KEY_O, 'o', 'O'},
    {0x13, lwjgl::Keyboard::KEY_P, 'p', 'P'},
    {0x14, lwjgl::Keyboard::KEY_Q, 'q', 'Q'},
    {0x15, lwjgl::Keyboard::KEY_R, 'r', 'R'},
    {0x16, lwjgl::Keyboard::KEY_S, 's', 'S'},
    {0x17, lwjgl::Keyboard::KEY_T, 't', 'T'},
    {0x18, lwjgl::Keyboard::KEY_U, 'u', 'U'},
    {0x19, lwjgl::Keyboard::KEY_V, 'v', 'V'},
    {0x1A, lwjgl::Keyboard::KEY_W, 'w', 'W'},
    {0x1B, lwjgl::Keyboard::KEY_X, 'x', 'X'},
    {0x1C, lwjgl::Keyboard::KEY_Y, 'y', 'Y'},
    {0x1D, lwjgl::Keyboard::KEY_Z, 'z', 'Z'},
    // Number row.
    {0x1E, lwjgl::Keyboard::KEY_1, '1', '!'},
    {0x1F, lwjgl::Keyboard::KEY_2, '2', '@'},
    {0x20, lwjgl::Keyboard::KEY_3, '3', '#'},
    {0x21, lwjgl::Keyboard::KEY_4, '4', '$'},
    {0x22, lwjgl::Keyboard::KEY_5, '5', '%'},
    {0x23, lwjgl::Keyboard::KEY_6, '6', '^'},
    {0x24, lwjgl::Keyboard::KEY_7, '7', '&'},
    {0x25, lwjgl::Keyboard::KEY_8, '8', '*'},
    {0x26, lwjgl::Keyboard::KEY_9, '9', '('},
    {0x27, lwjgl::Keyboard::KEY_0, '0', ')'},
    // Editing and punctuation.
    {0x28, lwjgl::Keyboard::KEY_RETURN, 0, 0},
    {0x29, lwjgl::Keyboard::KEY_ESCAPE, 0, 0},
    {0x2A, lwjgl::Keyboard::KEY_BACK, 0, 0},
    {0x2B, lwjgl::Keyboard::KEY_TAB, 0, 0},
    {0x2C, lwjgl::Keyboard::KEY_SPACE, ' ', ' '},
    {0x2D, lwjgl::Keyboard::KEY_MINUS, '-', '_'},
    {0x2E, lwjgl::Keyboard::KEY_EQUALS, '=', '+'},
    {0x2F, lwjgl::Keyboard::KEY_LBRACKET, '[', '{'},
    {0x30, lwjgl::Keyboard::KEY_RBRACKET, ']', '}'},
    {0x31, lwjgl::Keyboard::KEY_BACKSLASH, '\\', '|'},
    {0x33, lwjgl::Keyboard::KEY_SEMICOLON, ';', ':'},
    {0x34, lwjgl::Keyboard::KEY_APOSTROPHE, '\'', '"'},
    {0x35, lwjgl::Keyboard::KEY_GRAVE, '`', '~'},
    {0x36, lwjgl::Keyboard::KEY_COMMA, ',', '<'},
    {0x37, lwjgl::Keyboard::KEY_PERIOD, '.', '>'},
    {0x38, lwjgl::Keyboard::KEY_SLASH, '/', '?'},
    {0x39, lwjgl::Keyboard::KEY_CAPITAL, 0, 0},
    // Function keys and system keys.
    {0x3A, lwjgl::Keyboard::KEY_F1, 0, 0},
    {0x3B, lwjgl::Keyboard::KEY_F2, 0, 0},
    {0x3C, lwjgl::Keyboard::KEY_F3, 0, 0},
    {0x3D, lwjgl::Keyboard::KEY_F4, 0, 0},
    {0x3E, lwjgl::Keyboard::KEY_F5, 0, 0},
    {0x3F, lwjgl::Keyboard::KEY_F6, 0, 0},
    {0x40, lwjgl::Keyboard::KEY_F7, 0, 0},
    {0x41, lwjgl::Keyboard::KEY_F8, 0, 0},
    {0x42, lwjgl::Keyboard::KEY_F9, 0, 0},
    {0x43, lwjgl::Keyboard::KEY_F10, 0, 0},
    {0x44, lwjgl::Keyboard::KEY_F11, 0, 0},
    {0x45, lwjgl::Keyboard::KEY_F12, 0, 0},
    {0x46, lwjgl::Keyboard::KEY_SYSRQ, 0, 0},
    {0x47, lwjgl::Keyboard::KEY_SCROLL, 0, 0},
    {0x48, lwjgl::Keyboard::KEY_PAUSE, 0, 0},
    {0x49, lwjgl::Keyboard::KEY_INSERT, 0, 0},
    {0x4A, lwjgl::Keyboard::KEY_HOME, 0, 0},
    {0x4B, lwjgl::Keyboard::KEY_PRIOR, 0, 0},
    {0x4C, lwjgl::Keyboard::KEY_DELETE, 0, 0},
    {0x4D, lwjgl::Keyboard::KEY_END, 0, 0},
    {0x4E, lwjgl::Keyboard::KEY_NEXT, 0, 0},
    {0x4F, lwjgl::Keyboard::KEY_RIGHT, 0, 0},
    {0x50, lwjgl::Keyboard::KEY_LEFT, 0, 0},
    {0x51, lwjgl::Keyboard::KEY_DOWN, 0, 0},
    {0x52, lwjgl::Keyboard::KEY_UP, 0, 0},
    // Keypad.
    {0x53, lwjgl::Keyboard::KEY_NUMLOCK, 0, 0},
    {0x54, lwjgl::Keyboard::KEY_DIVIDE, '/', '/'},
    {0x55, lwjgl::Keyboard::KEY_MULTIPLY, '*', '*'},
    {0x56, lwjgl::Keyboard::KEY_SUBTRACT, '-', '-'},
    {0x57, lwjgl::Keyboard::KEY_ADD, '+', '+'},
    {0x58, lwjgl::Keyboard::KEY_NUMPADENTER, 0, 0},
    {0x59, lwjgl::Keyboard::KEY_NUMPAD1, '1', '1'},
    {0x5A, lwjgl::Keyboard::KEY_NUMPAD2, '2', '2'},
    {0x5B, lwjgl::Keyboard::KEY_NUMPAD3, '3', '3'},
    {0x5C, lwjgl::Keyboard::KEY_NUMPAD4, '4', '4'},
    {0x5D, lwjgl::Keyboard::KEY_NUMPAD5, '5', '5'},
    {0x5E, lwjgl::Keyboard::KEY_NUMPAD6, '6', '6'},
    {0x5F, lwjgl::Keyboard::KEY_NUMPAD7, '7', '7'},
    {0x60, lwjgl::Keyboard::KEY_NUMPAD8, '8', '8'},
    {0x61, lwjgl::Keyboard::KEY_NUMPAD9, '9', '9'},
    {0x62, lwjgl::Keyboard::KEY_NUMPAD0, '0', '0'},
    {0x63, lwjgl::Keyboard::KEY_DECIMAL, '.', '.'},
    // Modifiers.
    {0xE0, lwjgl::Keyboard::KEY_LCONTROL, 0, 0},
    {0xE1, lwjgl::Keyboard::KEY_LSHIFT, 0, 0},
    {0xE2, lwjgl::Keyboard::KEY_LMENU, 0, 0},
    {0xE3, lwjgl::Keyboard::KEY_LMETA, 0, 0},
    {0xE4, lwjgl::Keyboard::KEY_RCONTROL, 0, 0},
    {0xE5, lwjgl::Keyboard::KEY_RSHIFT, 0, 0},
    {0xE6, lwjgl::Keyboard::KEY_RMENU, 0, 0},
    {0xE7, lwjgl::Keyboard::KEY_RMETA, 0, 0},
};

const HidKey* lookupHid(u8 hid)
{
    for (const HidKey& entry : kHidKeys)
        if (entry.hid == hid)
            return &entry;
    return nullptr;
}

bool isLetter(const HidKey& entry)
{
    return entry.hid >= 0x04 && entry.hid <= 0x1D;
}

int s_mods = 0;
bool s_caps = false;

int s_swallowed[256] = {};
int s_mappedCode[256] = {};

const u8 kHidT = 0x17;

struct HeldKey
{
    u8  hid;
    const HidKey* map;
    int nextRepeatMs;
    unsigned short padButton;
};

const int kHeldCap = 16;
HeldKey s_held[kHeldCap];
int s_heldCount = 0;

const int kRepeatDelayMs = 400;
const int kRepeatIntervalMs = 60;
const int kNavRepeatIntervalMs = 120;

bool keyRepeats(const HidKey& entry)
{
    switch (entry.lwjglKey)
    {
    case lwjgl::Keyboard::KEY_BACK:
    case lwjgl::Keyboard::KEY_DELETE:
    case lwjgl::Keyboard::KEY_LEFT:
    case lwjgl::Keyboard::KEY_RIGHT:
    case lwjgl::Keyboard::KEY_UP:
    case lwjgl::Keyboard::KEY_DOWN:
        return true;
    default:
        return entry.plain != 0;
    }
}

int keyCharacter(const HidKey& entry)
{
    if (entry.plain == 0)
        return 0;
    if (s_mods & (PS2KBD_CTRL | PS2KBD_ALT | PS2KBD_GUI))
        return 0;
    const bool shift = (s_mods & PS2KBD_SHIFT) != 0;
    const bool upper = isLetter(entry) ? (shift != s_caps) : shift;
    return (int)(unsigned char)(upper ? entry.shifted : entry.plain);
}

bool ctrlOrAltHeld()
{
    return (s_mods & (PS2KBD_CTRL | PS2KBD_ALT)) != 0;
}

enum class Action { None, Forward, Left, Back, Right, Jump, Sneak, Inventory, Drop, Crafting };

Action actionForHid(u8 hid)
{
    switch (hid)
    {
    case 0x1A: return Action::Forward;   // W
    case 0x04: return Action::Left;      // A
    case 0x16: return Action::Back;      // S
    case 0x07: return Action::Right;     // D
    case 0x2C: return Action::Jump;      // Space
    case 0xE1:                           // Left Shift
    case 0xE5: return Action::Sneak;     // Right Shift
    case 0x08: return Action::Inventory; // E
    case 0x14: return Action::Drop;      // Q
    case 0x06: return Action::Crafting;  // C
    default: return Action::None;
    }
}

int keyCodeForAction(Action action)
{
    Minecraft* mc = Minecraft::getMinecraft();
    if (mc == nullptr || mc->gameSettings == nullptr)
        return 0;
    GameSettings* gs = mc->gameSettings;
    KeyBinding* binding = nullptr;
    switch (action)
    {
    case Action::Forward:   binding = gs->keyBindForward; break;
    case Action::Left:      binding = gs->keyBindLeft; break;
    case Action::Back:      binding = gs->keyBindBack; break;
    case Action::Right:     binding = gs->keyBindRight; break;
    case Action::Jump:      binding = gs->keyBindJump; break;
    case Action::Sneak:     binding = gs->keyBindSneak; break;
    case Action::Inventory: binding = gs->keyBindInventory; break;
    case Action::Drop:      binding = gs->keyBindDrop; break;
    case Action::Crafting:  binding = gs->keyBindCrafting; break;
    default: break;
    }
    return binding != nullptr ? binding->keyCode : 0;
}

bool navPadMode(bool inMenu)
{
    return inMenu && s_specializedMenu && !Ps2UsbInput::menuPointerActive() &&
           !platformTextInputExclusive() && !platformPadRebindExclusive();
}

unsigned short navButtonForHid(u8 hid)
{
    switch (hid)
    {
    case 0x52: case 0x1A: return PS2_PAD_UP;
    case 0x51: case 0x16: return PS2_PAD_DOWN;
    case 0x50: case 0x04: return PS2_PAD_LEFT;
    case 0x4F: case 0x07: return PS2_PAD_RIGHT;
    case 0x28: case 0x58: case 0x2C: return PS2_PAD_CROSS;
    case 0x29: return PS2_PAD_CIRCLE;
    case 0x4B: return PS2_PAD_L1;
    case 0x4E: return PS2_PAD_R1;
    default: return 0;
    }
}

bool isNavDirection(unsigned short button)
{
    return (button & (PS2_PAD_UP | PS2_PAD_DOWN | PS2_PAD_LEFT | PS2_PAD_RIGHT)) != 0;
}

void pushKeyTap(int lwjglKey)
{
    lwjgl::Keyboard::detail::pushKey(lwjglKey, true);
    lwjgl::Keyboard::detail::pushKey(lwjglKey, false);
}

void onKeyboardDown(const HidKey& entry, bool inMenu)
{
    s_lastKeyDownMs = consoleInputNowMs();

    for (int i = 0; i < s_heldCount; ++i)
        if (s_held[i].hid == entry.hid)
            return;
    if (s_swallowed[entry.hid])
        return;

    if (!inMenu && entry.hid == kHidT && !ctrlOrAltHeld())
    {
        s_swallowed[entry.hid] = 1;
        Ps2InputMapper::requestChat();
        return;
    }

    if (inMenu && !platformTextInputExclusive() && !ctrlOrAltHeld() &&
        navButtonForHid(entry.hid) != 0)
        Ps2UsbInput::notifyMenuPadActivity();

    const Action action = actionForHid(entry.hid);
    if (action != Action::None && !ctrlOrAltHeld() &&
        (!inMenu || (action == Action::Inventory && !platformTextInputExclusive())))
    {
        const int code = keyCodeForAction(action);
        if (code > 0)
        {
            s_mappedCode[entry.hid] = code;
            lwjgl::Keyboard::detail::pushKey(code, true);
            return;
        }
    }

    if (navPadMode(inMenu) && !ctrlOrAltHeld())
    {
        const unsigned short button = navButtonForHid(entry.hid);
        if (button != 0)
        {
            ps2PadLatchPressed(platformMenuPad(), button);
            s_swallowed[entry.hid] = 1;
            if (isNavDirection(button) && s_heldCount < kHeldCap)
            {
                s_held[s_heldCount].hid = entry.hid;
                s_held[s_heldCount].map = &entry;
                s_held[s_heldCount].nextRepeatMs = consoleInputNowMs() + kRepeatDelayMs;
                s_held[s_heldCount].padButton = button;
                ++s_heldCount;
            }
            return;
        }
    }

    lwjgl::Keyboard::detail::pushKey(entry.lwjglKey, true);
    const int ch = keyCharacter(entry);
    if (ch != 0)
        lwjgl::Keyboard::detail::pushChar(ch);

    if (s_heldCount < kHeldCap && keyRepeats(entry))
    {
        s_held[s_heldCount].hid = entry.hid;
        s_held[s_heldCount].map = &entry;
        s_held[s_heldCount].nextRepeatMs = consoleInputNowMs() + kRepeatDelayMs;
        s_held[s_heldCount].padButton = 0;
        ++s_heldCount;
    }
}

void onKeyboardUp(const HidKey& entry)
{
    for (int i = 0; i < s_heldCount; ++i)
    {
        if (s_held[i].hid != entry.hid)
            continue;
        s_held[i] = s_held[--s_heldCount];
        break;
    }

    if (s_swallowed[entry.hid])
    {
        s_swallowed[entry.hid] = 0;
        return;
    }
    if (s_mappedCode[entry.hid] != 0)
    {
        lwjgl::Keyboard::detail::pushKey(s_mappedCode[entry.hid], false);
        s_mappedCode[entry.hid] = 0;
        return;
    }
    lwjgl::Keyboard::detail::pushKey(entry.lwjglKey, false);
}

void pollKeyboard(bool inMenu)
{
    kbd_rawkey key = {};
    for (int guard = 0; guard < 32; ++guard)
    {
        if (PS2KbdReadRaw(&key) <= 0)
            break;

        const bool down = key.state == PS2KBD_RAWKEY_DOWN || key.state == 1;

        if (key.key >= 0xE0 && key.key <= 0xE7)
        {
            const int bit = 1 << (key.key - 0xE0);
            if (down)
                s_mods |= bit;
            else
                s_mods &= ~bit;
        }

        const HidKey* entry = lookupHid(key.key);
        if (entry == nullptr)
            continue;
        if (entry->lwjglKey == lwjgl::Keyboard::KEY_CAPITAL && down)
            s_caps = !s_caps;
        if (down)
            onKeyboardDown(*entry, inMenu);
        else
            onKeyboardUp(*entry);
    }

    if (inMenu && s_heldCount > 0)
    {
        const int now = consoleInputNowMs();
        for (int i = 0; i < s_heldCount; ++i)
        {
            if (now < s_held[i].nextRepeatMs)
                continue;
            if (s_held[i].padButton != 0)
            {
                if (navPadMode(inMenu))
                    ps2PadLatchPressed(platformMenuPad(), s_held[i].padButton);
                s_held[i].nextRepeatMs = now + kNavRepeatIntervalMs;
                continue;
            }
            s_held[i].nextRepeatMs = now + kRepeatIntervalMs;
            const int ch = keyCharacter(*s_held[i].map);
            if (ch != 0)
                lwjgl::Keyboard::detail::pushChar(ch);
            else
                pushKeyTap(s_held[i].map->lwjglKey);
        }
    }
}

const float kMenuCursorScale = 1.5f;
const int kWheelSign = 1;
const int kMaxWheelNotches = 4;

int s_mousePollFrames = 0;
int s_mouseDiagLines = 0;

void pollMouse(bool inMenu)
{
    if (++s_mousePollFrames == 240)
        MC_LOG_INFO("input", "[PS2] USB mouse: driver reports %u mouse(s)\n", (unsigned)PS2MouseEnum());

    PS2MouseData data = {};
    if (PS2MouseRead(&data) <= 0)
        return;

    const int buttons = (int)(data.buttons & (PS2MOUSE_BTN1 | PS2MOUSE_BTN2 | PS2MOUSE_BTN3));
    const int dx = (int)data.x;
    const int dy = (int)data.y;
    const int wheel = (int)data.wheel;

    if (s_mouseDiagLines < 200 && (dx != 0 || dy != 0 || wheel != 0 || buttons != s_prevButtons))
    {
        ++s_mouseDiagLines;
        MC_LOG_DEBUG("input", "[PS2] mouse raw x=%d y=%d wheel=%d buttons=%02x\n",
                     dx, dy, wheel, (unsigned)data.buttons);
    }

    const int changed = buttons ^ s_prevButtons;
    if (inMenu && (dx != 0 || dy != 0 || wheel != 0 || changed != 0))
        Ps2UsbInput::notifyMenuPointerActivity();

    if (navPadMode(inMenu))
    {
        const int pressedNow = buttons & ~s_prevButtons;
        unsigned short latch = 0;
        if (pressedNow & PS2MOUSE_BTN1) latch |= PS2_PAD_CROSS;
        if (pressedNow & PS2MOUSE_BTN2) latch |= PS2_PAD_CIRCLE;
        if (wheel != 0)
            latch |= (wheel * kWheelSign > 0) ? PS2_PAD_UP : PS2_PAD_DOWN;
        if (latch != 0)
            ps2PadLatchPressed(platformMenuPad(), latch);
        s_prevButtons = buttons;
        return;
    }

    s_prevButtons = buttons;

    if (inMenu)
    {
        if (dx != 0 || dy != 0)
        {
            Ps2Pointer::move((float)dx * kMenuCursorScale, (float)dy * kMenuCursorScale);
            Ps2Pointer::publish();
        }
        const int x = Ps2Pointer::x();
        const int y = Ps2Pointer::y();
        for (int b = 0; b < 3; ++b)
            if (changed & (1 << b))
                lwjgl::Mouse::detail::pushButton(b, (buttons & (1 << b)) != 0, x, y);
        if (wheel != 0)
        {
            const int direction = wheel > 0 ? kWheelSign : -kWheelSign;
            int notches = wheel < 0 ? -wheel : wheel;
            if (notches > kMaxWheelNotches)
                notches = kMaxWheelNotches;
            for (int i = 0; i < notches; ++i)
                lwjgl::Mouse::detail::pushWheel(direction, x, y);
        }
    }
    else
    {
        if (dx != 0 || dy != 0)
            lwjgl::Mouse::detail::pushMotion(0, 0, dx, dy);
        for (int b = 0; b < 3; ++b)
            if (changed & (1 << b))
                lwjgl::Mouse::detail::pushButton(b, (buttons & (1 << b)) != 0, 0, 0);
        if (wheel != 0)
        {
            const int direction = wheel > 0 ? kWheelSign : -kWheelSign;
            int notches = wheel < 0 ? -wheel : wheel;
            if (notches > kMaxWheelNotches)
                notches = kMaxWheelNotches;
            for (int i = 0; i < notches; ++i)
                lwjgl::Mouse::detail::pushWheel(direction, 0, 0);
        }
    }
}

unsigned short bootButtonForHid(u8 hid)
{
    switch (hid)
    {
    case 0x50: case 0x04: return PS2_PAD_LEFT;
    case 0x4F: case 0x07: return PS2_PAD_RIGHT;
    case 0x28: case 0x58: case 0x2C: return PS2_PAD_CROSS;
    case 0x29: return PS2_PAD_CIRCLE;
    case 0x2B: return PS2_PAD_SELECT;
    default: return 0;
    }
}

bool s_usbdTried = false;

int loadHidDriver(const char* assetKey, const char* fallbackPath)
{
    int module = Ps2IrxLoader::load(assetKey, fallbackPath);
    if (module < 0 && !s_usbdTried)
    {
        s_usbdTried = true;
        Ps2IrxLoader::load("irx/usbd.irx", "host:usbd.irx");
        module = Ps2IrxLoader::load(assetKey, fallbackPath);
    }
    return module;
}

void initThread(void*)
{
    // Wait until Ps2Assets::init() finishes resolving data/ and mounting assets.pak.
    while (!Ps2Assets::initComplete())
        DelayThread(50 * 1000);

    const int kbdIrx = loadHidDriver("irx/ps2kbd.irx", "host:ps2kbd.irx");
    const int mouseIrx = loadHidDriver("irx/ps2mouse.irx", "host:ps2mouse.irx");

    if (kbdIrx >= 0 && PS2KbdInit() > 0)
    {
        PS2KbdSetReadmode(PS2KBD_READMODE_RAW);
        PS2KbdSetBlockingMode(PS2KBD_NONBLOCKING);
        s_kbdReady = true;
        MC_LOG_INFO("input", "[PS2] USB keyboard ready (irx=%d)\n", kbdIrx);
    }
    else
    {
        MC_LOG_INFO("input", "[PS2] USB keyboard unavailable (irx=%d)\n", kbdIrx);
    }

    if (mouseIrx >= 0 && PS2MouseInit() >= 0)
    {
        PS2MouseSetReadMode(PS2MOUSE_READMODE_DIFF);
        s_mouseReady = true;
        MC_LOG_INFO("input", "[PS2] USB mouse ready (irx=%d)\n", mouseIrx);
    }
    else
    {
        MC_LOG_INFO("input", "[PS2] USB mouse unavailable (irx=%d)\n", mouseIrx);
    }

    ExitThread();
}

} // namespace

namespace Ps2UsbInput
{

void initialize()
{
    // WHY: disabled for now. On the real PS2 (03-12) the boot hung right after loading ps2kbd.irx on top of
    // our embedded usbd; until agy fixes it, USB keyboard/mouse stay off so the game boots.
    return;
    ee_thread_t th = {};
    th.func = (void*)initThread;
    th.stack = s_initStack;
    th.stack_size = sizeof(s_initStack);
    th.gp_reg = &_gp;
    // Run slightly above kMain (96) so the one-shot init thread is never starved
    // by main's busy-wait vsync loop, while staying below network/audio workers.
    th.initial_priority = Ps2ThreadPriority::kMain - 2;
    const int tid = CreateThread(&th);
    if (tid >= 0)
    {
        StartThread(tid, nullptr);
        MC_LOG_INFO("input", "[PS2] USB input init thread %d\n", tid);
    }
    else
    {
        MC_LOG_ERROR("input", "[PS2] USB input init thread failed: %d\n", tid);
    }
}

void poll(bool inMenu, bool specializedMenuNavigation)
{
    s_specializedMenu = specializedMenuNavigation;
    if (s_kbdReady)
        pollKeyboard(inMenu);
    if (s_mouseReady)
        pollMouse(inMenu);
}

bool menuPointerActive()
{
    return s_mouseReady && s_menuPointerActive;
}

void notifyMenuPointerActivity()
{
    s_menuPointerActive = true;
}

void notifyMenuPadActivity()
{
    s_menuPointerActive = false;
}

unsigned short pollBootButtons()
{
    unsigned short out = 0;

    if (s_kbdReady)
    {
        kbd_rawkey key = {};
        for (int guard = 0; guard < 32; ++guard)
        {
            if (PS2KbdReadRaw(&key) <= 0)
                break;
            const bool down = key.state == PS2KBD_RAWKEY_DOWN || key.state == 1;
            if (key.key >= 0xE0 && key.key <= 0xE7)
            {
                const int bit = 1 << (key.key - 0xE0);
                if (down)
                    s_mods |= bit;
                else
                    s_mods &= ~bit;
                continue;
            }
            const unsigned short button = bootButtonForHid((u8)key.key);
            if (button == 0)
                continue;
            s_swallowed[key.key & 0xFF] = down ? 1 : 0;
            if (down)
                out |= button;
        }
    }

    if (s_mouseReady)
    {
        PS2MouseData data = {};
        if (PS2MouseRead(&data) > 0)
        {
            const int buttons = (int)(data.buttons & (PS2MOUSE_BTN1 | PS2MOUSE_BTN2 | PS2MOUSE_BTN3));
            if ((buttons & PS2MOUSE_BTN1) && !(s_prevButtons & PS2MOUSE_BTN1))
                out |= PS2_PAD_CROSS;
            const int wheel = (int)data.wheel;
            if (wheel != 0)
                out |= (wheel * kWheelSign > 0) ? PS2_PAD_LEFT : PS2_PAD_RIGHT;
            s_prevButtons = buttons;
        }
    }

    return out;
}

bool keyboardTypedWithin(int windowMs)
{
    if (s_lastKeyDownMs < 0)
        return false;
    return consoleInputNowMs() - s_lastKeyDownMs <= windowMs;
}

} // namespace Ps2UsbInput

#endif // PS2_PLATFORM
