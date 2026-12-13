/**
 * Window of the Android platform layer
 *
 * Android has exactly one window per activity (ANativeWindow), it is created/destroyed by the framework
 * (APP_CMD_INIT_WINDOW / APP_CMD_TERM_WINDOW) and always covers the screen.
 * The window functions of win32/linux exist with the same signatures, most of them don't do anything.
 *
 * Input: The input events of the activity are converted into AndroidInputEvent by the application (window thread)
 * and stored in WindowPlatform::input_events. The input handling (platform/android/input/AndroidInput.h) converts
 * them into the Input states once per tick (same as the raw input buffer on windows).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_WINDOW_H
#define COMS_PLATFORM_ANDROID_WINDOW_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"

struct ANativeWindow;
struct ANativeActivity;

// Same events as the linux platform layer (WindowEventProc)
enum WindowEventType : byte {
    WINDOW_EVENT_NONE,
    WINDOW_EVENT_CLOSE,
    WINDOW_EVENT_FOCUS_IN,
    WINDOW_EVENT_FOCUS_OUT,

    // The client size changed (width/height = new client size)
    WINDOW_EVENT_SIZE,
    WINDOW_EVENT_POS,
    WINDOW_EVENT_MINIMIZE,
    WINDOW_EVENT_RESTORE,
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

enum WindowPlatformState : uint32 {
    // The native window exists (between APP_CMD_INIT_WINDOW and APP_CMD_TERM_WINDOW)
    WINDOW_PLATFORM_STATE_MAPPED = 1 << 0,
    WINDOW_PLATFORM_STATE_FOCUSED = 1 << 4,

    // The activity is in the background (APP_CMD_PAUSE ... APP_CMD_RESUME)
    WINDOW_PLATFORM_STATE_MINIMIZED = 1 << 3,
};

enum AndroidInputEventType : byte {
    ANDROID_INPUT_EVENT_NONE,

    // Touch (finger, stylus): one event per pointer (id + position)
    // A move of several pointers creates an event per pointer
    ANDROID_INPUT_EVENT_TOUCH_DOWN,
    ANDROID_INPUT_EVENT_TOUCH_MOVE,
    ANDROID_INPUT_EVENT_TOUCH_UP,

    // Mouse (also touchpads in mouse mode): position + buttons (AMOTION_EVENT_BUTTON_*)
    ANDROID_INPUT_EVENT_MOUSE_MOVE,
    ANDROID_INPUT_EVENT_MOUSE_BUTTON,

    // Mouse wheel (value = wheel delta in WHEEL_DELTA units of windows = 120 per notch)
    ANDROID_INPUT_EVENT_MOUSE_WHEEL,

    // Keyboard (hardware + soft keyboard)
    ANDROID_INPUT_EVENT_KEY_DOWN,
    ANDROID_INPUT_EVENT_KEY_UP,
};

struct AndroidInputEvent {
    // AndroidInputEventType
    byte type;

    // Touch: id of the pointer (finger) of this event, unique while the pointer is down
    byte pointer_id;

    // Keys: scan code + virtual key (windows set 1 scan codes + virtual keys, see input/KeyCodes.h)
    // Mouse buttons: AMOTION_EVENT_BUTTON_* (scan_code)
    uint16 scan_code;
    uint16 virtual_code;

    // Mouse wheel delta
    int16 value;

    // Position in pixels (touch: of the pointer, mouse: of the cursor)
    int16 x;
    int16 y;

    // Keys: unicode character (0 = no character)
    uint32 unicode;

    uint64 time;
};

// Events per tick, more are dropped (e.g. very long frames)
#define ANDROID_INPUT_EVENT_MAX 256

struct WindowPlatform {
    WindowEventProc proc;

    // android_app* of android_native_app_glue (void* -> no dependency on the glue header)
    void* app;

    ANativeActivity* activity;
    ANativeWindow* native_window;

    // Screen density (160 = mdpi)
    int32 density;

    // WindowPlatformState
    uint32 state;

    // Incremented every time the framework hands us a new native window (e.g. app was in the background)
    // The renderer recreates its surface/swapchain if it differs from the generation it was created for
    atomic<uint32> surface_generation;

    // Soft keyboard is requested (the input handling shows/hides it on changes)
    bool soft_keyboard;

    // window_close_request() can be called from any thread
    atomic<uint32> close_requested;

    // Input events since the last input handling (filled + consumed by the window thread)
    // ANDROID_INPUT_EVENT_MAX elements, owned by the window (window_create)
    int32 input_event_count;
    AndroidInputEvent* input_events;
};

#endif
