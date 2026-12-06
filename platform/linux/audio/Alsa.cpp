/**
 * ALSA audio output (linux)
 *
 * The kernel level audio API of linux, always available (PulseAudio/PipeWire are user space servers on top of it).
 * Usually the fallback if no sound server runs. The "default" device is used, on systems with a sound server
 * it is routed through the server, otherwise it is dmix (shared) or the hardware device.
 *
 * Same model as WASAPI: we poll the free space of the device buffer from the audio thread and stay
 * "latency" frames ahead of the device. The device is opened non-blocking -> a write never stalls the audio thread.
 *
 * libasound is loaded at runtime, the few types/constants we need are declared here (same values as alsa/pcm.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_ALSA_C
#define COMS_SOUND_ALSA_C

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "../../../log/Log.h"
#include "../../../system/Library.h"
#include "../../../system/Library.cpp"
#include "Alsa.h"

// BEGIN: alsa/pcm.h
#define ALSA_PCM_STREAM_PLAYBACK 0
#define ALSA_PCM_FORMAT_S16_LE 2
#define ALSA_PCM_ACCESS_RW_INTERLEAVED 3
#define ALSA_PCM_NONBLOCK 0x00000001

#define ALSA_PCM_STATE_PREPARED 2
// END: alsa/pcm.h

// BEGIN: Dynamically load ALSA
typedef int (*snd_pcm_open_t)(void** pcm, const char* name, int stream, int mode);
typedef int (*snd_pcm_close_t)(void* pcm);
typedef int (*snd_pcm_set_params_t)(void* pcm, int format, int access, unsigned int channels, unsigned int rate, int soft_resample, unsigned int latency_us);
typedef int (*snd_pcm_get_params_t)(void* pcm, unsigned long* buffer_size, unsigned long* period_size);
typedef long (*snd_pcm_avail_update_t)(void* pcm);
typedef long (*snd_pcm_writei_t)(void* pcm, const void* buffer, unsigned long size);
typedef int (*snd_pcm_recover_t)(void* pcm, int err, int silent);
typedef int (*snd_pcm_delay_t)(void* pcm, long* delay);
typedef int (*snd_pcm_state_t)(void* pcm);
typedef int (*snd_pcm_prepare_t)(void* pcm);
typedef int (*snd_pcm_start_t)(void* pcm);
typedef int (*snd_pcm_drop_t)(void* pcm);

static snd_pcm_open_t pSndPcmOpen = NULL;
static snd_pcm_close_t pSndPcmClose = NULL;
static snd_pcm_set_params_t pSndPcmSetParams = NULL;
static snd_pcm_get_params_t pSndPcmGetParams = NULL;
static snd_pcm_avail_update_t pSndPcmAvailUpdate = NULL;
static snd_pcm_writei_t pSndPcmWritei = NULL;
static snd_pcm_recover_t pSndPcmRecover = NULL;
static snd_pcm_delay_t pSndPcmDelay = NULL;
static snd_pcm_state_t pSndPcmState = NULL;
static snd_pcm_prepare_t pSndPcmPrepare = NULL;
static snd_pcm_start_t pSndPcmStart = NULL;
static snd_pcm_drop_t pSndPcmDrop = NULL;

static LibraryHandle _alsa_lib;

static int _alsa_lib_ref_count = 0;
// END: Dynamically load ALSA

static inline
void alsa_lib_unload() NO_EXCEPT
{
    library_dyn_unload(&_alsa_lib);

    pSndPcmOpen = NULL;
    pSndPcmClose = NULL;
    pSndPcmSetParams = NULL;
    pSndPcmGetParams = NULL;
    pSndPcmAvailUpdate = NULL;
    pSndPcmWritei = NULL;
    pSndPcmRecover = NULL;
    pSndPcmDelay = NULL;
    pSndPcmState = NULL;
    pSndPcmPrepare = NULL;
    pSndPcmStart = NULL;
    pSndPcmDrop = NULL;
}

static inline
bool alsa_lib_load() NO_EXCEPT
{
    if (!library_dyn_load(&_alsa_lib, "libasound.so.2")
        && !library_dyn_load(&_alsa_lib, "libasound.so")
    ) {
        return false;
    }

    pSndPcmOpen = (snd_pcm_open_t) library_dyn_proc(_alsa_lib, "snd_pcm_open");
    pSndPcmClose = (snd_pcm_close_t) library_dyn_proc(_alsa_lib, "snd_pcm_close");
    pSndPcmSetParams = (snd_pcm_set_params_t) library_dyn_proc(_alsa_lib, "snd_pcm_set_params");
    pSndPcmGetParams = (snd_pcm_get_params_t) library_dyn_proc(_alsa_lib, "snd_pcm_get_params");
    pSndPcmAvailUpdate = (snd_pcm_avail_update_t) library_dyn_proc(_alsa_lib, "snd_pcm_avail_update");
    pSndPcmWritei = (snd_pcm_writei_t) library_dyn_proc(_alsa_lib, "snd_pcm_writei");
    pSndPcmRecover = (snd_pcm_recover_t) library_dyn_proc(_alsa_lib, "snd_pcm_recover");
    pSndPcmDelay = (snd_pcm_delay_t) library_dyn_proc(_alsa_lib, "snd_pcm_delay");
    pSndPcmState = (snd_pcm_state_t) library_dyn_proc(_alsa_lib, "snd_pcm_state");
    pSndPcmPrepare = (snd_pcm_prepare_t) library_dyn_proc(_alsa_lib, "snd_pcm_prepare");
    pSndPcmStart = (snd_pcm_start_t) library_dyn_proc(_alsa_lib, "snd_pcm_start");
    pSndPcmDrop = (snd_pcm_drop_t) library_dyn_proc(_alsa_lib, "snd_pcm_drop");

    if (!pSndPcmOpen || !pSndPcmClose || !pSndPcmSetParams || !pSndPcmGetParams
        || !pSndPcmAvailUpdate || !pSndPcmWritei || !pSndPcmRecover || !pSndPcmDelay
        || !pSndPcmState || !pSndPcmPrepare || !pSndPcmStart || !pSndPcmDrop
    ) {
        LOG_1("[ERROR] ALSA: Missing functions in libasound");
        alsa_lib_unload();

        return false;
    }

    return true;
}

static inline
void alsa_settings_free(AlsaSetting* const __restrict api_setting) NO_EXCEPT
{
    if (api_setting->pcm) {
        pSndPcmDrop(api_setting->pcm);
        pSndPcmClose(api_setting->pcm);
        api_setting->pcm = NULL;
    }

    api_setting->buffer_frame_count = 0;
}

static
bool alsa_settings_load(const AudioSetting* const __restrict setting, AlsaSetting* const __restrict api_setting) NO_EXCEPT
{
    memset(api_setting, 0, sizeof(AlsaSetting));

    if (pSndPcmOpen(&api_setting->pcm, "default", ALSA_PCM_STREAM_PLAYBACK, ALSA_PCM_NONBLOCK) < 0) {
        LOG_1("[ERROR] ALSA: snd_pcm_open failed");
        api_setting->pcm = NULL;

        return false;
    }

    // Same format as our mixer output (16 bit stereo PCM), alsa-lib converts the sample rate if the device needs it
    // The buffer must be able to hold at least 2x our latency so we can stay "latency" ahead of the device
    const uint32 latency_us = (uint32) (2ULL * setting->latency * 1000000ULL / setting->sample_rate);
    if (pSndPcmSetParams(
            api_setting->pcm,
            ALSA_PCM_FORMAT_S16_LE,
            ALSA_PCM_ACCESS_RW_INTERLEAVED,
            2,
            setting->sample_rate,
            1,
            latency_us
        ) < 0
    ) {
        LOG_1("[ERROR] ALSA: snd_pcm_set_params failed");
        alsa_settings_free(api_setting);

        return false;
    }

    unsigned long buffer_size = 0;
    unsigned long period_size = 0;
    if (pSndPcmGetParams(api_setting->pcm, &buffer_size, &period_size) < 0 || !buffer_size) {
        LOG_1("[ERROR] ALSA: snd_pcm_get_params failed");
        alsa_settings_free(api_setting);

        return false;
    }

    api_setting->buffer_frame_count = (uint32) buffer_size;

    return true;
}

bool alsa_load(const AudioSetting* const __restrict setting, AlsaSetting* const __restrict api_setting) NO_EXCEPT
{
    LOG_1("[INFO] Load audio API ALSA");

    if (!_alsa_lib_ref_count && !alsa_lib_load()) {
        return false;
    }

    if (!alsa_settings_load(setting, api_setting)) {
        if (!_alsa_lib_ref_count) {
            alsa_lib_unload();
        }

        return false;
    }

    ++_alsa_lib_ref_count;

    return true;
}

/**
 * The device starts with the first write (alsa_play_buffer), the buffer would underrun if we started it empty
 */
inline
void alsa_play(AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    ASSERT_TRUE(api_setting->pcm);
    pSndPcmPrepare(api_setting->pcm);
}

inline
void alsa_stop(AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    ASSERT_TRUE(api_setting->pcm);

    // Drops the queued frames, prepare -> ready for the next write
    pSndPcmDrop(api_setting->pcm);
    pSndPcmPrepare(api_setting->pcm);
}

inline
void alsa_free(AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    // Every audio setting has its own pcm -> always release it
    alsa_settings_free(api_setting);

    // Only unload the library once the last user is gone
    if (_alsa_lib_ref_count > 1) {
        --_alsa_lib_ref_count;

        return;
    }

    alsa_lib_unload();
    _alsa_lib_ref_count = 0;
}

/**
 * Free frames of the device buffer
 * An underrun (xrun) or a suspend is recovered -> the buffer is empty afterwards
 *
 * @return uint32 Free frames, 0 on error
 */
static inline
uint32 alsa_buffer_free_frames(const AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    long avail = pSndPcmAvailUpdate(api_setting->pcm);
    if (avail < 0) {
        if (pSndPcmRecover(api_setting->pcm, (int) avail, 1) < 0) {
            return 0;
        }

        avail = pSndPcmAvailUpdate(api_setting->pcm);
        if (avail < 0) {
            return 0;
        }
    }

    return (uint32) oms_min((unsigned long) avail, (unsigned long) api_setting->buffer_frame_count);
}

/**
 * Calculates the bytes to generate for the buffer
 *
 * We try to stay "latency" samples ahead of the device
 */
inline
uint32 alsa_buffer_fillable(const AudioSetting* __restrict setting, const AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_BUFFER_FILLABLE);
    if (!api_setting->pcm) {
        return 0;
    }

    const uint32 free_frames = alsa_buffer_free_frames(api_setting);

    // Frames that are queued but not yet played
    const uint32 queued_frames = api_setting->buffer_frame_count - free_frames;
    const uint32 target_frames = oms_min((uint32) setting->latency, api_setting->buffer_frame_count);
    if (queued_frames >= target_frames) {
        return 0;
    }

    uint32 frames = oms_min(target_frames - queued_frames, free_frames);

    // Our mixer buffer can only hold buffer_size bytes
    frames = oms_min(frames, setting->buffer_size / setting->sample_size);

    // The mixer works in bytes, NOT in frames
    return frames * setting->sample_size;
}

inline
void alsa_play_buffer(AudioSetting* __restrict setting, AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_PLAY_BUFFER);
    if (!api_setting->pcm || setting->sample_buffer_size == 0) {
        return;
    }

    const unsigned long frames = setting->sample_buffer_size / setting->sample_size;
    setting->sample_buffer_size = 0;

    long written = pSndPcmWritei(api_setting->pcm, setting->buffer, frames);
    if (written < 0) {
        // Underrun/suspend: recover + write again, -EAGAIN (buffer full) drops the frames
        if (pSndPcmRecover(api_setting->pcm, (int) written, 1) < 0) {
            return;
        }

        written = pSndPcmWritei(api_setting->pcm, setting->buffer, frames);
        if (written < 0) {
            return;
        }
    }

    // A prepared device starts with the first frames (also after a recovered underrun)
    if (pSndPcmState(api_setting->pcm) == ALSA_PCM_STATE_PREPARED) {
        pSndPcmStart(api_setting->pcm);
    }
}

/**
 * Frames that are queued but not played yet incl. the latency of the device (= delay of the audio that is mixed now)
 */
inline
uint32 alsa_buffer_delay(const AlsaSetting* __restrict api_setting) NO_EXCEPT
{
    if (!api_setting->pcm) {
        return 0;
    }

    long delay = 0;
    if (pSndPcmDelay(api_setting->pcm, &delay) < 0 || delay < 0) {
        return 0;
    }

    return (uint32) delay;
}

#endif
