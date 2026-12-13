/**
 * Presents the frame of the software renderer in an Android native window
 *
 * The buffers of the window get the size of the frame -> the compositor stretches them to the window (no scaling here).
 * The renderer writes BGRX (windows DIB layout), android only guarantees RGBA_8888 -> red + blue are swapped.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_ANDROID_PRESENT_H
#define COMS_GPUAPI_SOFTWARE_ANDROID_PRESENT_H

#include "../../../stdlib/Stdlib.h"
#include "../SoftwareRenderer.h"

#include <android/native_window.h>

/**
 * Copies the visible part of the color buffer into the window
 *
 * @param const SoftRenderer*   r       Renderer
 * @param ANativeWindow*        window  Native window (NULL = the app is in the background, nothing happens)
 * @param int32                 width   Window client width (unused, the compositor scales)
 * @param int32                 height  Window client height (unused, the compositor scales)
 *
 * @return void
 */
static inline
void soft_present(const SoftRenderer* const r, ANativeWindow* const window, int32 width, int32 height) NO_EXCEPT
{
    PSEUDO_USE(width);
    PSEUDO_USE(height);

    // soft_resize() before the first frame
    ASSERT_TRUE(r->color);

    if (!window || r->width <= 0 || r->height <= 0) {
        return;
    }

    if (ANativeWindow_getWidth(window) != r->width
        || ANativeWindow_getHeight(window) != r->height
        || ANativeWindow_getFormat(window) != AHARDWAREBUFFER_FORMAT_R8G8B8X8_UNORM
    ) {
        ANativeWindow_setBuffersGeometry(window, r->width, r->height, AHARDWAREBUFFER_FORMAT_R8G8B8X8_UNORM);
    }

    ANativeWindow_Buffer buffer;
    if (ANativeWindow_lock(window, &buffer, NULL) != 0) {
        return;
    }

    const int32 rows = oms_min(buffer.height, r->height);
    const int32 columns = oms_min(buffer.width, r->width);

    for (int32 y = 0; y < rows; ++y) {
        const uint32* src = (const uint32 *) r->color + (size_t) y * r->buffer_width;
        uint32* dst = (uint32 *) buffer.bits + (size_t) y * buffer.stride;

        for (int32 x = 0; x < columns; ++x) {
            // BGRX -> RGBX (little endian: 0xXXRRGGBB -> 0xXXBBGGRR)
            const uint32 c = src[x];
            dst[x] = (c & 0xFF00FF00) | ((c & 0x00FF0000) >> 16) | ((c & 0x000000FF) << 16);
        }
    }

    ANativeWindow_unlockAndPost(window);
}

#endif
