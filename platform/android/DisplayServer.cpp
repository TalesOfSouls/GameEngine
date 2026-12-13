/**
 * Display "server" of the Android platform layer
 *
 * Same api as platform/linux/DisplayServer.cpp, which is used by platform/linux/SystemInfo.cpp.
 * Android has exactly one display for the application: the screen, its size = size of the native window.
 * The size is updated by the window (android_display_update), resolution changes aren't possible.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_DISPLAY_SERVER_C
#define COMS_PLATFORM_ANDROID_DISPLAY_SERVER_C

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"

#ifndef DISPLAY_SERVER_MAX_OUTPUTS
    #define DISPLAY_SERVER_MAX_OUTPUTS 1
#endif

enum DisplayServerType : byte {
    DISPLAY_SERVER_TYPE_NONE,
    DISPLAY_SERVER_TYPE_X11,
    DISPLAY_SERVER_TYPE_WAYLAND,
    DISPLAY_SERVER_TYPE_ANDROID,
};

struct DisplayServerOutput {
    char name[48];

    int32 x;
    int32 y;
    int32 width;
    int32 height;

    int32 hz;
    int32 scale;

    bool primary;
};

struct DisplayServer {
    DisplayServerType type;
    int32 ref_count;

    // Screen density (160 = mdpi)
    int32 density;

    int32 output_count;
    DisplayServerOutput outputs[DISPLAY_SERVER_MAX_OUTPUTS];
};

static DisplayServer _display_server = {};

/**
 * Updates the screen (called by the window on size changes)
 *
 * @param int32 width   Width in pixels
 * @param int32 height  Height in pixels
 * @param int32 hz      Refresh rate (0 = unknown -> 60)
 * @param int32 density Screen density (160 = mdpi)
 *
 * @return void
 */
static inline
void android_display_update(int32 width, int32 height, int32 hz, int32 density) NO_EXCEPT
{
    DisplayServerOutput* const output = &_display_server.outputs[0];
    memcpy(output->name, "android", sizeof("android"));
    output->x = 0;
    output->y = 0;
    output->width = width;
    output->height = height;
    output->hz = hz > 0 ? hz : 60;
    output->scale = 1;
    output->primary = true;

    _display_server.output_count = 1;
    _display_server.density = density;
}

static inline
void display_server_name_copy(char* const __restrict dst, int32 dst_size, const char* const __restrict src) NO_EXCEPT
{
    str_copy(dst, src, (int32) str_length(src, (size_t) (dst_size - 1)));
}

static inline
bool display_server_connect() NO_EXCEPT
{
    _display_server.type = DISPLAY_SERVER_TYPE_ANDROID;
    ++_display_server.ref_count;

    return true;
}

static inline
void display_server_disconnect() NO_EXCEPT
{
    if (_display_server.ref_count > 0) {
        --_display_server.ref_count;
    }
}

static inline
void display_server_outputs_update() NO_EXCEPT
{
}

static inline
const DisplayServerOutput* display_server_output_get(int32 index) NO_EXCEPT
{
    if (_display_server.output_count < 1 || index >= _display_server.output_count) {
        return NULL;
    }

    return &_display_server.outputs[index < 0 ? 0 : index];
}

static inline
const DisplayServerOutput* display_server_output_by_name(const char* const name) NO_EXCEPT
{
    PSEUDO_USE(name);

    return display_server_output_get(0);
}

static inline
const DisplayServerOutput* display_server_output_at(int32 x, int32 y) NO_EXCEPT
{
    PSEUDO_USE(x);
    PSEUDO_USE(y);

    return display_server_output_get(0);
}

static inline
bool display_server_higher_hz_available() NO_EXCEPT
{
    return false;
}

// Resolution changes aren't possible on Android (the fullscreen mode is always the native resolution)
static inline
bool display_server_x11_resolution_set(const char* const name, int32 width, int32 height) NO_EXCEPT
{
    PSEUDO_USE(name);
    PSEUDO_USE(width);
    PSEUDO_USE(height);

    return false;
}

static inline
void display_server_x11_resolution_restore(const char* const name) NO_EXCEPT
{
    PSEUDO_USE(name);
}

#endif
