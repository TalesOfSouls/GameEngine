/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SYSTEM_WINDOW_H
#define COMS_SYSTEM_WINDOW_H

#include "../stdlib/Stdlib.h"
#if _WIN32
    #include "../platform/win32/Window.h"
#elif __ANDROID__
    #include "../platform/android/Window.h"
#elif __linux__
    #include "../platform/linux/Window.h"
#endif
#include "Display.h"
#include "FrameCapture.h"

struct WindowState {
    // The client usable content may have different dimensions than the window (size without borders etc.)
    uint16 client_width;
    uint16 client_height;

    // Logical dimension
    uint16 logical_width;
    uint16 logical_height;

    // Physical dimension (a monitor may have more pixels than used in software e.g. retina)
    // @question Do I even need this? It is currently not really used
    uint16 physical_width;
    uint16 physical_height;

    uint16 x;
    uint16 y;

    uint64 style;
};

enum WindowStateChanges : byte {
    WINDOW_STATE_CHANGE_NONE = 0,
    WINDOW_STATE_CHANGE_SIZE = 1 << 0,
    WINDOW_STATE_CHANGE_POS = 1 << 1,
    WINDOW_STATE_CHANGE_FOCUS = 1 << 2,
    WINDOW_STATE_CHANGE_FULLSCREEN = 1 << 3,
    WINDOW_STATE_CHANGE_ALL = (1 << 4) - 1,
};

enum WindowStateFlag : byte {
    WINDOW_STATE_FLAG_FOCUSED = 1 << 0,
    WINDOW_STATE_FLAG_FULLSCREEN = 1 << 1,
    WINDOW_STATE_FLAG_BORDERLESS = 1 << 2,
    WINDOW_STATE_FLAG_DIMENSIONLESS = 1 << 3,

    // Re-apply the focus state (cursor clip/visibility, input base position) even if the focus didn't change
    WINDOW_STATE_FLAG_FOCUS_RESYNC = 1 << 4,
};

struct Window {
    WindowState state_current;
    WindowState state_old;

    // WindowStateChanges
    byte state_changes;

    // WindowsStateFlag
    byte state_flag;

    byte dpi;

    // Display mode state (fullscreen resolution change)
    DisplayState display;

    const char* name;

    WindowPlatform* platform_window;
    void* gpu_api_context;

    // Request for a copy of the next frame, handled by the renderer
    // Synchronizes the threads itself -> also usable with a const window
    mutable FrameCapture frame_capture;
};

#endif