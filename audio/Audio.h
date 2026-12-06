/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_H
#define COMS_AUDIO_H

#include "../stdlib/Stdlib.h"

// Size of the header in front of the encoded audio data (audio_header_to_data()): sample_rate, channels + bloc_size, size
#define AUDIO_HEADER_SIZE (sizeof(uint16) + sizeof(byte) + sizeof(uint32))

// This represents the audio file
struct Audio {
    // bits per sample
    // usually 48000 or 44100
    uint16 sample_rate;

    // audio channels
    // usually 2
    byte channels;

    // usually 16 = 2
    byte bloc_size;

    // bytes per bloc
    // channel count * bit
    // usually 2 * 16 = 4
    // channels * bloc_size
    byte sample_size;

    // sample_rate * sample_size
    uint32 byte_per_sec;

    // Decoded bytes in data
    // Chunked loading (asset_archive_audio_load_begin()): the bytes that are loaded so far, grows until the
    // whole sound is decoded (Asset::data_size - AUDIO_HEADER_SIZE). Written with atomic_set_release() by the
    // loader, read with atomic_get_acquire() by the mixer -> the samples below size are always valid
    uint32 size;
    byte* data; // owner of data
};

#endif
