/**
 * Decoded frames that wait until they are shown
 *
 * One thread decodes (write), one other thread shows the frames (read). The shown frame stays in the ring until the next
 * one is due, the reader can upload it again at any time.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_FRAME_RING_H
#define COMS_VIDEO_FRAME_RING_H

#include "../stdlib/Stdlib.h"
#include "VideoFrame.h"

#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

// Frames that are decoded ahead, must be a power of 2
// A 4K frame has 12 MB (8 bit) or 24 MB (10 bit)
#define VIDEO_FRAME_RING_SIZE 8
static_assert(OMS_IS_POW2(VIDEO_FRAME_RING_SIZE), "Used with MODULO_2");

struct VideoFrameRing {
    VideoFrame frames[VIDEO_FRAME_RING_SIZE];

    // Decoded frames since the start of the video, only changed by the decoding thread
    uint32 write;

    // Number of the shown frame, only changed by the reading thread
    uint32 read;
};

/**
 * Slot of the next frame
 *
 * @param const VideoFrameRing* ring Ring (decoding thread)
 *
 * @return int32 -1 = the ring is full
 */
static inline
int32 video_ring_slot_free(const VideoFrameRing* const ring) NO_EXCEPT
{
    return ring->write - atomic_get_acquire(&ring->read) < VIDEO_FRAME_RING_SIZE
        ? (int32) MODULO_2(ring->write, VIDEO_FRAME_RING_SIZE)
        : -1;
}

/**
 * Hands the frame in the slot of video_ring_slot_free() over to the reading thread
 *
 * @param VideoFrameRing* ring Ring (decoding thread)
 *
 * @return void
 */
static inline
void video_ring_publish(VideoFrameRing* const ring) NO_EXCEPT
{
    atomic_set_release(&ring->write, ring->write + 1);
}

/**
 * Frame that has to be shown now, late frames are skipped
 *
 * The first frame is shown right away, also before the start of the video.
 *
 * @param VideoFrameRing*   ring    Ring (reading thread)
 * @param int64             time    Microseconds since the start of the video, negative = not started yet
 * @param uint32*           number  Number of the returned frame
 *
 * @return const VideoFrame* NULL = nothing is decoded yet
 */
static inline
const VideoFrame* video_ring_frame_due(
    VideoFrameRing* const __restrict ring,
    int64 time,
    uint32* const __restrict number
) NO_EXCEPT
{
    const uint32 write = atomic_get_acquire(&ring->write);
    if (!write) {
        return NULL;
    }

    uint32 read = ring->read;
    while (read + 1 != write
        && (int64) ring->frames[MODULO_2(read + 1, VIDEO_FRAME_RING_SIZE)].time <= time
    ) {
        ++read;
    }

    // The slots of the skipped frames can be decoded into again
    if (read != ring->read) {
        atomic_set_release(&ring->read, read);
    }

    *number = read;

    return &ring->frames[MODULO_2(read, VIDEO_FRAME_RING_SIZE)];
}

#endif
