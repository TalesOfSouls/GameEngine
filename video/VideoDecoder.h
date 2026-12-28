/**
 * Decodes the frames of a video file
 *
 * The codec is hidden behind video_decoder_open(), video_decoder_frame_next() and video_decoder_close(). A new codec needs
 * a VideoCodec and a case in the functions of VideoDecoder.cpp.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_DECODER_H
#define COMS_VIDEO_DECODER_H

#include "../stdlib/Stdlib.h"
#include "../system/FileUtils.h"
#include "Ivf.h"
#include "VideoFrame.h"
#include "VideoFrameRing.h"

// Reserved bytes for the state of the codec (checked in the file of the codec)
#define VIDEO_CODEC_STATE_SIZE 4096

// Threads of the codec
// 4 threads of an i7-7700K decode 96 frames per second in 4K, 380 in 1080p
#define VIDEO_CODEC_THREADS 4

enum VideoCodec : byte {
    VIDEO_CODEC_NONE,
    VIDEO_CODEC_AV1,
};

enum VideoDecodeResult : byte {
    VIDEO_DECODE_RESULT_FRAME,

    // No frame left
    VIDEO_DECODE_RESULT_END,

    // The file is damaged or the codec doesn't support its format
    VIDEO_DECODE_RESULT_FAILED,
};

struct VideoDecoder {
    // The state contains pointers -> aligned
    alignas(16) byte state[VIDEO_CODEC_STATE_SIZE];

    // The file can be a part of an archive, position and end are positions in the archive
    FileHandle file;
    uint64 position;
    uint64 end;

    IvfHeader header;

    // @type VideoCodec
    // VIDEO_CODEC_NONE = the decoder is not open
    byte codec;
};

#endif
