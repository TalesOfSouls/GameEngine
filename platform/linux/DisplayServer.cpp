/**
 * Connection to the display server (X11 or Wayland), shared by the windows and the monitor functions
 *
 * We prefer Wayland if the compositor supports server side decorations (xdg-decoration, e.g. KDE, wlroots based).
 * E.g. GNOME doesn't support them and we don't draw our own, in that case we use X11 (also XWayland).
 * Without X11 we still use Wayland but then the windowed mode has no title bar/borders.
 *
 * The connection is reference counted, the windows and the monitor functions (SystemInfo) connect/disconnect.
 * The libraries are loaded at runtime -> no dependency on X11/Wayland (e.g. headless servers).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_DISPLAY_SERVER_C
#define COMS_PLATFORM_LINUX_DISPLAY_SERVER_C

#include <poll.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../utils/StringUtils.h"
#include "X11.h"
#include "Wayland.h"
#include "DisplayServer.h"
#include "input/WindowInput.h"

/**
 * Copies a name into a fixed size buffer (cut if too long)
 */
static inline
void display_server_name_copy(char* const __restrict dst, int32 dst_size, const char* const __restrict src) NO_EXCEPT
{
    str_copy(dst, src, (int32) str_length(src, (size_t) (dst_size - 1)));
}

// BEGIN: Wayland
static inline
DisplayServerOutput* display_server_wl_output_find(const void* const wl_output) NO_EXCEPT
{
    for (int32 i = 0; i < _display_server->output_count; ++i) {
        if (_display_server->outputs[i].wl_output == wl_output) {
            return &_display_server->outputs[i];
        }
    }

    return NULL;
}

static void wl_output_handle_geometry(void* data, void*, int32 x, int32 y, int32, int32, int32, const char*, const char*, int32) NO_EXCEPT
{
    DisplayServerOutput* const output = (DisplayServerOutput *) data;
    output->x = x;
    output->y = y;
}

static void wl_output_handle_mode(void* data, void*, uint32 flags, int32 width, int32 height, int32 refresh) NO_EXCEPT
{
    if (!(flags & WL_OUTPUT_MODE_CURRENT)) {
        return;
    }

    DisplayServerOutput* const output = (DisplayServerOutput *) data;
    output->width = width;
    output->height = height;

    // mHz
    output->hz = (refresh + 500) / 1000;
}

static void wl_output_handle_done(void*, void*) NO_EXCEPT
{
}

static void wl_output_handle_scale(void* data, void*, int32 factor) NO_EXCEPT
{
    ((DisplayServerOutput *) data)->scale = factor > 0 ? factor : 1;
}

static void wl_output_handle_name(void* data, void*, const char* name) NO_EXCEPT
{
    DisplayServerOutput* const output = (DisplayServerOutput *) data;
    display_server_name_copy(output->name, (int32) sizeof(output->name), name);
}

static void wl_output_handle_description(void*, void*, const char*) NO_EXCEPT
{
}

static const WlOutputListener _wl_output_listener = {
    wl_output_handle_geometry,
    wl_output_handle_mode,
    wl_output_handle_done,
    wl_output_handle_scale,
    wl_output_handle_name,
    wl_output_handle_description,
};

static void wl_buffer_handle_release(void* data, void*) NO_EXCEPT
{
    // DisplayServer::wl_buffer_used
    ((atomic<uint32> *) data)->store(0, memory_order_release);
}

static const WlBufferListener _wl_buffer_listener = {
    wl_buffer_handle_release,
};

static void wl_frame_handle_done(void* data, void* callback, uint32) NO_EXCEPT
{
    pWlProxyDestroy(callback);
    ((DisplayServer *) data)->wl_frame_callback = NULL;
}

static const WlCallbackListener _wl_frame_listener = {
    wl_frame_handle_done,
};

static void xdg_wm_base_handle_ping(void*, void* wm_base, uint32 serial) NO_EXCEPT
{
    // Without the answer the compositor considers the application as not responding
    xdg_wm_base_pong(wm_base, serial);
}

static const XdgWmBaseListener _xdg_wm_base_listener = {
    xdg_wm_base_handle_ping,
};

static void wl_registry_handle_global(void*, void* registry, uint32 name, const char* interface_name, uint32 version) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if (str_compare(interface_name, "wl_compositor") == 0) {
        server->wl_compositor_version = oms_min(version, (uint32) WL_COMPOSITOR_VERSION);
        server->wl_compositor = wl_registry_bind(registry, name, _wl_compositor_interface, server->wl_compositor_version);
    } else if (str_compare(interface_name, "xdg_wm_base") == 0) {
        server->xdg_wm_base = wl_registry_bind(registry, name, &_xdg_wm_base_interface, oms_min(version, (uint32) XDG_WM_BASE_VERSION));
        if (server->xdg_wm_base) {
            wl_listener_add(server->xdg_wm_base, &_xdg_wm_base_listener, NULL);
        }
    } else if (str_compare(interface_name, "zxdg_decoration_manager_v1") == 0) {
        server->decoration_manager = wl_registry_bind(registry, name, &_zxdg_decoration_manager_v1_interface, 1);
    } else if (str_compare(interface_name, "zwp_pointer_constraints_v1") == 0) {
        server->pointer_constraints = wl_registry_bind(registry, name, &_zwp_pointer_constraints_v1_interface, 1);
    } else if (str_compare(interface_name, "zwp_relative_pointer_manager_v1") == 0) {
        server->relative_pointer_manager = wl_registry_bind(registry, name, &_zwp_relative_pointer_manager_v1_interface, 1);
    } else if (str_compare(interface_name, "wp_cursor_shape_manager_v1") == 0) {
        server->cursor_shape_manager = wl_registry_bind(registry, name, &_wp_cursor_shape_manager_v1_interface, 1);
    } else if (str_compare(interface_name, "wl_data_device_manager") == 0) {
        server->wl_data_device_manager = wl_registry_bind(registry, name, _wl_data_device_manager_interface, WL_DATA_DEVICE_MANAGER_VERSION);
    } else if (str_compare(interface_name, "wl_shm") == 0) {
        server->wl_shm = wl_registry_bind(registry, name, _wl_shm_interface, WL_SHM_VERSION);
    } else if (str_compare(interface_name, "wl_seat") == 0 && !server->wl_seat) {
        // We only use the first seat
        server->wl_seat_version = oms_min(version, (uint32) WL_SEAT_VERSION);
        server->wl_seat = wl_registry_bind(registry, name, _wl_seat_interface, server->wl_seat_version);
        if (server->wl_seat) {
            wl_listener_add(server->wl_seat, &_wl_seat_listener, NULL);
        }
    } else if (str_compare(interface_name, "wl_output") == 0 && server->output_count < DISPLAY_SERVER_MAX_OUTPUTS) {
        DisplayServerOutput* const output = &server->outputs[server->output_count];
        memset(output, 0, sizeof(DisplayServerOutput));

        output->wl_output = wl_registry_bind(registry, name, _wl_output_interface, oms_min(version, (uint32) WL_OUTPUT_VERSION));
        if (!output->wl_output) {
            return;
        }

        output->wl_name = name;
        output->scale = 1;

        // Wayland has no primary monitor -> the first one
        output->primary = server->output_count == 0;

        // Replaced by the name event (wl_output version 4)
        sprintf_fast(output->name, sizeof(output->name), "wayland-%d", server->output_count);

        wl_listener_add(output->wl_output, &_wl_output_listener, output);
        ++server->output_count;
    }
}

static void wl_registry_handle_global_remove(void*, void*, uint32 name) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    for (int32 i = 0; i < server->output_count; ++i) {
        if (server->outputs[i].wl_name != name) {
            continue;
        }

        wl_proxy_release(server->outputs[i].wl_output);

        // WARNING: The listener data points to the output -> the outputs behind it must not move
        //          -> we keep the slot but mark it as removed (wl_output = NULL)
        server->outputs[i].wl_output = NULL;
        server->outputs[i].width = 0;
        server->outputs[i].height = 0;

        break;
    }
}

static const WlRegistryListener _wl_registry_listener = {
    wl_registry_handle_global,
    wl_registry_handle_global_remove,
};

static inline
void display_server_wayland_disconnect() NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    for (int32 i = 0; i < server->output_count; ++i) {
        if (server->outputs[i].wl_output) {
            wl_proxy_release(server->outputs[i].wl_output);
        }
    }

    server->output_count = 0;

    wl_input_shutdown(server);

    if (server->wl_seat) {
        wl_proxy_release(server->wl_seat);
    }

    if (server->wl_shm) {
        wl_proxy_release(server->wl_shm);
    }

    if (server->wl_data_device_manager) {
        wl_proxy_release(server->wl_data_device_manager);
    }

    if (server->cursor_shape_manager) {
        wl_global_destroy(server->cursor_shape_manager);
    }

    if (server->relative_pointer_manager) {
        wl_global_destroy(server->relative_pointer_manager);
    }

    if (server->pointer_constraints) {
        wl_global_destroy(server->pointer_constraints);
    }

    if (server->decoration_manager) {
        wl_global_destroy(server->decoration_manager);
    }

    if (server->xdg_wm_base) {
        wl_global_destroy(server->xdg_wm_base);
    }

    if (server->wl_compositor) {
        wl_proxy_release(server->wl_compositor);
    }

    if (server->wl_registry) {
        wl_proxy_release(server->wl_registry);
    }

    if (server->wl_frame_queue) {
        pWlEventQueueDestroy(server->wl_frame_queue);
        server->wl_frame_queue = NULL;
    }

    if (server->wl_display) {
        pWlDisplayDisconnect(server->wl_display);
    }

    server->wl_seat = NULL;
    server->wl_shm = NULL;
    server->wl_data_device_manager = NULL;
    server->cursor_shape_manager = NULL;
    server->relative_pointer_manager = NULL;
    server->wl_buffer_listener = NULL;
    server->wl_frame_listener = NULL;
    server->pointer_constraints = NULL;
    server->decoration_manager = NULL;
    server->xdg_wm_base = NULL;
    server->wl_compositor = NULL;
    server->wl_registry = NULL;
    server->wl_display = NULL;

    wayland_lib_unload();
}

static inline
bool display_server_wayland_connect() NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if (!wayland_lib_load()) {
        return false;
    }

    // NULL = $WAYLAND_DISPLAY (fails if no compositor runs, e.g. X11 session)
    server->wl_display = pWlDisplayConnect(NULL);
    if (!server->wl_display) {
        wayland_lib_unload();

        return false;
    }

    server->wl_registry = wl_display_get_registry(server->wl_display);
    if (!server->wl_registry) {
        display_server_wayland_disconnect();

        return false;
    }

    server->wl_buffer_listener = &_wl_buffer_listener;
    server->wl_frame_listener = &_wl_frame_listener;
    server->wl_frame_queue = pWlDisplayCreateQueue(server->wl_display);
    wl_input_init(server);
    wl_listener_add(server->wl_registry, &_wl_registry_listener, NULL);

    // The first roundtrip gets the globals, the second one the events of the bound globals (outputs, seat)
    pWlDisplayRoundtrip(server->wl_display);
    pWlDisplayRoundtrip(server->wl_display);

    if (!server->wl_compositor || !server->xdg_wm_base) {
        LOG_1("[WARNING] Wayland: The compositor doesn't support xdg-shell");
        display_server_wayland_disconnect();

        return false;
    }

    wl_input_objects_update(server);

    server->libs[0] = _wayland_lib;
    server->libs[1] = _xkb_lib;
    server->libs[2] = _wayland_cursor_lib;
    server->type = DISPLAY_SERVER_TYPE_WAYLAND;

    return true;
}

/**
 * Reads + dispatches the pending events without blocking
 */
static inline
void display_server_wayland_dispatch() NO_EXCEPT
{
    void* const display = _display_server->wl_display;

    // Events that were already read (e.g. by a roundtrip) must be dispatched before we can read
    while (pWlDisplayPrepareRead(display) != 0) {
        pWlDisplayDispatchPending(display);
    }

    pWlDisplayFlush(display);

    pollfd fd = {};
    fd.fd = pWlDisplayGetFd(display);
    fd.events = POLLIN;

    if (poll(&fd, 1, 0) > 0) {
        pWlDisplayReadEvents(display);
    } else {
        pWlDisplayCancelRead(display);
    }

    pWlDisplayDispatchPending(display);
}
// END: Wayland

// BEGIN: X11
static int x11_error_handler(void*, X11ErrorEvent* event) NO_EXCEPT
{
    // E.g. BadMatch/BadWindow if the window manager destroyed/changed something in the meantime
    // The default handler would terminate the application
    _display_server->x11_error_code.store(event->error_code);

    return 0;
}

static inline
void display_server_x11_outputs_update() NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    server->output_count = 0;

    if (server->xrandr) {
        X11RRScreenResources* const resources = pXRRGetScreenResourcesCurrent(server->x11_display, server->x11_root);
        if (resources) {
            const X11RROutput primary = pXRRGetOutputPrimary(server->x11_display, server->x11_root);

            for (int32 i = 0; i < resources->noutput && server->output_count < DISPLAY_SERVER_MAX_OUTPUTS; ++i) {
                X11RROutputInfo* const output_info = pXRRGetOutputInfo(server->x11_display, resources, resources->outputs[i]);
                if (!output_info) {
                    continue;
                }

                // Only monitors that are part of the desktop (connected + active crtc)
                if (output_info->connection != X11_RR_CONNECTED || !output_info->crtc) {
                    pXRRFreeOutputInfo(output_info);
                    continue;
                }

                X11RRCrtcInfo* const crtc = pXRRGetCrtcInfo(server->x11_display, resources, output_info->crtc);
                if (!crtc) {
                    pXRRFreeOutputInfo(output_info);
                    continue;
                }

                DisplayServerOutput* const output = &server->outputs[server->output_count];
                memset(output, 0, sizeof(DisplayServerOutput));

                str_copy(output->name, output_info->name, oms_min(output_info->name_length, (int32) sizeof(output->name) - 1));
                output->x = crtc->x;
                output->y = crtc->y;
                output->width = (int32) crtc->width;
                output->height = (int32) crtc->height;
                output->scale = 1;
                output->primary = resources->outputs[i] == primary;

                for (int32 j = 0; j < resources->nmode; ++j) {
                    const X11RRModeInfo* const mode = &resources->modes[j];
                    if (mode->id != crtc->mode || !mode->h_total || !mode->v_total) {
                        continue;
                    }

                    f64 hz = (f64) mode->dot_clock / ((f64) mode->h_total * (f64) mode->v_total);
                    if (mode->mode_flags & X11_RR_INTERLACE) {
                        hz *= 2.0;
                    }

                    if (mode->mode_flags & X11_RR_DOUBLE_SCAN) {
                        hz *= 0.5;
                    }

                    output->hz = (int32) (hz + 0.5);

                    break;
                }

                ++server->output_count;

                pXRRFreeCrtcInfo(crtc);
                pXRRFreeOutputInfo(output_info);
            }

            pXRRFreeScreenResources(resources);
        }
    }

    // No RandR (or no active output): the whole screen is one monitor
    if (!server->output_count) {
        DisplayServerOutput* const output = &server->outputs[0];
        memset(output, 0, sizeof(DisplayServerOutput));

        display_server_name_copy(output->name, (int32) sizeof(output->name), "default");
        output->width = pXDisplayWidth(server->x11_display, server->x11_screen);
        output->height = pXDisplayHeight(server->x11_display, server->x11_screen);
        output->scale = 1;
        output->primary = true;

        server->output_count = 1;
    }
}

static inline
void display_server_x11_disconnect() NO_EXCEPT
{
    if (_display_server->x11_display) {
        // Also closes the input method + cursor
        pXCloseDisplay(_display_server->x11_display);
        _display_server->x11_display = NULL;
        _display_server->x11_im = NULL;
        _display_server->x11_cursor_hidden = 0;
        _display_server->x11_input_window = 0;
    }

    _display_server->output_count = 0;

    x11_lib_unload();
}

static inline
bool display_server_x11_connect() NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if (!x11_lib_load()) {
        return false;
    }

    // NULL = $DISPLAY
    server->x11_display = pXOpenDisplay(NULL);
    if (!server->x11_display) {
        x11_lib_unload();

        return false;
    }

    pXSetErrorHandler(x11_error_handler);

    server->x11_screen = pXDefaultScreen(server->x11_display);
    server->x11_root = pXRootWindow(server->x11_display, server->x11_screen);

    server->atom_wm_protocols = pXInternAtom(server->x11_display, "WM_PROTOCOLS", 0);
    server->atom_wm_delete_window = pXInternAtom(server->x11_display, "WM_DELETE_WINDOW", 0);
    server->atom_utf8_string = pXInternAtom(server->x11_display, "UTF8_STRING", 0);
    server->atom_net_wm_name = pXInternAtom(server->x11_display, "_NET_WM_NAME", 0);
    server->atom_net_wm_state = pXInternAtom(server->x11_display, "_NET_WM_STATE", 0);
    server->atom_net_wm_state_fullscreen = pXInternAtom(server->x11_display, "_NET_WM_STATE_FULLSCREEN", 0);
    server->atom_net_wm_state_maximized_vert = pXInternAtom(server->x11_display, "_NET_WM_STATE_MAXIMIZED_VERT", 0);
    server->atom_net_wm_state_maximized_horz = pXInternAtom(server->x11_display, "_NET_WM_STATE_MAXIMIZED_HORZ", 0);
    server->atom_net_wm_state_hidden = pXInternAtom(server->x11_display, "_NET_WM_STATE_HIDDEN", 0);
    server->atom_net_active_window = pXInternAtom(server->x11_display, "_NET_ACTIVE_WINDOW", 0);
    server->atom_net_frame_extents = pXInternAtom(server->x11_display, "_NET_FRAME_EXTENTS", 0);
    server->atom_motif_wm_hints = pXInternAtom(server->x11_display, "_MOTIF_WM_HINTS", 0);
    server->atom_clipboard = pXInternAtom(server->x11_display, "CLIPBOARD", 0);
    server->atom_clipboard_data = pXInternAtom(server->x11_display, "OMS_CLIPBOARD", 0);
    server->atom_targets = pXInternAtom(server->x11_display, "TARGETS", 0);
    server->atom_text_utf8 = pXInternAtom(server->x11_display, "text/plain;charset=utf-8", 0);

    x11_input_method_open(server);

    int32 event_base = 0;
    int32 error_base = 0;
    server->xrandr = pXRRQueryExtension && pXRRQueryExtension(server->x11_display, &event_base, &error_base);

    display_server_x11_outputs_update();

    server->libs[0] = _x11_lib;
    server->libs[1] = _xrandr_lib;
    server->libs[2] = _xext_lib;
    server->type = DISPLAY_SERVER_TYPE_X11;

    return true;
}

/**
 * Finds the original mode of a monitor (resolution changed by us)
 */
static inline
DisplayServerSavedMode* display_server_saved_mode(const char* const name) NO_EXCEPT
{
    for (int32 i = 0; i < DISPLAY_SERVER_MAX_SAVED_MODES; ++i) {
        if (_display_server->saved_modes[i].name[0] && str_compare(_display_server->saved_modes[i].name, name) == 0) {
            return &_display_server->saved_modes[i];
        }
    }

    return NULL;
}

static inline
bool display_server_x11_resolution_set(const char* const name, int32 width, int32 height) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (!server->xrandr) {
        return false;
    }

    X11RRScreenResources* const resources = pXRRGetScreenResourcesCurrent(server->x11_display, server->x11_root);
    if (!resources) {
        return false;
    }

    bool success = false;
    for (int32 i = 0; i < resources->noutput && !success; ++i) {
        X11RROutputInfo* const output_info = pXRRGetOutputInfo(server->x11_display, resources, resources->outputs[i]);
        if (!output_info) {
            continue;
        }

        if (!output_info->crtc
            || output_info->name_length != (int32) str_length(name)
            || str_compare(output_info->name, name, (size_t) output_info->name_length) != 0
        ) {
            pXRRFreeOutputInfo(output_info);
            continue;
        }

        X11RRCrtcInfo* const crtc = pXRRGetCrtcInfo(server->x11_display, resources, output_info->crtc);
        if (!crtc) {
            pXRRFreeOutputInfo(output_info);
            break;
        }

        // Mode of the output with the resolution, the highest refresh rate wins
        X11RRMode mode_id = 0;
        f64 mode_hz = 0.0;
        for (int32 j = 0; j < output_info->nmode; ++j) {
            for (int32 k = 0; k < resources->nmode; ++k) {
                const X11RRModeInfo* const mode = &resources->modes[k];
                if (mode->id != output_info->modes[j]
                    || (int32) mode->width != width || (int32) mode->height != height
                    || !mode->h_total || !mode->v_total
                ) {
                    continue;
                }

                const f64 hz = (f64) mode->dot_clock / ((f64) mode->h_total * (f64) mode->v_total);
                if (hz > mode_hz) {
                    mode_id = mode->id;
                    mode_hz = hz;
                }
            }
        }

        // The screen (= all monitors) is not resized -> the new mode must fit into it
        const bool fits = crtc->x + width <= pXDisplayWidth(server->x11_display, server->x11_screen)
            && crtc->y + height <= pXDisplayHeight(server->x11_display, server->x11_screen);

        if (mode_id && fits) {
            // Only the first change is saved (that is the desktop resolution)
            if (!display_server_saved_mode(name)) {
                for (int32 j = 0; j < DISPLAY_SERVER_MAX_SAVED_MODES; ++j) {
                    DisplayServerSavedMode* const saved = &server->saved_modes[j];
                    if (saved->name[0]) {
                        continue;
                    }

                    display_server_name_copy(saved->name, (int32) sizeof(saved->name), name);
                    saved->crtc = output_info->crtc;
                    saved->mode = crtc->mode;
                    saved->x = crtc->x;
                    saved->y = crtc->y;
                    saved->rotation = crtc->rotation;
                    saved->output_count = oms_min(crtc->noutput, (int32) ARRAY_COUNT(saved->outputs));
                    memcpy(saved->outputs, crtc->outputs, sizeof(X11RROutput) * saved->output_count);

                    break;
                }
            }

            success = mode_id == crtc->mode
                || pXRRSetCrtcConfig(
                    server->x11_display, resources, output_info->crtc, X11_CURRENT_TIME,
                    crtc->x, crtc->y, mode_id, crtc->rotation, crtc->outputs, crtc->noutput
                ) == X11_RR_SET_CONFIG_SUCCESS;
        }

        pXRRFreeCrtcInfo(crtc);
        pXRRFreeOutputInfo(output_info);

        break;
    }

    pXRRFreeScreenResources(resources);
    pXSync(server->x11_display, 0);

    if (success) {
        display_server_x11_outputs_update();
    }

    return success;
}

static inline
void display_server_x11_resolution_restore(const char* const name) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    DisplayServerSavedMode* const saved = display_server_saved_mode(name);
    if (!saved || !server->xrandr) {
        return;
    }

    X11RRScreenResources* const resources = pXRRGetScreenResourcesCurrent(server->x11_display, server->x11_root);
    if (resources) {
        pXRRSetCrtcConfig(
            server->x11_display, resources, saved->crtc, X11_CURRENT_TIME,
            saved->x, saved->y, saved->mode, saved->rotation, saved->outputs, saved->output_count
        );

        pXRRFreeScreenResources(resources);
        pXSync(server->x11_display, 0);
    }

    saved->name[0] = '\0';

    display_server_x11_outputs_update();
}

/**
 * Dpi of the X11 desktop (Xft.dpi of the X resources, set by the desktop environment for the scaling)
 */
static inline
uint32 display_server_x11_dpi() NO_EXCEPT
{
    const char* const resources = pXResourceManagerString(_display_server->x11_display);
    if (!resources) {
        return 96;
    }

    const char* dpi = str_find(resources, "Xft.dpi:");
    if (!dpi) {
        return 96;
    }

    dpi += sizeof("Xft.dpi:") - 1;
    while (*dpi == ' ' || *dpi == '\t') {
        ++dpi;
    }

    const f32 value = str_to_float(dpi);

    return value >= 48.0f && value <= 960.0f ? (uint32) (value + 0.5f) : 96;
}
// END: X11

/**
 * Connects to the display server (reference counted)
 *
 * @return bool True if a display server is available
 */
bool display_server_connect() NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (server->ref_count > 0) {
        ++server->ref_count;

        return true;
    }

    bool success = display_server_wayland_connect();
    if (success && !server->decoration_manager) {
        // No server side decorations (e.g. GNOME), we don't draw our own -> XWayland if available
        display_server_wayland_disconnect();

        if (display_server_x11_connect()) {
            LOG_1("[INFO] Wayland without server side decorations, using X11");
        } else {
            // No XWayland: Wayland without decorations is still better than no window
            success = display_server_wayland_connect();
        }
    } else if (!success) {
        success = display_server_x11_connect();
    }

    if (!success) {
        LOG_1("[WARNING] No display server available (X11/Wayland)");
        server->type = DISPLAY_SERVER_TYPE_NONE;

        return false;
    }

    server->ref_count = 1;

    return true;
}

void display_server_disconnect() NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (server->ref_count > 1) {
        --server->ref_count;

        return;
    }

    if (server->ref_count == 0) {
        return;
    }

    if (server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        display_server_wayland_disconnect();
    } else if (server->type == DISPLAY_SERVER_TYPE_X11) {
        // The changed resolutions survive the connection on X11 (unlike windows) -> restore them
        for (int32 i = 0; i < DISPLAY_SERVER_MAX_SAVED_MODES; ++i) {
            if (server->saved_modes[i].name[0]) {
                display_server_x11_resolution_restore(server->saved_modes[i].name);
            }
        }

        display_server_x11_disconnect();
    }

    server->type = DISPLAY_SERVER_TYPE_NONE;
    server->ref_count = 0;
    server->clipboard_owned = false;
    server->clipboard_publish = false;
}

/**
 * Uses the connection of another module of the application (e.g. the connection of the executable in a library)
 *
 * Must be called by every library before it uses a window (again after a hot reload), doesn't change the ref_count.
 *
 * @param DisplayServer* server Connection (WindowPlatform::display_server), NULL = no window
 *
 * @return bool True if the connection can be used
 */
static inline
bool display_server_bind(DisplayServer* const server) NO_EXCEPT
{
    if (!server) {
        return false;
    }

    if (server == _display_server) {
        return true;
    }

    // This module has its own connection (e.g. it asked for the monitors before) -> would never be closed
    ASSERT_TRUE(!_display_server_memory.ref_count);

    bool success = false;
    if (server->type == DISPLAY_SERVER_TYPE_X11) {
        success = x11_lib_bind(server->libs[0], server->libs[1], server->libs[2]);
    } else if (server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        success = wayland_lib_bind(server->libs[0], server->libs[1], server->libs[2]);
    }

    if (success) {
        _display_server = server;
    }

    return success;
}

/**
 * Updates the monitor list (X11: queried, Wayland: updated by the output events)
 */
static inline
void display_server_outputs_update() NO_EXCEPT
{
    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        display_server_x11_outputs_update();
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        pWlDisplayRoundtrip(_display_server->wl_display);
    }
}

/**
 * Monitor by index
 *
 * @param int32 index Index (same order as display_info_get, removed wayland outputs are skipped), -1 = primary
 *
 * @return const DisplayServerOutput* NULL if it doesn't exist
 */
static inline
const DisplayServerOutput* display_server_output_get(int32 index) NO_EXCEPT
{
    int32 i = 0;
    for (int32 j = 0; j < _display_server->output_count; ++j) {
        const DisplayServerOutput* const output = &_display_server->outputs[j];
        if (output->width <= 0 || output->height <= 0) {
            // Removed wayland output (or no mode yet)
            continue;
        }

        if (index < 0 ? output->primary : i == index) {
            return output;
        }

        ++i;
    }

    // The primary wayland output may be removed -> the first one
    return index < 0 && i > 0 ? display_server_output_get(0) : NULL;
}

static inline
const DisplayServerOutput* display_server_output_by_name(const char* const name) NO_EXCEPT
{
    for (int32 i = 0; i < _display_server->output_count; ++i) {
        const DisplayServerOutput* const output = &_display_server->outputs[i];
        if (output->width > 0 && output->height > 0 && str_compare(output->name, name) == 0) {
            return output;
        }
    }

    return NULL;
}

/**
 * Monitor that contains a desktop position (primary monitor if none contains it)
 */
static inline
const DisplayServerOutput* display_server_output_at(int32 x, int32 y) NO_EXCEPT
{
    for (int32 i = 0; i < _display_server->output_count; ++i) {
        const DisplayServerOutput* const output = &_display_server->outputs[i];
        if (output->width > 0 && output->height > 0
            && x >= output->x && x < output->x + output->width
            && y >= output->y && y < output->y + output->height
        ) {
            return output;
        }
    }

    return display_server_output_get(-1);
}

/**
 * Checks if the primary monitor supports a higher refresh rate at the current resolution
 */
static inline
bool display_server_has_higher_hz() NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    // Wayland only reports the current mode (and clients can't change it)
    if (server->type != DISPLAY_SERVER_TYPE_X11 || !server->xrandr) {
        return false;
    }

    const DisplayServerOutput* const primary = display_server_output_get(-1);
    if (!primary || !primary->hz) {
        return false;
    }

    X11RRScreenResources* const resources = pXRRGetScreenResourcesCurrent(server->x11_display, server->x11_root);
    if (!resources) {
        return false;
    }

    bool higher = false;
    for (int32 i = 0; i < resources->noutput && !higher; ++i) {
        X11RROutputInfo* const output_info = pXRRGetOutputInfo(server->x11_display, resources, resources->outputs[i]);
        if (!output_info) {
            continue;
        }

        if (output_info->name_length == (int32) str_length(primary->name)
            && str_compare(output_info->name, primary->name, (size_t) output_info->name_length) == 0
        ) {
            // Higher refresh rates at a lower resolution don't count (e.g. 4k@60 vs 1080p@120)
            for (int32 j = 0; j < output_info->nmode && !higher; ++j) {
                for (int32 k = 0; k < resources->nmode; ++k) {
                    const X11RRModeInfo* const mode = &resources->modes[k];
                    if (mode->id != output_info->modes[j]
                        || (int32) mode->width != primary->width || (int32) mode->height != primary->height
                        || !mode->h_total || !mode->v_total
                    ) {
                        continue;
                    }

                    const f64 hz = (f64) mode->dot_clock / ((f64) mode->h_total * (f64) mode->v_total);
                    if ((int32) (hz + 0.5) > primary->hz) {
                        higher = true;

                        break;
                    }
                }
            }
        }

        pXRRFreeOutputInfo(output_info);
    }

    pXRRFreeScreenResources(resources);

    return higher;
}

#endif
