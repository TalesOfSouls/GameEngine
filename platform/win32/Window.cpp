/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_WINDOW_C
#define COMS_PLATFORM_WIN32_WINDOW_C

#include "../../stdlib/Stdlib.h"
#include "../../system/Window.h"
#include "../../image/Image.h"
#include "../../utils/StringUtils.h"
#include <windows.h>

FORCE_INLINE
bool window_is_created(const Window* const w) NO_EXCEPT
{
    return w->platform_window && ((const WindowPlatform *) w->platform_window)->hwnd;
}

FORCE_INLINE
v2_uint16 monitor_dimensions_get()
{
    return {(uint16) GetSystemMetrics(SM_CXSCREEN), (uint16) GetSystemMetrics(SM_CYSCREEN)};
}

FORCE_INLINE
uint32 window_dpi_get(const Window* const w) NO_EXCEPT
{
    HWND hwnd = ((WindowPlatform*) w->platform_window)->hwnd;

    uint32 dpi = GetDpiForWindow(hwnd);
    if (!dpi) {
        dpi = 96;
    }

    return dpi;
}

FORCE_INLINE
void physical_resolution_update(Window* const w) {
    WindowPlatform* const platform_window = (WindowPlatform*) w->platform_window;

    const uint32 dpi = GetDpiForWindow(platform_window->hwnd);

    w->dpi = (byte)(dpi ? dpi : 96);
    w->state_current.physical_width = w->state_current.client_width;
    w->state_current.physical_height = w->state_current.client_height;
}

FORCE_INLINE
void monitor_resolution(const Window* __restrict w, v2_int32* __restrict resolution) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*)w->platform_window;
    HWND hwnd = platform_window->hwnd;
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

    MONITORINFO monitor_info = {sizeof(MONITORINFO)};

    if (!GetMonitorInfoW(monitor, &monitor_info)) {
        return;
    }

    resolution->width = monitor_info.rcMonitor.right - monitor_info.rcMonitor.left;
    resolution->height = monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top;
}

FORCE_INLINE
void monitor_resolution(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*)w->platform_window;
    HWND hwnd = platform_window->hwnd;
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

    MONITORINFO monitor_info = {sizeof(MONITORINFO)};
    if (!GetMonitorInfoW(monitor, &monitor_info)) {
        return;
    }

    w->state_current.logical_width = (uint16) (monitor_info.rcMonitor.right - monitor_info.rcMonitor.left);
    w->state_current.logical_height = (uint16) (monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top);

    physical_resolution_update(w);
}

bool monitor_dim_get(
    const Window* const w,
    v4_int32* const dimension
) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*)w->platform_window;

    HMONITOR monitor = MonitorFromWindow(
        platform_window->hwnd,
        MONITOR_DEFAULTTONEAREST
    );

    MONITORINFO monitor_info = {sizeof(MONITORINFO)};
    if (!GetMonitorInfoW(monitor, &monitor_info)) {
        return false;
    }

    dimension->x = monitor_info.rcMonitor.left;
    dimension->y = monitor_info.rcMonitor.top;
    dimension->width = monitor_info.rcMonitor.right - monitor_info.rcMonitor.left;
    dimension->height = monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top;

    return true;
}

inline
void window_resolution_update(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*) w->platform_window;

    HWND hwnd = platform_window->hwnd;

    // Get window dimensions
    RECT window_rect;
    if (!GetWindowRect(hwnd, &window_rect)) {
        return;
    }

    w->state_current.x = (uint16) window_rect.left;
    w->state_current.y = (uint16) window_rect.top;
    w->state_current.logical_width = (uint16) (window_rect.right - window_rect.left);
    w->state_current.logical_height = (uint16) (window_rect.bottom - window_rect.top);

    // Get client dimensions (window without border, title etc. = drawable area)
    RECT client_rect;
    if (!GetClientRect(hwnd, &client_rect)) {
        return;
    }

    POINT client_origin = {0, 0};
    if (!ClientToScreen(hwnd, &client_origin)) {
        return;
    }

    // @question We don't have client x/y, do we need it?
    //w->state_current.x = (uint16) client_origin.x;
    //w->state_current.y = (uint16) client_origin.y;

    w->state_current.client_width = (uint16)(client_rect.right - client_rect.left);
    w->state_current.client_height = (uint16)(client_rect.bottom - client_rect.top);

    physical_resolution_update(w);

    if (!w->state_current.client_width
        || !w->state_current.client_height
    ) {
        w->state_flag |= WINDOW_STATE_FLAG_DIMENSIONLESS;
    } else {
        w->state_flag &= ~WINDOW_STATE_FLAG_DIMENSIONLESS;
    }
}

inline
void window_fullscreen_apply(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*)w->platform_window;

    HWND hwnd = platform_window->hwnd;
    v4_int32 monitor_dim;
    if (!monitor_dim_get(w, &monitor_dim)) {
        return;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);
    SetWindowPos(
        hwnd,
        HWND_TOP,
        monitor_dim.x,
        monitor_dim.y,
        monitor_dim.width,
        monitor_dim.height,
        SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED
    );

    w->state_current.x = (uint16) monitor_dim.x;
    w->state_current.y = (uint16) monitor_dim.y;

    w->state_current.client_width = (uint16) monitor_dim.width;
    w->state_current.client_height = (uint16) monitor_dim.height;

    w->state_current.logical_width = w->state_current.client_width;
    w->state_current.logical_height = w->state_current.client_height;

    physical_resolution_update(w);
}

/**
 * Removes all window styles effectively turning it into a full screen window
 */
FORCE_INLINE
void window_style_remove(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*) w->platform_window;
    HWND hwnd = platform_window->hwnd;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);

    style &= ~WS_OVERLAPPEDWINDOW;
    style |= WS_POPUP;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);

    window_resolution_update(w);

    // @question Do I need SetWindowPos here with SWP_FRAMECHANGED?
}

/**
 * Re-add window styles
 */
FORCE_INLINE
void window_style_add(Window* const w) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) w->platform_window;

    LONG_PTR style = GetWindowLongPtrW(platform_window->hwnd, GWL_STYLE);
    style |= WS_OVERLAPPEDWINDOW;
    SetWindowLongPtr(platform_window->hwnd, GWL_STYLE, style);

    window_resolution_update(w);
}

inline
void window_restore(Window* const w) NO_EXCEPT
{
    window_state_restore(w);

    WindowPlatform* const platform_window = (WindowPlatform *) w->platform_window;

    SetWindowLongPtr(platform_window->hwnd, GWL_STYLE, w->state_old.style);
    SetWindowPos(
        platform_window->hwnd, HWND_TOP,
        w->state_old.x, w->state_old.y,
        w->state_old.logical_width, w->state_old.logical_height,
        SWP_NOACTIVATE | SWP_NOZORDER
    );

    window_resolution_update(w);
}

static
bool window_client_screen_rect_get(
    const Window* const w,
    RECT* const rect
) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform*)w->platform_window;
    HWND hwnd = platform_window->hwnd;

    RECT client_rect;
    if (!GetClientRect(hwnd, &client_rect)) {
        return false;
    }

    POINT top_left = {client_rect.left, client_rect.top };
    if (!ClientToScreen(hwnd, &top_left)) {
        return false;
    }

    POINT bottom_right = {client_rect.right, client_rect.bottom};
    if (!ClientToScreen(hwnd, &bottom_right)) {
        return false;
    }

    rect->left = top_left.x;
    rect->top = top_left.y;
    rect->right = bottom_right.x;
    rect->bottom = bottom_right.y;

    return true;
}

FORCE_INLINE
void window_mouse_clip(Window* const w) NO_EXCEPT
{
    RECT rect;
    if (window_client_screen_rect_get(w, &rect)) {
        ClipCursor(&rect);
    }
}

/**
 * Re-applies the cursor clip rect if it no longer matches the client area
 *
 * The clip rect is global system state: other applications (e.g. explorer, overlays), the windows key/UAC or a
 * display change reset it, moving/resizing the window makes it outdated. Without this check the cursor could leave
 * the window until the next focus change. Only call it while the window has the focus.
 *
 * @param Window* w Window
 *
 * @return void
 */
inline
void window_mouse_clip_validate(Window* const w) NO_EXCEPT
{
    RECT rect;
    RECT current;
    if (!window_client_screen_rect_get(w, &rect)
        || rect.right <= rect.left || rect.bottom <= rect.top
        || !GetClipCursor(&current)
    ) {
        return;
    }

    if (current.left != rect.left || current.top != rect.top
        || current.right != rect.right || current.bottom != rect.bottom
    ) {
        ClipCursor(&rect);
    }
}

/**
 * Releases the cursor
 *
 * @param Window* w Window
 *
 * @return void
 */
FORCE_INLINE
void window_mouse_unclip(Window* const) NO_EXCEPT
{
    ClipCursor(NULL);
}

/**
 * Checks if the window is the foreground window
 *
 * @param Window* w Window
 *
 * @return bool
 */
FORCE_INLINE
bool window_has_focus(const Window* const w) NO_EXCEPT
{
    return GetForegroundWindow() == ((const WindowPlatform *) w->platform_window)->hwnd;
}

FORCE_INLINE
void window_state_backup(Window* const w) NO_EXCEPT
{
    memcpy(&w->state_old, &w->state_current, sizeof(w->state_current));
    w->state_old.style = GetWindowLongPtrW(
        ((WindowPlatform *) w->platform_window)->hwnd,
        GWL_STYLE
    );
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
    const HWND hwnd = ((WindowPlatform *) w->platform_window)->hwnd;

    if (!(w->state_flag & WINDOW_STATE_FLAG_FULLSCREEN)) {
        window_state_backup(w);
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style &= ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE);
    style |= WS_POPUP;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);

    SetWindowPos(
        hwnd, HWND_TOP,
        rect.x, rect.y,
        rect.width, rect.height,
        SWP_NOACTIVATE | SWP_FRAMECHANGED
    );

    w->state_flag |= WINDOW_STATE_FLAG_FULLSCREEN;
}

/**
 * Makes the window a normal window with the client size width x height, centered on a desktop rectangle (e.g. a monitor)
 *
 * The window is limited to the rectangle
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
    const HWND hwnd = ((WindowPlatform *) w->platform_window)->hwnd;

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style &= ~(WS_POPUP | WS_MAXIMIZE);
    style |= WS_OVERLAPPEDWINDOW;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);

    RECT outer = { 0, 0, (LONG) width, (LONG) height };
    AdjustWindowRectExForDpi(&outer, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(hwnd));

    const int32 outer_width = oms_min((int32) (outer.right - outer.left), monitor.width);
    const int32 outer_height = oms_min((int32) (outer.bottom - outer.top), monitor.height);

    SetWindowPos(
        hwnd, NULL,
        monitor.x + (monitor.width - outer_width) / 2,
        monitor.y + (monitor.height - outer_height) / 2,
        outer_width, outer_height,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED
    );

    w->state_flag &= ~WINDOW_STATE_FLAG_FULLSCREEN;
}

/**
 * Restores a maximized window to its normal size (a maximized window ignores new positions/sizes)
 *
 * @param Window* w Window
 *
 * @return void
 */
FORCE_INLINE
void window_unmaximize(Window* const w) NO_EXCEPT
{
    const HWND hwnd = ((WindowPlatform *) w->platform_window)->hwnd;
    if (IsZoomed(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }
}

FORCE_INLINE
void window_minimize(Window* const w) NO_EXCEPT
{
    ShowWindow(((WindowPlatform *) w->platform_window)->hwnd, SW_MINIMIZE);
}

void window_create(Window* const __restrict window, void* const __restrict proc) NO_EXCEPT
{
    ASSERT_TRUE(proc);

    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;

    WNDPROC wndproc = (WNDPROC) proc;

    if (!platform_window->hInstance) {
        platform_window->hInstance = GetModuleHandle(0);
    }

    wchar_t title[64];
    char_to_wchar(title, window->name, ARRAY_COUNT(title) - 1);

    WNDCLASSEXW wc = {
        SMN(cbSize) sizeof(WNDCLASSEXW),
        SMN(style) CS_OWNDC,
        SMN(lpfnWndProc) wndproc,
        SMN(cbClsExtra) 0,
        SMN(cbWndExtra) 0,
        SMN(hInstance) platform_window->hInstance,
        SMN(hIcon) NULL,
        SMN(hCursor) LoadCursor(NULL, IDC_ARROW),
        SMN(hbrBackground) NULL,
        SMN(lpszMenuName) NULL,
        SMN(lpszClassName) (LPCWSTR) title,
    };

    if (!RegisterClassExW(&wc)) {
        return;
    }

    HDC hdc = GetDC(NULL);
    int dpi = 96;
    if (hdc) {
        dpi = (int) GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(NULL, hdc);
    }

    RECT rect = {
        0,
        0,
        (LONG) window->state_current.logical_width,
        (LONG) window->state_current.logical_height
    };

    AdjustWindowRectExForDpi(
        &rect,
        WS_OVERLAPPEDWINDOW,
        FALSE,
        0,
        dpi
    );

    const int32 outer_width = rect.right - rect.left;
    const int32 outer_height = rect.bottom - rect.top;

    platform_window->hwnd = CreateWindowExW((DWORD) NULL,
        wc.lpszClassName, NULL,
        WS_OVERLAPPEDWINDOW,
        window->state_current.x, window->state_current.y,
        outer_width,
        outer_height,
        NULL, NULL, platform_window->hInstance, window
    );

    window_resolution_update(window);

    if (window->state_flag & WINDOW_STATE_FLAG_FULLSCREEN) {
        window_state_backup(window);
        window_fullscreen_apply(window);
        window->state_flag |= WINDOW_STATE_FLAG_FULLSCREEN;
        window_resolution_update(window);
    }

    ASSERT_TRUE(platform_window->hwnd);
}

/**
 * Shows the window and makes it the foreground window with the keyboard focus
 *
 * Windows only allows SetForegroundWindow() if the calling thread belongs to the foreground process
 * and the user didn't interact with another window in the meantime (foreground lock). After a long loading
 * screen (or if the splash screen of another thread is the foreground window) the call silently fails:
 * the window is shown without focus -> no keyboard/raw input, the cursor isn't captured until the user
 * alt + tabs into the window. Attaching to the input queue of the current foreground thread lifts this restriction.
 */
inline
void window_open(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    const HWND hwnd = platform_window->hwnd;

    ShowWindow(hwnd, SW_SHOW);

    const HWND foreground = GetForegroundWindow();
    const DWORD current_thread = GetCurrentThreadId();
    const DWORD foreground_thread = foreground ? GetWindowThreadProcessId(foreground, NULL) : 0;
    const bool attach = foreground_thread && foreground_thread != current_thread
        && AttachThreadInput(foreground_thread, current_thread, TRUE);

    BringWindowToTop(hwnd);
    if (!SetForegroundWindow(hwnd)) {
        // Still locked (e.g. the user works in another application): at least flash the task bar button,
        // the focus change is handled by WM_SETFOCUS once the user switches to the window
        FlashWindow(hwnd, TRUE);
    }

    SetActiveWindow(hwnd);
    SetFocus(hwnd);

    if (attach) {
        AttachThreadInput(foreground_thread, current_thread, FALSE);
    }

    UpdateWindow(hwnd);

    window->state_changes |= WINDOW_STATE_CHANGE_FOCUS;
}

inline
void window_hide(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    ShowWindow(platform_window->hwnd, SW_HIDE);
}

/**
 * Asks the window to close (same as the close button of the window, WM_CLOSE)
 * Can be called from any thread, the application handles the close in its window procedure
 */
inline
void window_close_request(const Window* const window) NO_EXCEPT
{
    const WindowPlatform* const platform_window = (const WindowPlatform *) window->platform_window;
    PostMessageW(platform_window->hwnd, WM_CLOSE, 0, 0);
}

inline
void window_close(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    PostMessageW(platform_window->hwnd, WM_CLOSE, 0, 0);
    CloseWindow(platform_window->hwnd);
    DestroyWindow(platform_window->hwnd);
}

HBITMAP CreateBitmapFromRGBA(
    HDC const __restrict hdc,
    const byte* const __restrict rgba,
    int32 width, int32 height
) NO_EXCEPT
{
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pbits;
    HBITMAP hbitmap = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &pbits, NULL, 0);
    if (hbitmap) {
        memcpy(pbits, rgba, width * height * 4);
    }

    return hbitmap;
}

/**
 * Copies the content of the window that is currently shown (client area, without the cursor) into image->pixels
 *
 * The window manager provides the content -> works with every gpu api and other windows in front of it are not
 * part of the image. Must be called by the thread of the window.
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
    const HWND hwnd = ((const WindowPlatform *) w->platform_window)->hwnd;

    const HDC screen = GetDC(NULL);
    if (!screen) {
        return false;
    }

    const HDC hdc = CreateCompatibleDC(screen);
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, (int32) image->width, (int32) image->height);
    ReleaseDC(NULL, screen);

    bool captured = false;
    if (hdc && bitmap) {
        const HGDIOBJ old = SelectObject(hdc, bitmap);

        // PW_RENDERFULLCONTENT is required for content that is drawn by a gpu api
        captured = PrintWindow(hwnd, hdc, PW_CLIENTONLY | PW_RENDERFULLCONTENT) != 0;

        // GetDIBits() requires that the bitmap isn't selected
        SelectObject(hdc, old);

        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = (LONG) image->width;
        // Negative = the first row is the top row
        info.bmiHeader.biHeight = -(LONG) image->height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        captured = captured
            && GetDIBits(hdc, bitmap, 0, image->height, image->pixels, &info, DIB_RGB_COLORS) == (int32) image->height;
    }

    if (bitmap) {
        DeleteObject(bitmap);
    }

    if (hdc) {
        DeleteDC(hdc);
    }

    image->image_settings = IMAGE_SETTING_PIXEL_BGR | 4;

    return captured;
}

#endif