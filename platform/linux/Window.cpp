/**
 * Window management for linux (X11 + Wayland), same api as platform/win32/Window.cpp
 *
 * The display server is selected by DisplayServer.cpp (Wayland with server side decorations, otherwise X11).
 *
 * Differences to windows:
 *      - Linux has no window procedure: window_events_process() translates the X11/Wayland events and sends them to
 *        the event procedure of window_create() (WindowEventProc), call it once per frame on the window thread
 *      - Wayland doesn't expose/allow window positions: x/y are 0 (fullscreen: the position of the monitor)
 *        and the compositor places the window (windowed mode isn't centered by us)
 *      - Wayland doesn't allow resolution changes (display_resolution_set fails -> borderless fullscreen)
 *      - Wayland maps the window with the first buffer of the renderer (window_open can't show an empty window)
 *      - The renderer creates its surface from WindowPlatform (X11: x11_window + DisplayServer::x11_display,
 *        Wayland: wl_surface + DisplayServer::wl_display)
 *      - Hot reloadable libraries must bind the connection of the window with display_server_bind() before they use it
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_WINDOW_C
#define COMS_PLATFORM_LINUX_WINDOW_C

#include "../../stdlib/Stdlib.h"
#include "../../system/Window.h"
#include "../../image/Image.h"
#include "../../log/Log.h"
#include "../../utils/StringUtils.h"
#include "../../system/Allocator.h"
#include "DisplayServer.cpp"
#include "Window.h"

// MWM_HINTS_DECORATIONS (_MOTIF_WM_HINTS), understood by all common X11 window managers
#define X11_MWM_HINTS_DECORATIONS (1L << 1)

// Max. roundtrips until the compositor sent the first configure event
#define WAYLAND_CONFIGURE_ROUNDTRIPS 16

FORCE_INLINE
WindowPlatform* window_platform(const Window* const w) NO_EXCEPT
{
    return (WindowPlatform *) w->platform_window;
}

FORCE_INLINE
bool window_is_created(const Window* const w) NO_EXCEPT
{
    const WindowPlatform* const platform_window = window_platform(w);

    return platform_window && (platform_window->x11_window || platform_window->wl_surface);
}

static inline
void window_event_send(
    Window* const w,
    WindowEventType type,
    int32 x = 0, int32 y = 0,
    int32 width = 0, int32 height = 0
) NO_EXCEPT
{
    const WindowPlatform* const platform_window = window_platform(w);
    if (!platform_window->proc) {
        return;
    }

    WindowEvent event;
    event.type = type;
    event.x = x;
    event.y = y;
    event.width = width;
    event.height = height;

    platform_window->proc(w, &event);
}

/**
 * Sets the client size (pixels) and sends the size event if it changed
 */
static inline
void window_client_size_set(Window* const w, int32 width, int32 height) NO_EXCEPT
{
    if (width == w->state_current.client_width && height == w->state_current.client_height) {
        return;
    }

    w->state_current.client_width = (uint16) width;
    w->state_current.client_height = (uint16) height;
    window_event_send(w, WINDOW_EVENT_SIZE, 0, 0, width, height);
}

// BEGIN: X11
/**
 * Size of the window manager frame (title bar, borders), 0 if unknown (e.g. not mapped yet, no window manager)
 */
static inline
void x11_window_frame_extents(
    const WindowPlatform* const __restrict platform_window,
    int32* const __restrict left, int32* const __restrict right,
    int32* const __restrict top, int32* const __restrict bottom
) NO_EXCEPT
{
    *left = 0;
    *right = 0;
    *top = 0;
    *bottom = 0;

    X11Atom type;
    int format;
    unsigned long count;
    unsigned long after;
    unsigned char* data = NULL;

    if (pXGetWindowProperty(
            _display_server->x11_display, platform_window->x11_window,
            _display_server->atom_net_frame_extents, 0, 4, 0, X11_XA_CARDINAL,
            &type, &format, &count, &after, &data
        ) != X11_SUCCESS || !data
    ) {
        return;
    }

    // Format 32 properties are returned as long (64 bit on LP64)
    if (count == 4 && format == 32) {
        const long* const extents = (const long *) data;
        *left = (int32) extents[0];
        *right = (int32) extents[1];
        *top = (int32) extents[2];
        *bottom = (int32) extents[3];
    }

    pXFree(data);
}

/**
 * Reads the _NET_WM_STATE atoms of the window
 *
 * @return int32 Number of atoms
 */
static inline
int32 x11_window_state_atoms(const WindowPlatform* const platform_window, X11Atom* const atoms, int32 max) NO_EXCEPT
{
    X11Atom type;
    int format;
    unsigned long count;
    unsigned long after;
    unsigned char* data = NULL;

    if (pXGetWindowProperty(
            _display_server->x11_display, platform_window->x11_window,
            _display_server->atom_net_wm_state, 0, max, 0, X11_XA_ATOM,
            &type, &format, &count, &after, &data
        ) != X11_SUCCESS || !data
    ) {
        return 0;
    }

    const int32 length = format == 32 ? oms_min((int32) count, max) : 0;
    memcpy(atoms, data, sizeof(X11Atom) * length);
    pXFree(data);

    return length;
}

/**
 * State reported by the window manager (_NET_WM_STATE)
 *
 * @return uint32 WINDOW_PLATFORM_STATE_MAXIMIZED, WINDOW_PLATFORM_STATE_FULLSCREEN, WINDOW_PLATFORM_STATE_MINIMIZED
 */
static inline
uint32 x11_window_state_read(const WindowPlatform* const platform_window) NO_EXCEPT
{
    X11Atom atoms[16];
    const int32 count = x11_window_state_atoms(platform_window, atoms, ARRAY_COUNT(atoms));

    bool maximized_vert = false;
    bool maximized_horz = false;
    uint32 state = 0;

    for (int32 i = 0; i < count; ++i) {
        if (atoms[i] == _display_server->atom_net_wm_state_fullscreen) {
            state |= WINDOW_PLATFORM_STATE_FULLSCREEN;
        } else if (atoms[i] == _display_server->atom_net_wm_state_hidden) {
            state |= WINDOW_PLATFORM_STATE_MINIMIZED;
        } else if (atoms[i] == _display_server->atom_net_wm_state_maximized_vert) {
            maximized_vert = true;
        } else if (atoms[i] == _display_server->atom_net_wm_state_maximized_horz) {
            maximized_horz = true;
        }
    }

    if (maximized_vert && maximized_horz) {
        state |= WINDOW_PLATFORM_STATE_MAXIMIZED;
    }

    return state;
}

/**
 * Adds/removes _NET_WM_STATE atoms (e.g. fullscreen)
 *
 * A mapped window asks the window manager (client message), an unmapped window sets the property (read by the
 * window manager when the window is mapped)
 */
static inline
void x11_window_state_change(WindowPlatform* const platform_window, bool add, X11Atom atom1, X11Atom atom2 = 0) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if (platform_window->state & WINDOW_PLATFORM_STATE_MAPPED) {
        X11Event event = {};
        event.xclient.type = X11_CLIENT_MESSAGE;
        event.xclient.window = platform_window->x11_window;
        event.xclient.message_type = server->atom_net_wm_state;
        event.xclient.format = 32;
        event.xclient.data.l[0] = add ? 1 : 0; // _NET_WM_STATE_ADD/_NET_WM_STATE_REMOVE
        event.xclient.data.l[1] = (long) atom1;
        event.xclient.data.l[2] = (long) atom2;
        event.xclient.data.l[3] = 1; // Source = application

        pXSendEvent(
            server->x11_display, server->x11_root, 0,
            X11_SUBSTRUCTURE_NOTIFY_MASK | X11_SUBSTRUCTURE_REDIRECT_MASK,
            &event
        );

        return;
    }

    X11Atom atoms[16];
    const int32 count = x11_window_state_atoms(platform_window, atoms, ARRAY_COUNT(atoms) - 2);

    // Without the changed atoms
    int32 length = 0;
    for (int32 i = 0; i < count; ++i) {
        if (atoms[i] != atom1 && (!atom2 || atoms[i] != atom2)) {
            atoms[length++] = atoms[i];
        }
    }

    if (add) {
        atoms[length++] = atom1;
        if (atom2) {
            atoms[length++] = atom2;
        }
    }

    pXChangeProperty(
        server->x11_display, platform_window->x11_window,
        server->atom_net_wm_state, X11_XA_ATOM, 32, X11_PROP_MODE_REPLACE,
        (const unsigned char *) atoms, length
    );
}

/**
 * Shows/hides the frame of the window manager (title bar, borders)
 */
static inline
void x11_window_decorations_set(WindowPlatform* const platform_window, bool decorated) NO_EXCEPT
{
    // flags, functions, decorations, input_mode, status
    const long hints[5] = { X11_MWM_HINTS_DECORATIONS, 0, decorated ? 1 : 0, 0, 0 };

    pXChangeProperty(
        _display_server->x11_display, platform_window->x11_window,
        _display_server->atom_motif_wm_hints, _display_server->atom_motif_wm_hints, 32, X11_PROP_MODE_REPLACE,
        (const unsigned char *) hints, 5
    );
}

static X11Bool x11_window_event_predicate(void*, X11Event* event, char* window) NO_EXCEPT
{
    // Every window only handles its own events (e.g. the splash screen has its own window)
    return event->xany.window == (X11Window) (uintptr_t) window;
}

/**
 * Handles a changed _NET_WM_STATE (maximize/fullscreen/minimize by the user or the window manager)
 */
static inline
void x11_window_state_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    const uint32 reported = x11_window_state_read(platform_window);
    const uint32 old = platform_window->state;

    platform_window->state = (old & ~(WINDOW_PLATFORM_STATE_MAXIMIZED | WINDOW_PLATFORM_STATE_FULLSCREEN | WINDOW_PLATFORM_STATE_MINIMIZED))
        | reported;

    if ((reported & WINDOW_PLATFORM_STATE_MINIMIZED) && !(old & WINDOW_PLATFORM_STATE_MINIMIZED)) {
        window_event_send(w, WINDOW_EVENT_MINIMIZE);
    } else if (!(reported & WINDOW_PLATFORM_STATE_MINIMIZED) && (old & WINDOW_PLATFORM_STATE_MINIMIZED)) {
        window_event_send(w, WINDOW_EVENT_RESTORE);
    }

    // Only changes we didn't request are reported
    if ((reported ^ old) & WINDOW_PLATFORM_STATE_MAXIMIZED) {
        if ((reported ^ platform_window->state_requested) & WINDOW_PLATFORM_STATE_MAXIMIZED) {
            window_event_send(w, (reported & WINDOW_PLATFORM_STATE_MAXIMIZED) ? WINDOW_EVENT_MAXIMIZE : WINDOW_EVENT_UNMAXIMIZE);
        }

        platform_window->state_requested = (platform_window->state_requested & ~WINDOW_PLATFORM_STATE_MAXIMIZED)
            | (reported & WINDOW_PLATFORM_STATE_MAXIMIZED);
    }

    if ((reported ^ old) & WINDOW_PLATFORM_STATE_FULLSCREEN) {
        if ((reported ^ platform_window->state_requested) & WINDOW_PLATFORM_STATE_FULLSCREEN) {
            window_event_send(w, (reported & WINDOW_PLATFORM_STATE_FULLSCREEN) ? WINDOW_EVENT_FULLSCREEN_ENTER : WINDOW_EVENT_FULLSCREEN_LEAVE);
        }

        platform_window->state_requested = (platform_window->state_requested & ~WINDOW_PLATFORM_STATE_FULLSCREEN)
            | (reported & WINDOW_PLATFORM_STATE_FULLSCREEN);
    }
}

static inline
void x11_window_event_handle(Window* const w, X11Event* const event) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (x11_input_event_handle(platform_window, event)) {
        return;
    }

    switch (event->type) {
        case X11_CONFIGURE_NOTIFY: {
            window_client_size_set(w, event->xconfigure.width, event->xconfigure.height);

            // The coordinates of the event are relative to the parent (window manager frame) unless synthetic
            // -> the application queries the position in window_resolution_update()
            window_event_send(w, WINDOW_EVENT_POS);
        } break;
        case X11_FOCUS_IN: {
            // Keyboard grabs of the window manager (e.g. alt + tab) are no focus change
            if (event->xfocus.mode == X11_NOTIFY_GRAB || event->xfocus.mode == X11_NOTIFY_UNGRAB
                || (platform_window->state & WINDOW_PLATFORM_STATE_FOCUSED)
            ) {
                break;
            }

            platform_window->state |= WINDOW_PLATFORM_STATE_FOCUSED;
            window_event_send(w, WINDOW_EVENT_FOCUS_IN);
        } break;
        case X11_FOCUS_OUT: {
            if (event->xfocus.mode == X11_NOTIFY_GRAB || event->xfocus.mode == X11_NOTIFY_UNGRAB
                || event->xfocus.detail == X11_NOTIFY_INFERIOR
                || !(platform_window->state & WINDOW_PLATFORM_STATE_FOCUSED)
            ) {
                break;
            }

            platform_window->state &= ~WINDOW_PLATFORM_STATE_FOCUSED;
            window_event_send(w, WINDOW_EVENT_FOCUS_OUT);
        } break;
        case X11_CLIENT_MESSAGE: {
            if (event->xclient.message_type == _display_server->atom_wm_protocols
                && (X11Atom) event->xclient.data.l[0] == _display_server->atom_wm_delete_window
            ) {
                window_event_send(w, WINDOW_EVENT_CLOSE);
            }
        } break;
        case X11_PROPERTY_NOTIFY: {
            if (event->xproperty.atom == _display_server->atom_net_wm_state) {
                x11_window_state_update(w);
            }
        } break;
        case X11_MAP_NOTIFY: {
            platform_window->state |= WINDOW_PLATFORM_STATE_MAPPED;

            if (platform_window->state & WINDOW_PLATFORM_STATE_MINIMIZED) {
                platform_window->state &= ~WINDOW_PLATFORM_STATE_MINIMIZED;
                window_event_send(w, WINDOW_EVENT_RESTORE);
            }
        } break;
        case X11_UNMAP_NOTIFY: {
            platform_window->state &= ~WINDOW_PLATFORM_STATE_MAPPED;

            // Iconified by the window manager (ICCCM window managers unmap minimized windows)
            if (!(platform_window->state & (WINDOW_PLATFORM_STATE_HIDDEN | WINDOW_PLATFORM_STATE_MINIMIZED))) {
                platform_window->state |= WINDOW_PLATFORM_STATE_MINIMIZED;
                window_event_send(w, WINDOW_EVENT_MINIMIZE);
            }
        } break;
        default: {
        }
    }
}
// END: X11

// BEGIN: Wayland
static inline
const DisplayServerOutput* wl_window_output(const WindowPlatform* const platform_window) NO_EXCEPT
{
    const DisplayServerOutput* const output = platform_window->wl_output
        ? display_server_wl_output_find((const void *) platform_window->wl_output)
        : NULL;

    return output && output->width > 0 ? output : display_server_output_get(-1);
}

/**
 * Uses the scale of the monitor the window is on (HiDPI) -> the window is rendered in native pixels like on windows
 */
static inline
void wl_window_scale_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    // wl_surface.set_buffer_scale requires version 3
    if (_display_server->wl_compositor_version < 3) {
        return;
    }

    const DisplayServerOutput* const output = wl_window_output(platform_window);
    const int32 scale = output ? output->scale : 1;
    if (scale == platform_window->scale) {
        return;
    }

    // Same size in compositor units -> new size in pixels
    const int32 old_scale = oms_max(1, platform_window->scale);

    platform_window->scale = scale;
    wl_surface_set_buffer_scale(platform_window->wl_surface, scale);

    window_client_size_set(
        w,
        w->state_current.client_width / old_scale * scale,
        w->state_current.client_height / old_scale * scale
    );
}

static void wl_surface_handle_enter(void* data, void*, void* output) NO_EXCEPT
{
    Window* const w = (Window *) data;
    window_platform(w)->wl_output = output;
    wl_window_scale_update(w);
}

static void wl_surface_handle_leave(void*, void*, void*) NO_EXCEPT
{
    // We keep the last monitor (a window that leaves a monitor usually entered another one)
}

static const WlSurfaceListener _wl_surface_listener = {
    wl_surface_handle_enter,
    wl_surface_handle_leave,
};

/**
 * Applies the configure (size + state) of the compositor
 *
 * The xdg_surface configure that follows (same event batch) only acknowledges it -> nothing reads the window in between,
 * so we can apply it here directly instead of keeping it pending until the xdg_surface configure
 */
static void xdg_toplevel_handle_configure(void* data, void*, int32 width, int32 height, WlArray* states) NO_EXCEPT
{
    Window* const w = (Window *) data;
    WindowPlatform* const platform_window = window_platform(w);

    const uint32 old = platform_window->state;
    uint32 state = old & ~(WINDOW_PLATFORM_STATE_MAXIMIZED | WINDOW_PLATFORM_STATE_FULLSCREEN | WINDOW_PLATFORM_STATE_FOCUSED);

    const uint32* const state_list = (const uint32 *) states->data;
    const size_t count = states->size / sizeof(uint32);
    for (size_t i = 0; i < count; ++i) {
        switch (state_list[i]) {
            case XDG_TOPLEVEL_STATE_MAXIMIZED:
                state |= WINDOW_PLATFORM_STATE_MAXIMIZED;
                break;
            case XDG_TOPLEVEL_STATE_FULLSCREEN:
                state |= WINDOW_PLATFORM_STATE_FULLSCREEN;
                break;
            case XDG_TOPLEVEL_STATE_ACTIVATED:
                state |= WINDOW_PLATFORM_STATE_FOCUSED;
                break;
            default: {
            }
        }
    }

    // Compositor units -> pixels, 0 = we choose the size -> keep the current size
    // (the size we choose ourselves is already in state_current: window_create, window_windowed_apply, window_restore)
    width = width > 0 ? width * platform_window->scale : w->state_current.client_width;
    height = height > 0 ? height * platform_window->scale : w->state_current.client_height;

    // Our windowed request is pending -> our size (state_current) wins:
    //      maximized/fullscreen = sent before the compositor handled our request (outdated size)
    //      windowed = the configure of our request (the compositor may send its last windowed size)
    if (old & WINDOW_PLATFORM_STATE_SIZE_FORCED) {
        width = w->state_current.client_width;
        height = w->state_current.client_height;

        if (!(state & (WINDOW_PLATFORM_STATE_MAXIMIZED | WINDOW_PLATFORM_STATE_FULLSCREEN))) {
            state &= ~WINDOW_PLATFORM_STATE_SIZE_FORCED;
        }
    }

    platform_window->state = state;

    if ((state ^ old) & WINDOW_PLATFORM_STATE_FOCUSED) {
        window_event_send(w, (state & WINDOW_PLATFORM_STATE_FOCUSED) ? WINDOW_EVENT_FOCUS_IN : WINDOW_EVENT_FOCUS_OUT);
    }

    // Only changes we didn't request are reported
    if ((state ^ old) & WINDOW_PLATFORM_STATE_MAXIMIZED) {
        if ((state ^ platform_window->state_requested) & WINDOW_PLATFORM_STATE_MAXIMIZED) {
            window_event_send(w, (state & WINDOW_PLATFORM_STATE_MAXIMIZED) ? WINDOW_EVENT_MAXIMIZE : WINDOW_EVENT_UNMAXIMIZE);
        }

        platform_window->state_requested = (platform_window->state_requested & ~WINDOW_PLATFORM_STATE_MAXIMIZED)
            | (state & WINDOW_PLATFORM_STATE_MAXIMIZED);
    }

    if ((state ^ old) & WINDOW_PLATFORM_STATE_FULLSCREEN) {
        if ((state ^ platform_window->state_requested) & WINDOW_PLATFORM_STATE_FULLSCREEN) {
            window_event_send(w, (state & WINDOW_PLATFORM_STATE_FULLSCREEN) ? WINDOW_EVENT_FULLSCREEN_ENTER : WINDOW_EVENT_FULLSCREEN_LEAVE);
        }

        platform_window->state_requested = (platform_window->state_requested & ~WINDOW_PLATFORM_STATE_FULLSCREEN)
            | (state & WINDOW_PLATFORM_STATE_FULLSCREEN);
    }

    window_client_size_set(w, width, height);
}

static void xdg_toplevel_handle_close(void* data, void*) NO_EXCEPT
{
    window_event_send((Window *) data, WINDOW_EVENT_CLOSE);
}

static const XdgToplevelListener _xdg_toplevel_listener = {
    xdg_toplevel_handle_configure,
    xdg_toplevel_handle_close,
};

/**
 * End of a configure (already applied by xdg_toplevel_handle_configure)
 */
static void xdg_surface_handle_configure(void* data, void* xdg_surface, uint32 serial) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform((Window *) data);

    xdg_surface_ack_configure(xdg_surface, serial);

    // Before the renderer attached a buffer we must commit ourselves (the first configure maps nothing)
    // WARNING: Afterwards the renderer commits (a buffer with the old size could violate a maximized/fullscreen configure)
    if (!(platform_window->state & WINDOW_PLATFORM_STATE_CONFIGURED)) {
        platform_window->state |= WINDOW_PLATFORM_STATE_CONFIGURED;
        wl_surface_commit(platform_window->wl_surface);
    }
}

static const XdgSurfaceListener _xdg_surface_listener = {
    xdg_surface_handle_configure,
};

static void zxdg_toplevel_decoration_handle_configure(void* data, void*, uint32 mode) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform((Window *) data);
    if (mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE) {
        platform_window->state |= WINDOW_PLATFORM_STATE_DECORATED;
    } else {
        platform_window->state &= ~WINDOW_PLATFORM_STATE_DECORATED;
    }
}

static const ZxdgToplevelDecorationV1Listener _zxdg_toplevel_decoration_listener = {
    zxdg_toplevel_decoration_handle_configure,
};

static void zwp_confined_pointer_handle_confined(void*, void*) NO_EXCEPT {}
static void zwp_confined_pointer_handle_unconfined(void*, void*) NO_EXCEPT {}

static const ZwpConfinedPointerV1Listener _zwp_confined_pointer_listener = {
    zwp_confined_pointer_handle_confined,
    zwp_confined_pointer_handle_unconfined,
};

static inline
void wl_window_decorations_set(WindowPlatform* const platform_window, bool decorated) NO_EXCEPT
{
    if (!platform_window->decoration) {
        return;
    }

    // Client side = no decorations (we don't draw our own)
    zxdg_toplevel_decoration_v1_set_mode(
        platform_window->decoration,
        decorated ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE : ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE
    );
}

/**
 * Output at the position of a monitor rectangle (the display modes pass the monitor as rectangle)
 */
static inline
void* wl_output_at(v4_int32 rect) NO_EXCEPT
{
    for (int32 i = 0; i < _display_server->output_count; ++i) {
        const DisplayServerOutput* const output = &_display_server->outputs[i];
        if (output->wl_output && output->x == rect.x && output->y == rect.y) {
            return output->wl_output;
        }
    }

    // The compositor chooses
    return NULL;
}
// END: Wayland

FORCE_INLINE
v2_uint16 monitor_dimensions_get() NO_EXCEPT
{
    v2_uint16 dim = {};
    if (!display_server_connect()) {
        return dim;
    }

    const DisplayServerOutput* const output = display_server_output_get(-1);
    if (output) {
        dim.width = (uint16) output->width;
        dim.height = (uint16) output->height;
    }

    display_server_disconnect();

    return dim;
}

FORCE_INLINE
uint32 window_dpi_get(const Window* const w) NO_EXCEPT
{
    if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        return 96 * (uint32) oms_max(1, window_platform(w)->scale);
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        return display_server_x11_dpi();
    }

    return 96;
}

FORCE_INLINE
void physical_resolution_update(Window* const w) NO_EXCEPT
{
    w->dpi = (byte) oms_min(window_dpi_get(w), (uint32) 255);
    w->state_current.physical_width = w->state_current.client_width;
    w->state_current.physical_height = w->state_current.client_height;
}

/**
 * Desktop rectangle of the monitor the window is on
 */
bool monitor_dim_get(
    const Window* const w,
    v4_int32* const dimension
) NO_EXCEPT
{
    const DisplayServerOutput* output = NULL;

    if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        output = wl_window_output(window_platform(w));
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        // The monitor that contains the center of the window
        display_server_x11_outputs_update();
        output = display_server_output_at(
            (int16) w->state_current.x + w->state_current.logical_width / 2,
            (int16) w->state_current.y + w->state_current.logical_height / 2
        );
    }

    if (!output) {
        return false;
    }

    dimension->x = output->x;
    dimension->y = output->y;
    dimension->width = output->width;
    dimension->height = output->height;

    return true;
}

FORCE_INLINE
void monitor_resolution(const Window* __restrict w, v2_int32* __restrict resolution) NO_EXCEPT
{
    v4_int32 dim;
    if (!monitor_dim_get(w, &dim)) {
        return;
    }

    resolution->width = dim.width;
    resolution->height = dim.height;
}

FORCE_INLINE
void monitor_resolution(Window* const w) NO_EXCEPT
{
    v4_int32 dim;
    if (!monitor_dim_get(w, &dim)) {
        return;
    }

    w->state_current.logical_width = (uint16) dim.width;
    w->state_current.logical_height = (uint16) dim.height;

    physical_resolution_update(w);
}

inline
void window_resolution_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (!window_is_created(w)) {
        return;
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        X11Window root;
        int32 x;
        int32 y;
        uint32 width;
        uint32 height;
        uint32 border;
        uint32 depth;

        if (!pXGetGeometry(_display_server->x11_display, platform_window->x11_window, &root, &x, &y, &width, &height, &border, &depth)) {
            return;
        }

        // Position of the client area on the desktop (the window is a child of the window manager frame)
        X11Window child;
        if (!pXTranslateCoordinates(_display_server->x11_display, platform_window->x11_window, _display_server->x11_root, 0, 0, &x, &y, &child)) {
            return;
        }

        int32 left;
        int32 right;
        int32 top;
        int32 bottom;
        x11_window_frame_extents(platform_window, &left, &right, &top, &bottom);

        // Same as windows: x/y + logical size = window incl. frame
        w->state_current.x = (uint16) (x - left);
        w->state_current.y = (uint16) (y - top);
        w->state_current.logical_width = (uint16) (width + left + right);
        w->state_current.logical_height = (uint16) (height + top + bottom);
        w->state_current.client_width = (uint16) width;
        w->state_current.client_height = (uint16) height;
    } else {
        // Wayland: no window positions, the size of the decorations is unknown
        const DisplayServerOutput* const output = (platform_window->state & WINDOW_PLATFORM_STATE_FULLSCREEN)
            ? wl_window_output(platform_window)
            : NULL;

        w->state_current.x = output ? (uint16) output->x : 0;
        w->state_current.y = output ? (uint16) output->y : 0;
        // The client size is set by the configure events
        w->state_current.logical_width = w->state_current.client_width;
        w->state_current.logical_height = w->state_current.client_height;
    }

    physical_resolution_update(w);

    if (!w->state_current.client_width
        || !w->state_current.client_height
        || (platform_window->state & WINDOW_PLATFORM_STATE_MINIMIZED)
    ) {
        w->state_flag |= WINDOW_STATE_FLAG_DIMENSIONLESS;
    } else {
        w->state_flag &= ~WINDOW_STATE_FLAG_DIMENSIONLESS;
    }
}

/**
 * Makes the window a borderless window that covers a desktop rectangle (= monitor)
 */
static inline
void window_cover(Window* const w, v4_int32 rect) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    platform_window->state_requested |= WINDOW_PLATFORM_STATE_FULLSCREEN;
    platform_window->state_requested &= ~(WINDOW_PLATFORM_STATE_MAXIMIZED | WINDOW_PLATFORM_STATE_DECORATED);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        // The window manager makes the window fullscreen on the monitor the window is on
        x11_window_decorations_set(platform_window, false);
        pXMoveResizeWindow(_display_server->x11_display, platform_window->x11_window, rect.x, rect.y, (uint32) rect.width, (uint32) rect.height);
        x11_window_state_change(platform_window, true, _display_server->atom_net_wm_state_fullscreen);
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        // The size is sent by the compositor (configure)
        wl_window_decorations_set(platform_window, false);
        xdg_toplevel_set_fullscreen(platform_window->xdg_toplevel, wl_output_at(rect));
        pWlDisplayFlush(_display_server->wl_display);
    }
}

/**
 * Leaves the fullscreen state of the window manager/compositor
 */
static inline
void window_uncover(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    platform_window->state_requested &= ~(WINDOW_PLATFORM_STATE_FULLSCREEN | WINDOW_PLATFORM_STATE_MAXIMIZED);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_state_change(
            platform_window, false,
            _display_server->atom_net_wm_state_maximized_vert, _display_server->atom_net_wm_state_maximized_horz
        );
        x11_window_state_change(platform_window, false, _display_server->atom_net_wm_state_fullscreen);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        xdg_toplevel_unset_maximized(platform_window->xdg_toplevel);
        xdg_toplevel_unset_fullscreen(platform_window->xdg_toplevel);
    }
}

inline
void window_fullscreen_apply(Window* const w) NO_EXCEPT
{
    v4_int32 monitor_dim;
    if (!monitor_dim_get(w, &monitor_dim)) {
        return;
    }

    window_cover(w, monitor_dim);

    w->state_current.x = (uint16) monitor_dim.x;
    w->state_current.y = (uint16) monitor_dim.y;

    w->state_current.client_width = (uint16) monitor_dim.width;
    w->state_current.client_height = (uint16) monitor_dim.height;

    w->state_current.logical_width = w->state_current.client_width;
    w->state_current.logical_height = w->state_current.client_height;

    physical_resolution_update(w);
}

/**
 * Removes the frame (title bar, borders)
 */
FORCE_INLINE
void window_style_remove(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    platform_window->state_requested &= ~WINDOW_PLATFORM_STATE_DECORATED;

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_decorations_set(platform_window, false);
    } else {
        wl_window_decorations_set(platform_window, false);
    }

    window_resolution_update(w);
}

/**
 * Re-adds the frame (title bar, borders)
 */
FORCE_INLINE
void window_style_add(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    platform_window->state_requested |= WINDOW_PLATFORM_STATE_DECORATED;

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_decorations_set(platform_window, true);
    } else {
        wl_window_decorations_set(platform_window, true);
    }

    window_resolution_update(w);
}

FORCE_INLINE
void window_state_backup(Window* const w) NO_EXCEPT
{
    memcpy(&w->state_old, &w->state_current, sizeof(w->state_current));

    // The style on linux = the state we requested (fullscreen, decorations)
    w->state_old.style = window_platform(w)->state_requested;
}

inline
void window_restore(Window* const w) NO_EXCEPT
{
    window_state_restore(w);

    WindowPlatform* const platform_window = window_platform(w);
    const uint32 style = (uint32) w->state_old.style;

    if (!(style & WINDOW_PLATFORM_STATE_FULLSCREEN)) {
        window_uncover(w);
    }

    if (style & WINDOW_PLATFORM_STATE_DECORATED) {
        platform_window->state_requested |= WINDOW_PLATFORM_STATE_DECORATED;
    } else {
        platform_window->state_requested &= ~WINDOW_PLATFORM_STATE_DECORATED;
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_decorations_set(platform_window, (style & WINDOW_PLATFORM_STATE_DECORATED) != 0);

        // The position is the position of the frame (NorthWest gravity), the size is the client size
        pXMoveResizeWindow(
            _display_server->x11_display, platform_window->x11_window,
            (int16) w->state_old.x, (int16) w->state_old.y,
            oms_max((uint32) w->state_old.client_width, 1U), oms_max((uint32) w->state_old.client_height, 1U)
        );
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        wl_window_decorations_set(platform_window, (style & WINDOW_PLATFORM_STATE_DECORATED) != 0);

        // window_state_restore() restored the size of state_old into state_current -> used by the next configure
        platform_window->state |= WINDOW_PLATFORM_STATE_SIZE_FORCED;

        pWlDisplayFlush(_display_server->wl_display);
    }

    window_resolution_update(w);
}

/**
 * Confines the cursor to the window
 *
 * X11: pointer grab (like ClipCursor on windows the cursor can't reach the title bar)
 * Wayland: pointer constraints (persistent, the compositor re-applies it when the window gets the focus again)
 */
FORCE_INLINE
void window_mouse_clip(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        const int32 result = pXGrabPointer(
            _display_server->x11_display, platform_window->x11_window, 1,
            (uint32) (X11_BUTTON_PRESS_MASK | X11_BUTTON_RELEASE_MASK | X11_POINTER_MOTION_MASK),
            X11_GRAB_MODE_ASYNC, X11_GRAB_MODE_ASYNC,
            platform_window->x11_window, X11_NONE, X11_CURRENT_TIME
        );

        if (result == X11_GRAB_SUCCESS) {
            platform_window->state |= WINDOW_PLATFORM_STATE_CLIPPED;
        }
    }

    // Wayland: applied by window_events_process()
    platform_window->state_requested |= WINDOW_PLATFORM_STATE_CLIPPED;
}

/**
 * Applies the requested confinement of the cursor
 *
 * The compositor calls the listener of the confinement -> it must be created by the module that owns the connection
 */
static inline
void wl_window_mouse_clip_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    DisplayServer* const server = _display_server;

    const bool clip = (platform_window->state_requested & WINDOW_PLATFORM_STATE_CLIPPED) && server->wl_pointer;

    if (!clip && platform_window->confined_pointer) {
        zwp_confined_pointer_v1_destroy(platform_window->confined_pointer);
        platform_window->confined_pointer = NULL;
        platform_window->state &= ~WINDOW_PLATFORM_STATE_CLIPPED;
    } else if (clip && !platform_window->confined_pointer && server->pointer_constraints) {
        platform_window->confined_pointer = zwp_pointer_constraints_v1_confine_pointer(
            server->pointer_constraints,
            platform_window->wl_surface,
            server->wl_pointer,
            NULL,
            ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT
        );

        if (platform_window->confined_pointer) {
            wl_listener_add(platform_window->confined_pointer, &_zwp_confined_pointer_listener, w);
            platform_window->state |= WINDOW_PLATFORM_STATE_CLIPPED;
        }
    }
}

/**
 * Re-applies the cursor confinement if it was lost (only call it while the window has the focus)
 *
 * X11: a pointer grab ends if the window is unmapped or another application grabs the pointer -> grab again
 * Wayland: the compositor keeps the persistent constraint -> nothing to do
 */
inline
void window_mouse_clip_validate(Window* const w) NO_EXCEPT
{
    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        // Grabbing again while we hold the grab only updates it
        window_mouse_clip(w);
    }
}

/**
 * Releases the cursor (same as ClipCursor(NULL) on windows)
 */
FORCE_INLINE
void window_mouse_unclip(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    platform_window->state_requested &= ~WINDOW_PLATFORM_STATE_CLIPPED;

    // Wayland: applied by window_events_process()
    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        platform_window->state &= ~WINDOW_PLATFORM_STATE_CLIPPED;
        pXUngrabPointer(_display_server->x11_display, X11_CURRENT_TIME);
        pXFlush(_display_server->x11_display);
    }
}

/**
 * Shows/hides the cursor while it is inside of the window
 *
 * @param Window*   w       Window
 * @param bool      visible Visible
 *
 * @return void
 */
inline
void window_cursor_visible_set(Window* const w, bool visible) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (!window_is_created(w)
        || visible == !(platform_window->state_requested & WINDOW_PLATFORM_STATE_CURSOR_HIDDEN)
    ) {
        return;
    }

    if (visible) {
        platform_window->state_requested &= ~WINDOW_PLATFORM_STATE_CURSOR_HIDDEN;
    } else {
        platform_window->state_requested |= WINDOW_PLATFORM_STATE_CURSOR_HIDDEN;
    }

    // Wayland: applied by window_events_process()
    DisplayServer* const server = _display_server;
    if (server->type != DISPLAY_SERVER_TYPE_X11) {
        return;
    }

    if (visible) {
        pXUndefineCursor(server->x11_display, platform_window->x11_window);
    } else {
        if (!server->x11_cursor_hidden) {
            // X11 can't hide the cursor -> cursor without visible pixels
            const char pixels[1] = {};
            X11Color color = {};
            const X11Xid bitmap = pXCreateBitmapFromData(server->x11_display, platform_window->x11_window, pixels, 1, 1);
            server->x11_cursor_hidden = pXCreatePixmapCursor(server->x11_display, bitmap, bitmap, &color, &color, 0, 0);
            pXFreePixmap(server->x11_display, bitmap);
        }

        pXDefineCursor(server->x11_display, platform_window->x11_window, server->x11_cursor_hidden);
    }

    pXFlush(server->x11_display);
}

/**
 * Moves the pointer without creating a mouse movement
 *
 * Only X11, Wayland doesn't allow to move the pointer (not necessary, it reports the movement without position)
 *
 * @param Window*   w   Window
 * @param int32     x   Position in window coordinates
 * @param int32     y   Position in window coordinates
 *
 * @return void
 */
inline
void window_mouse_warp(Window* const w, int32 x, int32 y) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (_display_server->type != DISPLAY_SERVER_TYPE_X11
        || !window_is_created(w)
        || (x == platform_window->mouse_x && y == platform_window->mouse_y)
    ) {
        return;
    }

    platform_window->mouse_warp_x = x;
    platform_window->mouse_warp_y = y;
    platform_window->mouse_warp_pending = true;

    pXWarpPointer(_display_server->x11_display, X11_NONE, platform_window->x11_window, 0, 0, 0, 0, x, y);
    pXFlush(_display_server->x11_display);
}

/**
 * Makes the window a borderless window that covers a rectangle of the desktop (e.g. a monitor)
 *
 * The windowed state is backed up first (restored by the maximize/restore toggle)
 *
 * @param Window*   w       Window
 * @param v4_int32  rect    Desktop rectangle
 *
 * @return void
 */
inline
void window_borderless_apply(Window* const w, v4_int32 rect) NO_EXCEPT
{
    if (!(w->state_flag & WINDOW_STATE_FLAG_FULLSCREEN)) {
        window_state_backup(w);
    }

    window_cover(w, rect);

    w->state_flag |= WINDOW_STATE_FLAG_FULLSCREEN;
}

/**
 * Makes the window a normal window with the client size width x height, centered on a desktop rectangle (e.g. a monitor)
 *
 * The window is limited to the rectangle (Wayland: the compositor places the window)
 *
 * @param Window*   w       Window
 * @param v4_int32  monitor Desktop rectangle
 * @param int32     width   Client width
 * @param int32     height  Client height
 *
 * @return void
 */
inline
void window_windowed_apply(Window* const w, v4_int32 monitor, int32 width, int32 height) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    window_uncover(w);
    platform_window->state_requested |= WINDOW_PLATFORM_STATE_DECORATED;

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_decorations_set(platform_window, true);

        // The frame extents are known once the window manager decorated the window (0 before the first map)
        int32 left;
        int32 right;
        int32 top;
        int32 bottom;
        x11_window_frame_extents(platform_window, &left, &right, &top, &bottom);

        const int32 outer_width = oms_min(width + left + right, monitor.width);
        const int32 outer_height = oms_min(height + top + bottom, monitor.height);

        // The position is the position of the frame (NorthWest gravity), the size is the client size
        pXMoveResizeWindow(
            _display_server->x11_display, platform_window->x11_window,
            monitor.x + (monitor.width - outer_width) / 2,
            monitor.y + (monitor.height - outer_height) / 2,
            (uint32) oms_max(outer_width - left - right, 1),
            (uint32) oms_max(outer_height - top - bottom, 1)
        );
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        wl_window_decorations_set(platform_window, true);

        // Used by the next configure (the compositor places the window)
        // The size must be a multiple of the buffer scale
        const int32 scale = oms_max(platform_window->scale, 1);
        w->state_current.client_width = (uint16) (oms_max(1, oms_min(width, monitor.width) / scale) * scale);
        w->state_current.client_height = (uint16) (oms_max(1, oms_min(height, monitor.height) / scale) * scale);
        platform_window->state |= WINDOW_PLATFORM_STATE_SIZE_FORCED;

        pWlDisplayFlush(_display_server->wl_display);
    }

    w->state_flag &= ~WINDOW_STATE_FLAG_FULLSCREEN;
}

/**
 * Restores a maximized window to its normal size
 *
 * @param Window* w Window
 *
 * @return void
 */
FORCE_INLINE
void window_unmaximize(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (!(platform_window->state & WINDOW_PLATFORM_STATE_MAXIMIZED)) {
        return;
    }

    platform_window->state_requested &= ~WINDOW_PLATFORM_STATE_MAXIMIZED;

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        x11_window_state_change(
            platform_window, false,
            _display_server->atom_net_wm_state_maximized_vert, _display_server->atom_net_wm_state_maximized_horz
        );
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        xdg_toplevel_unset_maximized(platform_window->xdg_toplevel);
        pWlDisplayFlush(_display_server->wl_display);
    }
}

FORCE_INLINE
void window_minimize(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        pXIconifyWindow(_display_server->x11_display, platform_window->x11_window, _display_server->x11_screen);
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        xdg_toplevel_set_minimized(platform_window->xdg_toplevel);
        pWlDisplayFlush(_display_server->wl_display);
    }
}

/**
 * Checks if the window has the keyboard focus
 */
FORCE_INLINE
bool window_has_focus(const Window* const w) NO_EXCEPT
{
    const WindowPlatform* const platform_window = window_platform(w);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        X11Window focus = 0;
        int revert_to = 0;
        pXGetInputFocus(_display_server->x11_display, &focus, &revert_to);

        return focus == platform_window->x11_window;
    }

    return (platform_window->state & WINDOW_PLATFORM_STATE_FOCUSED) != 0;
}

static inline
bool x11_window_create(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    DisplayServer* const server = _display_server;

    // Same as windows: logical_width/height is the client size
    const uint32 width = oms_max((uint32) w->state_current.logical_width, 1U);
    const uint32 height = oms_max((uint32) w->state_current.logical_height, 1U);

    platform_window->x11_window = pXCreateSimpleWindow(
        server->x11_display, server->x11_root,
        (int16) w->state_current.x, (int16) w->state_current.y,
        width, height,
        0, 0, 0
    );

    if (!platform_window->x11_window) {
        return false;
    }

    pXSelectInput(
        server->x11_display, platform_window->x11_window,
        X11_STRUCTURE_NOTIFY_MASK | X11_FOCUS_CHANGE_MASK | X11_PROPERTY_CHANGE_MASK | X11_EXPOSURE_MASK
            | X11_KEY_PRESS_MASK | X11_KEY_RELEASE_MASK
            | X11_BUTTON_PRESS_MASK | X11_BUTTON_RELEASE_MASK | X11_POINTER_MOTION_MASK
            | X11_ENTER_WINDOW_MASK | X11_LEAVE_WINDOW_MASK
    );

    x11_input_context_create(server, platform_window);

    // Close button -> ClientMessage instead of killing the connection
    X11Atom protocols[1] = { server->atom_wm_delete_window };
    pXSetWMProtocols(server->x11_display, platform_window->x11_window, protocols, 1);

    if (w->name) {
        // WM_NAME is latin1, _NET_WM_NAME is utf-8
        pXStoreName(server->x11_display, platform_window->x11_window, w->name);
        pXChangeProperty(
            server->x11_display, platform_window->x11_window,
            server->atom_net_wm_name, server->atom_utf8_string, 8, X11_PROP_MODE_REPLACE,
            (const unsigned char *) w->name, (int32) str_length(w->name)
        );
    }

    // Without the position hints most window managers ignore our position
    X11SizeHints hints = {};
    hints.flags = X11_US_POSITION | X11_P_POSITION | X11_P_SIZE;
    hints.x = (int16) w->state_current.x;
    hints.y = (int16) w->state_current.y;
    hints.width = (int32) width;
    hints.height = (int32) height;
    pXSetWMNormalHints(server->x11_display, platform_window->x11_window, &hints);

    x11_window_decorations_set(platform_window, true);
    platform_window->state_requested = WINDOW_PLATFORM_STATE_DECORATED;

    pXFlush(server->x11_display);

    return true;
}

static inline
bool wl_window_create(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    DisplayServer* const server = _display_server;

    platform_window->wl_surface = wl_compositor_create_surface(server->wl_compositor);
    if (!platform_window->wl_surface) {
        return false;
    }

    wl_listener_add(platform_window->wl_surface, &_wl_surface_listener, w);

    platform_window->xdg_surface = xdg_wm_base_get_xdg_surface(server->xdg_wm_base, platform_window->wl_surface);
    platform_window->xdg_toplevel = platform_window->xdg_surface
        ? xdg_surface_get_toplevel(platform_window->xdg_surface)
        : NULL;

    if (!platform_window->xdg_toplevel) {
        if (platform_window->xdg_surface) {
            xdg_surface_destroy(platform_window->xdg_surface);
            platform_window->xdg_surface = NULL;
        }

        wl_surface_destroy(platform_window->wl_surface);
        platform_window->wl_surface = NULL;

        return false;
    }

    wl_listener_add(platform_window->xdg_surface, &_xdg_surface_listener, w);
    wl_listener_add(platform_window->xdg_toplevel, &_xdg_toplevel_listener, w);

    if (w->name) {
        xdg_toplevel_set_title(platform_window->xdg_toplevel, w->name);
        xdg_toplevel_set_app_id(platform_window->xdg_toplevel, w->name);
    }

    if (server->decoration_manager) {
        platform_window->decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(
            server->decoration_manager,
            platform_window->xdg_toplevel
        );

        if (platform_window->decoration) {
            wl_listener_add(platform_window->decoration, &_zxdg_toplevel_decoration_listener, w);
            wl_window_decorations_set(platform_window, true);
        }
    }

    platform_window->state_requested = WINDOW_PLATFORM_STATE_DECORATED;
    // Same as windows: logical_width/height is the requested client size
    w->state_current.client_width = (uint16) oms_max((int32) w->state_current.logical_width, 1);
    w->state_current.client_height = (uint16) oms_max((int32) w->state_current.logical_height, 1);

    // The initial commit (without buffer) requests the first configure
    wl_surface_commit(platform_window->wl_surface);

    for (int32 i = 0; i < WAYLAND_CONFIGURE_ROUNDTRIPS && !(platform_window->state & WINDOW_PLATFORM_STATE_CONFIGURED); ++i) {
        if (pWlDisplayRoundtrip(server->wl_display) < 0) {
            break;
        }
    }

    return true;
}

/**
 * Creates the window (not visible until window_open)
 *
 * @param Window*   window  Window (Window::platform_window must point to a WindowPlatform)
 * @param void*     proc    Event procedure (WindowEventProc), called by window_events_process()
 *
 * @return void
 */
void window_create(Window* const __restrict window, void* const __restrict proc) NO_EXCEPT
{
    ASSERT_TRUE(proc);

    WindowPlatform* const platform_window = window_platform(window);
    platform_window->proc = (WindowEventProc) proc;
    platform_window->display_server = NULL;
    platform_window->x11_window = 0;
    platform_window->x11_ic = NULL;
    platform_window->wl_surface = NULL;
    platform_window->xdg_surface = NULL;
    platform_window->xdg_toplevel = NULL;
    platform_window->decoration = NULL;
    platform_window->confined_pointer = NULL;
    platform_window->wl_output = NULL;
    platform_window->scale = 1;
    platform_window->state = 0;
    platform_window->state_requested = 0;
    platform_window->close_requested.store(0);
    platform_window->mouse_x = 0;
    platform_window->mouse_y = 0;
    platform_window->mouse_rest_x = 0;
    platform_window->mouse_rest_y = 0;
    platform_window->mouse_warp_pending = false;
    platform_window->input_event_count = 0;
    platform_window->input_events = NULL;

    if (!display_server_connect()) {
        return;
    }

    const bool success = _display_server->type == DISPLAY_SERVER_TYPE_X11
        ? x11_window_create(window)
        : wl_window_create(window);

    if (!success) {
        LOG_1("[ERROR] Couldn't create the window");
        display_server_disconnect();

        return;
    }

    platform_window->display_server = _display_server;
    platform_window->input_events = (WindowInputEvent *) platform_alloc_aligned(sizeof(WindowInputEvent) * WINDOW_INPUT_EVENT_MAX);

    window_resolution_update(window);

    if (window->state_flag & WINDOW_STATE_FLAG_FULLSCREEN) {
        window_state_backup(window);
        window_fullscreen_apply(window);
        window->state_flag |= WINDOW_STATE_FLAG_FULLSCREEN;
        window_resolution_update(window);
    }
}

/**
 * Shows the window and asks the window manager for the focus
 *
 * X11: _NET_ACTIVE_WINDOW (the focus stealing prevention of the window manager may still deny it,
 *      the focus change is handled by the focus event once the user switches to the window)
 * Wayland: the window is mapped with the first buffer of the renderer, the compositor decides about the focus
 */
inline
void window_open(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);
    DisplayServer* const server = _display_server;

    if (server->type == DISPLAY_SERVER_TYPE_X11) {
        platform_window->state &= ~WINDOW_PLATFORM_STATE_HIDDEN;
        pXMapRaised(server->x11_display, platform_window->x11_window);

        X11Event event = {};
        event.xclient.type = X11_CLIENT_MESSAGE;
        event.xclient.window = platform_window->x11_window;
        event.xclient.message_type = server->atom_net_active_window;
        event.xclient.format = 32;
        event.xclient.data.l[0] = 1; // Source = application
        event.xclient.data.l[1] = (long) X11_CURRENT_TIME;

        pXSendEvent(
            server->x11_display, server->x11_root, 0,
            X11_SUBSTRUCTURE_NOTIFY_MASK | X11_SUBSTRUCTURE_REDIRECT_MASK,
            &event
        );

        pXFlush(server->x11_display);
    } else if (server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        wl_surface_commit(platform_window->wl_surface);
        pWlDisplayFlush(server->wl_display);
    }

    window->state_changes |= WINDOW_STATE_CHANGE_FOCUS;
}

/**
 * Hides the window
 *
 * Wayland: a window can only be unmapped by destroying its role -> minimized instead
 */
inline
void window_hide(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        platform_window->state |= WINDOW_PLATFORM_STATE_HIDDEN;
        pXUnmapWindow(_display_server->x11_display, platform_window->x11_window);
        pXFlush(_display_server->x11_display);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        window_minimize(window);
    }
}

/**
 * Asks the window to close (same as the close button of the window)
 * Can be called from any thread, the application handles the close in its event procedure (WINDOW_EVENT_CLOSE)
 */
inline
void window_close_request(const Window* const window) NO_EXCEPT
{
    window_platform(window)->close_requested.store(1);
}

inline
void window_close(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);
    if (!window_is_created(window)) {
        return;
    }

    window_mouse_unclip(window);

    platform_window->input_event_count = 0;
    if (platform_window->input_events) {
        platform_aligned_free((void **) &platform_window->input_events);
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        if (platform_window->x11_ic) {
            pXDestroyIC(platform_window->x11_ic);
            platform_window->x11_ic = NULL;
        }

        // The clipboard text belongs to the window
        if (_display_server->x11_input_window == platform_window->x11_window) {
            _display_server->x11_input_window = 0;
            _display_server->clipboard_owned = false;
        }

        pXDestroyWindow(_display_server->x11_display, platform_window->x11_window);
        pXFlush(_display_server->x11_display);
        platform_window->x11_window = 0;
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        wl_window_mouse_clip_update(window);

        if (_display_server->wl_pointer_window == platform_window) {
            _display_server->wl_pointer_window = NULL;
        }

        if (_display_server->wl_keyboard_window == platform_window) {
            _display_server->wl_keyboard_window = NULL;
        }

        if (platform_window->decoration) {
            zxdg_toplevel_decoration_v1_destroy(platform_window->decoration);
            platform_window->decoration = NULL;
        }

        // Hidden window: the callback never arrived (the renderer is already stopped)
        if (_display_server->wl_frame_callback) {
            pWlProxyDestroy(_display_server->wl_frame_callback);
            _display_server->wl_frame_callback = NULL;
        }

        xdg_toplevel_destroy(platform_window->xdg_toplevel);
        xdg_surface_destroy(platform_window->xdg_surface);
        wl_surface_destroy(platform_window->wl_surface);
        pWlDisplayFlush(_display_server->wl_display);

        platform_window->xdg_toplevel = NULL;
        platform_window->xdg_surface = NULL;
        platform_window->wl_surface = NULL;
        platform_window->wl_output = NULL;
    }

    platform_window->state = 0;
    platform_window->display_server = NULL;

    display_server_disconnect();
}

/**
 * Handles the pending events of the window without blocking (same purpose as the message loop on windows)
 *
 * The events are sent to the event procedure of the window, call it once per frame on the window thread
 *
 * @param Window* window Window
 *
 * @return void
 */
void window_events_process(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);
    if (!window_is_created(window)) {
        return;
    }

    if (platform_window->close_requested.exchange(0)) {
        window_event_send(window, WINDOW_EVENT_CLOSE);
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        X11Event event;
        while (pXCheckIfEvent(
                _display_server->x11_display, &event,
                x11_window_event_predicate, (char *) (uintptr_t) platform_window->x11_window
            )
        ) {
            x11_window_event_handle(window, &event);
        }
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        // The listeners send the events (also of other windows, every listener knows its window)
        display_server_wayland_dispatch();

        // Requests of the libraries (cursor, clipboard) + key repeat
        wl_window_mouse_clip_update(window);
        wl_input_update(_display_server, platform_window);
        pWlDisplayFlush(_display_server->wl_display);
    }
}

/**
 * X11: the server provides the content of the window
 *
 * Parts of the window outside of the screen are black.
 * Without a compositing window manager other windows in front of it are part of the image.
 *
 * @param const Window* w       Window
 * @param Image*        image   See window_screenshot()
 *
 * @return bool false if the window couldn't be captured
 */
static inline
bool x11_window_screenshot(const Window* const __restrict w, Image* const __restrict image) NO_EXCEPT
{
    void* const display = _display_server->x11_display;
    const X11Window window = window_platform(w)->x11_window;

    // The window may already have another size than the image (resize event not handled yet)
    X11Window root;
    X11Window child;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    unsigned int border;
    unsigned int depth;
    if (!pXGetGeometry(display, window, &root, &x, &y, &width, &height, &border, &depth)
        || !pXTranslateCoordinates(display, window, root, 0, 0, &x, &y, &child)
    ) {
        return false;
    }

    // XGetImage() fails if a part of the area is outside of the screen
    const int32 left = oms_max(-x, 0);
    const int32 top = oms_max(-y, 0);
    const int32 right = oms_min(
        oms_min((int32) width, (int32) image->width),
        pXDisplayWidth(display, _display_server->x11_screen) - x
    );
    const int32 bottom = oms_min(
        oms_min((int32) height, (int32) image->height),
        pXDisplayHeight(display, _display_server->x11_screen) - y
    );
    if (left >= right || top >= bottom) {
        return false;
    }

    // NULL if the window isn't visible (e.g. minimized)
    X11Image* const capture = pXGetImage(
        display, window,
        left, top, (uint32) (right - left), (uint32) (bottom - top),
        X11_ALL_PLANES, X11_Z_PIXMAP
    );
    if (!capture) {
        return false;
    }

    // 8 bit per channel (bgrx), e.g. no 30 bit displays
    const bool is_supported = capture->bits_per_pixel == 32
        && (capture->depth == 24 || capture->depth == 32)
        && capture->byte_order == X11_LSB_FIRST;

    if (is_supported) {
        const size_t row_size = (size_t) image->width * 4;
        memset(image->pixels, 0, row_size * image->height);

        for (int32 row = 0; row < bottom - top; ++row) {
            memcpy(
                image->pixels + row_size * (top + row) + (size_t) left * 4,
                capture->data + (size_t) capture->bytes_per_line * row,
                (size_t) (right - left) * 4
            );
        }

        image->image_settings = IMAGE_SETTING_PIXEL_BGR | 4;
    }

    // Same as XDestroyImage() (a macro)
    pXFree(capture->data);
    pXFree(capture);

    return is_supported;
}

/**
 * Copies the content of the window that is currently shown (client area, without the cursor) into image->pixels
 *
 * Works with every gpu api. Must be called by the thread of the window.
 * Wayland: not possible -> the renderer copies its next frame (FrameCapture.h), it must run on another thread.
 *
 * @param const Window* w       Window
 * @param Image*        image   Size of the client area + pixel memory (width * height * 4 bytes),
 *                              output: pixels + image_settings
 *
 * @return bool false if the window couldn't be captured
 */
inline
bool window_screenshot(const Window* const __restrict w, Image* const __restrict image) NO_EXCEPT
{
    switch (_display_server->type) {
        case DISPLAY_SERVER_TYPE_X11:
            return x11_window_screenshot(w, image);
        case DISPLAY_SERVER_TYPE_WAYLAND:
            return frame_capture_request(&w->frame_capture, image);
        default:
            return false;
    }
}

#endif
