/**
 * Vertical synchronization of a Wayland window
 *
 * The drivers wait for the frame callback of the compositor if vsync is on (eglSwapBuffers(), vkQueuePresentKHR()).
 * The compositor doesn't send it while the window is hidden (other workspace, minimized, covered) -> the render thread
 * would be blocked until the window is visible again, e.g. the application couldn't be closed.
 *
 * Therefore the drivers never wait (swap interval 0, mailbox) and we wait for the frame callback with a time limit.
 * There is no tearing without vsync either, the compositor always shows complete frames.
 *
 * The render thread receives the callback itself (own event queue) -> it doesn't depend on the window thread,
 * which e.g. waits for the render thread while the application is closed.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_WAYLAND_FRAME_H
#define COMS_PLATFORM_LINUX_WAYLAND_FRAME_H

#include <poll.h>

#include "../../stdlib/Stdlib.h"
#include "DisplayServer.cpp"
#include "TimeUtils.h"
#include "Window.h"

// Max. time of a frame = frame time of a hidden window, must be longer than a frame of the slowest monitor
#define WL_WINDOW_FRAME_TIMEOUT_MS 100

/**
 * Waits for the requested frame callback (render thread)
 *
 * @param DisplayServer* server Connection
 *
 * @return bool false = timeout (hidden window) or the connection is lost
 */
static inline
bool wl_window_frame_wait(DisplayServer* const server) NO_EXCEPT
{
    void* const display = server->wl_display;
    const uint64 end = time_mu() + WL_WINDOW_FRAME_TIMEOUT_MS * MILLI_MICRO;

    while (true) {
        // Events that were already read (e.g. by the window thread) must be dispatched before we can read
        while (pWlDisplayPrepareReadQueue(display, server->wl_frame_queue) != 0) {
            if (pWlDisplayDispatchQueuePending(display, server->wl_frame_queue) < 0) {
                return false;
            }
        }

        // From here on we must read or cancel, the other threads can't finish their read otherwise
        const uint64 now = time_mu();
        if (!server->wl_frame_callback || now >= end) {
            pWlDisplayCancelRead(display);

            return !server->wl_frame_callback;
        }

        pWlDisplayFlush(display);

        pollfd fd = {};
        fd.fd = pWlDisplayGetFd(display);
        fd.events = POLLIN;

        // + 1: rounded up
        if (poll(&fd, 1, (int32) ((end - now) / MILLI_MICRO) + 1) > 0) {
            if (pWlDisplayReadEvents(display) < 0) {
                return false;
            }
        } else {
            pWlDisplayCancelRead(display);
        }

        if (pWlDisplayDispatchQueuePending(display, server->wl_frame_queue) < 0) {
            return false;
        }
    }
}

/**
 * Waits until the compositor wants a new frame, must be called right before every present with vsync (render thread)
 *
 * @param const WindowPlatform* platform_window Window (Wayland)
 *
 * @return void
 */
static inline
void wl_window_frame_sync(const WindowPlatform* const platform_window) NO_EXCEPT
{
    if (!platform_window->wl_surface || !display_server_bind(platform_window->display_server)) {
        return;
    }

    DisplayServer* const server = _display_server;

    // Hidden: the callback stays requested, it arrives once the window is visible again
    if (server->wl_frame_callback && !wl_window_frame_wait(server)) {
        return;
    }

    // The wrapper assigns the callback to our queue, the surface itself stays in the queue of the window thread
    void* const surface = pWlProxyCreateWrapper(platform_window->wl_surface);
    if (!surface) {
        return;
    }

    pWlProxySetQueue(surface, server->wl_frame_queue);

    // Part of the next commit of the surface = the present that follows
    server->wl_frame_callback = wl_surface_frame(surface);
    pWlProxyWrapperDestroy(surface);

    if (server->wl_frame_callback) {
        wl_listener_add(server->wl_frame_callback, server->wl_frame_listener, server);
    }
}

#endif
