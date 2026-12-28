/**
 * AV1 decoder (dav1d, EngineDependencies/dav1d)
 *
 * dav1d keeps the memory of a picture until all references are released, every slot of the frame ring holds one.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_DECODER_AV1_C
#define COMS_VIDEO_DECODER_AV1_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../../EngineDependencies/dav1d/include/dav1d/dav1d.h"
#include "VideoDecoder.h"

struct VideoDecoderAv1 {
    Dav1dContext* context;

    // Compressed frame that dav1d didn't take completely
    Dav1dData data;

    // Pictures of the frame ring
    Dav1dPicture pictures[VIDEO_FRAME_RING_SIZE];

    // The whole file was read, only the frames inside of dav1d are left
    bool is_flushing;
};

static_assert(
    sizeof(VideoDecoderAv1) <= VIDEO_CODEC_STATE_SIZE,
    "VideoDecoderAv1 doesn't fit into VideoDecoder::state, increase VIDEO_CODEC_STATE_SIZE"
);

/**
 * Creates the decoder
 *
 * @param VideoDecoder* decoder Decoder, the state is zeroed
 *
 * @return bool
 */
static inline
bool video_av1_open(VideoDecoder* const decoder) NO_EXCEPT
{
    VideoDecoderAv1* const av1 = (VideoDecoderAv1 *) decoder->state;

    Dav1dSettings settings;
    dav1d_default_settings(&settings);
    settings.n_threads = VIDEO_CODEC_THREADS;

    // Damaged files must not reserve any amount of memory
    settings.frame_size_limit = 8192 * 8192;

    return dav1d_open(&av1->context, &settings) == 0;
}

/**
 * Reads the next compressed frame of the file
 *
 * @param VideoDecoder* decoder Decoder
 *
 * @return bool false = the file is damaged
 */
static inline
bool video_av1_read(VideoDecoder* const decoder) NO_EXCEPT
{
    VideoDecoderAv1* const av1 = (VideoDecoderAv1 *) decoder->state;

    if (decoder->position + IVF_FRAME_HEADER_SIZE > decoder->end) {
        av1->is_flushing = true;

        return true;
    }

    byte header[IVF_FRAME_HEADER_SIZE];
    if (file_read_at(decoder->file, decoder->position, header, sizeof(header)) != sizeof(header)) {
        return false;
    }

    IvfFrameHeader frame;
    ivf_frame_header_from_data(header, &frame);
    decoder->position += sizeof(header);

    if (!frame.size || frame.size > decoder->end - decoder->position) {
        return false;
    }

    // The memory belongs to dav1d, it is released once the frame is decoded
    byte* const data = dav1d_data_create(&av1->data, frame.size);
    if (!data || file_read_at(decoder->file, decoder->position, data, frame.size) != frame.size) {
        return false;
    }

    av1->data.m.timestamp = (int64) frame.time;
    decoder->position += frame.size;

    return true;
}

/**
 * Decodes the next frame
 *
 * @param VideoDecoder* decoder Decoder
 * @param VideoFrame*   frame   Output frame, valid until the slot is used again or the decoder is closed
 * @param int32         slot    Slot of the frame in the frame ring, the previous frame of the slot is released
 *
 * @return VideoDecodeResult
 */
static inline
VideoDecodeResult video_av1_frame_next(VideoDecoder* const __restrict decoder, VideoFrame* const __restrict frame, int32 slot) NO_EXCEPT
{
    VideoDecoderAv1* const av1 = (VideoDecoderAv1 *) decoder->state;
    Dav1dPicture* const picture = &av1->pictures[slot];

    if (picture->data[0]) {
        dav1d_picture_unref(picture);
    }

    // dav1d buffers frames: most of the time a compressed frame has to be sent before a picture is returned
    while (true) {
        if (!av1->data.sz && !av1->is_flushing && !video_av1_read(decoder)) {
            return VIDEO_DECODE_RESULT_FAILED;
        }

        if (av1->data.sz) {
            const int32 result = dav1d_send_data(av1->context, &av1->data);
            if (result < 0 && result != DAV1D_ERR(EAGAIN)) {
                return VIDEO_DECODE_RESULT_FAILED;
            }
        }

        const int32 result = dav1d_get_picture(av1->context, picture);
        if (!result) {
            break;
        }

        if (result != DAV1D_ERR(EAGAIN)) {
            return VIDEO_DECODE_RESULT_FAILED;
        }

        if (av1->is_flushing && !av1->data.sz) {
            return VIDEO_DECODE_RESULT_END;
        }
    }

    if (picture->p.layout != DAV1D_PIXEL_LAYOUT_I420) {
        LOG_1("[ERROR] Video: only the pixel format 4:2:0 is supported");

        return VIDEO_DECODE_RESULT_FAILED;
    }

    for (int32 i = 0; i < VIDEO_PLANE_COUNT; ++i) {
        frame->planes[i] = (const byte *) picture->data[i];
        frame->strides[i] = (int32) picture->stride[i ? 1 : 0];
    }

    frame->width = picture->p.w;
    frame->height = picture->p.h;
    frame->bit_depth = picture->p.bpc;
    frame->time = ivf_time_mu(&decoder->header, (uint64) picture->m.timestamp);

    return VIDEO_DECODE_RESULT_FRAME;
}

/**
 * Releases all frames and the decoder
 *
 * @param VideoDecoder* decoder Decoder
 *
 * @return void
 */
static inline
void video_av1_close(VideoDecoder* const decoder) NO_EXCEPT
{
    VideoDecoderAv1* const av1 = (VideoDecoderAv1 *) decoder->state;

    for (int32 i = 0; i < VIDEO_FRAME_RING_SIZE; ++i) {
        if (av1->pictures[i].data[0]) {
            dav1d_picture_unref(&av1->pictures[i]);
        }
    }

    if (av1->data.sz) {
        dav1d_data_unref(&av1->data);
    }

    dav1d_close(&av1->context);
}

#endif
