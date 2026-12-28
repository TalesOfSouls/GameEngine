/**
 * Decoded picture of a video
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_FRAME_H
#define COMS_VIDEO_FRAME_H

#include "../stdlib/Stdlib.h"

// Y, Cb, Cr
#define VIDEO_PLANE_COUNT 3

// The brightness (Y) has the full resolution, the colors (Cb, Cr) have half the width and height (4:2:0)
struct VideoFrame {
    // The memory belongs to the decoder
    // 1 byte per sample, 2 bytes if bit_depth > 8
    const byte* planes[VIDEO_PLANE_COUNT];

    // Bytes between two rows
    int32 strides[VIDEO_PLANE_COUNT];

    int32 width;
    int32 height;
    int32 bit_depth;

    // Microseconds since the start of the video at which the frame has to be shown
    uint64 time;
};

/**
 * Width or height of a plane
 *
 * @param int32 size    Width or height of the frame
 * @param int32 plane   Plane (0 = Y, 1 = Cb, 2 = Cr)
 *
 * @return int32
 */
CONSTEXPR FORCE_INLINE
int32 video_plane_size(int32 size, int32 plane) NO_EXCEPT
{
    return plane ? (size + 1) / 2 : size;
}

#endif
