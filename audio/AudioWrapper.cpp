/**
 * Audio API wrapper
 *
 * The platform wrapper (platform/.../audio/AudioWrapper.cpp) provides the API dispatch:
 *      _audio_api_order, audio_api_load(), audio_play(), audio_buffer_fillable(), audio_play_buffer(),
 *      audio_buffer_delay(), audio_free()
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_WRAPPER_C
#define COMS_AUDIO_WRAPPER_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "AudioSetting.h"
#include "AudioWrapper.h"

#if _WIN32
    #include "../platform/win32/audio/AudioWrapper.cpp"
#elif __ANDROID__
    #include "../platform/android/audio/AudioWrapper.cpp"
#elif __linux__
    #include "../platform/linux/audio/AudioWrapper.cpp"
#endif

/**
 * Loads the audio API setting->type
 *
 * If it fails (or doesn't exist on this platform) the next API of _audio_api_order is used.
 * setting->type is updated to the API that is actually used.
 *
 * @param void*            platform_window Platform window (only required by some APIs)
 * @param AudioSetting*    setting         Audio setting
 * @param ApiAudioSetting* api_setting     Api specific setting
 *
 * @return bool True if an audio API was loaded
 */
inline
bool audio_load(
    void* platform_window,
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_INIT, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);

    // Start with the preferred API, an API of another platform starts with the platform default
    int32 start = 0;
    for (int32 i = 0; i < (int32) ARRAY_COUNT(_audio_api_order); ++i) {
        if (_audio_api_order[i] == setting->type) {
            start = i;
            break;
        }
    }

    for (int32 i = 0; i < (int32) ARRAY_COUNT(_audio_api_order); ++i) {
        const SoundApiType type = _audio_api_order[(start + i) % ARRAY_COUNT(_audio_api_order)];
        if (audio_api_load(platform_window, setting, api_setting, type)) {
            setting->type = type;

            return true;
        }

        LOG_1("[WARNING] Failed loading audio API");
    }

    LOG_1("[ERROR] No audio API available");

    // Keeps a valid type for this platform, the api functions handle the not loaded api (NULL handles)
    setting->type = _audio_api_order[start];

    return false;
}

// Get delay of the buffer in microseconds
FORCE_INLINE
int64 audio_buffer_delay_us(
    const AudioSetting* const __restrict setting,
    const ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    return setting->sample_rate
        ? (int64) audio_buffer_delay(setting, api_setting) * 1000000 / setting->sample_rate
        : 0;
}

#endif
