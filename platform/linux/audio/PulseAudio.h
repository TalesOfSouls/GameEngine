/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_PULSE_AUDIO_H
#define COMS_SOUND_PULSE_AUDIO_H

#include "../../../stdlib/Stdlib.h"

// libpulse is loaded at runtime (PulseAudio.cpp) -> no dependency on the pulse headers, the handles are opaque
struct PulseAudioSetting {
    // pa_mainloop*, iterated by the audio thread (never blocking after the setup)
    void* mainloop;

    // pa_context*
    void* context;

    // pa_stream*
    void* stream;
};

#endif
