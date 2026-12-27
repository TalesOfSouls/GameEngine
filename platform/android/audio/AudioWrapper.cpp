/**
 * Audio output of the Android platform layer (AAudio, Android 8+)
 *
 * Same push model as PulseAudio on linux: the mixer asks how many bytes are missing to the target fill level
 * (= latency) and writes them without blocking.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_AUDIO_WRAPPER_C
#define COMS_PLATFORM_ANDROID_AUDIO_WRAPPER_C

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "../../../log/Log.h"
#include "../../../log/PerformanceProfiler.h"
#include "AudioWrapper.h"

#include <aaudio/AAudio.h>

static const AudioApiOption _audio_api_order[] = {
    {SOUND_API_TYPE_AAUDIO, 50},
};

static inline
void aaudio_free(AAudioSetting* const api_setting) NO_EXCEPT
{
    if (api_setting->stream) {
        AAudioStream_requestStop((AAudioStream *) api_setting->stream);
        AAudioStream_close((AAudioStream *) api_setting->stream);
        api_setting->stream = NULL;
    }
}

static inline
bool aaudio_load(const AudioSetting* const __restrict setting, AAudioSetting* const __restrict api_setting) NO_EXCEPT
{
    LOG_1("[INFO] Load audio API AAudio");
    memset(api_setting, 0, sizeof(AAudioSetting));

    AAudioStreamBuilder* builder;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
        LOG_1("[ERROR] AAudio: Couldn't create the stream builder");

        return false;
    }

    // Same format as our mixer output (16 bit stereo PCM)
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setSampleRate(builder, setting->sample_rate);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);

    AAudioStream* stream = NULL;
    const aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream);
    AAudioStreamBuilder_delete(builder);

    if (result != AAUDIO_OK || !stream) {
        LOG_1("[ERROR] AAudio: Couldn't open the stream: %d", (int32) result);

        return false;
    }

    // The target fill level of the device buffer = latency (frames), limited by the capacity
    if (setting->latency) {
        AAudioStream_setBufferSizeInFrames(stream, setting->latency);
    }

    api_setting->stream = stream;

    return true;
}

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
        case SOUND_API_TYPE_AAUDIO:
            return aaudio_load(setting, &api_setting->aaudio_setting);
        default:
            return false;
    }
}

inline
void audio_play(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PSEUDO_USE(setting);

    if (api_setting->aaudio_setting.stream) {
        AAudioStream_requestStart((AAudioStream *) api_setting->aaudio_setting.stream);
    }
}

/**
 * Bytes the mixer should generate (missing to the target fill level of the device buffer)
 */
inline
uint32 audio_buffer_fillable(
    const AudioSetting* const __restrict setting,
    const ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_BUFFER_FILLABLE);

    AAudioStream* const stream = (AAudioStream *) api_setting->aaudio_setting.stream;
    if (!stream || AAudioStream_getState(stream) != AAUDIO_STREAM_STATE_STARTED) {
        return 0;
    }

    const int64 queued = AAudioStream_getFramesWritten(stream) - AAudioStream_getFramesRead(stream);
    const int64 target = AAudioStream_getBufferSizeInFrames(stream);
    if (queued >= target) {
        return 0;
    }

    const uint32 bytes = (uint32) oms_min((int64) (target - queued) * setting->sample_size, (int64) setting->buffer_size);

    return bytes - bytes % setting->sample_size;
}

inline
void audio_play_buffer(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_PLAY_BUFFER);

    AAudioStream* const stream = (AAudioStream *) api_setting->aaudio_setting.stream;
    if (!stream || setting->sample_buffer_size == 0 || !setting->sample_size) {
        return;
    }

    // Timeout 0 = never blocks, the fillable size guarantees the space
    const aaudio_result_t written = AAudioStream_write(
        stream, setting->buffer, (int32) (setting->sample_buffer_size / setting->sample_size), 0
    );

    if (written < 0) {
        LOG_1("[ERROR] AAudio: write failed: %d", (int32) written);
    }

    setting->sample_buffer_size = 0;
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
 * @param SoundApiType type Audio API
 *
 * @return void
 */
inline
void audio_api_rebind(SoundApiType) NO_EXCEPT
{
    // AAudio is linked, there are no loaded functions
}

/**
 * Frames that are queued but not played yet (= delay of the audio that is mixed now)
 */
inline
uint32 audio_buffer_delay(
    const AudioSetting* const __restrict setting,
    const ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PSEUDO_USE(setting);

    AAudioStream* const stream = (AAudioStream *) api_setting->aaudio_setting.stream;
    if (!stream) {
        return 0;
    }

    const int64 queued = AAudioStream_getFramesWritten(stream) - AAudioStream_getFramesRead(stream);

    return queued > 0 ? (uint32) queued : 0;
}

inline
void audio_free(
    AudioSetting* const __restrict setting,
    ApiAudioSetting* const __restrict api_setting
) NO_EXCEPT
{
    PSEUDO_USE(setting);
    aaudio_free(&api_setting->aaudio_setting);
}

#endif
