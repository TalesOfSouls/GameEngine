/**
 * Windows audio API dispatch, provides the platform functions that audio/AudioWrapper.cpp calls
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_AUDIO_WRAPPER_C
#define COMS_PLATFORM_WIN32_AUDIO_WRAPPER_C

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "AudioWrapper.h"

#include "DirectSound.cpp"
#include "XAudio2.cpp"
#include "Wasapi.cpp"
#include "WinMM.cpp"

// Fallback order if an API fails to load (the preferred API is the first one)
static const AudioApiOption _audio_api_order[] = {
    // The device wakes the audio thread
    {SOUND_API_TYPE_WASAPI, 20},

    // Size of one of the 3 queued buffers
    {SOUND_API_TYPE_XAUDIO2, 20},

    // The write cursor is already 10 - 30 ms ahead of the play cursor
    {SOUND_API_TYPE_DIRECT_SOUND, 50},
    {SOUND_API_TYPE_WINMM, 50},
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
    switch (type) {
        case SOUND_API_TYPE_DIRECT_SOUND:
            return direct_sound_load(platform_window, setting, &api_setting->direct_sound_setting);
        case SOUND_API_TYPE_XAUDIO2:
            return xaudio2_load(setting, &api_setting->xaudio2_setting);
        case SOUND_API_TYPE_WASAPI:
            return wasapi_load(setting, &api_setting->wasapi_setting);
        case SOUND_API_TYPE_WINMM:
            return winmm_load(setting, &api_setting->winmm_setting);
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
        case SOUND_API_TYPE_DIRECT_SOUND: {
            direct_sound_play(setting, &api_setting->direct_sound_setting);
        } break;
        case SOUND_API_TYPE_XAUDIO2: {
            xaudio2_play(&api_setting->xaudio2_setting);
        } break;
        case SOUND_API_TYPE_WASAPI: {
            wasapi_play(&api_setting->wasapi_setting);
        } break;
        case SOUND_API_TYPE_WINMM: {
            winmm_play(&api_setting->winmm_setting);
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
        case SOUND_API_TYPE_DIRECT_SOUND: {
            return direct_sound_buffer_fillable(setting, &api_setting->direct_sound_setting);
        } break;
        case SOUND_API_TYPE_XAUDIO2: {
            return xaudio2_buffer_fillable(setting, &api_setting->xaudio2_setting);
        } break;
        case SOUND_API_TYPE_WASAPI: {
            return wasapi_buffer_fillable(setting, &api_setting->wasapi_setting);
        } break;
        case SOUND_API_TYPE_WINMM: {
            return winmm_buffer_fillable(setting, &api_setting->winmm_setting);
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
        case SOUND_API_TYPE_DIRECT_SOUND: {
            direct_sound_play_buffer(setting, &api_setting->direct_sound_setting);
        } break;
        case SOUND_API_TYPE_XAUDIO2: {
            xaudio2_play_buffer(setting, &api_setting->xaudio2_setting);
        } break;
        case SOUND_API_TYPE_WASAPI: {
            wasapi_play_buffer(setting, &api_setting->wasapi_setting);
        } break;
        case SOUND_API_TYPE_WINMM: {
            winmm_play_buffer(setting, &api_setting->winmm_setting);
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
bool audio_buffer_wait(const ApiAudioSetting* const api_setting, SoundApiType type, uint32 timeout_us) NO_EXCEPT
{
    return type == SOUND_API_TYPE_WASAPI && wasapi_buffer_wait(&api_setting->wasapi_setting, timeout_us);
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
        case SOUND_API_TYPE_WASAPI:
        case SOUND_API_TYPE_XAUDIO2: {
            #if !defined(COMS_IMPLICIT_LINKING) || !COMS_IMPLICIT_LINKING
                const bool is_first = !_ole32_lib_ref_count;
                if (ole32_init() && is_first) {
                    LibraryHandle replaced = _ole32_lib;
                    library_dyn_unload(&replaced);
                }
            #endif
        } break;
        case SOUND_API_TYPE_WINMM: {
            if (!_winmm_lib_ref_count) {
                if (!winmm_lib_load()) {
                    return;
                }

                LibraryHandle replaced = _winmm_lib;
                library_dyn_unload(&replaced);
            }

            ++_winmm_lib_ref_count;
        } break;
        default: {
            // The other APIs only call methods of their objects
        }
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
        case SOUND_API_TYPE_DIRECT_SOUND: {
            return direct_sound_buffer_delay(setting, &api_setting->direct_sound_setting);
        } break;
        case SOUND_API_TYPE_XAUDIO2: {
            return xaudio2_buffer_delay(&api_setting->xaudio2_setting);
        } break;
        case SOUND_API_TYPE_WASAPI: {
            return wasapi_buffer_delay(setting, &api_setting->wasapi_setting);
        } break;
        case SOUND_API_TYPE_WINMM: {
            return winmm_buffer_delay(&api_setting->winmm_setting);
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
        case SOUND_API_TYPE_DIRECT_SOUND: {
            direct_sound_free(setting, &api_setting->direct_sound_setting);
        } break;
        case SOUND_API_TYPE_XAUDIO2: {
            xaudio2_free(&api_setting->xaudio2_setting);
        } break;
        case SOUND_API_TYPE_WASAPI: {
            wasapi_free(&api_setting->wasapi_setting);
        } break;
        case SOUND_API_TYPE_WINMM: {
            winmm_free(&api_setting->winmm_setting);
        } break;
        default:
            UNREACHABLE();
    }
}

#endif
