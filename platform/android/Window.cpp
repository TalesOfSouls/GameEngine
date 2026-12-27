/**
 * Window management for Android, same api as platform/win32/Window.cpp and platform/linux/Window.cpp
 *
 * Differences to windows/linux:
 *      - The window is owned by the framework (NativeActivity). window_create() only connects the Window with
 *        the activity (android_app of android_native_app_glue), the native window arrives with APP_CMD_INIT_WINDOW
 *      - The window always covers the screen: windowed/fullscreen/position changes don't do anything
 *      - The native window is destroyed while the app is in the background (APP_CMD_TERM_WINDOW) and a new one
 *        is created on resume -> the window is dimensionless in the meantime and WindowPlatform::surface_generation
 *        tells the renderer to recreate its surface
 *      - window_events_process() handles the activity commands + input events (ALooper), call it once per frame
 *        on the thread of android_main()
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_WINDOW_C
#define COMS_PLATFORM_ANDROID_WINDOW_C

#include "../../stdlib/Stdlib.h"
#include "../../system/Window.h"
#include "../../image/Image.h"
#include "../../log/Log.h"
#include "../../utils/StringUtils.h"
#include "../../utils/TimeUtils.h"
#include "Android.h"
#include "DisplayServer.cpp"
#include "Window.h"
#include "input/AndroidKeys.h"

#include <android/native_window.h>
#include <android/input.h>
#include <android/configuration.h>
#include <android_native_app_glue.h>

// Input events of the window (WindowPlatform::input_events), android has one window per activity
static AndroidInputEvent _android_input_events[ANDROID_INPUT_EVENT_MAX];

FORCE_INLINE
WindowPlatform* window_platform(const Window* const w) NO_EXCEPT
{
    return (WindowPlatform *) w->platform_window;
}

FORCE_INLINE
bool window_is_created(const Window* const w) NO_EXCEPT
{
    const WindowPlatform* const platform_window = window_platform(w);

    return platform_window && platform_window->app;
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

FORCE_INLINE
v2_uint16 monitor_dimensions_get() NO_EXCEPT
{
    v2_uint16 dim = {};

    const DisplayServerOutput* const output = display_server_output_get(-1);
    if (output) {
        dim.width = (uint16) output->width;
        dim.height = (uint16) output->height;
    }

    return dim;
}

/**
 * Dpi of the window (96 = 100%)
 *
 * Android densities: 160 = mdpi (1.0), 320 = xhdpi (2.0), 480 = xxhdpi (3.0)
 * Window::dpi is a byte -> max. 255 (= 265%)
 */
FORCE_INLINE
uint32 window_dpi_get(const Window* const w) NO_EXCEPT
{
    const int32 density = window_platform(w)->density;
    if (density <= 0) {
        return 96;
    }

    return (uint32) oms_clamp(density * 96 / 160, 96, 255);
}

FORCE_INLINE
void physical_resolution_update(Window* const w) NO_EXCEPT
{
    w->dpi = (byte) window_dpi_get(w);
    w->state_current.physical_width = w->state_current.client_width;
    w->state_current.physical_height = w->state_current.client_height;
}

bool monitor_dim_get(
    const Window* const w,
    v4_int32* const dimension
) NO_EXCEPT
{
    PSEUDO_USE(w);

    const DisplayServerOutput* const output = display_server_output_get(-1);
    if (!output) {
        return false;
    }

    dimension->x = 0;
    dimension->y = 0;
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

/**
 * Reads the size of the native window
 * Without native window (app in the background) the window is dimensionless
 */
inline
void window_resolution_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (!platform_window) {
        return;
    }

    int32 width = 0;
    int32 height = 0;
    if (platform_window->native_window) {
        width = ANativeWindow_getWidth(platform_window->native_window);
        height = ANativeWindow_getHeight(platform_window->native_window);
    }

    w->state_current.x = 0;
    w->state_current.y = 0;

    if (width > 0 && height > 0) {
        w->state_current.client_width = (uint16) width;
        w->state_current.client_height = (uint16) height;
        w->state_current.logical_width = (uint16) width;
        w->state_current.logical_height = (uint16) height;
    }

    physical_resolution_update(w);

    if (width <= 0 || height <= 0
        || !(platform_window->state & WINDOW_PLATFORM_STATE_MAPPED)
    ) {
        w->state_flag |= WINDOW_STATE_FLAG_DIMENSIONLESS;
    } else {
        w->state_flag &= ~WINDOW_STATE_FLAG_DIMENSIONLESS;
    }
}

// The window always covers the screen -> the display mode functions only update the state
static inline
void window_cover(Window* const w, v4_int32 rect) NO_EXCEPT
{
    PSEUDO_USE(rect);
    window_resolution_update(w);
}

static inline
void window_uncover(Window* const w) NO_EXCEPT
{
    window_resolution_update(w);
}

inline
void window_fullscreen_apply(Window* const w) NO_EXCEPT
{
    window_resolution_update(w);
}

FORCE_INLINE
void window_style_remove(Window* const w) NO_EXCEPT
{
    window_resolution_update(w);
}

FORCE_INLINE
void window_style_add(Window* const w) NO_EXCEPT
{
    window_resolution_update(w);
}

FORCE_INLINE
void window_state_backup(Window* const w) NO_EXCEPT
{
    memcpy(&w->state_old, &w->state_current, sizeof(w->state_current));
}

inline
void window_restore(Window* const w) NO_EXCEPT
{
    window_resolution_update(w);
}

// Touch screens have no cursor to confine
FORCE_INLINE
void window_mouse_clip(Window* const w) NO_EXCEPT
{
    PSEUDO_USE(w);
}

FORCE_INLINE
void window_mouse_clip_validate(Window* const w) NO_EXCEPT
{
    PSEUDO_USE(w);
}

FORCE_INLINE
void window_mouse_unclip(Window* const w) NO_EXCEPT
{
    PSEUDO_USE(w);
}

inline
void window_borderless_apply(Window* const w, v4_int32 rect) NO_EXCEPT
{
    PSEUDO_USE(rect);
    window_resolution_update(w);
}

inline
void window_windowed_apply(Window* const w, v4_int32 monitor, int32 width, int32 height) NO_EXCEPT
{
    PSEUDO_USE(monitor);
    PSEUDO_USE(width);
    PSEUDO_USE(height);
    window_resolution_update(w);
}

FORCE_INLINE
void window_unmaximize(Window* const w) NO_EXCEPT
{
    PSEUDO_USE(w);
}

// Moves the activity to the background (same as the home button)
inline
void window_minimize(Window* const w) NO_EXCEPT
{
    const WindowPlatform* const platform_window = window_platform(w);
    if (!platform_window->activity) {
        return;
    }

    JNIEnv* const env = android_jni_env(platform_window->activity);
    if (!env) {
        return;
    }

    jobject const activity = platform_window->activity->clazz;
    jclass const activity_class = env->GetObjectClass(activity);
    jmethodID const method = env->GetMethodID(activity_class, "moveTaskToBack", "(Z)Z");
    env->CallBooleanMethod(activity, method, JNI_TRUE);
    env->DeleteLocalRef(activity_class);
}

FORCE_INLINE
bool window_has_focus(const Window* const w) NO_EXCEPT
{
    return (window_platform(w)->state & WINDOW_PLATFORM_STATE_FOCUSED) != 0;
}

/**
 * Shows/hides the soft keyboard (only on changes)
 *
 * @param Window*   w       Window
 * @param bool      show    Show or hide
 *
 * @return void
 */
inline
void window_soft_keyboard(Window* const w, bool show) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(w);
    if (platform_window->soft_keyboard == show) {
        return;
    }

    platform_window->soft_keyboard = show;
    android_soft_keyboard(platform_window->activity, show);
}

// BEGIN: Activity events
/**
 * Stores an input event for the input handling (dropped if the buffer is full)
 */
static inline
AndroidInputEvent* android_input_event_add(WindowPlatform* const platform_window, AndroidInputEventType type) NO_EXCEPT
{
    if (!platform_window->input_events || platform_window->input_event_count >= ANDROID_INPUT_EVENT_MAX) {
        return NULL;
    }

    AndroidInputEvent* const event = &platform_window->input_events[platform_window->input_event_count++];
    memset(event, 0, sizeof(*event));
    event->type = type;
    event->time = time_mu();

    return event;
}

/**
 * Converts a motion event (touch, mouse, stylus)
 */
static inline
int32 android_motion_event_handle(WindowPlatform* const platform_window, const AInputEvent* const input_event) NO_EXCEPT
{
    const int32 action = AMotionEvent_getAction(input_event);
    const int32 action_type = action & AMOTION_EVENT_ACTION_MASK;
    const int32 pointer_count = (int32) AMotionEvent_getPointerCount(input_event);
    const int32 tool = AMotionEvent_getToolType(input_event, 0);
    const bool mouse = tool == AMOTION_EVENT_TOOL_TYPE_MOUSE
        || (AInputEvent_getSource(input_event) & AINPUT_SOURCE_MOUSE) == AINPUT_SOURCE_MOUSE;

    AndroidInputEventType type = ANDROID_INPUT_EVENT_NONE;

    if (mouse && tool == AMOTION_EVENT_TOOL_TYPE_MOUSE) {
        switch (action_type) {
            case AMOTION_EVENT_ACTION_HOVER_MOVE:
            case AMOTION_EVENT_ACTION_MOVE:
                type = ANDROID_INPUT_EVENT_MOUSE_MOVE;
                break;
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_BUTTON_PRESS:
            case AMOTION_EVENT_ACTION_BUTTON_RELEASE:
                type = ANDROID_INPUT_EVENT_MOUSE_BUTTON;
                break;
            case AMOTION_EVENT_ACTION_SCROLL:
                type = ANDROID_INPUT_EVENT_MOUSE_WHEEL;
                break;
            default:
                return 0;
        }
    } else {
        switch (action_type) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                type = ANDROID_INPUT_EVENT_TOUCH_DOWN;
                break;
            case AMOTION_EVENT_ACTION_MOVE:
                type = ANDROID_INPUT_EVENT_TOUCH_MOVE;
                break;
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP:
            case AMOTION_EVENT_ACTION_CANCEL:
                type = ANDROID_INPUT_EVENT_TOUCH_UP;
                break;
            case AMOTION_EVENT_ACTION_SCROLL:
                type = ANDROID_INPUT_EVENT_MOUSE_WHEEL;
                break;
            default:
                return 0;
        }
    }

    if (type == ANDROID_INPUT_EVENT_TOUCH_DOWN
        || type == ANDROID_INPUT_EVENT_TOUCH_MOVE
        || type == ANDROID_INPUT_EVENT_TOUCH_UP
    ) {
        // One event per pointer:
        //      down/up: the pointer of the action (cancel = all pointers go up)
        //      move: all pointers (the event contains the positions of all pointers that are down)
        const int32 action_index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        const bool all = type == ANDROID_INPUT_EVENT_TOUCH_MOVE || action_type == AMOTION_EVENT_ACTION_CANCEL;

        for (int32 i = 0; i < pointer_count; ++i) {
            if (!all && i != action_index) {
                continue;
            }

            AndroidInputEvent* const event = android_input_event_add(platform_window, type);
            if (!event) {
                return 1;
            }

            event->pointer_id = (byte) AMotionEvent_getPointerId(input_event, (size_t) i);
            event->x = (int16) AMotionEvent_getX(input_event, (size_t) i);
            event->y = (int16) AMotionEvent_getY(input_event, (size_t) i);
        }

        return 1;
    }

    AndroidInputEvent* const event = android_input_event_add(platform_window, type);
    if (!event) {
        return 1;
    }

    event->x = (int16) AMotionEvent_getX(input_event, 0);
    event->y = (int16) AMotionEvent_getY(input_event, 0);

    if (type == ANDROID_INPUT_EVENT_MOUSE_BUTTON) {
        event->scan_code = (uint16) AMotionEvent_getButtonState(input_event);
    } else if (type == ANDROID_INPUT_EVENT_MOUSE_WHEEL) {
        // Windows: 120 per notch
        event->value = (int16) (AMotionEvent_getAxisValue(input_event, AMOTION_EVENT_AXIS_VSCROLL, 0) * 120.0f);
    }

    return 1;
}

static inline
int32 android_key_event_handle(WindowPlatform* const platform_window, const AInputEvent* const input_event) NO_EXCEPT
{
    const int32 key_code = AKeyEvent_getKeyCode(input_event);

    // The system handles the volume keys (+ power etc.)
    if (key_code == AKEYCODE_VOLUME_UP || key_code == AKEYCODE_VOLUME_DOWN || key_code == AKEYCODE_VOLUME_MUTE
        || key_code == AKEYCODE_POWER || key_code == AKEYCODE_HOME
    ) {
        return 0;
    }

    const int32 action = AKeyEvent_getAction(input_event);
    if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP) {
        return 0;
    }

    const AndroidKeyMapping mapping = android_key_map(key_code);
    const uint32 unicode = action == AKEY_EVENT_ACTION_DOWN
        ? android_key_unicode(platform_window->activity, key_code, AKeyEvent_getMetaState(input_event))
        : 0;

    if (!mapping.scan_code && !unicode) {
        return 0;
    }

    AndroidInputEvent* const event = android_input_event_add(
        platform_window,
        action == AKEY_EVENT_ACTION_DOWN ? ANDROID_INPUT_EVENT_KEY_DOWN : ANDROID_INPUT_EVENT_KEY_UP
    );

    if (event) {
        event->scan_code = mapping.scan_code;
        event->virtual_code = mapping.virtual_code;
        event->unicode = unicode;
    }

    // Consumed (e.g. the back button doesn't close the activity)
    return 1;
}

static
int32 android_input_event_handle(android_app* const app, AInputEvent* const input_event) NO_EXCEPT
{
    Window* const window = (Window *) app->userData;
    WindowPlatform* const platform_window = window_platform(window);

    switch (AInputEvent_getType(input_event)) {
        case AINPUT_EVENT_TYPE_MOTION:
            return android_motion_event_handle(platform_window, input_event);
        case AINPUT_EVENT_TYPE_KEY:
            return android_key_event_handle(platform_window, input_event);
        default:
            return 0;
    }
}

/**
 * Size of the native window changed (new window, rotation, multi window)
 */
static inline
void android_window_size_update(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);
    const uint16 old_width = window->state_current.client_width;
    const uint16 old_height = window->state_current.client_height;

    window_resolution_update(window);

    if (platform_window->native_window) {
        android_display_update(
            window->state_current.client_width, window->state_current.client_height,
            0, platform_window->density
        );
    }

    if (old_width != window->state_current.client_width || old_height != window->state_current.client_height) {
        window_event_send(
            window, WINDOW_EVENT_SIZE, 0, 0,
            window->state_current.client_width, window->state_current.client_height
        );
    }
}

static
void android_app_cmd_handle(android_app* const app, int32 cmd) NO_EXCEPT
{
    Window* const window = (Window *) app->userData;
    WindowPlatform* const platform_window = window_platform(window);

    switch (cmd) {
        case APP_CMD_INIT_WINDOW: {
            if (!app->window) {
                break;
            }

            // We keep a reference: the render thread may still use the old window for a moment
            ANativeWindow_acquire(app->window);
            ANativeWindow* const old_window = platform_window->native_window;
            platform_window->native_window = app->window;
            platform_window->state |= WINDOW_PLATFORM_STATE_MAPPED;

            if (old_window && old_window != app->window) {
                ANativeWindow_release(old_window);
            }

            platform_window->surface_generation.fetch_add(1);
            android_window_size_update(window);

            window_event_send(window, WINDOW_EVENT_RESTORE);
        } break;
        case APP_CMD_TERM_WINDOW: {
            // The surface is gone, the native window object stays valid until we release it
            // (rendering into it fails silently) -> released when the next window arrives or on close
            platform_window->state &= ~WINDOW_PLATFORM_STATE_MAPPED;
            window->state_flag |= WINDOW_STATE_FLAG_DIMENSIONLESS;

            window_event_send(window, WINDOW_EVENT_MINIMIZE);
        } break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONFIG_CHANGED:
        case APP_CMD_CONTENT_RECT_CHANGED: {
            if (app->config) {
                platform_window->density = AConfiguration_getDensity(app->config);
            }

            android_window_size_update(window);
        } break;
        case APP_CMD_GAINED_FOCUS: {
            platform_window->state |= WINDOW_PLATFORM_STATE_FOCUSED;
            window_event_send(window, WINDOW_EVENT_FOCUS_IN);
        } break;
        case APP_CMD_LOST_FOCUS: {
            platform_window->state &= ~WINDOW_PLATFORM_STATE_FOCUSED;
            window_event_send(window, WINDOW_EVENT_FOCUS_OUT);
        } break;
        case APP_CMD_PAUSE: {
            platform_window->state |= WINDOW_PLATFORM_STATE_MINIMIZED;
        } break;
        case APP_CMD_RESUME: {
            platform_window->state &= ~WINDOW_PLATFORM_STATE_MINIMIZED;
        } break;
        case APP_CMD_DESTROY: {
            window_event_send(window, WINDOW_EVENT_CLOSE);
        } break;
        default: {}
    }
}
// END: Activity events

/**
 * Connects the window with the activity
 *
 * @param Window*   window  Window (Window::platform_window must point to a WindowPlatform)
 * @param void*     proc    Event procedure (WindowEventProc), called by window_events_process()
 *
 * WARNING: android_main() must have set _android.app
 *
 * @return void
 */
void window_create(Window* const __restrict window, void* const __restrict proc) NO_EXCEPT
{
    ASSERT_TRUE(proc);
    ASSERT_TRUE(_android.app);

    WindowPlatform* const platform_window = window_platform(window);
    platform_window->proc = (WindowEventProc) proc;
    platform_window->close_requested.store(0);

    android_app* const app = _android.app;
    platform_window->app = app;
    platform_window->activity = app->activity;
    platform_window->density = _android.density;
    platform_window->input_events = _android_input_events;
    platform_window->input_event_count = 0;

    app->userData = window;
    app->onAppCmd = android_app_cmd_handle;
    app->onInputEvent = android_input_event_handle;

    // The native window may already exist (the application waits for it before the setup)
    if (app->window && !platform_window->native_window) {
        ANativeWindow_acquire(app->window);
        platform_window->native_window = app->window;
        platform_window->state |= WINDOW_PLATFORM_STATE_MAPPED | WINDOW_PLATFORM_STATE_FOCUSED;
        platform_window->surface_generation.fetch_add(1);
    }

    android_window_size_update(window);
}

inline
void window_open(Window* const window) NO_EXCEPT
{
    window->state_changes |= WINDOW_STATE_CHANGE_FOCUS;
}

inline
void window_hide(Window* const window) NO_EXCEPT
{
    window_minimize(window);
}

/**
 * Asks the window to close
 * Can be called from any thread, the application handles the close in its event procedure (WINDOW_EVENT_CLOSE)
 */
inline
void window_close_request(const Window* const window) NO_EXCEPT
{
    window_platform(window)->close_requested.store(1);
}

/**
 * Releases the native window and finishes the activity
 */
inline
void window_close(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = window_platform(window);
    if (!window_is_created(window)) {
        return;
    }

    if (platform_window->native_window) {
        ANativeWindow_release(platform_window->native_window);
        platform_window->native_window = NULL;
    }

    android_app* const app = platform_window->app;
    if (!app->destroyRequested) {
        ANativeActivity_finish(app->activity);
    }

    app->onAppCmd = NULL;
    app->onInputEvent = NULL;
    app->userData = NULL;

    platform_window->state = 0;
}

/**
 * Handles the pending activity commands + input events without blocking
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

    android_app* const app = platform_window->app;

    int32 events;
    android_poll_source* source;
    while (ALooper_pollOnce(0, NULL, &events, (void **) &source) >= 0) {
        if (source) {
            source->process(app, source);
        }

        if (app->destroyRequested) {
            window_event_send(window, WINDOW_EVENT_CLOSE);

            break;
        }
    }
}

/**
 * Copies the content of the window that is currently shown (client area, without the cursor) into image->pixels
 *
 * @todo Not implemented, requires PixelCopy (java)
 *
 * @param const Window* w       Window
 * @param Image*        image   Size of the client area + pixel memory (width * height * 4 bytes),
 *                              output: pixels + image_settings
 *
 * @return bool false if the window couldn't be captured
 */
inline
bool window_screenshot(const Window* const, Image* const) NO_EXCEPT
{
    return false;
}

#endif
