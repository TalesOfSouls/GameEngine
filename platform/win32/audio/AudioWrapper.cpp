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
static const SoundApiType _audio_api_order[] = {
    SOUND_API_TYPE_WASAPI,
    SOUND_API_TYPE_XAUDIO2,
    SOUND_API_TYPE_DIRECT_SOUND,
    SOUND_API_TYPE_WINMM,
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
