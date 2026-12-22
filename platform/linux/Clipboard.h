/**
 * Clipboard text (X11 selection/wayland data device), same api as platform/win32/Clipboard.h
 *
 * Linux has no central clipboard: the application that copied a text sends it to the application that pastes it
 * -> the copied text is kept in the DisplayServer, window_events_process() answers the requests of other applications
 * -> the text is gone once the application closes (unless the desktop has a clipboard manager)
 *
 * Only works with an open window (display_server_bind() in libraries), must be called on the window thread.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_CLIPBOARD_H
#define COMS_PLATFORM_LINUX_CLIPBOARD_H

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"
#include "../../utils/TimeUtils.h"
#include "DisplayServer.h"

// Max. time we wait for the application that owns the clipboard
#define CLIPBOARD_TIMEOUT_MS 250

/**
 * Length without a cut off utf8 character at the end
 */
static inline
int32 clipboard_text_length(const char* const text, int32 length, int32 max_length) NO_EXCEPT
{
    if (length <= max_length) {
        return length;
    }

    // The first byte that is cut off is a continuation byte -> remove the whole character
    length = max_length;
    while (length > 0 && ((byte) text[length] & 0xC0) == 0x80) {
        --length;
    }

    return length;
}

static inline
int32 clipboard_x11_get(char* const text, int32 max_length) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (!server->x11_input_window || !pXGetSelectionOwner(server->x11_display, server->atom_clipboard)) {
        return 0;
    }

    pXConvertSelection(
        server->x11_display, server->atom_clipboard, server->atom_utf8_string, server->atom_clipboard_data,
        server->x11_input_window, server->x11_input_time
    );
    pXFlush(server->x11_display);

    X11Event event;
    bool received = false;
    const uint64 end = time_mu() + CLIPBOARD_TIMEOUT_MS * MILLI_MICRO;
    while (!(received = pXCheckTypedWindowEvent(server->x11_display, server->x11_input_window, X11_SELECTION_NOTIFY, &event) != 0)
        && time_mu() < end
    ) {
        thread_usleep(1000);
    }

    // No text or the owner doesn't answer
    if (!received || !event.xselection.property) {
        return 0;
    }

    X11Atom type;
    int format;
    unsigned long count;
    unsigned long after;
    unsigned char* data = NULL;

    // The length is in 32 bit units
    if (pXGetWindowProperty(
            server->x11_display, server->x11_input_window, server->atom_clipboard_data,
            0, max_length / 4 + 1, 0, X11_ANY_PROPERTY_TYPE,
            &type, &format, &count, &after, &data
        ) != X11_SUCCESS || !data
    ) {
        return 0;
    }

    // Other types: INCR = very large texts that are sent in several parts (not supported)
    int32 length = 0;
    if (type == server->atom_utf8_string && format == 8) {
        length = clipboard_text_length((const char *) data, (int32) count, max_length - 1);
        memcpy(text, data, (size_t) length);
    }

    pXFree(data);
    pXDeleteProperty(server->x11_display, server->x11_input_window, server->atom_clipboard_data);
    pXFlush(server->x11_display);

    return length;
}

static inline
int32 clipboard_wayland_get(char* const text, int32 max_length) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (!server->wl_data_offer || !server->wl_data_offer_text) {
        return 0;
    }

    int32 fds[2];
    if (pipe2(fds, O_CLOEXEC | O_NONBLOCK) != 0) {
        return 0;
    }

    wl_data_offer_receive(server->wl_data_offer, "text/plain;charset=utf-8", fds[1]);
    pWlDisplayFlush(server->wl_display);
    close(fds[1]);

    int32 length = 0;
    const uint64 end = time_mu() + CLIPBOARD_TIMEOUT_MS * MILLI_MICRO;
    while (length < max_length) {
        const uint64 time = time_mu();
        if (time >= end) {
            break;
        }

        pollfd fd = {};
        fd.fd = fds[0];
        fd.events = POLLIN;
        if (poll(&fd, 1, (int32) ((end - time) / MILLI_MICRO) + 1) <= 0) {
            continue;
        }

        const ssize_t bytes = read(fds[0], text + length, (size_t) (max_length - length));
        if (bytes > 0) {
            length += (int32) bytes;
        } else if (bytes == 0 || (errno != EINTR && errno != EAGAIN)) {
            // End of the text
            break;
        }
    }

    close(fds[0]);

    return clipboard_text_length(text, length, max_length - 1);
}

/**
 * Copies the clipboard text
 *
 * @param char* text        Text (utf8, zero terminated)
 * @param int32 max_length  Size of text
 *
 * @return int32 Length of the text, 0 = no text
 */
inline
int32 clipboard_get(char* const text, int32 max_length) NO_EXCEPT
{
    if (max_length <= 0) {
        return 0;
    }

    int32 length = 0;
    if (_display_server->clipboard_owned) {
        // Our own text
        length = clipboard_text_length(_display_server->clipboard_text, _display_server->clipboard_length, max_length - 1);
        memcpy(text, _display_server->clipboard_text, (size_t) length);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        length = clipboard_x11_get(text, max_length);
    } else if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        length = clipboard_wayland_get(text, max_length);
    }

    text[length] = '\0';

    return length;
}

/**
 * Sets the clipboard text
 *
 * @param const char*   text    Text (utf8)
 * @param int32         length  Length of the text
 *
 * @return bool false if there is no window or the text is too long
 */
inline
bool clipboard_set(const char* const text, int32 length) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (server->type == DISPLAY_SERVER_TYPE_NONE
        || length < 0 || length >= (int32) sizeof(server->clipboard_text)
    ) {
        return false;
    }

    memcpy(server->clipboard_text, text, (size_t) length);
    server->clipboard_text[length] = '\0';
    server->clipboard_length = length;

    if (server->type == DISPLAY_SERVER_TYPE_X11) {
        if (!server->x11_input_window) {
            return false;
        }

        pXSetSelectionOwner(server->x11_display, server->atom_clipboard, server->x11_input_window, server->x11_input_time);
        pXFlush(server->x11_display);
        server->clipboard_owned = pXGetSelectionOwner(server->x11_display, server->atom_clipboard) == server->x11_input_window;
    } else {
        // Published by window_events_process()
        server->clipboard_publish = true;
        server->clipboard_owned = true;
    }

    return server->clipboard_owned;
}

#endif
