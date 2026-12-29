/**
 * WinMM (waveOut) audio output
 *
 * The oldest windows audio API, available on every windows version (and wine) -> last fallback.
 * Same model as XAudio2: WINMM_BUFFER_COUNT buffers of "latency" frames are queued, a buffer is
 * filled again once the device played it. No callback/event, the audio thread polls the buffers.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_WINMM_C
#define COMS_SOUND_WINMM_C

#include <windows.h>
#include <mmeapi.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "../../../log/Log.h"
#include "../../../memory/PointerMemory.h"
#include "../../../system/Library.h"
#include "../../../system/Library.cpp"
#include "WinMM.h"

// BEGIN: Dynamically load WinMM
typedef MMRESULT (WINAPI *waveOutOpen_t)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI *waveOutClose_t)(HWAVEOUT);
typedef MMRESULT (WINAPI *waveOutPrepareHeader_t)(HWAVEOUT, LPWAVEHDR, UINT);
typedef MMRESULT (WINAPI *waveOutUnprepareHeader_t)(HWAVEOUT, LPWAVEHDR, UINT);
typedef MMRESULT (WINAPI *waveOutWrite_t)(HWAVEOUT, LPWAVEHDR, UINT);
typedef MMRESULT (WINAPI *waveOutReset_t)(HWAVEOUT);
typedef MMRESULT (WINAPI *waveOutPause_t)(HWAVEOUT);
typedef MMRESULT (WINAPI *waveOutRestart_t)(HWAVEOUT);
typedef MMRESULT (WINAPI *waveOutGetPosition_t)(HWAVEOUT, LPMMTIME, UINT);

static waveOutOpen_t pWaveOutOpen = NULL;
static waveOutClose_t pWaveOutClose = NULL;
static waveOutPrepareHeader_t pWaveOutPrepareHeader = NULL;
static waveOutUnprepareHeader_t pWaveOutUnprepareHeader = NULL;
static waveOutWrite_t pWaveOutWrite = NULL;
static waveOutReset_t pWaveOutReset = NULL;
static waveOutPause_t pWaveOutPause = NULL;
static waveOutRestart_t pWaveOutRestart = NULL;
static waveOutGetPosition_t pWaveOutGetPosition = NULL;

static LibraryHandle _winmm_lib;

static int _winmm_lib_ref_count = 0;
// END: Dynamically load WinMM

static inline
void winmm_lib_unload() NO_EXCEPT
{
    library_dyn_unload(&_winmm_lib);

    pWaveOutOpen = NULL;
    pWaveOutClose = NULL;
    pWaveOutPrepareHeader = NULL;
    pWaveOutUnprepareHeader = NULL;
    pWaveOutWrite = NULL;
    pWaveOutReset = NULL;
    pWaveOutPause = NULL;
    pWaveOutRestart = NULL;
    pWaveOutGetPosition = NULL;
}

static inline
bool winmm_lib_load() NO_EXCEPT
{
    if (!library_dyn_load(&_winmm_lib, "winmm.dll")) {
        return false;
    }

    pWaveOutOpen = (waveOutOpen_t) library_dyn_proc(_winmm_lib, "waveOutOpen");
    pWaveOutClose = (waveOutClose_t) library_dyn_proc(_winmm_lib, "waveOutClose");
    pWaveOutPrepareHeader = (waveOutPrepareHeader_t) library_dyn_proc(_winmm_lib, "waveOutPrepareHeader");
    pWaveOutUnprepareHeader = (waveOutUnprepareHeader_t) library_dyn_proc(_winmm_lib, "waveOutUnprepareHeader");
    pWaveOutWrite = (waveOutWrite_t) library_dyn_proc(_winmm_lib, "waveOutWrite");
    pWaveOutReset = (waveOutReset_t) library_dyn_proc(_winmm_lib, "waveOutReset");
    pWaveOutPause = (waveOutPause_t) library_dyn_proc(_winmm_lib, "waveOutPause");
    pWaveOutRestart = (waveOutRestart_t) library_dyn_proc(_winmm_lib, "waveOutRestart");
    pWaveOutGetPosition = (waveOutGetPosition_t) library_dyn_proc(_winmm_lib, "waveOutGetPosition");

    if (!pWaveOutOpen || !pWaveOutClose || !pWaveOutPrepareHeader || !pWaveOutUnprepareHeader
        || !pWaveOutWrite || !pWaveOutReset || !pWaveOutPause || !pWaveOutRestart || !pWaveOutGetPosition
    ) {
        LOG_1("[ERROR] WinMM: Missing functions in winmm.dll");
        winmm_lib_unload();

        return false;
    }

    return true;
}

static inline
void winmm_settings_free(WinMMSetting* const __restrict api_setting) NO_EXCEPT
{
    if (!api_setting->wave_out) {
        return;
    }

    // Marks all queued buffers as done -> they can be unprepared
    pWaveOutReset(api_setting->wave_out);

    // WARNING: The buffer memory (lpData) is NOT owned by us (setting->buffer_internal)
    //          -> we must not free it
    for (int32 i = 0; i < WINMM_BUFFER_COUNT; ++i) {
        WAVEHDR* const header = &api_setting->headers[i];
        if (header->dwFlags & WHDR_PREPARED) {
            pWaveOutUnprepareHeader(api_setting->wave_out, header, sizeof(WAVEHDR));
        }

        header->lpData = NULL;
    }

    pWaveOutClose(api_setting->wave_out);
    api_setting->wave_out = NULL;
}

static
bool winmm_settings_load(AudioSetting* const __restrict setting, WinMMSetting* const __restrict api_setting) NO_EXCEPT
{
    memset(api_setting, 0, sizeof(WinMMSetting));

    WAVEFORMATEX wf = {
        WAVE_FORMAT_PCM, // .wFormatTag =
        2, // .nChannels =
        setting->sample_rate, // .nSamplesPerSec =
        (DWORD) (setting->sample_rate * 4), // .nAvgBytesPerSec =
        (WORD) 4, // .nBlockAlign =
        16, // .wBitsPerSample =
        0
    };

    // CALLBACK_NULL: we poll the buffer flags from the audio thread
    if (pWaveOutOpen(&api_setting->wave_out, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        LOG_1("[ERROR] WinMM: waveOutOpen failed");
        api_setting->wave_out = NULL;

        return false;
    }

    // We don't queue 1 second buffers (that would result in 1-2 seconds of latency)
    // Instead every buffer holds "latency" samples and we keep up to WINMM_BUFFER_COUNT buffers queued
    api_setting->chunk_size = setting->latency * setting->sample_size;
    ASSERT_TRUE(api_setting->chunk_size > 0);

    // WARNING: buffer_internal must be unique per mixer/audio setting and at least
    //          WINMM_BUFFER_COUNT * (chunk_size + ASSUMED_CACHE_LINE_SIZE) large
    ASSERT_TRUE(setting->buffer_internal);
    ASSERT_TRUE(WINMM_BUFFER_COUNT * (api_setting->chunk_size + ASSUMED_CACHE_LINE_SIZE) <= setting->buffer_size);

    byte* mem = setting->buffer_internal;
    for (int32 i = 0; i < WINMM_BUFFER_COUNT; ++i) {
        WAVEHDR* const header = &api_setting->headers[i];
        header->lpData = (LPSTR) memory_get(&mem, api_setting->chunk_size, ASSUMED_CACHE_LINE_SIZE);
        header->dwBufferLength = api_setting->chunk_size;
    }

    setting->sample_output = 0;

    return true;
}

bool winmm_load(AudioSetting* const __restrict setting, WinMMSetting* const __restrict api_setting) NO_EXCEPT
{
    LOG_1("[INFO] Load audio API WinMM");

    if (!_winmm_lib_ref_count && !winmm_lib_load()) {
        return false;
    }

    if (!winmm_settings_load(setting, api_setting)) {
        if (!_winmm_lib_ref_count) {
            winmm_lib_unload();
        }

        return false;
    }

    ++_winmm_lib_ref_count;

    return true;
}

inline
void winmm_play(WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    ASSERT_TRUE(api_setting->wave_out);

    // The device plays as soon as buffers are written, this only resumes a paused device
    pWaveOutRestart(api_setting->wave_out);
}

inline
void winmm_stop(WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    ASSERT_TRUE(api_setting->wave_out);
    pWaveOutPause(api_setting->wave_out);
}

inline
void winmm_free(WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    // Every audio setting has its own device handle -> always release it
    winmm_settings_free(api_setting);

    // Only unload the library once the last user is gone
    if (_winmm_lib_ref_count > 1) {
        --_winmm_lib_ref_count;

        return;
    }

    winmm_lib_unload();
    _winmm_lib_ref_count = 0;
}

/**
 * Calculates the bytes to generate for the next buffer
 *
 * We always fill exactly one chunk (= latency) as long as the next buffer is not queued anymore
 */
inline
uint32 winmm_buffer_fillable(const AudioSetting* __restrict setting, const WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_BUFFER_FILLABLE);
    if (!api_setting->wave_out) {
        return 0;
    }

    // The buffers are played in the order they were written -> only the next one has to be checked
    const WAVEHDR* const header = &api_setting->headers[setting->sample_output % WINMM_BUFFER_COUNT];
    if (header->dwFlags & WHDR_INQUEUE) {
        return 0;
    }

    return api_setting->chunk_size;
}

inline
void winmm_play_buffer(AudioSetting* __restrict setting, WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_PLAY_BUFFER);

    if (!api_setting->wave_out || setting->sample_buffer_size == 0) {
        return;
    }

    WAVEHDR* const header = &api_setting->headers[setting->sample_output % WINMM_BUFFER_COUNT];
    ASSERT_TRUE(!(header->dwFlags & WHDR_INQUEUE));

    // The length must not change while a header is prepared -> prepare it again for every write
    if (header->dwFlags & WHDR_PREPARED) {
        pWaveOutUnprepareHeader(api_setting->wave_out, header, sizeof(WAVEHDR));
    }

    const uint32 size = oms_min(setting->sample_buffer_size, api_setting->chunk_size);
    setting->sample_buffer_size = 0;

    memcpy(header->lpData, setting->buffer, size);
    header->dwBufferLength = size;
    header->dwFlags = 0;

    if (pWaveOutPrepareHeader(api_setting->wave_out, header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
        LOG_1("[ERROR] WinMM: waveOutPrepareHeader failed");

        return;
    }

    if (pWaveOutWrite(api_setting->wave_out, header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
        LOG_1("[ERROR] WinMM: waveOutWrite failed");

        return;
    }

    api_setting->frames_submitted += size / setting->sample_size;

    // Wrap manually, sample_output is only a byte and 256 is no multiple of WINMM_BUFFER_COUNT
    setting->sample_output = (byte) ((setting->sample_output + 1) % WINMM_BUFFER_COUNT);
}

/**
 * Frames that are written but not played yet (= delay of the audio that is mixed now)
 */
inline
uint32 winmm_buffer_delay(const WinMMSetting* __restrict api_setting) NO_EXCEPT
{
    if (!api_setting->wave_out) {
        return 0;
    }

    MMTIME time;
    time.wType = TIME_SAMPLES;
    if (pWaveOutGetPosition(api_setting->wave_out, &time, sizeof(MMTIME)) != MMSYSERR_NOERROR
        || time.wType != TIME_SAMPLES
    ) {
        return 0;
    }

    // The position is a 32 bit sample counter (wraps after ~24 h at 48 kHz) -> compare the lower 32 bit
    const uint32 queued = (uint32) api_setting->frames_submitted - (uint32) time.u.sample;

    // At most all buffers are queued (the device format is 16 bit stereo = 4 bytes per frame)
    return oms_min(queued, (uint32) ((WINMM_BUFFER_COUNT * api_setting->chunk_size) >> div_pow2(4)));
}

#endif
