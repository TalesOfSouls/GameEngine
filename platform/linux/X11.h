/**
 * X11 (Xlib) + XRandR, loaded at runtime
 *
 * Only the types/constants/functions we need are declared here (same values/layouts as X11/Xlib.h and
 * X11/extensions/Xrandr.h, LP64) -> no dependency on the X11 headers and no link dependency.
 * The names are prefixed (X11Window, ...) since X11's "Window" would collide with our Window struct.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_X11_H
#define COMS_PLATFORM_LINUX_X11_H

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../system/Library.h"
#include "../../system/Library.cpp"

// BEGIN: X11/Xlib.h
typedef unsigned long X11Xid;
typedef X11Xid X11Window;
typedef X11Xid X11Atom;
typedef X11Xid X11Cursor;
typedef unsigned long X11Time;
typedef int X11Bool;
typedef int X11Status;


#define X11_NONE 0L
#define X11_CURRENT_TIME 0L
#define X11_SUCCESS 0

// Event types
#define X11_KEY_PRESS 2
#define X11_FOCUS_IN 9
#define X11_FOCUS_OUT 10
#define X11_EXPOSE 12
#define X11_DESTROY_NOTIFY 17
#define X11_UNMAP_NOTIFY 18
#define X11_MAP_NOTIFY 19
#define X11_CONFIGURE_NOTIFY 22
#define X11_PROPERTY_NOTIFY 28
#define X11_CLIENT_MESSAGE 33

// Event masks
#define X11_KEY_PRESS_MASK (1L << 0)
#define X11_KEY_RELEASE_MASK (1L << 1)
#define X11_BUTTON_PRESS_MASK (1L << 2)
#define X11_BUTTON_RELEASE_MASK (1L << 3)
#define X11_ENTER_WINDOW_MASK (1L << 4)
#define X11_LEAVE_WINDOW_MASK (1L << 5)
#define X11_POINTER_MOTION_MASK (1L << 6)
#define X11_EXPOSURE_MASK (1L << 15)
#define X11_STRUCTURE_NOTIFY_MASK (1L << 17)
#define X11_SUBSTRUCTURE_NOTIFY_MASK (1L << 19)
#define X11_SUBSTRUCTURE_REDIRECT_MASK (1L << 20)
#define X11_FOCUS_CHANGE_MASK (1L << 21)
#define X11_PROPERTY_CHANGE_MASK (1L << 22)

// Focus modes/details
#define X11_NOTIFY_NORMAL 0
#define X11_NOTIFY_GRAB 1
#define X11_NOTIFY_UNGRAB 2
#define X11_NOTIFY_WHILE_GRABBED 3
#define X11_NOTIFY_INFERIOR 2

#define X11_GRAB_MODE_ASYNC 1
#define X11_GRAB_SUCCESS 0

#define X11_REVERT_TO_PARENT 2

#define X11_PROP_MODE_REPLACE 0

#define X11_XA_ATOM 4
#define X11_XA_CARDINAL 6

// XSizeHints::flags
#define X11_US_POSITION (1L << 0)
#define X11_US_SIZE (1L << 1)
#define X11_P_POSITION (1L << 2)
#define X11_P_SIZE (1L << 3)

struct X11AnyEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
};

struct X11ConfigureEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window event;
    X11Window window;
    int x;
    int y;
    int width;
    int height;
    int border_width;
    X11Window above;
    X11Bool override_redirect;
};

struct X11FocusChangeEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
    int mode;
    int detail;
};

struct X11ClientMessageEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
    X11Atom message_type;
    int format;
    union {
        char b[20];
        short s[10];
        long l[5];
    } data;
};

struct X11PropertyEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
    X11Atom atom;
    X11Time time;
    int state;
};

struct X11MapEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window event;
    X11Window window;
    X11Bool override_redirect;
};

union X11Event {
    int type;
    X11AnyEvent xany;
    X11ConfigureEvent xconfigure;
    X11FocusChangeEvent xfocus;
    X11ClientMessageEvent xclient;
    X11PropertyEvent xproperty;
    X11MapEvent xmap;

    // Size of XEvent
    long pad[24];
};

struct X11ErrorEvent {
    int type;
    void* display;
    X11Xid resourceid;
    unsigned long serial;
    unsigned char error_code;
    unsigned char request_code;
    unsigned char minor_code;
};

struct X11SizeHints {
    long flags;
    int x;
    int y;
    int width;
    int height;
    int min_width;
    int min_height;
    int max_width;
    int max_height;
    int width_inc;
    int height_inc;
    struct { int x; int y; } min_aspect;
    struct { int x; int y; } max_aspect;
    int base_width;
    int base_height;
    int win_gravity;
};

typedef int (*X11ErrorHandler)(void*, X11ErrorEvent*);
// END: X11/Xlib.h

// BEGIN: X11/extensions/Xrandr.h
typedef X11Xid X11RROutput;
typedef X11Xid X11RRCrtc;
typedef X11Xid X11RRMode;
typedef unsigned short X11Rotation;

#define X11_RR_CONNECTED 0
#define X11_RR_SET_CONFIG_SUCCESS 0

#define X11_RR_INTERLACE 0x00000010
#define X11_RR_DOUBLE_SCAN 0x00000020

struct X11RRModeInfo {
    X11RRMode id;
    unsigned int width;
    unsigned int height;
    unsigned long dot_clock;
    unsigned int h_sync_start;
    unsigned int h_sync_end;
    unsigned int h_total;
    unsigned int h_skew;
    unsigned int v_sync_start;
    unsigned int v_sync_end;
    unsigned int v_total;
    char* name;
    unsigned int name_length;
    unsigned long mode_flags;
};

struct X11RRScreenResources {
    X11Time timestamp;
    X11Time config_timestamp;
    int ncrtc;
    X11RRCrtc* crtcs;
    int noutput;
    X11RROutput* outputs;
    int nmode;
    X11RRModeInfo* modes;
};

struct X11RROutputInfo {
    X11Time timestamp;
    X11RRCrtc crtc;
    char* name;
    int name_length;
    unsigned long mm_width;
    unsigned long mm_height;
    unsigned short connection;
    unsigned short subpixel_order;
    int ncrtc;
    X11RRCrtc* crtcs;
    int nclone;
    X11RROutput* clones;
    int nmode;
    int npreferred;
    X11RRMode* modes;
};

struct X11RRCrtcInfo {
    X11Time timestamp;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    X11RRMode mode;
    X11Rotation rotation;
    int noutput;
    X11RROutput* outputs;
    X11Rotation rotations;
    int npossible;
    X11RROutput* possible;
};
// END: X11/extensions/Xrandr.h

// BEGIN: Dynamically load X11
typedef X11Status (*XInitThreads_t)();
typedef void* (*XOpenDisplay_t)(const char*);
typedef int (*XCloseDisplay_t)(void*);
typedef int (*XDefaultScreen_t)(void*);
typedef X11Window (*XRootWindow_t)(void*, int);
typedef int (*XDisplayWidth_t)(void*, int);
typedef int (*XDisplayHeight_t)(void*, int);
typedef X11Window (*XCreateSimpleWindow_t)(void*, X11Window, int, int, unsigned int, unsigned int, unsigned int, unsigned long, unsigned long);
typedef int (*XDestroyWindow_t)(void*, X11Window);
typedef int (*XSelectInput_t)(void*, X11Window, long);
typedef int (*XStoreName_t)(void*, X11Window, const char*);
typedef X11Atom (*XInternAtom_t)(void*, const char*, X11Bool);
typedef X11Status (*XSetWMProtocols_t)(void*, X11Window, X11Atom*, int);
typedef void (*XSetWMNormalHints_t)(void*, X11Window, X11SizeHints*);
typedef int (*XChangeProperty_t)(void*, X11Window, X11Atom, X11Atom, int, int, const unsigned char*, int);
typedef int (*XGetWindowProperty_t)(void*, X11Window, X11Atom, long, long, X11Bool, X11Atom, X11Atom*, int*, unsigned long*, unsigned long*, unsigned char**);
typedef int (*XFree_t)(void*);
typedef int (*XMapRaised_t)(void*, X11Window);
typedef int (*XUnmapWindow_t)(void*, X11Window);
typedef int (*XMoveResizeWindow_t)(void*, X11Window, int, int, unsigned int, unsigned int);
typedef X11Status (*XIconifyWindow_t)(void*, X11Window, int);
typedef X11Status (*XSendEvent_t)(void*, X11Window, X11Bool, long, X11Event*);
typedef int (*XFlush_t)(void*);
typedef int (*XSync_t)(void*, X11Bool);
// Predicate of XCheckIfEvent (XPointer = char*)
typedef X11Bool (*X11EventPredicate)(void*, X11Event*, char*);
typedef X11Bool (*XCheckIfEvent_t)(void*, X11Event*, X11EventPredicate, char*);
typedef X11Status (*XGetGeometry_t)(void*, X11Xid, X11Window*, int*, int*, unsigned int*, unsigned int*, unsigned int*, unsigned int*);
typedef X11Bool (*XTranslateCoordinates_t)(void*, X11Window, X11Window, int, int, int*, int*, X11Window*);
typedef int (*XGetInputFocus_t)(void*, X11Window*, int*);
typedef int (*XGrabPointer_t)(void*, X11Window, X11Bool, unsigned int, int, int, X11Window, X11Cursor, X11Time);
typedef int (*XUngrabPointer_t)(void*, X11Time);
typedef X11ErrorHandler (*XSetErrorHandler_t)(X11ErrorHandler);
typedef char* (*XResourceManagerString_t)(void*);

static XInitThreads_t pXInitThreads = NULL;
static XOpenDisplay_t pXOpenDisplay = NULL;
static XCloseDisplay_t pXCloseDisplay = NULL;
static XDefaultScreen_t pXDefaultScreen = NULL;
static XRootWindow_t pXRootWindow = NULL;
static XDisplayWidth_t pXDisplayWidth = NULL;
static XDisplayHeight_t pXDisplayHeight = NULL;
static XCreateSimpleWindow_t pXCreateSimpleWindow = NULL;
static XDestroyWindow_t pXDestroyWindow = NULL;
static XSelectInput_t pXSelectInput = NULL;
static XStoreName_t pXStoreName = NULL;
static XInternAtom_t pXInternAtom = NULL;
static XSetWMProtocols_t pXSetWMProtocols = NULL;
static XSetWMNormalHints_t pXSetWMNormalHints = NULL;
static XChangeProperty_t pXChangeProperty = NULL;
static XGetWindowProperty_t pXGetWindowProperty = NULL;
static XFree_t pXFree = NULL;
static XMapRaised_t pXMapRaised = NULL;
static XUnmapWindow_t pXUnmapWindow = NULL;
static XMoveResizeWindow_t pXMoveResizeWindow = NULL;
static XIconifyWindow_t pXIconifyWindow = NULL;
static XSendEvent_t pXSendEvent = NULL;
static XFlush_t pXFlush = NULL;
static XSync_t pXSync = NULL;
static XCheckIfEvent_t pXCheckIfEvent = NULL;
static XGetGeometry_t pXGetGeometry = NULL;
static XTranslateCoordinates_t pXTranslateCoordinates = NULL;
static XGetInputFocus_t pXGetInputFocus = NULL;
static XGrabPointer_t pXGrabPointer = NULL;
static XUngrabPointer_t pXUngrabPointer = NULL;
static XSetErrorHandler_t pXSetErrorHandler = NULL;
static XResourceManagerString_t pXResourceManagerString = NULL;

static LibraryHandle _x11_lib;
// END: Dynamically load X11

// BEGIN: Dynamically load XRandR (optional, without it there is only one monitor = the screen)
typedef X11Bool (*XRRQueryExtension_t)(void*, int*, int*);
typedef X11RRScreenResources* (*XRRGetScreenResourcesCurrent_t)(void*, X11Window);
typedef void (*XRRFreeScreenResources_t)(X11RRScreenResources*);
typedef X11RROutputInfo* (*XRRGetOutputInfo_t)(void*, X11RRScreenResources*, X11RROutput);
typedef void (*XRRFreeOutputInfo_t)(X11RROutputInfo*);
typedef X11RRCrtcInfo* (*XRRGetCrtcInfo_t)(void*, X11RRScreenResources*, X11RRCrtc);
typedef void (*XRRFreeCrtcInfo_t)(X11RRCrtcInfo*);
typedef X11RROutput (*XRRGetOutputPrimary_t)(void*, X11Window);
typedef X11Status (*XRRSetCrtcConfig_t)(void*, X11RRScreenResources*, X11RRCrtc, X11Time, int, int, X11RRMode, X11Rotation, X11RROutput*, int);

static XRRQueryExtension_t pXRRQueryExtension = NULL;
static XRRGetScreenResourcesCurrent_t pXRRGetScreenResourcesCurrent = NULL;
static XRRFreeScreenResources_t pXRRFreeScreenResources = NULL;
static XRRGetOutputInfo_t pXRRGetOutputInfo = NULL;
static XRRFreeOutputInfo_t pXRRFreeOutputInfo = NULL;
static XRRGetCrtcInfo_t pXRRGetCrtcInfo = NULL;
static XRRFreeCrtcInfo_t pXRRFreeCrtcInfo = NULL;
static XRRGetOutputPrimary_t pXRRGetOutputPrimary = NULL;
static XRRSetCrtcConfig_t pXRRSetCrtcConfig = NULL;

static LibraryHandle _xrandr_lib;
// END: Dynamically load XRandR

static inline
void x11_lib_unload() NO_EXCEPT
{
    library_dyn_unload(&_xrandr_lib);
    pXRRQueryExtension = NULL;
    pXRRGetScreenResourcesCurrent = NULL;
    pXRRFreeScreenResources = NULL;
    pXRRGetOutputInfo = NULL;
    pXRRFreeOutputInfo = NULL;
    pXRRGetCrtcInfo = NULL;
    pXRRFreeCrtcInfo = NULL;
    pXRRGetOutputPrimary = NULL;
    pXRRSetCrtcConfig = NULL;

    library_dyn_unload(&_x11_lib);
    pXInitThreads = NULL;
    pXOpenDisplay = NULL;
    pXCloseDisplay = NULL;
    pXDefaultScreen = NULL;
    pXRootWindow = NULL;
    pXDisplayWidth = NULL;
    pXDisplayHeight = NULL;
    pXCreateSimpleWindow = NULL;
    pXDestroyWindow = NULL;
    pXSelectInput = NULL;
    pXStoreName = NULL;
    pXInternAtom = NULL;
    pXSetWMProtocols = NULL;
    pXSetWMNormalHints = NULL;
    pXChangeProperty = NULL;
    pXGetWindowProperty = NULL;
    pXFree = NULL;
    pXMapRaised = NULL;
    pXUnmapWindow = NULL;
    pXMoveResizeWindow = NULL;
    pXIconifyWindow = NULL;
    pXSendEvent = NULL;
    pXFlush = NULL;
    pXSync = NULL;
    pXCheckIfEvent = NULL;
    pXGetGeometry = NULL;
    pXTranslateCoordinates = NULL;
    pXGetInputFocus = NULL;
    pXGrabPointer = NULL;
    pXUngrabPointer = NULL;
    pXSetErrorHandler = NULL;
    pXResourceManagerString = NULL;
}

/**
 * Loads libX11 (required) and libXrandr (optional)
 *
 * @return bool True if libX11 could be loaded
 */
static inline
bool x11_lib_load() NO_EXCEPT
{
    if (!library_dyn_load(&_x11_lib, "libX11.so.6")
        && !library_dyn_load(&_x11_lib, "libX11.so")
    ) {
        return false;
    }

    pXInitThreads = (XInitThreads_t) library_dyn_proc(_x11_lib, "XInitThreads");
    pXOpenDisplay = (XOpenDisplay_t) library_dyn_proc(_x11_lib, "XOpenDisplay");
    pXCloseDisplay = (XCloseDisplay_t) library_dyn_proc(_x11_lib, "XCloseDisplay");
    pXDefaultScreen = (XDefaultScreen_t) library_dyn_proc(_x11_lib, "XDefaultScreen");
    pXRootWindow = (XRootWindow_t) library_dyn_proc(_x11_lib, "XRootWindow");
    pXDisplayWidth = (XDisplayWidth_t) library_dyn_proc(_x11_lib, "XDisplayWidth");
    pXDisplayHeight = (XDisplayHeight_t) library_dyn_proc(_x11_lib, "XDisplayHeight");
    pXCreateSimpleWindow = (XCreateSimpleWindow_t) library_dyn_proc(_x11_lib, "XCreateSimpleWindow");
    pXDestroyWindow = (XDestroyWindow_t) library_dyn_proc(_x11_lib, "XDestroyWindow");
    pXSelectInput = (XSelectInput_t) library_dyn_proc(_x11_lib, "XSelectInput");
    pXStoreName = (XStoreName_t) library_dyn_proc(_x11_lib, "XStoreName");
    pXInternAtom = (XInternAtom_t) library_dyn_proc(_x11_lib, "XInternAtom");
    pXSetWMProtocols = (XSetWMProtocols_t) library_dyn_proc(_x11_lib, "XSetWMProtocols");
    pXSetWMNormalHints = (XSetWMNormalHints_t) library_dyn_proc(_x11_lib, "XSetWMNormalHints");
    pXChangeProperty = (XChangeProperty_t) library_dyn_proc(_x11_lib, "XChangeProperty");
    pXGetWindowProperty = (XGetWindowProperty_t) library_dyn_proc(_x11_lib, "XGetWindowProperty");
    pXFree = (XFree_t) library_dyn_proc(_x11_lib, "XFree");
    pXMapRaised = (XMapRaised_t) library_dyn_proc(_x11_lib, "XMapRaised");
    pXUnmapWindow = (XUnmapWindow_t) library_dyn_proc(_x11_lib, "XUnmapWindow");
    pXMoveResizeWindow = (XMoveResizeWindow_t) library_dyn_proc(_x11_lib, "XMoveResizeWindow");
    pXIconifyWindow = (XIconifyWindow_t) library_dyn_proc(_x11_lib, "XIconifyWindow");
    pXSendEvent = (XSendEvent_t) library_dyn_proc(_x11_lib, "XSendEvent");
    pXFlush = (XFlush_t) library_dyn_proc(_x11_lib, "XFlush");
    pXSync = (XSync_t) library_dyn_proc(_x11_lib, "XSync");
    pXCheckIfEvent = (XCheckIfEvent_t) library_dyn_proc(_x11_lib, "XCheckIfEvent");
    pXGetGeometry = (XGetGeometry_t) library_dyn_proc(_x11_lib, "XGetGeometry");
    pXTranslateCoordinates = (XTranslateCoordinates_t) library_dyn_proc(_x11_lib, "XTranslateCoordinates");
    pXGetInputFocus = (XGetInputFocus_t) library_dyn_proc(_x11_lib, "XGetInputFocus");
    pXGrabPointer = (XGrabPointer_t) library_dyn_proc(_x11_lib, "XGrabPointer");
    pXUngrabPointer = (XUngrabPointer_t) library_dyn_proc(_x11_lib, "XUngrabPointer");
    pXSetErrorHandler = (XSetErrorHandler_t) library_dyn_proc(_x11_lib, "XSetErrorHandler");
    pXResourceManagerString = (XResourceManagerString_t) library_dyn_proc(_x11_lib, "XResourceManagerString");

    if (!pXInitThreads || !pXOpenDisplay || !pXCloseDisplay || !pXDefaultScreen || !pXRootWindow
        || !pXDisplayWidth || !pXDisplayHeight || !pXCreateSimpleWindow || !pXDestroyWindow || !pXSelectInput
        || !pXStoreName || !pXInternAtom || !pXSetWMProtocols || !pXSetWMNormalHints || !pXChangeProperty
        || !pXGetWindowProperty || !pXFree || !pXMapRaised || !pXUnmapWindow || !pXMoveResizeWindow
        || !pXIconifyWindow || !pXSendEvent || !pXFlush || !pXSync || !pXCheckIfEvent
        || !pXGetGeometry || !pXTranslateCoordinates || !pXGetInputFocus || !pXGrabPointer
        || !pXUngrabPointer || !pXSetErrorHandler || !pXResourceManagerString
    ) {
        LOG_1("[ERROR] X11: Missing functions in libX11");
        x11_lib_unload();

        return false;
    }

    if (library_dyn_load(&_xrandr_lib, "libXrandr.so.2")
        || library_dyn_load(&_xrandr_lib, "libXrandr.so")
    ) {
        pXRRQueryExtension = (XRRQueryExtension_t) library_dyn_proc(_xrandr_lib, "XRRQueryExtension");
        pXRRGetScreenResourcesCurrent = (XRRGetScreenResourcesCurrent_t) library_dyn_proc(_xrandr_lib, "XRRGetScreenResourcesCurrent");
        pXRRFreeScreenResources = (XRRFreeScreenResources_t) library_dyn_proc(_xrandr_lib, "XRRFreeScreenResources");
        pXRRGetOutputInfo = (XRRGetOutputInfo_t) library_dyn_proc(_xrandr_lib, "XRRGetOutputInfo");
        pXRRFreeOutputInfo = (XRRFreeOutputInfo_t) library_dyn_proc(_xrandr_lib, "XRRFreeOutputInfo");
        pXRRGetCrtcInfo = (XRRGetCrtcInfo_t) library_dyn_proc(_xrandr_lib, "XRRGetCrtcInfo");
        pXRRFreeCrtcInfo = (XRRFreeCrtcInfo_t) library_dyn_proc(_xrandr_lib, "XRRFreeCrtcInfo");
        pXRRGetOutputPrimary = (XRRGetOutputPrimary_t) library_dyn_proc(_xrandr_lib, "XRRGetOutputPrimary");
        pXRRSetCrtcConfig = (XRRSetCrtcConfig_t) library_dyn_proc(_xrandr_lib, "XRRSetCrtcConfig");

        if (!pXRRQueryExtension || !pXRRGetScreenResourcesCurrent || !pXRRFreeScreenResources
            || !pXRRGetOutputInfo || !pXRRFreeOutputInfo || !pXRRGetCrtcInfo || !pXRRFreeCrtcInfo
            || !pXRRGetOutputPrimary || !pXRRSetCrtcConfig
        ) {
            LOG_1("[WARNING] X11: Missing functions in libXrandr");
            library_dyn_unload(&_xrandr_lib);
            pXRRQueryExtension = NULL;
        }
    }

    // The window is also used by other threads (e.g. the render thread for the vulkan/opengl surface)
    // WARNING: Must be the first Xlib call
    pXInitThreads();

    return true;
}

#endif
