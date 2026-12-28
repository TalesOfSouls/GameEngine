/**
 * Copies the next frame of the renderer into an image (e.g. for a screenshot)
 *
 * The renderer copies its own finished frame right before it is presented -> works the same way with every window
 * system and never contains other windows. The alternative is window_screenshot(), it asks the window system.
 *
 *      window/update thread    frame_capture_request()     IDLE -> REQUESTED, waits for DONE/FAILED -> IDLE
 *      render thread           frame_capture_begin()       REQUESTED -> RUNNING
 *                              frame_capture_end()         RUNNING -> DONE/FAILED
 *
 * The request is part of the window: it is shared by the executable + all hot reloadable libraries.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SYSTEM_FRAME_CAPTURE_H
#define COMS_SYSTEM_FRAME_CAPTURE_H

#include "../stdlib/Stdlib.h"
#include "../image/Image.h"
#include "../thread/Atomic.h"
#if _WIN32
    #include "../platform/win32/TimeUtils.h"
    #include "../platform/win32/Sleep.h"
#elif __linux__
    #include "../platform/linux/TimeUtils.h"
#endif

// Max. time until the renderer starts the capture, e.g. a hidden/minimized window doesn't get new frames
#define FRAME_CAPTURE_TIMEOUT_MS 3000

enum FrameCaptureState : uint32 {
    FRAME_CAPTURE_STATE_IDLE,
    FRAME_CAPTURE_STATE_REQUESTED,

    // The renderer writes the pixels
    FRAME_CAPTURE_STATE_RUNNING,
    FRAME_CAPTURE_STATE_DONE,
    FRAME_CAPTURE_STATE_FAILED,
};

struct FrameCapture {
    // @type FrameCaptureState
    atomic<uint32> state;

    // Size + memory (width * height * 4 bytes) of the image
    int32 width;
    int32 height;
    byte* pixels;

    // Output: pixel format
    // @type ImageSettingType
    byte image_settings;
};

/**
 * Requests the next frame of the renderer + waits for it (one thread at a time, not the render thread)
 *
 * @param FrameCapture* capture Request (Window::frame_capture)
 * @param Image*        image   Size of the client area + pixel memory (width * height * 4 bytes),
 *                              output: pixels + image_settings
 *
 * @return bool false if there was no frame in time or the renderer couldn't read it
 */
static inline
bool frame_capture_request(FrameCapture* const __restrict capture, Image* const __restrict image) NO_EXCEPT
{
    // Only written while the state is IDLE, the renderer reads them after REQUESTED
    capture->pixels = image->pixels;
    capture->width = (int32) image->width;
    capture->height = (int32) image->height;
    capture->state.store(FRAME_CAPTURE_STATE_REQUESTED, memory_order_release);

    const uint64 end = time_mu() + FRAME_CAPTURE_TIMEOUT_MS * MILLI_MICRO;
    while (true) {
        const uint32 state = capture->state.load(memory_order_acquire);
        if (state == FRAME_CAPTURE_STATE_DONE || state == FRAME_CAPTURE_STATE_FAILED) {
            image->image_settings = capture->image_settings;
            capture->state.store(FRAME_CAPTURE_STATE_IDLE, memory_order_release);

            return state == FRAME_CAPTURE_STATE_DONE;
        }

        // A running capture can't be cancelled, the renderer writes into the pixels
        uint32 expected = FRAME_CAPTURE_STATE_REQUESTED;
        if (time_mu() >= end && capture->state.compare_exchange_strong(expected, FRAME_CAPTURE_STATE_IDLE)) {
            return false;
        }

        thread_usleep(500);
    }
}

/**
 * Takes the open request (render thread, before the frame is presented)
 *
 * @param FrameCapture* capture Request (Window::frame_capture)
 * @param int32         width   Size of the frame, a request of another size stays open (the window was just resized)
 * @param int32         height
 *
 * @return bool false = nothing to do, otherwise frame_capture_end() must follow
 */
static inline
bool frame_capture_begin(FrameCapture* const capture, int32 width, int32 height) NO_EXCEPT
{
    // The common case, one relaxed read per frame
    if (capture->state.load(memory_order_relaxed) != FRAME_CAPTURE_STATE_REQUESTED) LIKELY {
        return false;
    }

    uint32 expected = FRAME_CAPTURE_STATE_REQUESTED;
    if (!capture->state.compare_exchange_strong(expected, FRAME_CAPTURE_STATE_RUNNING)) {
        return false;
    }

    if (capture->width != width || capture->height != height) {
        capture->state.store(FRAME_CAPTURE_STATE_REQUESTED, memory_order_release);

        return false;
    }

    return true;
}

/**
 * Completes the request (render thread)
 *
 * @param FrameCapture* capture         Request
 * @param bool          success         The pixels were written (width * height * 4 bytes)
 * @param uint32        image_settings  Pixel format (ImageSettingType)
 *
 * @return void
 */
static inline
void frame_capture_end(FrameCapture* const capture, bool success, uint32 image_settings) NO_EXCEPT
{
    capture->image_settings = (byte) image_settings;
    capture->state.store(success ? FRAME_CAPTURE_STATE_DONE : FRAME_CAPTURE_STATE_FAILED, memory_order_release);
}

/**
 * Fails the open request immediately if the renderer has no frame for the window (render thread, e.g. VR headset)
 *
 * @param FrameCapture* capture Request (Window::frame_capture)
 *
 * @return void
 */
static inline
void frame_capture_reject(FrameCapture* const capture) NO_EXCEPT
{
    uint32 expected = FRAME_CAPTURE_STATE_REQUESTED;
    capture->state.compare_exchange_strong(expected, FRAME_CAPTURE_STATE_FAILED);
}

#endif
