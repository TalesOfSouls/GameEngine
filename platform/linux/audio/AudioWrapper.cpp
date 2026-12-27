/**
 * Linux audio API dispatch, provides the platform functions that audio/AudioWrapper.cpp calls
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_AUDIO_WRAPPER_C
#define COMS_PLATFORM_LINUX_AUDIO_WRAPPER_C

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "AudioWrapper.h"

#include "Alsa.cpp"
#include "PulseAudio.cpp"

// Fallback order if an API fails to load (the preferred API is the first one)
// PulseAudio also covers PipeWire (pipewire-pulse), ALSA works without any sound server
static const AudioApiOption _audio_api_order[] = {
    {SOUND_API_TYPE_PULSE_AUDIO, 50},
    {SOUND_API_TYPE_ALSA, 50},
};

/**
 * Loads a single audio API
 *
 * @param void*            platform_window Platform window (only required by some APIs)
 * @param AudioSetting*    setting         Audio setting (setting->type is NOT used)
 * @param ApiAudioSetting* api_setting     Api specific setting
 * @param SoundApiType     type            Audio API to load
 *
 * @return bool True on success, false if it failed or doesn't exist on this platform
 */
static inline
bool audio_api_load(
    void* platform_window,
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting,
    SoundApiType type
) NO_EXCEPT
{
    PSEUDO_USE(platform_window);

    switch (type) {
        case SOUND_API_TYPE_ALSA:
            return alsa_load(setting, &api_setting->alsa_setting);
        case SOUND_API_TYPE_PULSE_AUDIO:
            return pulse_audio_load(setting, &api_setting->pulse_audio_setting);
        default:
            // API doesn't exist on this platform
            return false;
    }
}

inline
void audio_play(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    switch (setting->type) {
        case SOUND_API_TYPE_ALSA: {
            alsa_play(&api_setting->alsa_setting);
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            pulse_audio_play(&api_setting->pulse_audio_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

inline
uint32 audio_buffer_fillable(
    const AudioSetting* const __restrict setting,
    const ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    switch (setting->type) {
        case SOUND_API_TYPE_ALSA: {
            return alsa_buffer_fillable(setting, &api_setting->alsa_setting);
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            return pulse_audio_buffer_fillable(setting, &api_setting->pulse_audio_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

inline
void audio_play_buffer(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    switch (setting->type) {
        case SOUND_API_TYPE_ALSA: {
            alsa_play_buffer(setting, &api_setting->alsa_setting);
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            pulse_audio_play_buffer(setting, &api_setting->pulse_audio_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

/**
 * Waits until the audio device needs new data
 *
 * @param const ApiAudioSetting*    api_setting Api specific setting
 * @param SoundApiType              type        Audio API
 * @param uint32                    timeout_us  Max. time to wait
 *
 * @return bool false = the API can't wait (nothing was waited), the caller has to sleep
 */
inline
bool audio_buffer_wait(const ApiAudioSetting*, SoundApiType, uint32) NO_EXCEPT
{
    // @todo Wait for the device like WASAPI does, this would allow a smaller latency_min_ms
    return false;
}

/**
 * Loads the functions of an API again that is already in use
 * A reloaded library starts with new globals but keeps the audio settings of the replaced version
 *
 * Loading a library again only adds a reference. The replaced version never releases its own reference
 * -> it is released here, the new version continues with the one it just added.
 *
 * @param SoundApiType type Audio API
 *
 * @return void
 */
inline
void audio_api_rebind(SoundApiType type) NO_EXCEPT
{
    switch (type) {
        case SOUND_API_TYPE_ALSA: {
            if (!_alsa_lib_ref_count) {
                if (!alsa_lib_load()) {
                    return;
                }

                LibraryHandle replaced = _alsa_lib;
                library_dyn_unload(&replaced);
            }

            ++_alsa_lib_ref_count;
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            if (!_pulse_lib_ref_count) {
                if (!pulse_audio_lib_load()) {
                    return;
                }

                LibraryHandle replaced = _pulse_lib;
                library_dyn_unload(&replaced);
            }

            ++_pulse_lib_ref_count;
        } break;
        default:
            UNREACHABLE();
    }
}

/**
 * Get delay of the buffer in sample rate
 */
inline
uint32 audio_buffer_delay(
    const AudioSetting* const __restrict setting,
    const ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    switch (setting->type) {
        case SOUND_API_TYPE_ALSA: {
            return alsa_buffer_delay(&api_setting->alsa_setting);
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            return pulse_audio_buffer_delay(setting, &api_setting->pulse_audio_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

inline
void audio_free(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    switch (setting->type) {
        case SOUND_API_TYPE_ALSA: {
            alsa_free(&api_setting->alsa_setting);
        } break;
        case SOUND_API_TYPE_PULSE_AUDIO: {
            pulse_audio_free(&api_setting->pulse_audio_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

#endif
