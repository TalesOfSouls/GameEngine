/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_WAV_H
#define COMS_AUDIO_WAV_H

#include "../stdlib/Stdlib.h"
#include "../utils/Utils.h"
#include "../log/Log.h"
#include "Audio.h"

// See: https://en.wikipedia.org/wiki/WAV
// IMPORTANT: Remember that we are not using packing for the headers
//      Because of that the struct size is different from the actual header size in the file
//      This means we have to manually asign the data to the headers

// Packed header size
#define WAV_HEADER_SIZE 44

// Position of the data format (WavHeader::audio_format), its size is WavHeader::bloc_size
#define WAV_FORMAT_START 20

// Id + size in front of every block
#define WAV_BLOC_HEADER_SIZE 8

struct WavHeader {
    // RIFF header
    byte file_type_bloc_id[4];
    uint32 size;
    byte file_format_id[4];

    // Data format header
    byte format_bloc_id[4];
    uint32 bloc_size;
    uint16 audio_format;
    uint16 nbr_channels;
    uint32 frequency;
    uint32 byte_per_sec;
    uint16 byte_per_bloc;
    uint16 bits_per_sample;

    // Sample data header
    byte data_bloc_id[4];
    uint32 data_size;
};

struct Wav {
    WavHeader header;

    byte* sample_data; // WARNING: This is not the owner of the data.

    uint32 size;
    byte* data; // Data owner
};

void generate_default_wav_references(const byte* data, uint32 size, Wav* const __restrict wav)
{
    wav->size = size;
    ASSERT_TRUE(size >= WAV_HEADER_SIZE);

    // Check if we can copy memory directly
    // The struct layout and header size should match on x86, but we still check it
    IF_CONSTEXPR(sizeof(WavHeader) == WAV_HEADER_SIZE) {
        memcpy(&wav->header, data, WAV_HEADER_SIZE);

        // swap endian if we are on big endian system
        #if !OMS_LITTLE_ENDIAN
            wav->header.size = SWAP_ENDIAN_LITTLE(wav->header.size);
            wav->header.bloc_size = SWAP_ENDIAN_LITTLE(wav->header.bloc_size);
            wav->header.audio_format = SWAP_ENDIAN_LITTLE(wav->header.audio_format);
            wav->header.nbr_channels = SWAP_ENDIAN_LITTLE(wav->header.nbr_channels);
            wav->header.frequency = SWAP_ENDIAN_LITTLE(wav->header.frequency);
            wav->header.byte_per_sec = SWAP_ENDIAN_LITTLE(wav->header.byte_per_sec);
            wav->header.byte_per_bloc = SWAP_ENDIAN_LITTLE(wav->header.byte_per_bloc);
            wav->header.bits_per_sample = SWAP_ENDIAN_LITTLE(wav->header.bits_per_sample);
            wav->header.data_size = SWAP_ENDIAN_LITTLE(wav->header.data_size);
        #endif
    } else {
        // RIFF header
        memcpy(wav->header.file_type_bloc_id, data, 4);
        // should be (0x52, 0x49, 0x46, 0x46)

        memcpy(&wav->header.size, data + 4, sizeof(wav->header.size));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.size);
        // should be file size - 8 bytes

        memcpy(wav->header.file_format_id, data + 8, 4);
        // should be (0x57, 0x41, 0x56, 0x45)

        // Data format header
        memcpy(wav->header.format_bloc_id, data + 12, 4);
        // should be (0x66, 0x6D, 0x74, 0x20)

        memcpy(&wav->header.bloc_size, data + 16, sizeof(wav->header.bloc_size));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.bloc_size);
        // should be 16

        memcpy(&wav->header.audio_format, data + 20, sizeof(wav->header.audio_format));
        memcpy(&wav->header.nbr_channels, data + 22, sizeof(wav->header.nbr_channels));
        memcpy(&wav->header.frequency, data + 24, sizeof(wav->header.frequency));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.audio_format);
        SWAP_ENDIAN_LITTLE_SELF(wav->header.nbr_channels);
        SWAP_ENDIAN_LITTLE_SELF(wav->header.frequency);

        memcpy(&wav->header.byte_per_sec, data + 28, sizeof(wav->header.byte_per_sec));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.byte_per_sec);
        // should be frequency * byte_per_bloc

        memcpy(&wav->header.byte_per_bloc, data + 32, sizeof(wav->header.byte_per_bloc));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.byte_per_bloc);
        // should be nbr channels * bits_per_sample / 8

        memcpy(&wav->header.bits_per_sample, data + 34, sizeof(wav->header.bits_per_sample));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.bits_per_sample);

        // Sample data header
        memcpy(wav->header.data_bloc_id, data + 36, 4);

        memcpy(&wav->header.data_size, data + WAV_HEADER_SIZE - sizeof(wav->header.data_bloc_id), sizeof(wav->header.data_size));
        SWAP_ENDIAN_LITTLE_SELF(wav->header.data_size);
    }

    // The samples are usually behind the format, but some programs (e.g. ffmpeg) write other blocks in front of them
    uint32 pos = WAV_FORMAT_START + wav->header.bloc_size;
    while (true) {
        if (size < WAV_BLOC_HEADER_SIZE || pos > size - WAV_BLOC_HEADER_SIZE) {
            LOG_1("[ERROR] The wav file has no samples");
            wav->size = 0;

            return;
        }

        memcpy(wav->header.data_bloc_id, data + pos, sizeof(wav->header.data_bloc_id));
        read_le(data + pos + sizeof(wav->header.data_bloc_id), &wav->header.data_size);
        pos += WAV_BLOC_HEADER_SIZE;

        // The size is wrong if the program didn't know it (e.g. ffmpeg writing to a pipe)
        wav->header.data_size = oms_min(wav->header.data_size, size - pos);
        if (memcmp(wav->header.data_bloc_id, "data", sizeof(wav->header.data_bloc_id)) == 0) {
            break;
        }

        // Blocks start at even positions
        pos += wav->header.data_size + (wav->header.data_size & 1);
    }

    wav->sample_data = wav->data;
    memcpy(wav->sample_data, data + pos, wav->header.data_size);
}

void wav_from_data(const byte* data, uint32 size, Audio* audio, RingMemory* const ring)
{
    Wav src = {
        {}, // .header =
        NULL, // .sample_data =
        0, // .size =
        memory_get(ring, size, sizeof(size_t)) // .data =
    };

    generate_default_wav_references(data, size, &src);

    if (!src.size) {
        audio->size = 0;

        return;
    }

    audio->sample_rate = (uint16) src.header.frequency;
    audio->sample_size = (byte) ((src.header.bits_per_sample >> div_pow2(8)) * src.header.nbr_channels);
    audio->channels = (byte) src.header.nbr_channels;
    audio->byte_per_sec = (uint32) src.header.byte_per_sec;
    // WARNING: header.bloc_size is the size of the fmt chunk (usually 16), NOT the bytes per sample.
    //          Audio::bloc_size is the bytes per sample per channel (e.g. 2 for 16 bit)
    audio->bloc_size = (byte) (src.header.bits_per_sample / 8);
    audio->size = src.header.data_size;

    memcpy((void *) audio->data, src.sample_data, audio->size);
}

#endif