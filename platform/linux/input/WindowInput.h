/**
 * Input events of the linux windows (X11 + Wayland)
 *
 * The X11 events/wayland listeners add their events to WindowPlatform::input_events (window_events_process),
 * the input handling (LinuxInput.h) converts them into the Input states once per tick
 * (same purpose as the raw input buffer on windows).
 *
 * Also handles the clipboard requests of other applications, the clipboard functions are in platform/linux/Clipboard.h
 *
 * WARNING: The wayland listeners are referenced by the connection -> they must be part of the module that created the
 *          connection (executable), hot reloadable libraries only set states that window_events_process() applies
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_INPUT_WINDOW_INPUT_H
#define COMS_PLATFORM_LINUX_INPUT_WINDOW_INPUT_H

#include <errno.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../input/Input.h"
#include "../../../system/Window.h"
#include "../../../utils/StringUtils.h"
#include "../../../utils/TimeUtils.h"
#include "../DisplayServer.h"
#include "../X11.h"
#include "../Wayland.h"
#include "LinuxKeys.h"

// Mouse wheel delta of one notch (WHEEL_DELTA on windows)
#define WINDOW_INPUT_WHEEL_DELTA 120

// Wayland touchpad scroll distance (surface units) that equals one mouse wheel notch
#define WINDOW_INPUT_WHEEL_DISTANCE 10

// linux/input-event-codes.h (BTN_LEFT, wl_pointer.button)
#define WINDOW_INPUT_EVDEV_BTN_LEFT 0x110

/**
 * Adds an input event to the window
 *
 * @param WindowPlatform*       platform_window Window
 * @param WindowInputEventType  type            Event type
 *
 * @return WindowInputEvent* NULL if the queue is full (e.g. very long frame)
 */
static inline
WindowInputEvent* window_input_event_add(WindowPlatform* const platform_window, WindowInputEventType type) NO_EXCEPT
{
    if (!platform_window->input_events || platform_window->input_event_count >= WINDOW_INPUT_EVENT_MAX) {
        return NULL;
    }

    WindowInputEvent* const event = &platform_window->input_events[platform_window->input_event_count++];
    memset(event, 0, sizeof(WindowInputEvent));
    event->type = type;
    event->x = (int16) platform_window->mouse_x;
    event->y = (int16) platform_window->mouse_y;
    event->time = time_mu();

    return event;
}

/**
 * Adds a mouse movement (consecutive movements are combined into one event)
 *
 * @param WindowPlatform*       platform_window Window (mouse_x/y = new position)
 * @param WindowInputEventType  type            WINDOW_INPUT_EVENT_MOUSE_MOVE or WINDOW_INPUT_EVENT_MOUSE_MOVE_RELATIVE
 * @param int32                 dx              Movement
 * @param int32                 dy              Movement
 *
 * @return void
 */
static inline
void window_input_mouse_move(WindowPlatform* const platform_window, WindowInputEventType type, int32 dx, int32 dy) NO_EXCEPT
{
    WindowInputEvent* event = platform_window->input_event_count > 0
        ? &platform_window->input_events[platform_window->input_event_count - 1]
        : NULL;

    if (!event || event->type != type) {
        event = window_input_event_add(platform_window, type);
        if (!event) {
            return;
        }
    }

    event->x = (int16) platform_window->mouse_x;
    event->y = (int16) platform_window->mouse_y;
    event->dx = (int16) (event->dx + dx);
    event->dy = (int16) (event->dy + dy);
}

static inline
void window_input_wheel(WindowPlatform* const platform_window, WindowInputEventType type, int32 value) NO_EXCEPT
{
    WindowInputEvent* const event = window_input_event_add(platform_window, type);
    if (event) {
        event->value = (int16) value;
    }
}

/**
 * Adds a key event
 *
 * @param WindowPlatform*   platform_window Window
 * @param uint32            key_code        Linux key code (0 = only text, e.g. the result of a compose sequence)
 * @param uint32            keysym          Keysym of the key without modifiers
 * @param bool              down            Pressed (also key repeat)
 * @param byte              modifiers       WindowInputModifier
 * @param const char*       text            Text of the key (utf8, may be empty)
 *
 * @return void
 */
static inline
void window_input_key(
    WindowPlatform* const __restrict platform_window,
    uint32 key_code, uint32 keysym,
    bool down, byte modifiers,
    const char* __restrict text
) NO_EXCEPT
{
    LinuxKeyMapping key = linux_key_map(key_code);
    if (!key.scan_code && !*text) {
        return;
    }

    key.virtual_code = linux_key_virtual_code(key.virtual_code, keysym);
    if (down && !*text) {
        // The numpad creates no text without num lock
        key.virtual_code = linux_key_numpad_navigation(key.virtual_code);
    }

    WindowInputEvent* event = window_input_event_add(platform_window, down ? WINDOW_INPUT_EVENT_KEY_DOWN : WINDOW_INPUT_EVENT_KEY_UP);
    if (!event) {
        return;
    }

    event->scan_code = key.scan_code;
    event->virtual_code = key.virtual_code;
    event->modifiers = modifiers;

    // A key can create several characters (e.g. some layouts, failed compose sequence)
    // -> the first one belongs to the key, the others are text only events
    bool first = true;
    while (*text) {
        uint32 codepoint = 0;
        const int32 length = utf8_decode(text, &codepoint);
        if (length <= 0) {
            break;
        }

        text += length;

        if (!first) {
            event = window_input_event_add(platform_window, WINDOW_INPUT_EVENT_KEY_DOWN);
            if (!event) {
                break;
            }

            event->modifiers = modifiers;
        }

        event->unicode = codepoint;
        first = false;
    }
}

// BEGIN: X11
/**
 * Opens the input method of the display (dead keys + compose sequences), optional
 *
 * Only the built in input method of libX11 is used ("@im=none"), external ones (e.g. ibus) need a preedit window
 */
static inline
void x11_input_method_open(DisplayServer* const server) NO_EXCEPT
{
    // libX11 needs the locale of the user for the compose table
    // The locale of the application isn't changed permanently (e.g. isalpha)
    char locale[128];
    const char* const locale_old = setlocale(LC_CTYPE, NULL);
    str_copy(
        locale, locale_old ? locale_old : "C",
        (int32) str_length(locale_old ? locale_old : "C", sizeof(locale) - 1)
    );

    setlocale(LC_CTYPE, "");
    pXSetLocaleModifiers("@im=none");
    server->x11_im = pXOpenIM(server->x11_display, NULL, NULL, NULL);
    setlocale(LC_CTYPE, locale);

    // Without this a held key sends release + press events for every repeat
    pXkbSetDetectableAutoRepeat(server->x11_display, 1, NULL);
}

static inline
void x11_input_context_create(DisplayServer* const __restrict server, WindowPlatform* const __restrict platform_window) NO_EXCEPT
{
    if (!server->x11_im) {
        return;
    }

    platform_window->x11_ic = pXCreateIC(
        server->x11_im,
        "inputStyle", (unsigned long) (X11_IM_PREEDIT_NOTHING | X11_IM_STATUS_NOTHING),
        "clientWindow", (unsigned long) platform_window->x11_window,
        "focusWindow", (unsigned long) platform_window->x11_window,
        (void *) NULL
    );

    if (platform_window->x11_ic) {
        pXSetICFocus(platform_window->x11_ic);
    }
}

/**
 * Handles a new pointer position (dx/dy = movement since the last position)
 */
static inline
void x11_input_pointer_position(WindowPlatform* const platform_window, int32 x, int32 y) NO_EXCEPT
{
    // Our own pointer movement (window_mouse_warp) is no mouse movement
    // Events that were created before the warp still belong to the old position
    const bool warped = platform_window->mouse_warp_pending
        && x == platform_window->mouse_warp_x
        && y == platform_window->mouse_warp_y;

    const int32 dx = warped ? 0 : x - platform_window->mouse_x;
    const int32 dy = warped ? 0 : y - platform_window->mouse_y;

    platform_window->mouse_x = x;
    platform_window->mouse_y = y;

    if (warped) {
        platform_window->mouse_warp_pending = false;
    }

    if (dx || dy || warped) {
        window_input_mouse_move(platform_window, WINDOW_INPUT_EVENT_MOUSE_MOVE, dx, dy);
    }
}

static inline
void x11_input_key_handle(WindowPlatform* const __restrict platform_window, X11Event* const __restrict event) NO_EXCEPT
{
    X11KeyEvent* const key = &event->xkey;
    const bool down = event->type == X11_KEY_PRESS;

    // Part of a dead key/compose sequence -> the key itself is still reported (hotkeys) but it has no text
    const bool filtered = platform_window->x11_ic && pXFilterEvent(event, X11_NONE);

    char text[64];
    int32 length = 0;
    if (down && !filtered) {
        unsigned long symbol = 0;
        if (platform_window->x11_ic) {
            X11Status status = 0;
            length = pXutf8LookupString(platform_window->x11_ic, key, text, (int32) sizeof(text) - 1, &symbol, &status);

            // Longer texts (XBufferOverflow) only exist for external input methods
            length = length > (int32) sizeof(text) - 1 ? 0 : length;
        } else {
            // latin1 -> utf8
            char latin1[16];
            const int32 count = pXLookupString(key, latin1, (int32) sizeof(latin1), &symbol, NULL);
            for (int32 i = 0; i < count; ++i) {
                length += utf8_encode((uint32) (byte) latin1[i], text + length);
            }
        }
    }

    text[oms_max(length, 0)] = '\0';

    byte modifiers = 0;
    modifiers |= (key->state & X11_SHIFT_MASK) ? WINDOW_INPUT_MODIFIER_SHIFT : 0;
    modifiers |= (key->state & X11_CONTROL_MASK) ? WINDOW_INPUT_MODIFIER_CTRL : 0;

    // Key code 0 = result of a compose sequence
    const uint32 keysym = key->keycode
        ? (uint32) pXkbKeycodeToKeysym(_display_server->x11_display, (unsigned char) key->keycode, (key->state >> 13) & 0x03, 0)
        : 0;

    window_input_key(
        platform_window,
        key->keycode >= 8 ? key->keycode - 8 : 0, keysym,
        down, modifiers, text
    );
}

static inline
void x11_input_button_handle(WindowPlatform* const __restrict platform_window, const X11KeyEvent* const __restrict event, bool down) NO_EXCEPT
{
    x11_input_pointer_position(platform_window, event->x, event->y);

    // The mouse wheel is a button (press + release per notch)
    uint16 button = 0;
    switch (event->keycode) {
        case 1: button = INPUT_MOUSE_BUTTON_1; break;
        case 2: button = INPUT_MOUSE_BUTTON_3; break;
        case 3: button = INPUT_MOUSE_BUTTON_2; break;
        case 8: button = INPUT_MOUSE_BUTTON_4; break;
        case 9: button = INPUT_MOUSE_BUTTON_5; break;
        case 4:
        case 5: {
            if (down) {
                window_input_wheel(
                    platform_window, WINDOW_INPUT_EVENT_MOUSE_WHEEL,
                    event->keycode == 4 ? WINDOW_INPUT_WHEEL_DELTA : -WINDOW_INPUT_WHEEL_DELTA
                );
            }
        } break;
        case 6:
        case 7: {
            if (down) {
                window_input_wheel(
                    platform_window, WINDOW_INPUT_EVENT_MOUSE_HWHEEL,
                    event->keycode == 7 ? WINDOW_INPUT_WHEEL_DELTA : -WINDOW_INPUT_WHEEL_DELTA
                );
            }
        } break;
        default: {
        }
    }

    if (!button) {
        return;
    }

    WindowInputEvent* const input_event = window_input_event_add(
        platform_window,
        down ? WINDOW_INPUT_EVENT_MOUSE_DOWN : WINDOW_INPUT_EVENT_MOUSE_UP
    );
    if (input_event) {
        input_event->scan_code = button;
    }
}

/**
 * Another application pastes our clipboard text
 */
static inline
void x11_clipboard_request_handle(const X11SelectionRequestEvent* const request) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    // Old applications don't set the property
    const X11Atom property = request->property ? request->property : request->target;
    bool success = false;

    if (request->selection == server->atom_clipboard && server->clipboard_owned) {
        if (request->target == server->atom_targets) {
            const X11Atom targets[] = { server->atom_targets, server->atom_utf8_string, server->atom_text_utf8, X11_XA_STRING };
            pXChangeProperty(
                server->x11_display, request->requestor,
                property, X11_XA_ATOM, 32, X11_PROP_MODE_REPLACE,
                (const unsigned char *) targets, ARRAY_COUNT(targets)
            );
            success = true;
        } else if (request->target == server->atom_utf8_string || request->target == server->atom_text_utf8) {
            pXChangeProperty(
                server->x11_display, request->requestor,
                property, request->target, 8, X11_PROP_MODE_REPLACE,
                (const unsigned char *) server->clipboard_text, server->clipboard_length
            );
            success = true;
        } else if (request->target == X11_XA_STRING) {
            // Old applications: latin 1, other characters don't exist
            char text[DISPLAY_SERVER_CLIPBOARD_SIZE];
            int32 length = 0;
            for (int32 i = 0; i < server->clipboard_length;) {
                uint32 codepoint = 0;
                i += oms_max(utf8_decode(server->clipboard_text + i, &codepoint), 1);
                text[length++] = codepoint < 0x100 ? (char) codepoint : '?';
            }

            pXChangeProperty(
                server->x11_display, request->requestor,
                property, request->target, 8, X11_PROP_MODE_REPLACE,
                (const unsigned char *) text, length
            );
            success = true;
        }
    }

    X11Event event = {};
    event.xselection.type = X11_SELECTION_NOTIFY;
    event.xselection.requestor = request->requestor;
    event.xselection.selection = request->selection;
    event.xselection.target = request->target;
    event.xselection.property = success ? property : X11_NONE;
    event.xselection.time = request->time;

    pXSendEvent(server->x11_display, request->requestor, 0, 0, &event);
    pXFlush(server->x11_display);
}

/**
 * Handles the input + clipboard events of a window
 *
 * @param WindowPlatform*   platform_window Window
 * @param X11Event*         event           Event
 *
 * @return bool false if it isn't an input event
 */
static inline
bool x11_input_event_handle(WindowPlatform* const __restrict platform_window, X11Event* const __restrict event) NO_EXCEPT
{
    switch (event->type) {
        case X11_KEY_PRESS:
        case X11_KEY_RELEASE: {
            _display_server->x11_input_window = platform_window->x11_window;
            _display_server->x11_input_time = event->xkey.time;
            x11_input_key_handle(platform_window, event);
        } return true;
        case X11_BUTTON_PRESS:
        case X11_BUTTON_RELEASE: {
            _display_server->x11_input_window = platform_window->x11_window;
            _display_server->x11_input_time = event->xkey.time;
            x11_input_button_handle(platform_window, &event->xkey, event->type == X11_BUTTON_PRESS);
        } return true;
        case X11_MOTION_NOTIFY: {
            x11_input_pointer_position(platform_window, event->xkey.x, event->xkey.y);
        } return true;
        case X11_ENTER_NOTIFY: {
            // The pointer was moved outside of the window -> new position but no mouse movement
            // Grabs (window_mouse_clip) also create crossing events
            if (event->xcrossing.mode == X11_NOTIFY_NORMAL) {
                platform_window->mouse_x = event->xcrossing.x;
                platform_window->mouse_y = event->xcrossing.y;
                platform_window->mouse_warp_pending = false;
                window_input_mouse_move(platform_window, WINDOW_INPUT_EVENT_MOUSE_MOVE, 0, 0);
            }
        } return true;
        case X11_SELECTION_REQUEST: {
            x11_clipboard_request_handle(&event->xselectionrequest);
        } return true;
        case X11_SELECTION_CLEAR: {
            // Another application copied something
            _display_server->clipboard_owned = false;
        } return true;
        default: {
        }
    }

    return false;
}
// END: X11

// BEGIN: Wayland
/**
 * Window of a wl_surface (the user data of our surface listener)
 */
static inline
WindowPlatform* wl_input_window(void* const surface) NO_EXCEPT
{
    Window* const w = surface ? (Window *) pWlProxyGetUserData(surface) : NULL;

    return w ? (WindowPlatform *) w->platform_window : NULL;
}

/**
 * Shows/hides the cursor (only possible while the pointer is in one of our windows)
 */
static inline
void wl_input_cursor_apply(DisplayServer* const server) NO_EXCEPT
{
    const WindowPlatform* const platform_window = server->wl_pointer_window;
    if (!platform_window || !server->wl_pointer) {
        return;
    }

    if (platform_window->state_requested & WINDOW_PLATFORM_STATE_CURSOR_HIDDEN) {
        wl_pointer_set_cursor(server->wl_pointer, server->wl_pointer_serial, NULL, 0, 0);
    } else if (server->cursor_shape_device) {
        wp_cursor_shape_device_v1_set_shape(server->cursor_shape_device, server->wl_pointer_serial, WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
    } else if (server->wl_cursor_surface) {
        // Older compositors: we have to attach the image of the cursor theme ourselves
        const WlCursorImage* const image = server->wl_cursor_image;
        wl_pointer_set_cursor(
            server->wl_pointer, server->wl_pointer_serial, server->wl_cursor_surface,
            (int32) image->hotspot_x, (int32) image->hotspot_y
        );
        wl_surface_attach(server->wl_cursor_surface, pWlCursorImageGetBuffer(image), 0, 0);
        wl_surface_damage(server->wl_cursor_surface, 0, 0, (int32) image->width, (int32) image->height);
        wl_surface_commit(server->wl_cursor_surface);
    }

    server->wl_cursor_hidden = (platform_window->state_requested & WINDOW_PLATFORM_STATE_CURSOR_HIDDEN) != 0;
}

/**
 * Sets the pointer position from surface coordinates (24.8 fixed point)
 */
static inline
void wl_input_pointer_position(WindowPlatform* const platform_window, int32 x, int32 y) NO_EXCEPT
{
    platform_window->mouse_x = (int32) (((int64) x * platform_window->scale) >> 8);
    platform_window->mouse_y = (int32) (((int64) y * platform_window->scale) >> 8);
}

static void wl_pointer_handle_enter(void*, void*, uint32 serial, void* surface, int32 x, int32 y) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    WindowPlatform* const platform_window = wl_input_window(surface);

    server->wl_pointer_window = platform_window;
    server->wl_pointer_serial = serial;
    if (!platform_window) {
        return;
    }

    // New position without mouse movement
    wl_input_pointer_position(platform_window, x, y);
    platform_window->mouse_rest_x = 0;
    platform_window->mouse_rest_y = 0;
    window_input_mouse_move(platform_window, WINDOW_INPUT_EVENT_MOUSE_MOVE, 0, 0);

    // The cursor image is undefined after the enter event
    wl_input_cursor_apply(server);
}

static void wl_pointer_handle_leave(void*, void*, uint32, void*) NO_EXCEPT
{
    _display_server->wl_pointer_window = NULL;
}

static void wl_pointer_handle_motion(void*, void*, uint32, int32 x, int32 y) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    WindowPlatform* const platform_window = server->wl_pointer_window;

    // The relative pointer reports the same movement (also at the border of the window)
    if (!platform_window || server->relative_pointer) {
        return;
    }

    const int32 old_x = platform_window->mouse_x;
    const int32 old_y = platform_window->mouse_y;
    wl_input_pointer_position(platform_window, x, y);
    window_input_mouse_move(
        platform_window, WINDOW_INPUT_EVENT_MOUSE_MOVE,
        platform_window->mouse_x - old_x, platform_window->mouse_y - old_y
    );
}

static void wl_pointer_handle_button(void*, void*, uint32 serial, uint32, uint32 button, uint32 state) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    WindowPlatform* const platform_window = server->wl_pointer_window;
    if (!platform_window) {
        return;
    }

    server->wl_input_serial = serial;

    // BTN_LEFT, BTN_RIGHT, BTN_MIDDLE, BTN_SIDE, BTN_EXTRA
    const uint32 index = button - WINDOW_INPUT_EVDEV_BTN_LEFT;
    if (index >= 5) {
        return;
    }

    WindowInputEvent* const event = window_input_event_add(
        platform_window,
        state ? WINDOW_INPUT_EVENT_MOUSE_DOWN : WINDOW_INPUT_EVENT_MOUSE_UP
    );
    if (event) {
        event->scan_code = (uint16) (INPUT_MOUSE_BUTTON_1 + index);
    }
}

static void wl_pointer_handle_frame(void*, void*) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    // 0 = vertical, 1 = horizontal
    for (int32 i = 0; i < 2; ++i) {
        // Notches of a mouse wheel or the distance of a touchpad
        int32 notches = server->wl_axis_discrete[i];
        if (notches) {
            server->wl_axis_rest[i] = 0;
        } else {
            server->wl_axis_rest[i] += server->wl_axis_value[i];
            notches = server->wl_axis_rest[i] / (WINDOW_INPUT_WHEEL_DISTANCE << 8);
            server->wl_axis_rest[i] -= notches * (WINDOW_INPUT_WHEEL_DISTANCE << 8);
        }

        server->wl_axis_discrete[i] = 0;
        server->wl_axis_value[i] = 0;

        if (notches && server->wl_pointer_window) {
            // Wayland: positive = down/right, windows: positive = up/right
            window_input_wheel(
                server->wl_pointer_window,
                i == WL_POINTER_AXIS_VERTICAL ? WINDOW_INPUT_EVENT_MOUSE_WHEEL : WINDOW_INPUT_EVENT_MOUSE_HWHEEL,
                (i == WL_POINTER_AXIS_VERTICAL ? -notches : notches) * WINDOW_INPUT_WHEEL_DELTA
            );
        }
    }
}

static void wl_pointer_handle_axis(void*, void* pointer, uint32, uint32 axis, int32 value) NO_EXCEPT
{
    _display_server->wl_axis_value[axis & 1] += value;

    // Old compositors have no frame event
    if (_display_server->wl_seat_version < 5) {
        wl_pointer_handle_frame(NULL, pointer);
    }
}

static void wl_pointer_handle_axis_source(void*, void*, uint32) NO_EXCEPT
{
}

static void wl_pointer_handle_axis_stop(void*, void*, uint32, uint32 axis) NO_EXCEPT
{
    _display_server->wl_axis_rest[axis & 1] = 0;
}

static void wl_pointer_handle_axis_discrete(void*, void*, uint32 axis, int32 discrete) NO_EXCEPT
{
    _display_server->wl_axis_discrete[axis & 1] += discrete;
}

static const WlPointerListener _wl_pointer_listener = {
    wl_pointer_handle_enter,
    wl_pointer_handle_leave,
    wl_pointer_handle_motion,
    wl_pointer_handle_button,
    wl_pointer_handle_axis,
    wl_pointer_handle_frame,
    wl_pointer_handle_axis_source,
    wl_pointer_handle_axis_stop,
    wl_pointer_handle_axis_discrete,
};

static void zwp_relative_pointer_handle_motion(void*, void*, uint32, uint32, int32 dx, int32 dy, int32, int32) NO_EXCEPT
{
    WindowPlatform* const platform_window = _display_server->wl_pointer_window;
    if (!platform_window) {
        return;
    }

    // The movement is a fraction of a pixel for slow movements -> the rest is kept
    platform_window->mouse_rest_x += dx * platform_window->scale;
    platform_window->mouse_rest_y += dy * platform_window->scale;

    const int32 x = platform_window->mouse_rest_x / 256;
    const int32 y = platform_window->mouse_rest_y / 256;
    platform_window->mouse_rest_x -= x * 256;
    platform_window->mouse_rest_y -= y * 256;

    if (x || y) {
        // The compositor keeps the cursor inside of the window (window_mouse_clip)
        platform_window->mouse_x += x;
        platform_window->mouse_y += y;
        window_input_mouse_move(platform_window, WINDOW_INPUT_EVENT_MOUSE_MOVE_RELATIVE, x, y);
    }
}

static const ZwpRelativePointerV1Listener _zwp_relative_pointer_listener = {
    zwp_relative_pointer_handle_motion,
};

static void wl_keyboard_handle_keymap(void*, void*, uint32 format, int32 fd, uint32 size) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || !server->xkb_context) {
        close(fd);

        return;
    }

    char* const text = (char *) mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (text == MAP_FAILED) {
        return;
    }

    void* const keymap = pXkbKeymapNewFromString(server->xkb_context, text, 1, 0);
    munmap(text, size);

    void* const state = keymap ? pXkbStateNew(keymap) : NULL;
    if (!state) {
        LOG_1("[WARNING] Wayland: Invalid keyboard layout");
        if (keymap) {
            pXkbKeymapUnref(keymap);
        }

        return;
    }

    if (server->xkb_state) {
        pXkbStateUnref(server->xkb_state);
        pXkbKeymapUnref(server->xkb_keymap);
    }

    server->xkb_keymap = keymap;
    server->xkb_state = state;
}

static void wl_keyboard_handle_enter(void*, void*, uint32 serial, void* surface, WlArray*) NO_EXCEPT
{
    // Keys that are already down are ignored (e.g. alt + tab)
    _display_server->wl_keyboard_window = wl_input_window(surface);
    _display_server->wl_input_serial = serial;
}

static void wl_keyboard_handle_leave(void*, void*, uint32, void*) NO_EXCEPT
{
    _display_server->wl_keyboard_window = NULL;
    _display_server->wl_repeat_key = 0;
}

/**
 * Adds the key event incl. the text of the key (keyboard layout + dead keys)
 */
static inline
void wl_input_key(DisplayServer* const server, uint32 key, bool down) NO_EXCEPT
{
    char text[64];
    text[0] = '\0';

    uint32 keysym = 0;
    if (server->xkb_state) {
        const uint32 code = key + XKB_EVDEV_OFFSET;
        const uint32 symbol = pXkbStateKeyGetOneSym(server->xkb_state, code);

        // Without modifiers (virtual key)
        // The layout (group) isn't part of the modifiers of the symbol -> ctrl + c works in every latin layout
        keysym = symbol >= 'A' && symbol <= 'Z' ? symbol - 'A' + 'a' : symbol;

        if (down) {
            int32 status = 0;
            if (server->xkb_compose_state) {
                pXkbComposeStateFeed(server->xkb_compose_state, symbol);
                status = pXkbComposeStateGetStatus(server->xkb_compose_state);
            }

            if (status == XKB_COMPOSE_COMPOSED) {
                pXkbComposeStateGetUtf8(server->xkb_compose_state, text, sizeof(text));
                pXkbComposeStateReset(server->xkb_compose_state);
            } else if (status == XKB_COMPOSE_CANCELLED) {
                pXkbComposeStateReset(server->xkb_compose_state);
            } else if (status != XKB_COMPOSE_COMPOSING) {
                const uint32 codepoint = pXkbStateKeyGetUtf32(server->xkb_state, code);
                text[codepoint ? utf8_encode(codepoint, text) : 0] = '\0';
            }
        }
    }

    window_input_key(server->wl_keyboard_window, key, keysym, down, server->wl_modifiers, text);
}

static void wl_keyboard_handle_key(void*, void*, uint32 serial, uint32, uint32 key, uint32 state) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (!server->wl_keyboard_window) {
        return;
    }

    server->wl_input_serial = serial;
    wl_input_key(server, key, state != 0);

    // The client has to repeat the keys
    if (!state) {
        server->wl_repeat_key = server->wl_repeat_key == key ? 0 : server->wl_repeat_key;
    } else if (server->wl_repeat_rate > 0
        && (!server->xkb_keymap || pXkbKeymapKeyRepeats(server->xkb_keymap, key + XKB_EVDEV_OFFSET))
    ) {
        server->wl_repeat_key = key;
        server->wl_repeat_time = time_mu() + (uint64) server->wl_repeat_delay * MILLI_MICRO;
    }
}

static void wl_keyboard_handle_modifiers(void*, void*, uint32, uint32 depressed, uint32 latched, uint32 locked, uint32 group) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (server->xkb_state) {
        pXkbStateUpdateMask(server->xkb_state, depressed, latched, locked, 0, 0, group);
    }

    // The first modifiers are the same in all keymaps: shift, lock, control
    server->wl_modifiers = 0;
    server->wl_modifiers |= ((depressed | latched) & X11_SHIFT_MASK) ? WINDOW_INPUT_MODIFIER_SHIFT : 0;
    server->wl_modifiers |= ((depressed | latched) & X11_CONTROL_MASK) ? WINDOW_INPUT_MODIFIER_CTRL : 0;
}

static void wl_keyboard_handle_repeat_info(void*, void*, int32 rate, int32 delay) NO_EXCEPT
{
    _display_server->wl_repeat_rate = rate;
    _display_server->wl_repeat_delay = delay;
}

static const WlKeyboardListener _wl_keyboard_listener = {
    wl_keyboard_handle_keymap,
    wl_keyboard_handle_enter,
    wl_keyboard_handle_leave,
    wl_keyboard_handle_key,
    wl_keyboard_handle_modifiers,
    wl_keyboard_handle_repeat_info,
};

static void wl_data_offer_handle_offer(void*, void*, const char* mime_type) NO_EXCEPT
{
    // The offer events follow directly after the data_offer event
    if (str_compare(mime_type, "text/plain;charset=utf-8") == 0) {
        _display_server->wl_data_offer_pending_text = true;
    }
}

static const WlDataOfferListener _wl_data_offer_listener = {
    wl_data_offer_handle_offer,
};

static void wl_data_device_handle_data_offer(void*, void*, void* offer) NO_EXCEPT
{
    _display_server->wl_data_offer_pending_text = false;
    wl_listener_add(offer, &_wl_data_offer_listener, NULL);
}

static void wl_data_device_handle_enter(void*, void*, uint32, void*, int32, int32, void* offer) NO_EXCEPT
{
    // We don't support drag & drop
    if (offer) {
        wl_data_offer_destroy(offer);
    }
}

static void wl_data_device_handle_leave(void*, void*) NO_EXCEPT {}
static void wl_data_device_handle_motion(void*, void*, uint32, int32, int32) NO_EXCEPT {}
static void wl_data_device_handle_drop(void*, void*) NO_EXCEPT {}

static void wl_data_device_handle_selection(void*, void*, void* offer) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (server->wl_data_offer) {
        wl_data_offer_destroy(server->wl_data_offer);
    }

    server->wl_data_offer = offer;
    server->wl_data_offer_text = offer && server->wl_data_offer_pending_text;
}

static const WlDataDeviceListener _wl_data_device_listener = {
    wl_data_device_handle_data_offer,
    wl_data_device_handle_enter,
    wl_data_device_handle_leave,
    wl_data_device_handle_motion,
    wl_data_device_handle_drop,
    wl_data_device_handle_selection,
};

static void wl_data_source_handle_target(void*, void*, const char*) NO_EXCEPT
{
}

static void wl_data_source_handle_send(void*, void*, const char*, int32 fd) NO_EXCEPT
{
    // The receiver may close the pipe -> no SIGPIPE
    void (*const handler)(int) = signal(SIGPIPE, SIG_IGN);

    // The text fits into the buffer of the pipe -> doesn't block
    int32 offset = 0;
    while (offset < _display_server->clipboard_length) {
        const ssize_t written = write(fd, _display_server->clipboard_text + offset, (size_t) (_display_server->clipboard_length - offset));
        if (written <= 0) {
            if (written < 0 && errno == EINTR) {
                continue;
            }

            break;
        }

        offset += (int32) written;
    }

    close(fd);
    signal(SIGPIPE, handler);
}

static void wl_data_source_handle_cancelled(void*, void* source) NO_EXCEPT
{
    // Another application copied something
    wl_data_source_destroy(source);
    if (_display_server->wl_data_source == source) {
        _display_server->wl_data_source = NULL;
        _display_server->clipboard_owned = false;
    }
}

static const WlDataSourceListener _wl_data_source_listener = {
    wl_data_source_handle_target,
    wl_data_source_handle_send,
    wl_data_source_handle_cancelled,
};

/**
 * Publishes our clipboard text (clipboard_set)
 */
static inline
void wl_clipboard_publish(DisplayServer* const server) NO_EXCEPT
{
    server->clipboard_publish = false;
    if (!server->wl_data_device) {
        return;
    }

    void* const source = wl_data_device_manager_create_data_source(server->wl_data_device_manager);
    if (!source) {
        return;
    }

    wl_listener_add(source, &_wl_data_source_listener, NULL);
    wl_data_source_offer(source, "text/plain;charset=utf-8");
    wl_data_source_offer(source, "UTF8_STRING");
    wl_data_device_set_selection(server->wl_data_device, source, server->wl_input_serial);

    // The old source is replaced (no cancelled event for sources we destroyed)
    if (server->wl_data_source) {
        wl_data_source_destroy(server->wl_data_source);
    }

    server->wl_data_source = source;
}

/**
 * Creates/releases the devices of the seat (mouse, keyboard)
 */
static void wl_seat_handle_capabilities(void*, void* seat, uint32 capabilities) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if ((capabilities & WL_SEAT_CAPABILITY_POINTER) && !server->wl_pointer) {
        server->wl_pointer = wl_seat_get_pointer(seat);
        if (server->wl_pointer) {
            wl_listener_add(server->wl_pointer, &_wl_pointer_listener, NULL);
        }
    } else if (!(capabilities & WL_SEAT_CAPABILITY_POINTER) && server->wl_pointer) {
        if (server->relative_pointer) {
            wl_global_destroy(server->relative_pointer);
            server->relative_pointer = NULL;
        }

        if (server->cursor_shape_device) {
            wl_global_destroy(server->cursor_shape_device);
            server->cursor_shape_device = NULL;
        }

        wl_proxy_release(server->wl_pointer);
        server->wl_pointer = NULL;
        server->wl_pointer_window = NULL;
    }

    if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && !server->wl_keyboard) {
        server->wl_keyboard = wl_seat_get_keyboard(seat);
        if (server->wl_keyboard) {
            wl_listener_add(server->wl_keyboard, &_wl_keyboard_listener, NULL);
        }
    } else if (!(capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && server->wl_keyboard) {
        wl_proxy_release(server->wl_keyboard);
        server->wl_keyboard = NULL;
        server->wl_keyboard_window = NULL;
        server->wl_repeat_key = 0;
    }
}

static void wl_seat_handle_name(void*, void*, const char*) NO_EXCEPT
{
}

static const WlSeatListener _wl_seat_listener = {
    wl_seat_handle_capabilities,
    wl_seat_handle_name,
};

/**
 * Creates the keyboard layout context + cursor image (optional libraries)
 */
static inline
void wl_input_init(DisplayServer* const server) NO_EXCEPT
{
    // Defaults if the compositor doesn't send them (wl_seat version < 4)
    server->wl_repeat_rate = 25;
    server->wl_repeat_delay = 600;

    if (pXkbContextNew) {
        server->xkb_context = pXkbContextNew(0);
    }

    if (server->xkb_context) {
        // Same order as setlocale()
        const char* locale = getenv("LC_ALL");
        locale = locale && *locale ? locale : getenv("LC_CTYPE");
        locale = locale && *locale ? locale : getenv("LANG");
        locale = locale && *locale ? locale : "C";

        server->xkb_compose_table = pXkbComposeTableNewFromLocale(server->xkb_context, locale, 0);
        if (server->xkb_compose_table) {
            server->xkb_compose_state = pXkbComposeStateNew(server->xkb_compose_table, 0);
        }
    }
}

/**
 * Creates the objects that need several globals of the compositor (registry events have no order)
 * Called until everything exists (the mouse may be connected later)
 */
static inline
void wl_input_objects_update(DisplayServer* const server) NO_EXCEPT
{
    if (server->wl_data_device_manager && server->wl_seat && !server->wl_data_device) {
        server->wl_data_device = wl_data_device_manager_get_data_device(server->wl_data_device_manager, server->wl_seat);
        if (server->wl_data_device) {
            wl_listener_add(server->wl_data_device, &_wl_data_device_listener, NULL);
        }
    }

    if (!server->wl_pointer) {
        return;
    }

    if (server->relative_pointer_manager && !server->relative_pointer) {
        server->relative_pointer = zwp_relative_pointer_manager_v1_get_relative_pointer(server->relative_pointer_manager, server->wl_pointer);
        if (server->relative_pointer) {
            wl_listener_add(server->relative_pointer, &_zwp_relative_pointer_listener, NULL);
        }
    }

    if (server->cursor_shape_manager) {
        if (!server->cursor_shape_device) {
            server->cursor_shape_device = wp_cursor_shape_manager_v1_get_pointer(server->cursor_shape_manager, server->wl_pointer);
        }
    } else if (!server->wl_cursor_surface && server->wl_shm && pWlCursorThemeLoad && !server->wl_cursor_theme) {
        server->wl_cursor_theme = pWlCursorThemeLoad(getenv("XCURSOR_THEME"), 24, server->wl_shm);
        const WlCursor* const cursor = server->wl_cursor_theme
            ? pWlCursorThemeGetCursor(server->wl_cursor_theme, "left_ptr")
            : NULL;

        if (cursor && cursor->image_count) {
            server->wl_cursor_image = cursor->images[0];
            server->wl_cursor_surface = wl_compositor_create_surface(server->wl_compositor);
        }
    }
}

/**
 * Applies the requested states of the window + key repeat (window_events_process)
 */
static inline
void wl_input_update(DisplayServer* const __restrict server, WindowPlatform* const __restrict platform_window) NO_EXCEPT
{
    wl_input_objects_update(server);

    if (server->clipboard_publish) {
        wl_clipboard_publish(server);
    }

    if (server->wl_pointer_window == platform_window
        && server->wl_cursor_hidden != ((platform_window->state_requested & WINDOW_PLATFORM_STATE_CURSOR_HIDDEN) != 0)
    ) {
        wl_input_cursor_apply(server);
    }

    if (server->wl_repeat_key && server->wl_keyboard_window == platform_window) {
        const uint64 time = time_mu();
        if (time >= server->wl_repeat_time) {
            wl_input_key(server, server->wl_repeat_key, true);

            // Max. one repeat per call -> no burst after a long frame
            server->wl_repeat_time = oms_max(
                server->wl_repeat_time + 1000000 / (uint64) oms_max(server->wl_repeat_rate, 1),
                time
            );
        }
    }
}

static inline
void wl_input_shutdown(DisplayServer* const server) NO_EXCEPT
{
    if (server->wl_cursor_surface) {
        wl_surface_destroy(server->wl_cursor_surface);
    }

    if (server->wl_cursor_theme) {
        pWlCursorThemeDestroy(server->wl_cursor_theme);
    }

    if (server->relative_pointer) {
        wl_global_destroy(server->relative_pointer);
    }

    if (server->cursor_shape_device) {
        wl_global_destroy(server->cursor_shape_device);
    }

    if (server->wl_data_offer) {
        wl_data_offer_destroy(server->wl_data_offer);
    }

    if (server->wl_data_source) {
        wl_data_source_destroy(server->wl_data_source);
    }

    if (server->wl_data_device) {
        wl_proxy_release(server->wl_data_device);
    }

    if (server->wl_keyboard) {
        wl_proxy_release(server->wl_keyboard);
    }

    if (server->wl_pointer) {
        wl_proxy_release(server->wl_pointer);
    }

    if (server->xkb_compose_state) {
        pXkbComposeStateUnref(server->xkb_compose_state);
    }

    if (server->xkb_compose_table) {
        pXkbComposeTableUnref(server->xkb_compose_table);
    }

    if (server->xkb_state) {
        pXkbStateUnref(server->xkb_state);
        pXkbKeymapUnref(server->xkb_keymap);
    }

    if (server->xkb_context) {
        pXkbContextUnref(server->xkb_context);
    }

    server->wl_cursor_surface = NULL;
    server->wl_cursor_image = NULL;
    server->wl_cursor_theme = NULL;
    server->relative_pointer = NULL;
    server->cursor_shape_device = NULL;
    server->wl_data_offer = NULL;
    server->wl_data_source = NULL;
    server->wl_data_device = NULL;
    server->wl_keyboard = NULL;
    server->wl_pointer = NULL;
    server->wl_pointer_window = NULL;
    server->wl_keyboard_window = NULL;
    server->wl_repeat_key = 0;
    server->xkb_compose_state = NULL;
    server->xkb_compose_table = NULL;
    server->xkb_state = NULL;
    server->xkb_keymap = NULL;
    server->xkb_context = NULL;
}
// END: Wayland

#endif
