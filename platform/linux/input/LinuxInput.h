/**
 * Keyboard + mouse input of the linux platform layer
 *
 * Converts the input events of the window (WindowPlatform::input_events, see WindowInput.h) into the Input states,
 * once per tick (same purpose as the raw input buffer on windows).
 *
 * X11/Wayland combine all keyboards + mice of the user -> they are one virtual keyboard + mouse device of the first input.
 * The controllers are handled by LinuxController.h
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_INPUT_H
#define COMS_PLATFORM_LINUX_INPUT_H

#include "../../../stdlib/Stdlib.h"
#include "../../../input/Input.cpp"
#include "../../../system/Window.h"
#include "../../../system/Window.cpp"
#include "../../../utils/TimeUtils.h"
#include "../../../architecture/Intrinsics.h"

// Handle of the virtual keyboard + mouse device (InputHandle, NULL = no device)
#define LINUX_INPUT_DEVICE_HANDLE ((InputHandle) (uintptr_t) 1)

// The pointer is moved to the center of the window again if the event of the last movement didn't arrive
#define LINUX_INPUT_WARP_TIMEOUT_US (100 * MILLI_MICRO)

struct LinuxMouseState {
    // The pointer was locked in the last tick (Input::pointer_locked)
    bool was_locked;

    // Last time we moved the pointer
    uint64 warp_time;

    // Movement that is smaller than a pixel because of the sensitivity
    f32 rest_x;
    f32 rest_y;
};

static LinuxMouseState _linux_mouse = {};

/**
 * Last pointer position in window coordinates
 *
 * @param Window* window Window
 *
 * @return v2_int32
 */
FORCE_INLINE
v2_int32 input_mouse_position(const Window* const window) NO_EXCEPT
{
    return { window->platform_window->mouse_x, window->platform_window->mouse_y };
}

/**
 * System mouse sensitivity (X11/Wayland already apply the settings of the desktop to the movement)
 */
FORCE_INLINE
f32 input_mouse_sensitivity() NO_EXCEPT
{
    return 1.0f;
}

/**
 * Scan code of the key with a letter in the current keyboard layout (e.g. 'z' is on another key on QWERTZ keyboards)
 *
 * @param char letter Lower case letter
 *
 * @return int32 Scan code (0 = unknown)
 */
static inline
int32 input_linux_layout_scan_code(char letter) NO_EXCEPT
{
    const DisplayServer* const server = _display_server;
    if (!server) {
        return 0;
    }

    // Keysyms of ASCII letters are their ASCII codes. X11 + xkb key codes = evdev key codes + 8
    // The evdev codes of the letter keys (Q - M) are identical to the scan codes
    for (uint32 code = 16; code <= 50; ++code) {
        uint32 symbol = 0;
        if (server->type == DISPLAY_SERVER_TYPE_X11) {
            symbol = (uint32) pXkbKeycodeToKeysym(server->x11_display, (unsigned char) (code + 8), 0, 0);
        } else if (server->type == DISPLAY_SERVER_TYPE_WAYLAND && server->xkb_state) {
            symbol = pXkbStateKeyGetOneSym(server->xkb_state, code + 8);
        }

        if (symbol == (uint32) letter) {
            return (int32) code;
        }
    }

    return 0;
}

/**
 * Connects the virtual keyboard + mouse device to an input
 *
 * @param Input* input Input
 *
 * @return void
 */
static inline
void input_linux_init(Input* const input) NO_EXCEPT
{
    input->keyboard.handle[0] = LINUX_INPUT_DEVICE_HANDLE;
    input->mouse.handle[0] = LINUX_INPUT_DEVICE_HANDLE;
    input->device_types |= INPUT_TYPE_MOUSE_KEYBOARD;
    input_state_connection_update(input);
}

/**
 * Resets the pointer to the position of the cursor (e.g. the window got the focus)
 *
 * @param const Window* window      Window
 * @param Input*        states      Input states
 * @param int32         state_count Amount of input states
 *
 * @return void
 */
static inline
void input_linux_mouse_update(const Window* const __restrict window, Input* const __restrict states, int32 state_count) NO_EXCEPT
{
    Input* const input = input_kbm_find(states, state_count);
    if (!input) {
        return;
    }

    // X11: the window manager may have moved/created the window below the pointer without an enter event
    WindowPlatform* const platform_window = window->platform_window;
    if (platform_window->display_server && platform_window->display_server->type == DISPLAY_SERVER_TYPE_X11) {
        unsigned long root, child;
        int32 root_x, root_y, x, y;
        uint32 mask;
        if (pXQueryPointer(
                platform_window->display_server->x11_display, platform_window->x11_window,
                &root, &child, &root_x, &root_y, &x, &y, &mask
            )
        ) {
            platform_window->mouse_x = x;
            platform_window->mouse_y = y;
        }
    }

    const v2_int32 position = input_mouse_position(window);
    input->state.x[0] = (int16) oms_clamp(position.x, 0, (int32) window->state_current.client_width);
    input->state.y[0] = (int16) oms_clamp(position.y, 0, (int32) window->state_current.client_height);
}

static inline
void input_linux_mouse_key(Input* const input, uint16 button, KeyPressType state, int16 value, uint64 time) NO_EXCEPT
{
    const InputKey key = {
        SMN(scan_code) (uint16) (button | INPUT_MOUSE_PREFIX),
        SMN(virtual_code) 0,
        SMN(key_state) state,
        SMN(flags) 0,
        SMN(value) value,
        SMN(time) time
    };

    input_set_state(input->state.active_keys, &key);
    input->general_states |= INPUT_STATE_GENERAL_INPUT_CHANGE;
}

static inline
void input_linux_mouse_move(Input* const __restrict input, const WindowInputEvent* const __restrict event, v2_int16 window_dim) NO_EXCEPT
{
    int16 dx = event->dx;
    int16 dy = event->dy;

    if (input->pointer_locked) {
        // The sensitivity only affects the movement (e.g. camera), the pointer uses the speed of the desktop
        LinuxMouseState* const mouse = &_linux_mouse;
        mouse->rest_x += (f32) dx * input->cursor_sensitivity;
        mouse->rest_y += (f32) dy * input->cursor_sensitivity;

        dx = (int16) mouse->rest_x;
        dy = (int16) mouse->rest_y;
        mouse->rest_x -= (f32) dx;
        mouse->rest_y -= (f32) dy;
    } else if (event->type == WINDOW_INPUT_EVENT_MOUSE_MOVE) {
        input->state.x[0] = event->x;
        input->state.y[0] = event->y;
    } else {
        // The cursor of the application is drawn at our position -> must stay inside of the window
        input->state.x[0] = oms_clamp((int16) (input->state.x[0] + dx), (int16) 0, window_dim.width);
        input->state.y[0] = oms_clamp((int16) (input->state.y[0] + dy), (int16) 0, window_dim.height);
    }

    if (!dx && !dy) {
        return;
    }

    input->state.dx[0] += dx;
    input->state.dy[0] += dy;

    // Mouse movement is handled like a key (same as raw input on windows)
    input_linux_mouse_key(input, INPUT_MOUSE_MOVE, KEY_PRESS_TYPE_RELEASED, 0, event->time);
}

/**
 * Text of a key down event (only while typing)
 *
 * @return bool true if the key created text
 */
static inline
bool input_linux_text_add(InputState* const __restrict state, const WindowInputEvent* const __restrict event) NO_EXCEPT
{
    const bool ctrl = (event->modifiers & WINDOW_INPUT_MODIFIER_CTRL) != 0;
    const bool shift = (event->modifiers & WINDOW_INPUT_MODIFIER_SHIFT) != 0;

    uint32 code = 0;
    if (ctrl) {
        switch (event->virtual_code) {
            case VIRTUAL_KEY_A: code = INPUT_TEXT_SELECT_ALL; break;
            case VIRTUAL_KEY_C: code = INPUT_TEXT_COPY; break;
            case VIRTUAL_KEY_V: code = INPUT_TEXT_PASTE; break;
            case VIRTUAL_KEY_X: code = INPUT_TEXT_CUT; break;
            default: {
            }
        }
    } else if (event->unicode >= 0x20 && event->unicode != 0x7F) {
        code = event->unicode;
    }

    if (!code) {
        switch (event->virtual_code) {
            case VIRTUAL_KEY_BACK: code = INPUT_TEXT_BACKSPACE; break;
            case VIRTUAL_KEY_TAB: code = INPUT_TEXT_TAB; break;
            case VIRTUAL_KEY_RETURN: code = INPUT_TEXT_ENTER; break;
            case VIRTUAL_KEY_ESCAPE: code = INPUT_TEXT_ESCAPE; break;
            case VIRTUAL_KEY_DELETE: code = INPUT_TEXT_DELETE; break;
            case VIRTUAL_KEY_LEFT: code = INPUT_TEXT_LEFT; break;
            case VIRTUAL_KEY_RIGHT: code = INPUT_TEXT_RIGHT; break;
            case VIRTUAL_KEY_UP: code = INPUT_TEXT_UP; break;
            case VIRTUAL_KEY_DOWN: code = INPUT_TEXT_DOWN; break;
            case VIRTUAL_KEY_HOME: code = INPUT_TEXT_HOME; break;
            case VIRTUAL_KEY_END: code = INPUT_TEXT_END; break;
            default: return false;
        }

        if (code != INPUT_TEXT_ENTER && code != INPUT_TEXT_ESCAPE) {
            code |= shift ? (uint32) INPUT_TEXT_MOD_SHIFT : 0;
            code |= ctrl ? (uint32) INPUT_TEXT_MOD_CTRL : 0;
        }
    }

    if (state->text_count < INPUT_TEXT_MAX_CODES) {
        state->text[state->text_count++] = code;
    }

    return true;
}

/**
 * Keeps the real pointer inside of the window while the application locks the pointer (e.g. camera rotation)
 *
 * X11 only reports the movement of the pointer -> it must not reach the border of the window
 * Wayland reports the movement independent from the position -> nothing to do
 */
static inline
void input_linux_pointer_lock_update(Window* const __restrict window, Input* const __restrict input) NO_EXCEPT
{
    LinuxMouseState* const mouse = &_linux_mouse;
    WindowPlatform* const platform_window = window->platform_window;

    if (!platform_window->display_server || platform_window->display_server->type != DISPLAY_SERVER_TYPE_X11) {
        return;
    }

    if (!input->pointer_locked) {
        if (mouse->was_locked) {
            // The pointer continues where the application draws it
            window_mouse_warp(window, input->state.x[0], input->state.y[0]);
            mouse->rest_x = 0.0f;
            mouse->rest_y = 0.0f;
        }

        mouse->was_locked = false;

        return;
    }

    mouse->was_locked = true;

    const uint64 time = time_mu();
    if (platform_window->mouse_warp_pending && time < mouse->warp_time + LINUX_INPUT_WARP_TIMEOUT_US) {
        return;
    }

    const int32 center_x = window->state_current.client_width / 2;
    const int32 center_y = window->state_current.client_height / 2;
    if (abs(platform_window->mouse_x - center_x) > center_x / 2
        || abs(platform_window->mouse_y - center_y) > center_y / 2
    ) {
        mouse->warp_time = time;
        window_mouse_warp(window, center_x, center_y);
    }
}

/**
 * Converts the input events of the window into the input states
 *
 * @param Window*   window      Window (the events are consumed)
 * @param Input*    states      Input states
 * @param int32     state_count Amount of input states
 *
 * @return int16 Amount of handled events
 */
static inline
int16 input_linux_handle(
    Window* const __restrict window,
    Input* const __restrict states, int32 state_count
) NO_EXCEPT
{
    WindowPlatform* const platform_window = window->platform_window;
    const int32 event_count = platform_window->input_event_count;
    platform_window->input_event_count = 0;

    Input* const input = input_kbm_find(states, state_count);
    if (!input) {
        return 0;
    }

    const v2_int16 window_dim = {
        (int16) window->state_current.client_width,
        (int16) window->state_current.client_height
    };

    for (int32 i = 0; i < event_count; ++i) {
        const WindowInputEvent* const event = &platform_window->input_events[i];

        switch (event->type) {
            case WINDOW_INPUT_EVENT_MOUSE_MOVE:
            case WINDOW_INPUT_EVENT_MOUSE_MOVE_RELATIVE: {
                input_linux_mouse_move(input, event, window_dim);
            } break;
            case WINDOW_INPUT_EVENT_MOUSE_DOWN: {
                input_linux_mouse_key(input, event->scan_code, KEY_PRESS_TYPE_PRESSED, 0, event->time);
            } break;
            case WINDOW_INPUT_EVENT_MOUSE_UP: {
                input_linux_mouse_key(input, event->scan_code, KEY_PRESS_TYPE_RELEASED, 0, event->time);
            } break;
            case WINDOW_INPUT_EVENT_MOUSE_WHEEL: {
                input_linux_mouse_key(input, INPUT_MOUSE_BUTTON_WHEEL, KEY_PRESS_TYPE_RELEASED, event->value, event->time);
            } break;
            case WINDOW_INPUT_EVENT_MOUSE_HWHEEL: {
                input_linux_mouse_key(input, INPUT_MOUSE_BUTTON_HWHEEL, KEY_PRESS_TYPE_RELEASED, event->value, event->time);
            } break;
            case WINDOW_INPUT_EVENT_KEY_DOWN:
            case WINDOW_INPUT_EVENT_KEY_UP: {
                const bool down = event->type == WINDOW_INPUT_EVENT_KEY_DOWN;

                InputKey* active_key = NULL;
                if (event->scan_code) {
                    const InputKey key = {
                        SMN(scan_code) (uint16) (event->scan_code | INPUT_KEYBOARD_PREFIX),
                        SMN(virtual_code) (uint16) (event->virtual_code | INPUT_KEYBOARD_PREFIX),
                        SMN(key_state) down ? KEY_PRESS_TYPE_PRESSED : KEY_PRESS_TYPE_RELEASED,
                        SMN(flags) 0,
                        SMN(value) 0,
                        SMN(time) event->time
                    };

                    active_key = input_set_state(input->state.active_keys, &key);
                    input->general_states |= INPUT_STATE_GENERAL_INPUT_CHANGE;
                }

                // Text is created directly from the key event (also for key repeat events)
                // Text keys don't trigger hotkeys while typing
                if (down
                    && (input->context & HOTKEY_CONTEXT_TYPING)
                    && input_linux_text_add(&input->state, event)
                    && active_key
                ) {
                    active_key->flags |= INPUT_KEY_FLAG_TEXT;
                }
            } break;
            default: {
            }
        }
    }

    input_linux_pointer_lock_update(window, input);

    return (int16) event_count;
}

#endif
