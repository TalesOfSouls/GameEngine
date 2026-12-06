/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_ALSA_H
#define COMS_SOUND_ALSA_H

#include "../../../stdlib/Stdlib.h"

// libasound is loaded at runtime (Alsa.cpp) -> no dependency on the alsa headers, the pcm handle is opaque
struct AlsaSetting {
    // snd_pcm_t*
    void* pcm;

    // Size of the device buffer in frames (1 frame = 1 sample for all channels)
    uint32 buffer_frame_count;
};

#endif
