/**
 * Input handling of the Android platform layer
 *
 * Converts the input events of the window (WindowPlatform::input_events, see platform/android/Window.cpp)
 * into the Input states, once per tick (same purpose as the raw input buffer on windows).
 *
 * All android devices (touch screen, mice, hardware + soft keyboards) are one virtual keyboard + mouse device
 * of the first input. The touch screen emulates a mouse:
 *      1 finger                    left mouse button + mouse movement (ui, selection, ...)
 *      2 fingers                   right mouse button + movement of the center (camera orientation)
 *      pinch (2 fingers)           mouse wheel (zoom)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_INPUT_H
#define COMS_PLATFORM_ANDROID_INPUT_H

#include "../../../stdlib/Stdlib.h"
#include "../../../input/Input.cpp"
#include "../../../architecture/Intrinsics.h"
#include "../../../system/Window.h"
#include "../../../input/TouchControls.h"
#include "AndroidKeys.h"

#include <android/input.h>

// Handle of the virtual keyboard + mouse device (InputHandle, NULL = no device)
#define ANDROID_INPUT_DEVICE_HANDLE ((InputHandle) (uintptr_t) 1)

// Pinch distance change (pixels) that equals one mouse wheel notch
#define ANDROID_INPUT_PINCH_NOTCH 40

// State of the touch gesture between ticks
// The gesture (mouse emulation) uses the first two pointers that don't belong to the touch controls
struct AndroidTouchState {
    // Pointers of the gesture: pointer id + 1 (0 = free), the first pointer is always in slot 0
    int32 gesture_pointer[2];
    int16 gesture_x[2];
    int16 gesture_y[2];

    // Pointers of the gesture in the last update
    int32 pointer_count;

    // Mouse button that is emulated by the current gesture (0 = none)
    uint16 button;

    // Last position of the gesture (single pointer or the center of two pointers)
    int16 x;
    int16 y;

    // Last distance between two pointers (pinch)
    f32 distance;

    // Pinch distance that isn't converted into wheel notches yet
    f32 pinch_rest;

    // Mouse buttons of the last mouse event (AMOTION_EVENT_BUTTON_*)
    int32 mouse_buttons;
};

static AndroidTouchState _android_touch = {};

/**
 * Last pointer position (touch or mouse) in window coordinates
 *
 * @param Window* window Window
 *
 * @return v2_int32
 */
FORCE_INLINE
v2_int32 input_mouse_position(const Window* window) NO_EXCEPT
{
    PSEUDO_USE(window);

    return { _android_touch.x, _android_touch.y };
}

/**
 * System mouse sensitivity (android has none, the pointer positions are absolute)
 */
FORCE_INLINE
f32 input_mouse_sensitivity() NO_EXCEPT
{
    return 1.0f;
}

/**
 * Connects the virtual keyboard + mouse device to an input
 *
 * @param Input* input Input
 *
 * @return void
 */
static inline
void input_android_init(Input* const input) NO_EXCEPT
{
    input->keyboard.handle[0] = ANDROID_INPUT_DEVICE_HANDLE;
    input->mouse.handle[0] = ANDROID_INPUT_DEVICE_HANDLE;
    input->device_types |= INPUT_TYPE_MOUSE_KEYBOARD;
    input_state_connection_update(input);
}

static inline
void input_android_key(Input* const input, uint16 scan_code, KeyPressType state, int16 value, uint64 time) NO_EXCEPT
{
    const InputKey key = {
        SMN(scan_code) (uint16) (scan_code | INPUT_MOUSE_PREFIX),
        SMN(virtual_code) 0,
        SMN(key_state) state,
        SMN(flags) 0,
        SMN(value) value,
        SMN(time) time
    };

    input_set_state(input->state.active_keys, &key);
    input->general_states |= INPUT_STATE_GENERAL_INPUT_CHANGE;
}

/**
 * Moves the pointer to an absolute position (dx/dy = movement since the last position)
 */
static inline
void input_android_pointer_move(Input* const input, int16 x, int16 y, int16 dx, int16 dy, uint64 time) NO_EXCEPT
{
    if (!dx && !dy) {
        return;
    }

    input->state.dx[0] += dx;
    input->state.dy[0] += dy;

    if (!input->pointer_locked) {
        input->state.x[0] = x;
        input->state.y[0] = y;
    }

    // Mouse movement is handled like a key (same as raw input on windows)
    input_android_key(input, INPUT_MOUSE_MOVE, KEY_PRESS_TYPE_RELEASED, 0, time);
}

/**
 * Text of a key down event (only while typing)
 *
 * @return bool true if the key created text
 */
static inline
bool input_android_text_add(InputState* const __restrict state, const AndroidInputEvent* const __restrict event) NO_EXCEPT
{
    bool ctrl = false;
    bool shift = false;
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        const InputKey* const active = &state->active_keys[i];
        if (!(active->scan_code & INPUT_KEYBOARD_PREFIX) || (active->key_state & KEY_PRESS_TYPE_RELEASED)) {
            continue;
        }

        const uint16 vk = (uint16) (active->virtual_code & ~INPUT_KEYBOARD_PREFIX);
        ctrl = ctrl || vk == VIRTUAL_KEY_LCONTROL || vk == VIRTUAL_KEY_RCONTROL;
        shift = shift || vk == VIRTUAL_KEY_LSHIFT || vk == VIRTUAL_KEY_RSHIFT;
    }

    uint32 code = 0;
    if (ctrl) {
        switch (event->virtual_code) {
            case VIRTUAL_KEY_A: code = INPUT_TEXT_SELECT_ALL; break;
            case VIRTUAL_KEY_C: code = INPUT_TEXT_COPY; break;
            case VIRTUAL_KEY_V: code = INPUT_TEXT_PASTE; break;
            case VIRTUAL_KEY_X: code = INPUT_TEXT_CUT; break;
            default: {}
        }
    }

    // Printable characters (the soft keyboard may send characters without a key mapping)
    if (!code && !ctrl && event->unicode >= 0x20 && event->unicode != 0x7F) {
        code = event->unicode;
    }

    if (!code) {
        code = android_key_text_control(event->virtual_code);

        if ((code >= INPUT_TEXT_LEFT && code <= INPUT_TEXT_END)
            || code == INPUT_TEXT_BACKSPACE || code == INPUT_TEXT_DELETE || code == INPUT_TEXT_TAB
        ) {
            if (shift) {
                code |= INPUT_TEXT_MOD_SHIFT;
            }

            if (ctrl) {
                code |= INPUT_TEXT_MOD_CTRL;
            }
        }
    }

    if (!code) {
        return false;
    }

    if (state->text_count < INPUT_TEXT_MAX_CODES) {
        state->text[state->text_count++] = code;
    }

    return true;
}

/**
 * Mouse emulation from the pointers of the gesture
 *      1 pointer = mouse button 1 (tap = click, drag = drag/camera)
 *      2 pointers = mouse button 2 at the center + pinch = mouse wheel
 */
static inline
void input_android_touch(Input* const input, uint64 time) NO_EXCEPT
{
    AndroidTouchState* const touch = &_android_touch;
    const int32 count = (touch->gesture_pointer[0] != 0) + (touch->gesture_pointer[1] != 0);

    // Position of the gesture: 1 pointer = the pointer, 2 pointers = center
    const int16 x = count >= 2 ? (int16) ((touch->gesture_x[0] + touch->gesture_x[1]) / 2) : touch->gesture_x[0];
    const int16 y = count >= 2 ? (int16) ((touch->gesture_y[0] + touch->gesture_y[1]) / 2) : touch->gesture_y[0];

    const f32 distance = count >= 2
        ? intrin_sqrt_f32((f32) ((touch->gesture_x[0] - touch->gesture_x[1]) * (touch->gesture_x[0] - touch->gesture_x[1])
            + (touch->gesture_y[0] - touch->gesture_y[1]) * (touch->gesture_y[0] - touch->gesture_y[1])))
        : 0.0f;

    // The emulated button depends on the amount of pointers
    const uint16 button = count >= 2
        ? INPUT_MOUSE_BUTTON_2
        : (count == 1 ? INPUT_MOUSE_BUTTON_1 : 0);

    if (button != touch->button) {
        // Gesture changed (e.g. second finger) -> release the old button at the old position, start the new one
        if (touch->button) {
            input_android_key(input, touch->button, KEY_PRESS_TYPE_RELEASED, 0, time);
        }

        if (button) {
            // The pointer jumps to the touch position without movement (no camera rotation)
            if (!input->pointer_locked) {
                input->state.x[0] = x;
                input->state.y[0] = y;
            }

            input_android_key(input, button, KEY_PRESS_TYPE_PRESSED, 0, time);
        }

        touch->button = button;
        touch->x = x;
        touch->y = y;
        touch->distance = distance;
        touch->pinch_rest = 0.0f;
        touch->pointer_count = count;

        return;
    }

    if (!button) {
        touch->pointer_count = 0;

        return;
    }

    input_android_pointer_move(input, x, y, (int16) (x - touch->x), (int16) (y - touch->y), time);

    if (count >= 2 && touch->distance > 0.0f) {
        // Pinch: fingers apart = zoom in = wheel up (positive like windows)
        touch->pinch_rest += distance - touch->distance;

        const int32 notches = (int32) (touch->pinch_rest / ANDROID_INPUT_PINCH_NOTCH);
        if (notches) {
            touch->pinch_rest -= (f32) (notches * ANDROID_INPUT_PINCH_NOTCH);
            input_android_key(input, INPUT_MOUSE_BUTTON_WHEEL, KEY_PRESS_TYPE_RELEASED, (int16) (notches * 120), time);
        }
    }

    touch->x = x;
    touch->y = y;
    touch->distance = distance;
    touch->pointer_count = count;
}

/**
 * Pointer event of the gesture (pointers that don't belong to the touch controls)
 * A third pointer is ignored
 */
static inline
void input_android_touch_pointer(Input* const input, const AndroidInputEvent* const event) NO_EXCEPT
{
    AndroidTouchState* const touch = &_android_touch;
    const int32 id = (int32) event->pointer_id + 1;

    int32 slot = touch->gesture_pointer[0] == id ? 0 : (touch->gesture_pointer[1] == id ? 1 : -1);
    if (event->type == ANDROID_INPUT_EVENT_TOUCH_DOWN && slot < 0) {
        slot = touch->gesture_pointer[0] == 0 ? 0 : (touch->gesture_pointer[1] == 0 ? 1 : -1);
        if (slot >= 0) {
            touch->gesture_pointer[slot] = id;
        }
    }

    if (slot < 0) {
        return;
    }

    if (event->type == ANDROID_INPUT_EVENT_TOUCH_UP) {
        // The remaining pointer moves into slot 0
        if (slot == 0) {
            touch->gesture_pointer[0] = touch->gesture_pointer[1];
            touch->gesture_x[0] = touch->gesture_x[1];
            touch->gesture_y[0] = touch->gesture_y[1];
        }

        touch->gesture_pointer[1] = 0;
    } else {
        touch->gesture_x[slot] = event->x;
        touch->gesture_y[slot] = event->y;
    }

    input_android_touch(input, event->time);
}

static inline
void input_android_mouse_buttons(Input* const input, int32 buttons, uint64 time) NO_EXCEPT
{
    static const struct {
        int32 android;
        uint16 button;
    } mapping[] = {
        { AMOTION_EVENT_BUTTON_PRIMARY, INPUT_MOUSE_BUTTON_1 },
        { AMOTION_EVENT_BUTTON_SECONDARY, INPUT_MOUSE_BUTTON_2 },
        { AMOTION_EVENT_BUTTON_TERTIARY, INPUT_MOUSE_BUTTON_3 },
        { AMOTION_EVENT_BUTTON_BACK, INPUT_MOUSE_BUTTON_4 },
        { AMOTION_EVENT_BUTTON_FORWARD, INPUT_MOUSE_BUTTON_5 },
    };

    const int32 changed = buttons ^ _android_touch.mouse_buttons;
    for (int32 i = 0; i < ARRAY_COUNT(mapping); ++i) {
        if (!(changed & mapping[i].android)) {
            continue;
        }

        input_android_key(
            input, mapping[i].button,
            (buttons & mapping[i].android) ? KEY_PRESS_TYPE_PRESSED : KEY_PRESS_TYPE_RELEASED,
            0, time
        );
    }

    _android_touch.mouse_buttons = buttons;
}

/**
 * Converts the input events of the window into the input states
 *
 * The touch controls (on screen sticks + buttons) take the pointers that start on them first,
 * the other pointers emulate the mouse (input_android_touch)
 *
 * @param WindowPlatform*   platform_window Window (the events are consumed)
 * @param Input*            states          Input states
 * @param int32             state_count     Amount of input states
 * @param v2_int16          window_dim      Client size of the window
 * @param TouchControl*     touch_controls  On screen controls (NULL = none), the caller creates the controller state
 * @param int32             touch_count     Amount of touch controls
 *
 * @return int16 Amount of handled events
 */
static inline
int16 input_android_handle(
    WindowPlatform* const __restrict platform_window,
    Input* const __restrict states, int32 state_count,
    v2_int16 window_dim,
    TouchControl* const __restrict touch_controls = NULL, int32 touch_count = 0
) NO_EXCEPT
{
    const int32 event_count = platform_window->input_event_count;
    platform_window->input_event_count = 0;

    Input* const input = input_kbm_find(states, state_count);
    if (!input) {
        return 0;
    }

    for (int32 i = 0; i < event_count; ++i) {
        const AndroidInputEvent* const event = &platform_window->input_events[i];

        switch (event->type) {
            case ANDROID_INPUT_EVENT_TOUCH_DOWN: {
                if (!touch_controls_pointer_down(touch_controls, touch_count, event->pointer_id, (f32) event->x, (f32) event->y)) {
                    input_android_touch_pointer(input, event);
                }
            } break;
            case ANDROID_INPUT_EVENT_TOUCH_MOVE: {
                if (!touch_controls_pointer_move(touch_controls, touch_count, event->pointer_id, (f32) event->x, (f32) event->y)) {
                    input_android_touch_pointer(input, event);
                }
            } break;
            case ANDROID_INPUT_EVENT_TOUCH_UP: {
                if (!touch_controls_pointer_up(touch_controls, touch_count, event->pointer_id)) {
                    input_android_touch_pointer(input, event);
                }
            } break;
            case ANDROID_INPUT_EVENT_MOUSE_MOVE: {
                const int16 old_x = input->state.x[0];
                const int16 old_y = input->state.y[0];
                input_android_pointer_move(
                    input, event->x, event->y,
                    (int16) (event->x - old_x), (int16) (event->y - old_y),
                    event->time
                );
            } break;
            case ANDROID_INPUT_EVENT_MOUSE_BUTTON: {
                if (!input->pointer_locked) {
                    input->state.x[0] = event->x;
                    input->state.y[0] = event->y;
                }

                input_android_mouse_buttons(input, (int32) event->scan_code, event->time);
            } break;
            case ANDROID_INPUT_EVENT_MOUSE_WHEEL: {
                if (event->value) {
                    input_android_key(input, INPUT_MOUSE_BUTTON_WHEEL, KEY_PRESS_TYPE_RELEASED, event->value, event->time);
                }
            } break;
            case ANDROID_INPUT_EVENT_KEY_DOWN:
            case ANDROID_INPUT_EVENT_KEY_UP: {
                const bool down = event->type == ANDROID_INPUT_EVENT_KEY_DOWN;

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

                // Text keys don't trigger hotkeys while typing
                if (down
                    && (input->context & HOTKEY_CONTEXT_TYPING)
                    && input_android_text_add(&input->state, event)
                    && active_key
                ) {
                    active_key->flags |= INPUT_KEY_FLAG_TEXT;
                }
            } break;
            default: {}
        }
    }

    input->state.x[0] = oms_clamp(input->state.x[0], (int16) 0, window_dim.width);
    input->state.y[0] = oms_clamp(input->state.y[0], (int16) 0, window_dim.height);

    return (int16) event_count;
}

#endif
