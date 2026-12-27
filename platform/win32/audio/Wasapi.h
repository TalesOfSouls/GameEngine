/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_WASAPI_H
#define COMS_SOUND_WASAPI_H

#include <mmdeviceapi.h>
#include <audioclient.h>

struct WasapiSetting {
    IAudioClient* wasapi_handle;
    IAudioRenderClient* render_client;

    // Position of the device with the time it was measured
    IAudioClock* clock;

    // Units of the clock per second
    uint64 clock_frequency;

    // Signaled by the device after every period (auto reset)
    HANDLE event;

    // Frames we keep queued
    uint32 target_frame_count;

    // Frames written since the start
    uint64 frames_submitted;

    // Size of the WASAPI buffer in frames (1 frame = 1 sample for all channels)
    uint32 buffer_frame_count;

    // Did we successfully initialize COM on this thread (needs to be released again)
    bool com_initialized;
};

#endif
