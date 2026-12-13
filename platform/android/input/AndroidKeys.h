/**
 * Android key codes (AKEYCODE_*) -> scan codes + virtual keys of the engine (input/KeyCodes.h)
 *
 * The engine uses the windows set 1 scan codes and virtual keys on all platforms -> the hotkey files are the same.
 * Android has scan codes (AKeyEvent_getScanCode = linux evdev codes), but soft keyboards don't send them
 * -> the mapping is based on the key code, which every keyboard sends.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_INPUT_KEYS_H
#define COMS_PLATFORM_ANDROID_INPUT_KEYS_H

#include "../../../stdlib/Stdlib.h"
#include "../../../input/KeyCodes.h"

#include <android/keycodes.h>

struct AndroidKeyMapping {
    uint16 scan_code;
    uint16 virtual_code;
};

/**
 * Scan code + virtual key of an android key code
 *
 * @param int32 key_code AKEYCODE_*
 *
 * @return AndroidKeyMapping {0, 0} = the engine doesn't know this key
 */
static inline
AndroidKeyMapping android_key_map(int32 key_code) NO_EXCEPT
{
    // Letters A-Z and digits 0-9 are contiguous in both systems
    if (key_code >= AKEYCODE_A && key_code <= AKEYCODE_Z) {
        static const uint16 letters[26] = {
            KEY_SCAN_CODE_A, KEY_SCAN_CODE_B, KEY_SCAN_CODE_C, KEY_SCAN_CODE_D, KEY_SCAN_CODE_E,
            KEY_SCAN_CODE_F, KEY_SCAN_CODE_G, KEY_SCAN_CODE_H, KEY_SCAN_CODE_I, KEY_SCAN_CODE_J,
            KEY_SCAN_CODE_K, KEY_SCAN_CODE_L, KEY_SCAN_CODE_M, KEY_SCAN_CODE_N, KEY_SCAN_CODE_O,
            KEY_SCAN_CODE_P, KEY_SCAN_CODE_Q, KEY_SCAN_CODE_R, KEY_SCAN_CODE_S, KEY_SCAN_CODE_T,
            KEY_SCAN_CODE_U, KEY_SCAN_CODE_V, KEY_SCAN_CODE_W, KEY_SCAN_CODE_X, KEY_SCAN_CODE_Y,
            KEY_SCAN_CODE_Z,
        };

        const int32 index = key_code - AKEYCODE_A;

        return { letters[index], (uint16) (VIRTUAL_KEY_A + index) };
    }

    if (key_code >= AKEYCODE_0 && key_code <= AKEYCODE_9) {
        const int32 index = key_code - AKEYCODE_0;

        // Scan codes: 1-9 = 0x02-0x0A, 0 = 0x0B
        return {
            (uint16) (index == 0 ? KEY_SCAN_CODE_0 : KEY_SCAN_CODE_1 + index - 1),
            (uint16) (VIRTUAL_KEY_0 + index)
        };
    }

    if (key_code >= AKEYCODE_F1 && key_code <= AKEYCODE_F12) {
        const int32 index = key_code - AKEYCODE_F1;

        return {
            (uint16) (index < 10 ? KEY_SCAN_CODE_F1 + index : KEY_SCAN_CODE_F11 + index - 10),
            (uint16) (VIRTUAL_KEY_F1 + index)
        };
    }

    if (key_code >= AKEYCODE_NUMPAD_0 && key_code <= AKEYCODE_NUMPAD_9) {
        static const uint16 numpad[10] = {
            KEY_SCAN_CODE_NUM_0, KEY_SCAN_CODE_NUM_1, KEY_SCAN_CODE_NUM_2, KEY_SCAN_CODE_NUM_3, KEY_SCAN_CODE_NUM_4,
            KEY_SCAN_CODE_NUM_5, KEY_SCAN_CODE_NUM_6, KEY_SCAN_CODE_NUM_7, KEY_SCAN_CODE_NUM_8, KEY_SCAN_CODE_NUM_9,
        };

        const int32 index = key_code - AKEYCODE_NUMPAD_0;

        return { numpad[index], (uint16) (VIRTUAL_KEY_NUMPAD0 + index) };
    }

    switch (key_code) {
        case AKEYCODE_ESCAPE: return { KEY_SCAN_CODE_ESCAPE, VIRTUAL_KEY_ESCAPE };
        // The back button/gesture behaves like escape (closes windows/menus)
        case AKEYCODE_BACK: return { KEY_SCAN_CODE_ESCAPE, VIRTUAL_KEY_ESCAPE };
        case AKEYCODE_MINUS: return { KEY_SCAN_CODE_MINUS, VIRTUAL_KEY_OEM_MINUS };
        case AKEYCODE_EQUALS: return { KEY_SCAN_CODE_EQUALS, VIRTUAL_KEY_OEM_PLUS };
        case AKEYCODE_DEL: return { KEY_SCAN_CODE_BACKSPACE, VIRTUAL_KEY_BACK };
        case AKEYCODE_TAB: return { KEY_SCAN_CODE_TAB, VIRTUAL_KEY_TAB };
        case AKEYCODE_LEFT_BRACKET: return { KEY_SCAN_CODE_LBRACKET, VIRTUAL_KEY_OEM_4 };
        case AKEYCODE_RIGHT_BRACKET: return { KEY_SCAN_CODE_RBRACKET, VIRTUAL_KEY_OEM_6 };
        case AKEYCODE_ENTER: return { KEY_SCAN_CODE_ENTER, VIRTUAL_KEY_RETURN };
        case AKEYCODE_CTRL_LEFT: return { KEY_SCAN_CODE_LCTRL, VIRTUAL_KEY_LCONTROL };
        case AKEYCODE_SEMICOLON: return { KEY_SCAN_CODE_SEMICOLON, VIRTUAL_KEY_OEM_1 };
        case AKEYCODE_APOSTROPHE: return { KEY_SCAN_CODE_APOSTROPHE, VIRTUAL_KEY_OEM_7 };
        case AKEYCODE_GRAVE: return { KEY_SCAN_CODE_GRAVE, VIRTUAL_KEY_OEM_3 };
        case AKEYCODE_SHIFT_LEFT: return { KEY_SCAN_CODE_LSHIFT, VIRTUAL_KEY_LSHIFT };
        case AKEYCODE_BACKSLASH: return { KEY_SCAN_CODE_BACKSLASH, VIRTUAL_KEY_OEM_5 };
        case AKEYCODE_COMMA: return { KEY_SCAN_CODE_COMMA, VIRTUAL_KEY_OEM_COMMA };
        case AKEYCODE_PERIOD: return { KEY_SCAN_CODE_PERIOD, VIRTUAL_KEY_OEM_PERIOD };
        case AKEYCODE_SLASH: return { KEY_SCAN_CODE_SLASH, VIRTUAL_KEY_OEM_2 };
        case AKEYCODE_SHIFT_RIGHT: return { KEY_SCAN_CODE_RSHIFT, VIRTUAL_KEY_RSHIFT };
        case AKEYCODE_NUMPAD_MULTIPLY: return { KEY_SCAN_CODE_NUM_MULTIPLY, VIRTUAL_KEY_MULTIPLY };
        case AKEYCODE_ALT_LEFT: return { KEY_SCAN_CODE_LALT, VIRTUAL_KEY_LMENU };
        case AKEYCODE_SPACE: return { KEY_SCAN_CODE_SPACE, VIRTUAL_KEY_SPACE };
        case AKEYCODE_CAPS_LOCK: return { KEY_SCAN_CODE_CAPSLOCK, VIRTUAL_KEY_CAPITAL };
        case AKEYCODE_NUM_LOCK: return { KEY_SCAN_CODE_NUMLOCK, VIRTUAL_KEY_NUMLOCK };
        case AKEYCODE_SCROLL_LOCK: return { KEY_SCAN_CODE_SCROLLLOCK, VIRTUAL_KEY_SCROLL };
        case AKEYCODE_NUMPAD_SUBTRACT: return { KEY_SCAN_CODE_NUM_MINUS, VIRTUAL_KEY_SUBTRACT };
        case AKEYCODE_NUMPAD_ADD: return { KEY_SCAN_CODE_NUM_PLUS, VIRTUAL_KEY_ADD };
        case AKEYCODE_NUMPAD_DOT: return { KEY_SCAN_CODE_NUM_PERIOD, VIRTUAL_KEY_DECIMAL };
        case AKEYCODE_NUMPAD_ENTER: return { (uint16) KEY_SCAN_CODE_E0_NUM_ENTER, VIRTUAL_KEY_RETURN };
        case AKEYCODE_NUMPAD_DIVIDE: return { (uint16) KEY_SCAN_CODE_E0_NUM_DIVIDE, VIRTUAL_KEY_DIVIDE };
        case AKEYCODE_INSERT: return { (uint16) KEY_SCAN_CODE_E0_INSERT, VIRTUAL_KEY_INSERT };
        case AKEYCODE_FORWARD_DEL: return { (uint16) KEY_SCAN_CODE_E0_DELETE, VIRTUAL_KEY_DELETE };
        case AKEYCODE_MOVE_HOME: return { (uint16) KEY_SCAN_CODE_E0_HOME, VIRTUAL_KEY_HOME };
        case AKEYCODE_MOVE_END: return { (uint16) KEY_SCAN_CODE_E0_END, VIRTUAL_KEY_END };
        case AKEYCODE_PAGE_UP: return { (uint16) KEY_SCAN_CODE_E0_PAGEUP, VIRTUAL_KEY_PRIOR };
        case AKEYCODE_PAGE_DOWN: return { (uint16) KEY_SCAN_CODE_E0_PAGEDOWN, VIRTUAL_KEY_NEXT };
        case AKEYCODE_DPAD_UP: return { (uint16) KEY_SCAN_CODE_E0_UP, VIRTUAL_KEY_UP };
        case AKEYCODE_DPAD_LEFT: return { (uint16) KEY_SCAN_CODE_E0_LEFT, VIRTUAL_KEY_LEFT };
        case AKEYCODE_DPAD_DOWN: return { (uint16) KEY_SCAN_CODE_E0_DOWN, VIRTUAL_KEY_DOWN };
        case AKEYCODE_DPAD_RIGHT: return { (uint16) KEY_SCAN_CODE_E0_RIGHT, VIRTUAL_KEY_RIGHT };
        case AKEYCODE_CTRL_RIGHT: return { (uint16) KEY_SCAN_CODE_E0_RCTRL, VIRTUAL_KEY_RCONTROL };
        case AKEYCODE_ALT_RIGHT: return { (uint16) KEY_SCAN_CODE_E0_RALT, VIRTUAL_KEY_RMENU };
        default: return { 0, 0 };
    }
}

/**
 * Text control code (InputTextControl) of keys that don't create a character
 *
 * @param uint16 virtual_code Virtual key
 *
 * @return uint32 0 = no text control
 */
static inline
uint32 android_key_text_control(uint16 virtual_code) NO_EXCEPT
{
    switch (virtual_code) {
        case VIRTUAL_KEY_BACK: return INPUT_TEXT_BACKSPACE;
        case VIRTUAL_KEY_TAB: return INPUT_TEXT_TAB;
        case VIRTUAL_KEY_RETURN: return INPUT_TEXT_ENTER;
        case VIRTUAL_KEY_ESCAPE: return INPUT_TEXT_ESCAPE;
        case VIRTUAL_KEY_DELETE: return INPUT_TEXT_DELETE;
        case VIRTUAL_KEY_LEFT: return INPUT_TEXT_LEFT;
        case VIRTUAL_KEY_RIGHT: return INPUT_TEXT_RIGHT;
        case VIRTUAL_KEY_UP: return INPUT_TEXT_UP;
        case VIRTUAL_KEY_DOWN: return INPUT_TEXT_DOWN;
        case VIRTUAL_KEY_HOME: return INPUT_TEXT_HOME;
        case VIRTUAL_KEY_END: return INPUT_TEXT_END;
        default: return 0;
    }
}

#endif
