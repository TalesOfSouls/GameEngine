/**
 * Copies the finished frame for a screenshot (FrameCapture.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_FRAME_CAPTURE_H
#define COMS_GPUAPI_SOFTWARE_FRAME_CAPTURE_H

#include "../../stdlib/Stdlib.h"
#include "../../system/FrameCapture.h"
#include "SoftwareRenderer.h"

/**
 * Copies the visible part of the color buffer, stretched to the size of the window (nearest pixel)
 */
static inline
void soft_present_copy(const SoftRenderer* const __restrict r, byte* const __restrict pixels, int32 stride, int32 width, int32 height) NO_EXCEPT
{
    // 16.16 fixed point
    const uint32 step_x = (uint32) (((uint64) r->width << 16) / (uint32) width);

    int32 last_src_y = -1;
    for (int32 y = 0; y < height; ++y) {
        const int32 src_y = (int32) ((int64) y * r->height / height);
        uint32* const dst = (uint32 *) (pixels + (size_t) y * stride);

        if (src_y == last_src_y) {
            // Same source row (upscaling)
            memcpy(dst, pixels + (size_t) (y - 1) * stride, (size_t) width * sizeof(uint32));

            continue;
        }

        last_src_y = src_y;
        const uint32* const src = (const uint32 *) r->color + (size_t) src_y * r->buffer_width;

        if (width == r->width) {
            memcpy(dst, src, (size_t) width * sizeof(uint32));

            continue;
        }

        uint32 src_x = step_x >> div_pow2(2);
        for (int32 x = 0; x < width; ++x) {
            dst[x] = src[src_x >> 16];
            src_x += step_x;
        }
    }
}

/**
 * Must be called right before soft_present(), nothing happens without a request
 *
 * @param const SoftRenderer*   r       Renderer
 * @param FrameCapture*         capture Request (Window::frame_capture)
 * @param int32                 width   Window client width
 * @param int32                 height  Window client height
 *
 * @return void
 */
static inline
void soft_frame_capture(const SoftRenderer* const __restrict r, FrameCapture* const __restrict capture, int32 width, int32 height) NO_EXCEPT
{
    if (!frame_capture_begin(capture, width, height)) LIKELY {
        return;
    }

    soft_present_copy(r, capture->pixels, width * (int32) sizeof(uint32), width, height);
    frame_capture_end(capture, true, IMAGE_SETTING_PIXEL_BGR | 4);
}

#endif
