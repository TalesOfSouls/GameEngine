/**
 * Decodes the frames of a video file
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_DECODER_C
#define COMS_VIDEO_DECODER_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../system/FileUtils.cpp"
#include "VideoDecoder.h"

// EngineDependencies only contains the windows version of dav1d
#if _WIN32
    #include "VideoDecoderAv1.cpp"
#endif

/**
 * Closes the decoder and releases all its frames
 *
 * @param VideoDecoder* decoder Decoder, nothing happens if it is not open
 *
 * @return void
 */
static inline
void video_decoder_close(VideoDecoder* const decoder) NO_EXCEPT
{
    switch (decoder->codec) {
        #if _WIN32
            case VIDEO_CODEC_AV1: {
                video_av1_close(decoder);
            } break;
        #endif
        default: {}
    }

    decoder->codec = VIDEO_CODEC_NONE;
}

/**
 * Opens a video
 *
 * @param VideoDecoder* decoder Decoder, must not be open
 * @param FileHandle    file    File, must stay open as long as the decoder
 * @param uint64        start   Position of the video in the file (e.g. asset of an archive)
 * @param uint64        length  Size of the video in bytes
 *
 * @return bool false = damaged file or unsupported codec
 */
static inline
bool video_decoder_open(VideoDecoder* const decoder, FileHandle file, uint64 start, uint64 length) NO_EXCEPT
{
    memset(decoder->state, 0, sizeof(decoder->state));
    decoder->codec = VIDEO_CODEC_NONE;

    byte header[IVF_HEADER_SIZE];
    if (length < sizeof(header)
        || file_read_at(file, start, header, sizeof(header)) != sizeof(header)
        || !ivf_header_from_data(header, &decoder->header)
    ) {
        LOG_1("[ERROR] Video: damaged file");

        return false;
    }

    decoder->file = file;
    decoder->position = start + decoder->header.header_size;
    decoder->end = start + length;

    switch (decoder->header.codec) {
        #if _WIN32
            case IVF_FOURCC('A', 'V', '0', '1'): {
                if (video_av1_open(decoder)) {
                    decoder->codec = VIDEO_CODEC_AV1;
                }
            } break;
        #endif
        default: {}
    }

    if (decoder->codec == VIDEO_CODEC_NONE) {
        LOG_1("[ERROR] Video: the codec is not supported");

        return false;
    }

    return true;
}

/**
 * Decodes the next frame
 *
 * @param VideoDecoder* decoder Open decoder
 * @param VideoFrame*   frame   Output frame, valid until the slot is used again or the decoder is closed
 * @param int32         slot    Slot of the frame in the frame ring
 *
 * @return VideoDecodeResult
 */
static inline
VideoDecodeResult video_decoder_frame_next(
    VideoDecoder* const __restrict decoder,
    VideoFrame* const __restrict frame,
    int32 slot
) NO_EXCEPT
{
    switch (decoder->codec) {
        #if _WIN32
            case VIDEO_CODEC_AV1: {
                return video_av1_frame_next(decoder, frame, slot);
            }
        #endif
        default: {
            PSEUDO_USE(frame);
            PSEUDO_USE(slot);

            return VIDEO_DECODE_RESULT_FAILED;
        }
    }
}

#endif
