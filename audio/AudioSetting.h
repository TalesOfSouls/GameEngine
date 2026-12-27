/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_SETTING_H
#define COMS_AUDIO_SETTING_H

#include "../stdlib/Stdlib.h"

// Audio output APIs, loaded and called by AudioWrapper.cpp
// An API that doesn't exist on the platform (or fails to load) is replaced by the next API of the platform:
//      windows: WASAPI -> XAudio2 -> DirectSound -> WinMM
//      linux:   PulseAudio (incl. PipeWire via pipewire-pulse) -> ALSA
//      android: AAudio
// WARNING: The values are stored in settings, only append new APIs
enum SoundApiType : byte {
    SOUND_API_TYPE_DIRECT_SOUND,
    SOUND_API_TYPE_XAUDIO2,
    SOUND_API_TYPE_WASAPI,

    // waveOut, available on every windows version (last fallback)
    SOUND_API_TYPE_WINMM,

    SOUND_API_TYPE_ALSA,
    SOUND_API_TYPE_PULSE_AUDIO,

    SOUND_API_TYPE_AAUDIO,

    SOUND_API_TYPE_SIZE,
};

// Audio API of a platform, see _audio_api_order
struct AudioApiOption {
    SoundApiType type;

    // Smallest AudioSetting::latency that plays without gaps
    uint16 latency_min_ms;
};

struct AudioSetting {
    f32 master_volume;

    // bits per sample
    // usually 48000 or 44100
    uint16 sample_rate;

    // This sample index is used to calculate the position in a ring buffer
    uint16 sample_index;

    SoundApiType type;

    // Frames that are kept queued, the delay of a new sound is slightly larger
    // audio_load() raises it to the minimum of the API
    uint16 latency;

    // bytes per bloc
    // channel count * bit
    // usually 2 * 16 = 4
    byte sample_size;

    // how often has the audio_play been called (required for xaudio to switch between 2 buffers)
    byte sample_output;

    // max buffer content/size
    uint32 buffer_size;

    // Actual samples inside the buffer
    // The buffer could be larger than the data to output
    uint32 sample_buffer_size;
    int16* buffer;

    // Depending on the used sound API we need to provide a buffer for it for use
    // This is only used by the respective sound API if it needs it.
    byte* buffer_internal;
};

#endif
