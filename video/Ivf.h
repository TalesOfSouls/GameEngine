/**
 * IVF video files (*.ivf), the container of the raw frames of a video
 *
 * File layout (little endian, no padding)
 *
 *      offset  size    type        field
 *      0       4       char[4]     signature "DKIF"
 *      4       2       uint16      version (0)
 *      6       2       uint16      size of this header (32)
 *      8       4       char[4]     codec (e.g. "AV01")
 *      12      2       uint16      width in pixels
 *      14      2       uint16      height in pixels
 *      16      4       uint32      time base: ticks per second
 *      20      4       uint32      time base: seconds per tick
 *      24      4       uint32      amount of frames, not reliable (0 or wrong in files of some encoders)
 *      28      4       uint32      unused
 *      32      ...                 frames
 *
 * Frame
 *
 *      offset  size    type        field
 *      0       4       uint32      size of the frame data
 *      4       8       uint64      time of the frame in ticks
 *      12      ...     byte[]      frame data of the codec
 *
 * The file only contains the picture, the sound is an audio asset.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_IVF_H
#define COMS_VIDEO_IVF_H

#include "../stdlib/Stdlib.h"

#define IVF_HEADER_SIZE 32
#define IVF_FRAME_HEADER_SIZE 12

// Signature + codecs as they are read as little endian uint32
#define IVF_FOURCC(a, b, c, d) \
    ((uint32) (a) | ((uint32) (b) << 8) | ((uint32) (c) << 16) | ((uint32) (d) << 24))

#define IVF_SIGNATURE IVF_FOURCC('D', 'K', 'I', 'F')

struct IvfHeader {
    uint32 codec;
    uint32 header_size;
    int32 width;
    int32 height;

    // Seconds of a frame = time * time_scale / time_rate
    uint32 time_rate;
    uint32 time_scale;
};

struct IvfFrameHeader {
    uint32 size;
    uint64 time;
};

/**
 * Reads the header of an IVF file
 *
 * @param const byte*   data    First IVF_HEADER_SIZE bytes of the file
 * @param IvfHeader*    header  Output header
 *
 * @return bool false = not an IVF file or damaged
 */
static inline
bool ivf_header_from_data(const byte data[IVF_HEADER_SIZE], IvfHeader* const header) NO_EXCEPT
{
    uint32 signature;
    uint16 header_size;
    uint16 width;
    uint16 height;

    const byte* pos = read_le(data, &signature);
    pos += sizeof(uint16);
    pos = read_le(pos, &header_size);
    pos = read_le(pos, &header->codec);
    pos = read_le(pos, &width);
    pos = read_le(pos, &height);
    pos = read_le(pos, &header->time_rate);
    read_le(pos, &header->time_scale);

    header->header_size = header_size;
    header->width = width;
    header->height = height;

    return signature == IVF_SIGNATURE
        && header_size >= IVF_HEADER_SIZE
        && width && height
        && header->time_rate && header->time_scale;
}

/**
 * Reads the header of a frame
 *
 * @param const byte*       data    IVF_FRAME_HEADER_SIZE bytes in front of the frame data
 * @param IvfFrameHeader*   frame   Output header
 *
 * @return void
 */
static inline
void ivf_frame_header_from_data(const byte data[IVF_FRAME_HEADER_SIZE], IvfFrameHeader* const frame) NO_EXCEPT
{
    const byte* const pos = read_le(data, &frame->size);
    read_le(pos, &frame->time);
}

/**
 * Converts the time of a frame
 *
 * @param const IvfHeader*  header  Header of the file
 * @param uint64            time    Time in ticks
 *
 * @return uint64 Microseconds since the start of the video
 */
static inline
uint64 ivf_time_mu(const IvfHeader* const header, uint64 time) NO_EXCEPT
{
    return time * header->time_scale * 1000000 / header->time_rate;
}

#endif
