/**
 * Linux key codes (evdev, KEY_* of linux/input-event-codes.h) -> scan codes + virtual keys of the engine (input/KeyCodes.h)
 *
 * The engine uses the windows set 1 scan codes and virtual keys on all platforms -> the hotkey files are the same.
 * X11 (key code - 8) and Wayland both use the evdev codes. The codes 1 - 88 are identical to the set 1 scan codes.
 *
 * The scan codes have no E0 prefix (e.g. arrow up = numpad 8 = 0x48), same as the raw input on windows.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_INPUT_KEYS_H
#define COMS_PLATFORM_LINUX_INPUT_KEYS_H

#include "../../../stdlib/Stdlib.h"
#include "../../../input/KeyCodes.h"

struct LinuxKeyMapping {
    uint16 scan_code;
    uint16 virtual_code;
};

/**
 * Scan code + virtual key (us layout) of a linux key code
 *
 * @param uint32 key_code Linux key code (KEY_*)
 *
 * @return LinuxKeyMapping {0, 0} = the engine doesn't know this key
 */
static inline
LinuxKeyMapping linux_key_map(uint32 key_code) NO_EXCEPT
{
    // Index = key code = scan code (set 1)
    static const uint8 keys[89] = {
        0,
        VIRTUAL_KEY_ESCAPE,
        VIRTUAL_KEY_1, VIRTUAL_KEY_2, VIRTUAL_KEY_3, VIRTUAL_KEY_4, VIRTUAL_KEY_5,
        VIRTUAL_KEY_6, VIRTUAL_KEY_7, VIRTUAL_KEY_8, VIRTUAL_KEY_9, VIRTUAL_KEY_0,
        VIRTUAL_KEY_OEM_MINUS, VIRTUAL_KEY_OEM_PLUS, VIRTUAL_KEY_BACK,
        VIRTUAL_KEY_TAB,
        VIRTUAL_KEY_Q, VIRTUAL_KEY_W, VIRTUAL_KEY_E, VIRTUAL_KEY_R, VIRTUAL_KEY_T,
        VIRTUAL_KEY_Y, VIRTUAL_KEY_U, VIRTUAL_KEY_I, VIRTUAL_KEY_O, VIRTUAL_KEY_P,
        VIRTUAL_KEY_OEM_4, VIRTUAL_KEY_OEM_6, VIRTUAL_KEY_RETURN,
        VIRTUAL_KEY_LCONTROL,
        VIRTUAL_KEY_A, VIRTUAL_KEY_S, VIRTUAL_KEY_D, VIRTUAL_KEY_F, VIRTUAL_KEY_G,
        VIRTUAL_KEY_H, VIRTUAL_KEY_J, VIRTUAL_KEY_K, VIRTUAL_KEY_L,
        VIRTUAL_KEY_OEM_1, VIRTUAL_KEY_OEM_7, VIRTUAL_KEY_OEM_3,
        VIRTUAL_KEY_LSHIFT, VIRTUAL_KEY_OEM_5,
        VIRTUAL_KEY_Z, VIRTUAL_KEY_X, VIRTUAL_KEY_C, VIRTUAL_KEY_V, VIRTUAL_KEY_B,
        VIRTUAL_KEY_N, VIRTUAL_KEY_M,
        VIRTUAL_KEY_OEM_COMMA, VIRTUAL_KEY_OEM_PERIOD, VIRTUAL_KEY_OEM_2,
        VIRTUAL_KEY_RSHIFT, VIRTUAL_KEY_MULTIPLY,
        VIRTUAL_KEY_LMENU, VIRTUAL_KEY_SPACE, VIRTUAL_KEY_CAPITAL,
        VIRTUAL_KEY_F1, VIRTUAL_KEY_F2, VIRTUAL_KEY_F3, VIRTUAL_KEY_F4, VIRTUAL_KEY_F5,
        VIRTUAL_KEY_F6, VIRTUAL_KEY_F7, VIRTUAL_KEY_F8, VIRTUAL_KEY_F9, VIRTUAL_KEY_F10,
        VIRTUAL_KEY_NUMLOCK, VIRTUAL_KEY_SCROLL,
        VIRTUAL_KEY_NUMPAD7, VIRTUAL_KEY_NUMPAD8, VIRTUAL_KEY_NUMPAD9, VIRTUAL_KEY_SUBTRACT,
        VIRTUAL_KEY_NUMPAD4, VIRTUAL_KEY_NUMPAD5, VIRTUAL_KEY_NUMPAD6, VIRTUAL_KEY_ADD,
        VIRTUAL_KEY_NUMPAD1, VIRTUAL_KEY_NUMPAD2, VIRTUAL_KEY_NUMPAD3,
        VIRTUAL_KEY_NUMPAD0, VIRTUAL_KEY_DECIMAL,
        0, 0,
        // Additional key of iso keyboards (between left shift and z), VK_OEM_102
        0xE2,
        VIRTUAL_KEY_F11, VIRTUAL_KEY_F12,
    };

    if (key_code < ARRAY_COUNT(keys)) {
        return keys[key_code]
            ? LinuxKeyMapping { (uint16) key_code, keys[key_code] }
            : LinuxKeyMapping { 0, 0 };
    }

    // Extended keys
    switch (key_code) {
        case 96: return { KEY_SCAN_CODE_E0_NUM_ENTER & 0xFF, VIRTUAL_KEY_RETURN };
        case 97: return { KEY_SCAN_CODE_E0_RCTRL & 0xFF, VIRTUAL_KEY_RCONTROL };
        case 98: return { KEY_SCAN_CODE_E0_NUM_DIVIDE & 0xFF, VIRTUAL_KEY_DIVIDE };
        case 99: return { 0x37, VIRTUAL_KEY_SNAPSHOT };
        case 100: return { KEY_SCAN_CODE_E0_RALT & 0xFF, VIRTUAL_KEY_RMENU };
        case 102: return { KEY_SCAN_CODE_E0_HOME & 0xFF, VIRTUAL_KEY_HOME };
        case 103: return { KEY_SCAN_CODE_E0_UP & 0xFF, VIRTUAL_KEY_UP };
        case 104: return { KEY_SCAN_CODE_E0_PAGEUP & 0xFF, VIRTUAL_KEY_PRIOR };
        case 105: return { KEY_SCAN_CODE_E0_LEFT & 0xFF, VIRTUAL_KEY_LEFT };
        case 106: return { KEY_SCAN_CODE_E0_RIGHT & 0xFF, VIRTUAL_KEY_RIGHT };
        case 107: return { KEY_SCAN_CODE_E0_END & 0xFF, VIRTUAL_KEY_END };
        case 108: return { KEY_SCAN_CODE_E0_DOWN & 0xFF, VIRTUAL_KEY_DOWN };
        case 109: return { KEY_SCAN_CODE_E0_PAGEDOWN & 0xFF, VIRTUAL_KEY_NEXT };
        case 110: return { KEY_SCAN_CODE_E0_INSERT & 0xFF, VIRTUAL_KEY_INSERT };
        case 111: return { KEY_SCAN_CODE_E0_DELETE & 0xFF, VIRTUAL_KEY_DELETE };
        case 125: return { 0x5B, VIRTUAL_KEY_LWIN };
        case 126: return { 0x5C, VIRTUAL_KEY_RWIN };
        case 127: return { 0x5D, VIRTUAL_KEY_APPS };
        default: {
        }
    }

    // F13 - F23
    if (key_code >= 183 && key_code <= 193) {
        return { (uint16) (0x64 + key_code - 183), (uint16) (VIRTUAL_KEY_F13 + key_code - 183) };
    }

    return { 0, 0 };
}

/**
 * Virtual key of a key in the current keyboard layout
 *
 * Letters + digits follow the layout (e.g. qwertz: the key right of t is z -> VIRTUAL_KEY_Z), same as on windows.
 * Layouts without latin letters (e.g. cyrillic) use the position of the us layout.
 * The editing keys also follow the layout, they are often remapped (e.g. caps lock -> escape/backspace).
 *
 * @param uint16 virtual_code   Virtual key of the us layout from linux_key_map()
 * @param uint32 keysym         X11/xkb keysym of the key without modifiers
 *
 * @return uint16
 */
static inline
uint16 linux_key_virtual_code(uint16 virtual_code, uint32 keysym) NO_EXCEPT
{
    // Latin keysyms are identical to the character
    if (keysym >= 'a' && keysym <= 'z') {
        return (uint16) (VIRTUAL_KEY_A + keysym - 'a');
    }

    if (keysym >= '0' && keysym <= '9') {
        return (uint16) (VIRTUAL_KEY_0 + keysym - '0');
    }

    // X11/keysymdef.h (XK_BackSpace, ...)
    switch (keysym) {
        case 0xFF08: return VIRTUAL_KEY_BACK;
        case 0xFF09: return VIRTUAL_KEY_TAB;
        case 0xFF0D: return VIRTUAL_KEY_RETURN;
        case 0xFF1B: return VIRTUAL_KEY_ESCAPE;
        case 0xFF50: return VIRTUAL_KEY_HOME;
        case 0xFF51: return VIRTUAL_KEY_LEFT;
        case 0xFF52: return VIRTUAL_KEY_UP;
        case 0xFF53: return VIRTUAL_KEY_RIGHT;
        case 0xFF54: return VIRTUAL_KEY_DOWN;
        case 0xFF55: return VIRTUAL_KEY_PRIOR;
        case 0xFF56: return VIRTUAL_KEY_NEXT;
        case 0xFF57: return VIRTUAL_KEY_END;
        case 0xFF63: return VIRTUAL_KEY_INSERT;
        case 0xFFE5: return VIRTUAL_KEY_CAPITAL;
        case 0xFFFF: return VIRTUAL_KEY_DELETE;
        default: return virtual_code;
    }
}

/**
 * Virtual key of a numpad key without num lock (= navigation key)
 */
static inline
uint16 linux_key_numpad_navigation(uint16 virtual_code) NO_EXCEPT
{
    switch (virtual_code) {
        case VIRTUAL_KEY_NUMPAD0: return VIRTUAL_KEY_INSERT;
        case VIRTUAL_KEY_NUMPAD1: return VIRTUAL_KEY_END;
        case VIRTUAL_KEY_NUMPAD2: return VIRTUAL_KEY_DOWN;
        case VIRTUAL_KEY_NUMPAD3: return VIRTUAL_KEY_NEXT;
        case VIRTUAL_KEY_NUMPAD4: return VIRTUAL_KEY_LEFT;
        case VIRTUAL_KEY_NUMPAD5: return VIRTUAL_KEY_CLEAR;
        case VIRTUAL_KEY_NUMPAD6: return VIRTUAL_KEY_RIGHT;
        case VIRTUAL_KEY_NUMPAD7: return VIRTUAL_KEY_HOME;
        case VIRTUAL_KEY_NUMPAD8: return VIRTUAL_KEY_UP;
        case VIRTUAL_KEY_NUMPAD9: return VIRTUAL_KEY_PRIOR;
        case VIRTUAL_KEY_DECIMAL: return VIRTUAL_KEY_DELETE;
        default: return virtual_code;
    }
}

#endif
