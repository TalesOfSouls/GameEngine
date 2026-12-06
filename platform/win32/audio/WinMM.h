/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_WINMM_H
#define COMS_SOUND_WINMM_H

#include <windows.h>
#include <mmeapi.h>

#include "../../../stdlib/Stdlib.h"

// Amount of buffers we cycle through
// A buffer must not be modified while waveOut still has it queued (WHDR_INQUEUE)
// -> we only fill the next buffer once it is played
#define WINMM_BUFFER_COUNT 3

struct WinMMSetting {
    HWAVEOUT wave_out;

    // Size of every internal buffer in bytes (= latency)
    uint32 chunk_size;

    // Frames written to the device since it was opened
    uint64 frames_submitted;

    WAVEHDR headers[WINMM_BUFFER_COUNT];
};

#endif
