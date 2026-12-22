/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_WINDOW_H
#define COMS_PLATFORM_LINUX_WINDOW_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"

/**
 * Window events, sent to the event procedure of the window (window_create) by window_events_process()
 *
 * Linux has no window procedure like windows (WndProc) -> the platform layer translates the X11/Wayland events
 * and the application handles them in its event procedure (same purpose as the window procedure on windows)
 */
enum WindowEventType : byte {
    WINDOW_EVENT_NONE,

    // Close button, window manager close or window_close_request()
    WINDOW_EVENT_CLOSE,

    WINDOW_EVENT_FOCUS_IN,
    WINDOW_EVENT_FOCUS_OUT,

    // The client size changed (width/height = new client size)
    WINDOW_EVENT_SIZE,

    // The position changed (X11 only, Wayland doesn't expose window positions)
    WINDOW_EVENT_POS,

    // Minimized/restored (Wayland doesn't report the minimized state)
    WINDOW_EVENT_MINIMIZE,
    WINDOW_EVENT_RESTORE,

    // The user/window manager changed the state (e.g. maximize button, fullscreen shortcut of the window manager)
    // Changes we requested ourselves (display modes) are NOT reported
    WINDOW_EVENT_MAXIMIZE,
    WINDOW_EVENT_UNMAXIMIZE,
    WINDOW_EVENT_FULLSCREEN_ENTER,
    WINDOW_EVENT_FULLSCREEN_LEAVE,
};

struct WindowEvent {
    WindowEventType type;

    int32 x;
    int32 y;
    int32 width;
    int32 height;
};

struct Window;
typedef void (*WindowEventProc)(Window* window, const WindowEvent* event);

// State of the window (reported by the window manager/compositor or requested by us)
enum WindowPlatformState : uint32 {
    WINDOW_PLATFORM_STATE_MAPPED = 1 << 0,
    WINDOW_PLATFORM_STATE_MAXIMIZED = 1 << 1,
    WINDOW_PLATFORM_STATE_FULLSCREEN = 1 << 2,
    WINDOW_PLATFORM_STATE_MINIMIZED = 1 << 3,
    WINDOW_PLATFORM_STATE_FOCUSED = 1 << 4,
    WINDOW_PLATFORM_STATE_DECORATED = 1 << 5,

    // Wayland: the first configure event was acknowledged
    WINDOW_PLATFORM_STATE_CONFIGURED = 1 << 6,

    // The cursor is confined to the window
    WINDOW_PLATFORM_STATE_CLIPPED = 1 << 7,

    // Wayland: the next configure uses our size instead of the size of the compositor (windowed mode change)
    WINDOW_PLATFORM_STATE_SIZE_FORCED = 1 << 8,

    // X11: we unmapped the window ourselves (window_hide) -> no minimize event
    WINDOW_PLATFORM_STATE_HIDDEN = 1 << 9,

    // The cursor is invisible inside of the window (window_cursor_visible_set)
    WINDOW_PLATFORM_STATE_CURSOR_HIDDEN = 1 << 10,
};

enum WindowInputEventType : byte {
    WINDOW_INPUT_EVENT_NONE,

    // Position + movement since the last event (dx/dy)
    WINDOW_INPUT_EVENT_MOUSE_MOVE,

    // Only movement (dx/dy), the position isn't updated (Wayland relative pointer)
    WINDOW_INPUT_EVENT_MOUSE_MOVE_RELATIVE,

    // Mouse buttons (scan_code = InputMouseAction)
    WINDOW_INPUT_EVENT_MOUSE_DOWN,
    WINDOW_INPUT_EVENT_MOUSE_UP,

    // Mouse wheel (value = wheel delta in WHEEL_DELTA units of windows = 120 per notch, positive = up/right)
    WINDOW_INPUT_EVENT_MOUSE_WHEEL,
    WINDOW_INPUT_EVENT_MOUSE_HWHEEL,

    // Keyboard, also repeated key down events while a key is held
    WINDOW_INPUT_EVENT_KEY_DOWN,
    WINDOW_INPUT_EVENT_KEY_UP,
};

enum WindowInputModifier : byte {
    WINDOW_INPUT_MODIFIER_SHIFT = 1 << 0,
    WINDOW_INPUT_MODIFIER_CTRL = 1 << 1,
};

struct WindowInputEvent {
    // WindowInputEventType
    byte type;

    // Keys: WindowInputModifier
    byte modifiers;

    // Keys: windows set 1 scan code + virtual key (see input/KeyCodes.h), 0 = only text
    // Mouse buttons: InputMouseAction (scan_code)
    uint16 scan_code;
    uint16 virtual_code;

    // Mouse wheel delta
    int16 value;

    // Mouse position + movement in pixels
    int16 x;
    int16 y;
    int16 dx;
    int16 dy;

    // Keys: unicode character (0 = no character)
    uint32 unicode;

    uint64 time;
};

// Events per tick, more are dropped (e.g. very long frames)
#define WINDOW_INPUT_EVENT_MAX 256

struct DisplayServer;

struct WindowPlatform {
    WindowEventProc proc;

    // Connection of the window, bound by the libraries that use the window (display_server_bind)
    DisplayServer* display_server;

    // X11 (the display connection is DisplayServer::x11_display)
    unsigned long x11_window;

    // XIC (dead keys)
    void* x11_ic;

    // Wayland (wl_surface*, xdg_surface*, xdg_toplevel*, zxdg_toplevel_decoration_v1*, zwp_confined_pointer_v1*)
    void* wl_surface;
    void* xdg_surface;
    void* xdg_toplevel;
    void* decoration;
    void* confined_pointer;

    // wl_output* the window is on (surface enter event)
    void* wl_output;

    // Wayland buffer scale (HiDPI), the window size (WindowState) is in pixels = compositor size * scale
    int32 scale;

    // WindowPlatformState reported by the window manager/compositor
    uint32 state;

    // WindowPlatformState requested by us (MAXIMIZED, FULLSCREEN, DECORATED, CLIPPED, CURSOR_HIDDEN)
    // A reported state that differs from it was changed by the user/window manager
    uint32 state_requested;

    // window_close_request() can be called from any thread
    atomic<uint32> close_requested;

    // Last pointer position in window coordinates
    int32 mouse_x;
    int32 mouse_y;

    // Wayland: movement that is smaller than a pixel (24.8 fixed point)
    int32 mouse_rest_x;
    int32 mouse_rest_y;

    // X11: target of a pointer movement by us whose event is still pending (window_mouse_warp)
    bool mouse_warp_pending;
    int32 mouse_warp_x;
    int32 mouse_warp_y;

    // Input events since the last input handling (filled + consumed by the window thread)
    // WINDOW_INPUT_EVENT_MAX elements, owned by the window (window_create)
    int32 input_event_count;
    WindowInputEvent* input_events;
};

#endif
