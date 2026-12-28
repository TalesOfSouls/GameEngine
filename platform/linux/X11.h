/**
 * X11 (Xlib) + XRandR + XShm, loaded at runtime
 *
 * Only the types/constants/functions we need are declared here (same values/layouts as X11/Xlib.h,
 * X11/extensions/Xrandr.h and X11/extensions/XShm.h, LP64) -> no dependency on the X11 headers and no link dependency.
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
#define X11_KEY_RELEASE 3
#define X11_BUTTON_PRESS 4
#define X11_BUTTON_RELEASE 5
#define X11_MOTION_NOTIFY 6
#define X11_ENTER_NOTIFY 7
#define X11_FOCUS_IN 9
#define X11_FOCUS_OUT 10
#define X11_EXPOSE 12
#define X11_DESTROY_NOTIFY 17
#define X11_UNMAP_NOTIFY 18
#define X11_MAP_NOTIFY 19
#define X11_CONFIGURE_NOTIFY 22
#define X11_PROPERTY_NOTIFY 28
#define X11_SELECTION_CLEAR 29
#define X11_SELECTION_REQUEST 30
#define X11_SELECTION_NOTIFY 31
#define X11_CLIENT_MESSAGE 33
#define X11_MAPPING_NOTIFY 34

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

// Modifiers of the key/button events
#define X11_SHIFT_MASK (1 << 0)
#define X11_CONTROL_MASK (1 << 2)

#define X11_ANY_PROPERTY_TYPE 0L

#define X11_Z_PIXMAP 2
#define X11_ALL_PLANES (~0UL)

// XImage::byte_order
#define X11_LSB_FIRST 0

// XCreateIC: no preedit/status window, only dead keys + compose sequences
#define X11_IM_PREEDIT_NOTHING 0x0008L
#define X11_IM_STATUS_NOTHING 0x0400L

#define X11_XA_ATOM 4
#define X11_XA_CARDINAL 6
#define X11_XA_STRING 31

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

struct X11KeyEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
    X11Window root;
    X11Window subwindow;
    X11Time time;
    int x;
    int y;
    int x_root;
    int y_root;
    unsigned int state;

    // Key event: key code, button event: button, motion event: is_hint (char)
    unsigned int keycode;
    X11Bool same_screen;
};

struct X11CrossingEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window window;
    X11Window root;
    X11Window subwindow;
    X11Time time;
    int x;
    int y;
    int x_root;
    int y_root;
    int mode;
    int detail;
    X11Bool same_screen;
    X11Bool focus;
    unsigned int state;
};

struct X11SelectionRequestEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window owner;
    X11Window requestor;
    X11Atom selection;
    X11Atom target;
    X11Atom property;
    X11Time time;
};

struct X11SelectionEvent {
    int type;
    unsigned long serial;
    X11Bool send_event;
    void* display;
    X11Window requestor;
    X11Atom selection;
    X11Atom target;
    X11Atom property;
    X11Time time;
};

union X11Event {
    int type;
    X11AnyEvent xany;
    X11ConfigureEvent xconfigure;
    X11FocusChangeEvent xfocus;
    X11ClientMessageEvent xclient;
    X11PropertyEvent xproperty;
    X11MapEvent xmap;
    X11KeyEvent xkey;
    X11CrossingEvent xcrossing;
    X11SelectionRequestEvent xselectionrequest;
    X11SelectionEvent xselection;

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

struct X11Color {
    unsigned long pixel;
    unsigned short red;
    unsigned short green;
    unsigned short blue;
    char flags;
    char pad;
};

// XImage without the function pointers at the end (created by XCreateImage/XShmCreateImage, never by us)
struct X11Image {
    int width;
    int height;
    int xoffset;
    int format;
    char* data;
    int byte_order;
    int bitmap_unit;
    int bitmap_bit_order;
    int bitmap_pad;
    int depth;
    int bytes_per_line;
    int bits_per_pixel;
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

// BEGIN: X11/extensions/XShm.h
struct X11ShmSegmentInfo {
    unsigned long shmseg;
    int shmid;
    char* shmaddr;
    X11Bool read_only;
};
// END: X11/extensions/XShm.h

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
typedef int (*XWarpPointer_t)(void*, X11Window, X11Window, int, int, unsigned int, unsigned int, int, int);
typedef X11Bool (*XQueryPointer_t)(void*, X11Window, X11Window*, X11Window*, int*, int*, int*, int*, unsigned int*);
typedef X11Xid (*XCreateBitmapFromData_t)(void*, X11Window, const char*, unsigned int, unsigned int);
typedef X11Cursor (*XCreatePixmapCursor_t)(void*, X11Xid, X11Xid, X11Color*, X11Color*, unsigned int, unsigned int);
typedef int (*XFreePixmap_t)(void*, X11Xid);
typedef int (*XDefineCursor_t)(void*, X11Window, X11Cursor);
typedef int (*XUndefineCursor_t)(void*, X11Window);
typedef int (*XLookupString_t)(X11KeyEvent*, char*, int, unsigned long*, void*);
typedef unsigned long (*XkbKeycodeToKeysym_t)(void*, unsigned char, int, int);
typedef X11Bool (*XkbSetDetectableAutoRepeat_t)(void*, X11Bool, X11Bool*);
typedef int (*XRefreshKeyboardMapping_t)(X11Event*);
typedef char* (*XSetLocaleModifiers_t)(const char*);
typedef void* (*XOpenIM_t)(void*, void*, char*, char*);
typedef void* (*XCreateIC_t)(void*, ...);
typedef void (*XDestroyIC_t)(void*);
typedef void (*XSetICFocus_t)(void*);
typedef X11Bool (*XFilterEvent_t)(X11Event*, X11Window);
typedef int (*Xutf8LookupString_t)(void*, X11KeyEvent*, char*, int, unsigned long*, X11Status*);
typedef int (*XSetSelectionOwner_t)(void*, X11Atom, X11Window, X11Time);
typedef X11Window (*XGetSelectionOwner_t)(void*, X11Atom);
typedef int (*XConvertSelection_t)(void*, X11Atom, X11Atom, X11Atom, X11Window, X11Time);
typedef X11Bool (*XCheckTypedWindowEvent_t)(void*, X11Window, int, X11Event*);
typedef int (*XDeleteProperty_t)(void*, X11Window, X11Atom);
typedef void* (*XDefaultVisual_t)(void*, int);
typedef int (*XDefaultDepth_t)(void*, int);
typedef unsigned long (*XVisualIDFromVisual_t)(void*);
typedef void* (*XCreateGC_t)(void*, X11Xid, unsigned long, void*);
typedef int (*XFreeGC_t)(void*, void*);
typedef X11Image* (*XCreateImage_t)(void*, void*, unsigned int, int, int, char*, unsigned int, unsigned int, int, int);
typedef int (*XPutImage_t)(void*, X11Xid, void*, X11Image*, int, int, int, int, unsigned int, unsigned int);
typedef X11Image* (*XGetImage_t)(void*, X11Xid, int, int, unsigned int, unsigned int, unsigned long, int);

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
static XWarpPointer_t pXWarpPointer = NULL;
static XQueryPointer_t pXQueryPointer = NULL;
static XCreateBitmapFromData_t pXCreateBitmapFromData = NULL;
static XCreatePixmapCursor_t pXCreatePixmapCursor = NULL;
static XFreePixmap_t pXFreePixmap = NULL;
static XDefineCursor_t pXDefineCursor = NULL;
static XUndefineCursor_t pXUndefineCursor = NULL;
static XLookupString_t pXLookupString = NULL;
static XkbKeycodeToKeysym_t pXkbKeycodeToKeysym = NULL;
static XkbSetDetectableAutoRepeat_t pXkbSetDetectableAutoRepeat = NULL;
static XRefreshKeyboardMapping_t pXRefreshKeyboardMapping = NULL;
static XSetLocaleModifiers_t pXSetLocaleModifiers = NULL;
static XOpenIM_t pXOpenIM = NULL;
static XCreateIC_t pXCreateIC = NULL;
static XDestroyIC_t pXDestroyIC = NULL;
static XSetICFocus_t pXSetICFocus = NULL;
static XFilterEvent_t pXFilterEvent = NULL;
static Xutf8LookupString_t pXutf8LookupString = NULL;
static XSetSelectionOwner_t pXSetSelectionOwner = NULL;
static XGetSelectionOwner_t pXGetSelectionOwner = NULL;
static XConvertSelection_t pXConvertSelection = NULL;
static XCheckTypedWindowEvent_t pXCheckTypedWindowEvent = NULL;
static XDeleteProperty_t pXDeleteProperty = NULL;
static XDefaultVisual_t pXDefaultVisual = NULL;
static XDefaultDepth_t pXDefaultDepth = NULL;
static XVisualIDFromVisual_t pXVisualIDFromVisual = NULL;
static XCreateGC_t pXCreateGC = NULL;
static XFreeGC_t pXFreeGC = NULL;
static XCreateImage_t pXCreateImage = NULL;
static XPutImage_t pXPutImage = NULL;
static XGetImage_t pXGetImage = NULL;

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

// BEGIN: Dynamically load XShm (optional, used by the software renderer)
typedef X11Bool (*XShmQueryExtension_t)(void*);
typedef X11Image* (*XShmCreateImage_t)(void*, void*, unsigned int, int, char*, X11ShmSegmentInfo*, unsigned int, unsigned int);
typedef X11Status (*XShmAttach_t)(void*, X11ShmSegmentInfo*);
typedef X11Status (*XShmDetach_t)(void*, X11ShmSegmentInfo*);
typedef X11Status (*XShmPutImage_t)(void*, X11Xid, void*, X11Image*, int, int, int, int, unsigned int, unsigned int, X11Bool);

static XShmQueryExtension_t pXShmQueryExtension = NULL;
static XShmCreateImage_t pXShmCreateImage = NULL;
static XShmAttach_t pXShmAttach = NULL;
static XShmDetach_t pXShmDetach = NULL;
static XShmPutImage_t pXShmPutImage = NULL;

static LibraryHandle _xext_lib;
// END: Dynamically load XShm

static inline
void x11_lib_unload() NO_EXCEPT
{
    library_dyn_unload(&_xext_lib);
    pXShmQueryExtension = NULL;
    pXShmCreateImage = NULL;
    pXShmAttach = NULL;
    pXShmDetach = NULL;
    pXShmPutImage = NULL;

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
    pXWarpPointer = NULL;
    pXQueryPointer = NULL;
    pXCreateBitmapFromData = NULL;
    pXCreatePixmapCursor = NULL;
    pXFreePixmap = NULL;
    pXDefineCursor = NULL;
    pXUndefineCursor = NULL;
    pXLookupString = NULL;
    pXkbKeycodeToKeysym = NULL;
    pXkbSetDetectableAutoRepeat = NULL;
    pXRefreshKeyboardMapping = NULL;
    pXSetLocaleModifiers = NULL;
    pXOpenIM = NULL;
    pXCreateIC = NULL;
    pXDestroyIC = NULL;
    pXSetICFocus = NULL;
    pXFilterEvent = NULL;
    pXutf8LookupString = NULL;
    pXSetSelectionOwner = NULL;
    pXGetSelectionOwner = NULL;
    pXConvertSelection = NULL;
    pXCheckTypedWindowEvent = NULL;
    pXDeleteProperty = NULL;
    pXDefaultVisual = NULL;
    pXDefaultDepth = NULL;
    pXVisualIDFromVisual = NULL;
    pXCreateGC = NULL;
    pXFreeGC = NULL;
    pXCreateImage = NULL;
    pXPutImage = NULL;
    pXGetImage = NULL;
}

/**
 * Binds the functions of the loaded libraries (_x11_lib, _xrandr_lib, _xext_lib)
 *
 * The function pointers are per module (executable, every hot reloadable library)
 * -> the libraries of an application only bind them again with x11_lib_bind(), the executable owns the library handles
 *
 * @return bool True if all required functions of libX11 exist
 */
static inline
bool x11_functions_bind() NO_EXCEPT
{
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
    pXWarpPointer = (XWarpPointer_t) library_dyn_proc(_x11_lib, "XWarpPointer");
    pXQueryPointer = (XQueryPointer_t) library_dyn_proc(_x11_lib, "XQueryPointer");
    pXCreateBitmapFromData = (XCreateBitmapFromData_t) library_dyn_proc(_x11_lib, "XCreateBitmapFromData");
    pXCreatePixmapCursor = (XCreatePixmapCursor_t) library_dyn_proc(_x11_lib, "XCreatePixmapCursor");
    pXFreePixmap = (XFreePixmap_t) library_dyn_proc(_x11_lib, "XFreePixmap");
    pXDefineCursor = (XDefineCursor_t) library_dyn_proc(_x11_lib, "XDefineCursor");
    pXUndefineCursor = (XUndefineCursor_t) library_dyn_proc(_x11_lib, "XUndefineCursor");
    pXLookupString = (XLookupString_t) library_dyn_proc(_x11_lib, "XLookupString");
    pXkbKeycodeToKeysym = (XkbKeycodeToKeysym_t) library_dyn_proc(_x11_lib, "XkbKeycodeToKeysym");
    pXkbSetDetectableAutoRepeat = (XkbSetDetectableAutoRepeat_t) library_dyn_proc(_x11_lib, "XkbSetDetectableAutoRepeat");
    pXRefreshKeyboardMapping = (XRefreshKeyboardMapping_t) library_dyn_proc(_x11_lib, "XRefreshKeyboardMapping");
    pXSetLocaleModifiers = (XSetLocaleModifiers_t) library_dyn_proc(_x11_lib, "XSetLocaleModifiers");
    pXOpenIM = (XOpenIM_t) library_dyn_proc(_x11_lib, "XOpenIM");
    pXCreateIC = (XCreateIC_t) library_dyn_proc(_x11_lib, "XCreateIC");
    pXDestroyIC = (XDestroyIC_t) library_dyn_proc(_x11_lib, "XDestroyIC");
    pXSetICFocus = (XSetICFocus_t) library_dyn_proc(_x11_lib, "XSetICFocus");
    pXFilterEvent = (XFilterEvent_t) library_dyn_proc(_x11_lib, "XFilterEvent");
    pXutf8LookupString = (Xutf8LookupString_t) library_dyn_proc(_x11_lib, "Xutf8LookupString");
    pXSetSelectionOwner = (XSetSelectionOwner_t) library_dyn_proc(_x11_lib, "XSetSelectionOwner");
    pXGetSelectionOwner = (XGetSelectionOwner_t) library_dyn_proc(_x11_lib, "XGetSelectionOwner");
    pXConvertSelection = (XConvertSelection_t) library_dyn_proc(_x11_lib, "XConvertSelection");
    pXCheckTypedWindowEvent = (XCheckTypedWindowEvent_t) library_dyn_proc(_x11_lib, "XCheckTypedWindowEvent");
    pXDeleteProperty = (XDeleteProperty_t) library_dyn_proc(_x11_lib, "XDeleteProperty");
    pXDefaultVisual = (XDefaultVisual_t) library_dyn_proc(_x11_lib, "XDefaultVisual");
    pXDefaultDepth = (XDefaultDepth_t) library_dyn_proc(_x11_lib, "XDefaultDepth");
    pXVisualIDFromVisual = (XVisualIDFromVisual_t) library_dyn_proc(_x11_lib, "XVisualIDFromVisual");
    pXCreateGC = (XCreateGC_t) library_dyn_proc(_x11_lib, "XCreateGC");
    pXFreeGC = (XFreeGC_t) library_dyn_proc(_x11_lib, "XFreeGC");
    pXCreateImage = (XCreateImage_t) library_dyn_proc(_x11_lib, "XCreateImage");
    pXPutImage = (XPutImage_t) library_dyn_proc(_x11_lib, "XPutImage");
    pXGetImage = (XGetImage_t) library_dyn_proc(_x11_lib, "XGetImage");

    if (!pXInitThreads || !pXOpenDisplay || !pXCloseDisplay || !pXDefaultScreen || !pXRootWindow
        || !pXDisplayWidth || !pXDisplayHeight || !pXCreateSimpleWindow || !pXDestroyWindow || !pXSelectInput
        || !pXStoreName || !pXInternAtom || !pXSetWMProtocols || !pXSetWMNormalHints || !pXChangeProperty
        || !pXGetWindowProperty || !pXFree || !pXMapRaised || !pXUnmapWindow || !pXMoveResizeWindow
        || !pXIconifyWindow || !pXSendEvent || !pXFlush || !pXSync || !pXCheckIfEvent
        || !pXGetGeometry || !pXTranslateCoordinates || !pXGetInputFocus || !pXGrabPointer
        || !pXUngrabPointer || !pXSetErrorHandler || !pXResourceManagerString
        || !pXWarpPointer || !pXQueryPointer || !pXCreateBitmapFromData || !pXCreatePixmapCursor || !pXFreePixmap
        || !pXDefineCursor || !pXUndefineCursor || !pXLookupString || !pXkbKeycodeToKeysym || !pXkbSetDetectableAutoRepeat
        || !pXRefreshKeyboardMapping || !pXSetLocaleModifiers || !pXOpenIM || !pXCreateIC || !pXDestroyIC
        || !pXSetICFocus || !pXFilterEvent || !pXutf8LookupString || !pXSetSelectionOwner || !pXGetSelectionOwner
        || !pXConvertSelection || !pXCheckTypedWindowEvent || !pXDeleteProperty || !pXDefaultVisual || !pXDefaultDepth
        || !pXVisualIDFromVisual || !pXCreateGC || !pXFreeGC || !pXCreateImage || !pXPutImage || !pXGetImage
    ) {
        LOG_1("[ERROR] X11: Missing functions in libX11");

        return false;
    }

    if (_xrandr_lib) {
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
            pXRRQueryExtension = NULL;
        }
    }

    if (_xext_lib) {
        pXShmQueryExtension = (XShmQueryExtension_t) library_dyn_proc(_xext_lib, "XShmQueryExtension");
        pXShmCreateImage = (XShmCreateImage_t) library_dyn_proc(_xext_lib, "XShmCreateImage");
        pXShmAttach = (XShmAttach_t) library_dyn_proc(_xext_lib, "XShmAttach");
        pXShmDetach = (XShmDetach_t) library_dyn_proc(_xext_lib, "XShmDetach");
        pXShmPutImage = (XShmPutImage_t) library_dyn_proc(_xext_lib, "XShmPutImage");

        if (!pXShmQueryExtension || !pXShmCreateImage || !pXShmAttach || !pXShmDetach || !pXShmPutImage) {
            LOG_1("[WARNING] X11: Missing functions in libXext");
            pXShmQueryExtension = NULL;
        }
    }

    return true;
}

/**
 * Binds the functions of libraries that were loaded by a different module of the application (e.g. the executable)
 *
 * @param LibraryHandle x11     libX11
 * @param LibraryHandle xrandr  libXrandr (may be NULL)
 * @param LibraryHandle xext    libXext (may be NULL)
 *
 * @return bool
 */
static inline
bool x11_lib_bind(LibraryHandle x11, LibraryHandle xrandr, LibraryHandle xext) NO_EXCEPT
{
    _x11_lib = x11;
    _xrandr_lib = xrandr;
    _xext_lib = xext;

    return x11_functions_bind();
}

/**
 * Loads libX11 (required), libXrandr + libXext (optional)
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

    if (!library_dyn_load(&_xrandr_lib, "libXrandr.so.2")) {
        library_dyn_load(&_xrandr_lib, "libXrandr.so");
    }

    if (!library_dyn_load(&_xext_lib, "libXext.so.6")) {
        library_dyn_load(&_xext_lib, "libXext.so");
    }

    if (!x11_functions_bind()) {
        x11_lib_unload();

        return false;
    }

    // The window is also used by other threads (e.g. the render thread for the vulkan/opengl surface)
    // WARNING: Must be the first Xlib call
    pXInitThreads();

    return true;
}

#endif
