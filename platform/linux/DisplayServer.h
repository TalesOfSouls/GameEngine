/**
 * Connection to the display server (X11 or Wayland), shared by the windows and the monitor functions
 *
 * The connection is owned by the module that connected first (executable). Every hot reloadable library has its own
 * _display_server pointer + function pointers -> it must bind the connection with display_server_bind() before it uses windows
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_DISPLAY_SERVER_H
#define COMS_PLATFORM_LINUX_DISPLAY_SERVER_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"
#include "X11.h"
#include "Wayland.h"

// Max. monitors we track
#ifndef DISPLAY_SERVER_MAX_OUTPUTS
    #define DISPLAY_SERVER_MAX_OUTPUTS 8
#endif

// Max. monitors whose resolution can be changed at the same time (fullscreen mode)
#ifndef DISPLAY_SERVER_MAX_SAVED_MODES
    #define DISPLAY_SERVER_MAX_SAVED_MODES 4
#endif

// Max. size of our own clipboard text
#ifndef DISPLAY_SERVER_CLIPBOARD_SIZE
    #define DISPLAY_SERVER_CLIPBOARD_SIZE (16 * 1024)
#endif

// Buffers of the software renderer (Wayland)
#define DISPLAY_SERVER_SHM_BUFFERS 3

struct WindowPlatform;

enum DisplayServerType : byte {
    DISPLAY_SERVER_TYPE_NONE,
    DISPLAY_SERVER_TYPE_X11,
    DISPLAY_SERVER_TYPE_WAYLAND,
};

// A monitor
struct DisplayServerOutput {
    // X11: RandR output name (e.g. DP-1), Wayland: wl_output name (version 4) or wayland-<index>
    char name[48];

    // Desktop rectangle in pixels (Wayland: the position is logical, the compositor places the windows anyway)
    int32 x;
    int32 y;
    int32 width;
    int32 height;

    int32 hz;

    // Wayland buffer scale (HiDPI), always 1 on X11
    int32 scale;

    bool primary;

    // Wayland
    void* wl_output;
    uint32 wl_name;
};

// Original mode of a monitor whose resolution we changed (X11 only, Wayland doesn't allow mode changes)
struct DisplayServerSavedMode {
    char name[48];
    X11RRCrtc crtc;
    X11RRMode mode;
    int32 x;
    int32 y;
    X11Rotation rotation;
    int32 output_count;
    X11RROutput outputs[4];
};

struct DisplayServer {
    DisplayServerType type;
    int32 ref_count;

    // Loaded libraries, bound by display_server_bind() (X11: libX11, libXrandr, libXext,
    // Wayland: libwayland-client, libxkbcommon, libwayland-cursor)
    LibraryHandle libs[3];

    // Clipboard text we own
    // WARNING: Wayland publishes it in window_events_process() (clipboard_publish)
    bool clipboard_owned;
    bool clipboard_publish;
    int32 clipboard_length;
    char clipboard_text[DISPLAY_SERVER_CLIPBOARD_SIZE];

    // X11 or wayland are choosen at runtime
    // Because of that we need to define both in this struct

    // X11
    void* x11_display;
    int32 x11_screen;
    X11Window x11_root;
    bool xrandr;

    // Last X11 error (Xlib terminates the application on errors without an error handler)
    atomic<int32> x11_error_code;

    // XIM (dead keys), NULL = not available
    void* x11_im;

    // Invisible cursor, created on demand
    X11Cursor x11_cursor_hidden;

    // Window + time of the last key/button event (clipboard)
    X11Window x11_input_window;
    X11Time x11_input_time;

    X11Atom atom_wm_protocols;
    X11Atom atom_wm_delete_window;
    X11Atom atom_utf8_string;
    X11Atom atom_net_wm_name;
    X11Atom atom_net_wm_state;
    X11Atom atom_net_wm_state_fullscreen;
    X11Atom atom_net_wm_state_maximized_vert;
    X11Atom atom_net_wm_state_maximized_horz;
    X11Atom atom_net_wm_state_hidden;
    X11Atom atom_net_active_window;
    X11Atom atom_net_frame_extents;
    X11Atom atom_motif_wm_hints;
    X11Atom atom_clipboard;
    X11Atom atom_clipboard_data;
    X11Atom atom_targets;
    X11Atom atom_text_utf8;

    // Wayland
    void* wl_display;
    void* wl_registry;
    void* wl_compositor;
    uint32 wl_compositor_version;
    void* xdg_wm_base;
    void* decoration_manager;
    void* pointer_constraints;
    void* relative_pointer_manager;
    void* cursor_shape_manager;
    void* wl_data_device_manager;
    void* wl_shm;
    void* wl_seat;
    uint32 wl_seat_version;

    // Mouse
    void* wl_pointer;
    void* relative_pointer;
    void* cursor_shape_device;
    uint32 wl_pointer_serial;

    // Window that contains the pointer
    WindowPlatform* wl_pointer_window;

    // Scroll events of the current frame ([0] = vertical, [1] = horizontal)
    int32 wl_axis_value[2];
    int32 wl_axis_discrete[2];
    int32 wl_axis_rest[2];

    // Cursor image (only without cursor_shape_manager)
    bool wl_cursor_hidden;
    void* wl_cursor_theme;
    void* wl_cursor_surface;
    const WlCursorImage* wl_cursor_image;

    // Keyboard
    void* wl_keyboard;
    WindowPlatform* wl_keyboard_window;

    // Last key/button event (clipboard)
    uint32 wl_input_serial;

    // WindowInputModifier
    byte wl_modifiers;

    // Key repeat
    int32 wl_repeat_rate;
    int32 wl_repeat_delay;
    uint32 wl_repeat_key;
    uint64 wl_repeat_time;

    void* xkb_context;
    void* xkb_keymap;
    void* xkb_state;
    void* xkb_compose_table;
    void* xkb_compose_state;

    // Clipboard
    void* wl_data_device;
    void* wl_data_source;
    void* wl_data_offer;
    bool wl_data_offer_text;
    bool wl_data_offer_pending_text;

    // Buffers of the software renderer: the renderer sets them to 1 (attached), the release event of the compositor to 0
    // The listener must be part of the module that owns the connection
    const WlBufferListener* wl_buffer_listener;
    atomic<uint32> wl_buffer_used[DISPLAY_SERVER_SHM_BUFFERS];

    // Frame callback of the window (WaylandFrame.h), only used by the render thread -> own event queue
    // The listener must be part of the module that owns the connection
    const WlCallbackListener* wl_frame_listener;
    void* wl_frame_queue;

    // OpenGL: vsync is on
    bool wl_vsync;

    // Requested callback, NULL = received
    void* wl_frame_callback;

    int32 output_count;
    DisplayServerOutput outputs[DISPLAY_SERVER_MAX_OUTPUTS];

    DisplayServerSavedMode saved_modes[DISPLAY_SERVER_MAX_SAVED_MODES];
};

// Connection of this module, libraries set it with display_server_bind()
static DisplayServer _display_server_memory = {};
static DisplayServer* _display_server = &_display_server_memory;

#endif
