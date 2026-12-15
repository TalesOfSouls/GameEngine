/**
 * Connection to the display server (X11 or Wayland), shared by the windows and the monitor functions
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_DISPLAY_SERVER_H
#define COMS_PLATFORM_LINUX_DISPLAY_SERVER_H

#include "../../stdlib/Stdlib.h"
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

    // X11 or wayland are choosen at runtime
    // Because of that we need to define both in this struct

    // X11
    void* x11_display;
    int32 x11_screen;
    X11Window x11_root;
    bool xrandr;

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

    // Wayland
    void* wl_display;
    void* wl_registry;
    void* wl_compositor;
    uint32 wl_compositor_version;
    void* xdg_wm_base;
    void* decoration_manager;
    void* pointer_constraints;
    void* wl_seat;
    void* wl_pointer;

    int32 output_count;
    DisplayServerOutput outputs[DISPLAY_SERVER_MAX_OUTPUTS];

    DisplayServerSavedMode saved_modes[DISPLAY_SERVER_MAX_SAVED_MODES];
};

#endif
