/**
 * Presents the color buffer of the software rasterizer in a window (GDI)
 *
 * The color buffer is BGRA8, top-down = the layout of a 32 bit top-down DIB -> no conversion.
 * The buffer is stretched to the window size (render scale).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_WIN32_PRESENT_H
#define COMS_GPUAPI_SOFTWARE_WIN32_PRESENT_H

#include <windows.h>
#include "../../../stdlib/Stdlib.h"
#include "../SoftwareRenderer.h"

/**
 * Copies the visible part of the color buffer into the window
 *
 * @param const SoftRenderer*   r       Renderer
 * @param HDC                   hdc     Device context of the window
 * @param int32                 width   Window client width
 * @param int32                 height  Window client height
 *
 * @return void
 */
static inline
void soft_present(const SoftRenderer* const r, HDC hdc, int32 width, int32 height) NO_EXCEPT
{
    ASSERT_TRUE(hdc);

    // soft_resize() before the first frame
    ASSERT_TRUE(r->color);

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = r->buffer_width;

    // Negative = top-down
    // The height is the visible height: StretchDIBits measures the source rectangle of top-down DIBs from
    // the bottom, with the full height there is no difference
    info.bmiHeader.biHeight = -r->height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    if (width != r->width || height != r->height) {
        SetStretchBltMode(hdc, COLORONCOLOR);
    }

    StretchDIBits(
        hdc,
        0, 0, width, height,
        0, 0, r->width, r->height,
        r->color, &info,
        DIB_RGB_COLORS, SRCCOPY
    );
}

#endif
