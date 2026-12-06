/**
 * PulseAudio audio output (linux)
 *
 * The sound server of most linux desktops. PipeWire systems provide the same API (pipewire-pulse),
 * so this also covers PipeWire.
 *
 * We use the asynchronous API with our own pa_mainloop instead of the simple API (pa_simple):
 * pa_simple can't tell us the free space of the stream and its write blocks the audio thread.
 * The mainloop is only iterated by the audio thread (non-blocking after the setup) -> no extra thread, no locks.
 *
 * Same model as WASAPI: the server keeps "latency" frames queued (tlength), we fill what it reports as writable.
 *
 * libpulse is loaded at runtime, the few types/constants we need are declared here (same values as pulse/def.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SOUND_PULSE_AUDIO_C
#define COMS_SOUND_PULSE_AUDIO_C

#include "../../../stdlib/Stdlib.h"
#include "../../../audio/AudioSetting.h"
#include "../../../log/Log.h"
#include "../../../system/Library.h"
#include "../../../system/Library.cpp"
#include "PulseAudio.h"

// BEGIN: pulse/def.h + pulse/sample.h
// Same layout as pa_sample_spec
struct PulseSampleSpec {
    // pa_sample_format_t
    int32 format;
    uint32 rate;
    uint8 channels;
};

// Same layout as pa_buffer_attr, (uint32) -1 = server default
struct PulseBufferAttr {
    uint32 maxlength;
    uint32 tlength;
    uint32 prebuf;
    uint32 minreq;
    uint32 fragsize;
};

#define PULSE_SAMPLE_S16LE 3

#define PULSE_CONTEXT_NOFLAGS 0x00000000

#define PULSE_CONTEXT_READY 4
#define PULSE_CONTEXT_FAILED 5
#define PULSE_CONTEXT_TERMINATED 6

#define PULSE_STREAM_START_CORKED 0x00000001
#define PULSE_STREAM_INTERPOLATE_TIMING 0x00000002
#define PULSE_STREAM_AUTO_TIMING_UPDATE 0x00000008
#define PULSE_STREAM_ADJUST_LATENCY 0x00002000

#define PULSE_STREAM_READY 2
#define PULSE_STREAM_FAILED 3
#define PULSE_STREAM_TERMINATED 4

#define PULSE_SEEK_RELATIVE 0
// END: pulse/def.h + pulse/sample.h

// Max. blocking mainloop iterations while connecting (every iteration handles at least one server event)
#define PULSE_SETUP_ITERATIONS 1000

// Max. non-blocking mainloop iterations per audio update (handles the pending server events)
#define PULSE_UPDATE_ITERATIONS 16

// BEGIN: Dynamically load PulseAudio
typedef void* (*pa_mainloop_new_t)();
typedef void (*pa_mainloop_free_t)(void* m);
typedef void* (*pa_mainloop_get_api_t)(void* m);
typedef int (*pa_mainloop_iterate_t)(void* m, int block, int* retval);
typedef void* (*pa_context_new_t)(void* mainloop_api, const char* name);
typedef int (*pa_context_connect_t)(void* c, const char* server, int flags, const void* spawn_api);
typedef void (*pa_context_disconnect_t)(void* c);
typedef void (*pa_context_unref_t)(void* c);
typedef int (*pa_context_get_state_t)(void* c);
typedef void* (*pa_stream_new_t)(void* c, const char* name, const PulseSampleSpec* ss, const void* map);
typedef int (*pa_stream_connect_playback_t)(void* s, const char* dev, const PulseBufferAttr* attr, int flags, const void* volume, void* sync_stream);
typedef int (*pa_stream_disconnect_t)(void* s);
typedef void (*pa_stream_unref_t)(void* s);
typedef int (*pa_stream_get_state_t)(void* s);
typedef size_t (*pa_stream_writable_size_t)(void* s);
typedef int (*pa_stream_write_t)(void* s, const void* data, size_t nbytes, void (*free_cb)(void* p), int64 offset, int seek);
typedef int (*pa_stream_get_latency_t)(void* s, uint64* r_usec, int* negative);
typedef void* (*pa_stream_cork_t)(void* s, int b, void* cb, void* userdata);
typedef void (*pa_operation_unref_t)(void* o);

static pa_mainloop_new_t pPaMainloopNew = NULL;
static pa_mainloop_free_t pPaMainloopFree = NULL;
static pa_mainloop_get_api_t pPaMainloopGetApi = NULL;
static pa_mainloop_iterate_t pPaMainloopIterate = NULL;
static pa_context_new_t pPaContextNew = NULL;
static pa_context_connect_t pPaContextConnect = NULL;
static pa_context_disconnect_t pPaContextDisconnect = NULL;
static pa_context_unref_t pPaContextUnref = NULL;
static pa_context_get_state_t pPaContextGetState = NULL;
static pa_stream_new_t pPaStreamNew = NULL;
static pa_stream_connect_playback_t pPaStreamConnectPlayback = NULL;
static pa_stream_disconnect_t pPaStreamDisconnect = NULL;
static pa_stream_unref_t pPaStreamUnref = NULL;
static pa_stream_get_state_t pPaStreamGetState = NULL;
static pa_stream_writable_size_t pPaStreamWritableSize = NULL;
static pa_stream_write_t pPaStreamWrite = NULL;
static pa_stream_get_latency_t pPaStreamGetLatency = NULL;
static pa_stream_cork_t pPaStreamCork = NULL;
static pa_operation_unref_t pPaOperationUnref = NULL;

static LibraryHandle _pulse_lib;

static int _pulse_lib_ref_count = 0;
// END: Dynamically load PulseAudio

static inline
void pulse_audio_lib_unload() NO_EXCEPT
{
    library_dyn_unload(&_pulse_lib);

    pPaMainloopNew = NULL;
    pPaMainloopFree = NULL;
    pPaMainloopGetApi = NULL;
    pPaMainloopIterate = NULL;
    pPaContextNew = NULL;
    pPaContextConnect = NULL;
    pPaContextDisconnect = NULL;
    pPaContextUnref = NULL;
    pPaContextGetState = NULL;
    pPaStreamNew = NULL;
    pPaStreamConnectPlayback = NULL;
    pPaStreamDisconnect = NULL;
    pPaStreamUnref = NULL;
    pPaStreamGetState = NULL;
    pPaStreamWritableSize = NULL;
    pPaStreamWrite = NULL;
    pPaStreamGetLatency = NULL;
    pPaStreamCork = NULL;
    pPaOperationUnref = NULL;
}

static inline
bool pulse_audio_lib_load() NO_EXCEPT
{
    if (!library_dyn_load(&_pulse_lib, "libpulse.so.0")
        && !library_dyn_load(&_pulse_lib, "libpulse.so")
    ) {
        return false;
    }

    pPaMainloopNew = (pa_mainloop_new_t) library_dyn_proc(_pulse_lib, "pa_mainloop_new");
    pPaMainloopFree = (pa_mainloop_free_t) library_dyn_proc(_pulse_lib, "pa_mainloop_free");
    pPaMainloopGetApi = (pa_mainloop_get_api_t) library_dyn_proc(_pulse_lib, "pa_mainloop_get_api");
    pPaMainloopIterate = (pa_mainloop_iterate_t) library_dyn_proc(_pulse_lib, "pa_mainloop_iterate");
    pPaContextNew = (pa_context_new_t) library_dyn_proc(_pulse_lib, "pa_context_new");
    pPaContextConnect = (pa_context_connect_t) library_dyn_proc(_pulse_lib, "pa_context_connect");
    pPaContextDisconnect = (pa_context_disconnect_t) library_dyn_proc(_pulse_lib, "pa_context_disconnect");
    pPaContextUnref = (pa_context_unref_t) library_dyn_proc(_pulse_lib, "pa_context_unref");
    pPaContextGetState = (pa_context_get_state_t) library_dyn_proc(_pulse_lib, "pa_context_get_state");
    pPaStreamNew = (pa_stream_new_t) library_dyn_proc(_pulse_lib, "pa_stream_new");
    pPaStreamConnectPlayback = (pa_stream_connect_playback_t) library_dyn_proc(_pulse_lib, "pa_stream_connect_playback");
    pPaStreamDisconnect = (pa_stream_disconnect_t) library_dyn_proc(_pulse_lib, "pa_stream_disconnect");
    pPaStreamUnref = (pa_stream_unref_t) library_dyn_proc(_pulse_lib, "pa_stream_unref");
    pPaStreamGetState = (pa_stream_get_state_t) library_dyn_proc(_pulse_lib, "pa_stream_get_state");
    pPaStreamWritableSize = (pa_stream_writable_size_t) library_dyn_proc(_pulse_lib, "pa_stream_writable_size");
    pPaStreamWrite = (pa_stream_write_t) library_dyn_proc(_pulse_lib, "pa_stream_write");
    pPaStreamGetLatency = (pa_stream_get_latency_t) library_dyn_proc(_pulse_lib, "pa_stream_get_latency");
    pPaStreamCork = (pa_stream_cork_t) library_dyn_proc(_pulse_lib, "pa_stream_cork");
    pPaOperationUnref = (pa_operation_unref_t) library_dyn_proc(_pulse_lib, "pa_operation_unref");

    if (!pPaMainloopNew || !pPaMainloopFree || !pPaMainloopGetApi || !pPaMainloopIterate
        || !pPaContextNew || !pPaContextConnect || !pPaContextDisconnect || !pPaContextUnref || !pPaContextGetState
        || !pPaStreamNew || !pPaStreamConnectPlayback || !pPaStreamDisconnect || !pPaStreamUnref
        || !pPaStreamGetState || !pPaStreamWritableSize || !pPaStreamWrite || !pPaStreamGetLatency
        || !pPaStreamCork || !pPaOperationUnref
    ) {
        LOG_1("[ERROR] PulseAudio: Missing functions in libpulse");
        pulse_audio_lib_unload();

        return false;
    }

    return true;
}

static inline
void pulse_audio_settings_free(PulseAudioSetting* const __restrict api_setting) NO_EXCEPT
{
    if (api_setting->stream) {
        pPaStreamDisconnect(api_setting->stream);
        pPaStreamUnref(api_setting->stream);
        api_setting->stream = NULL;
    }

    if (api_setting->context) {
        pPaContextDisconnect(api_setting->context);
        pPaContextUnref(api_setting->context);
        api_setting->context = NULL;
    }

    if (api_setting->mainloop) {
        pPaMainloopFree(api_setting->mainloop);
        api_setting->mainloop = NULL;
    }
}

/**
 * Handles the pending server events without blocking (e.g. the stream requests more data, timing updates)
 */
static inline
void pulse_audio_iterate(void* const mainloop) NO_EXCEPT
{
    for (int32 i = 0; i < PULSE_UPDATE_ITERATIONS; ++i) {
        if (pPaMainloopIterate(mainloop, 0, NULL) <= 0) {
            break;
        }
    }
}

static
bool pulse_audio_settings_load(const AudioSetting* const __restrict setting, PulseAudioSetting* const __restrict api_setting) NO_EXCEPT
{
    memset(api_setting, 0, sizeof(PulseAudioSetting));

    api_setting->mainloop = pPaMainloopNew();
    if (!api_setting->mainloop) {
        LOG_1("[ERROR] PulseAudio: pa_mainloop_new failed");

        return false;
    }

    api_setting->context = pPaContextNew(pPaMainloopGetApi(api_setting->mainloop), "cOMS");
    if (!api_setting->context) {
        LOG_1("[ERROR] PulseAudio: pa_context_new failed");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    // NULL = default server, fails if no server runs (-> ALSA fallback)
    if (pPaContextConnect(api_setting->context, NULL, PULSE_CONTEXT_NOFLAGS, NULL) < 0) {
        LOG_1("[ERROR] PulseAudio: pa_context_connect failed");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    // The connection is asynchronous, every blocking iteration handles at least one server event
    int32 state = 0;
    for (int32 i = 0; i < PULSE_SETUP_ITERATIONS; ++i) {
        state = pPaContextGetState(api_setting->context);
        if (state == PULSE_CONTEXT_READY || state == PULSE_CONTEXT_FAILED || state == PULSE_CONTEXT_TERMINATED) {
            break;
        }

        if (pPaMainloopIterate(api_setting->mainloop, 1, NULL) < 0) {
            break;
        }
    }

    if (state != PULSE_CONTEXT_READY) {
        LOG_1("[ERROR] PulseAudio: Couldn't connect to the server");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    // Same format as our mixer output (16 bit stereo PCM), the server converts it for the device
    const PulseSampleSpec spec = {
        PULSE_SAMPLE_S16LE, // .format =
        setting->sample_rate, // .rate =
        2 // .channels =
    };

    api_setting->stream = pPaStreamNew(api_setting->context, "cOMS", &spec, NULL);
    if (!api_setting->stream) {
        LOG_1("[ERROR] PulseAudio: pa_stream_new failed");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    // The server keeps "latency" frames queued (tlength) -> writable = what is missing to that target
    // prebuf (default = tlength): the stream starts once it is filled, we always fill up to tlength
    const PulseBufferAttr attr = {
        (uint32) -1, // .maxlength =
        (uint32) setting->latency * setting->sample_size, // .tlength =
        (uint32) -1, // .prebuf =
        (uint32) -1, // .minreq =
        (uint32) -1 // .fragsize =
    };

    // Corked until pulse_audio_play()
    if (pPaStreamConnectPlayback(
            api_setting->stream,
            NULL,
            &attr,
            PULSE_STREAM_START_CORKED | PULSE_STREAM_ADJUST_LATENCY | PULSE_STREAM_INTERPOLATE_TIMING | PULSE_STREAM_AUTO_TIMING_UPDATE,
            NULL,
            NULL
        ) < 0
    ) {
        LOG_1("[ERROR] PulseAudio: pa_stream_connect_playback failed");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    for (int32 i = 0; i < PULSE_SETUP_ITERATIONS; ++i) {
        state = pPaStreamGetState(api_setting->stream);
        if (state == PULSE_STREAM_READY || state == PULSE_STREAM_FAILED || state == PULSE_STREAM_TERMINATED) {
            break;
        }

        if (pPaMainloopIterate(api_setting->mainloop, 1, NULL) < 0) {
            break;
        }
    }

    if (state != PULSE_STREAM_READY) {
        LOG_1("[ERROR] PulseAudio: Couldn't connect the stream");
        pulse_audio_settings_free(api_setting);

        return false;
    }

    return true;
}

bool pulse_audio_load(const AudioSetting* const __restrict setting, PulseAudioSetting* const __restrict api_setting) NO_EXCEPT
{
    LOG_1("[INFO] Load audio API PulseAudio");

    if (!_pulse_lib_ref_count && !pulse_audio_lib_load()) {
        return false;
    }

    if (!pulse_audio_settings_load(setting, api_setting)) {
        if (!_pulse_lib_ref_count) {
            pulse_audio_lib_unload();
        }

        return false;
    }

    ++_pulse_lib_ref_count;

    return true;
}

/**
 * Sets the cork state of the stream (corked = paused)
 */
static inline
void pulse_audio_cork(PulseAudioSetting* __restrict api_setting, bool corked) NO_EXCEPT
{
    ASSERT_TRUE(api_setting->stream);

    // We don't wait for the operation, it is handled by the next mainloop iteration
    void* const operation = pPaStreamCork(api_setting->stream, corked ? 1 : 0, NULL, NULL);
    if (operation) {
        pPaOperationUnref(operation);
    }

    pulse_audio_iterate(api_setting->mainloop);
}

FORCE_INLINE
void pulse_audio_play(PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    pulse_audio_cork(api_setting, false);
}

FORCE_INLINE
void pulse_audio_stop(PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    pulse_audio_cork(api_setting, true);
}

inline
void pulse_audio_free(PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    // Every audio setting has its own connection -> always release it
    pulse_audio_settings_free(api_setting);

    // Only unload the library once the last user is gone
    if (_pulse_lib_ref_count > 1) {
        --_pulse_lib_ref_count;

        return;
    }

    pulse_audio_lib_unload();
    _pulse_lib_ref_count = 0;
}

/**
 * Calculates the bytes to generate for the buffer
 *
 * The server tells us how much is missing to its target fill level (tlength = latency)
 */
inline
uint32 pulse_audio_buffer_fillable(const AudioSetting* __restrict setting, const PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_BUFFER_FILLABLE);
    if (!api_setting->stream) {
        return 0;
    }

    // The writable size is only updated by the server events
    pulse_audio_iterate(api_setting->mainloop);

    if (pPaStreamGetState(api_setting->stream) != PULSE_STREAM_READY) {
        return 0;
    }

    const size_t writable = pPaStreamWritableSize(api_setting->stream);
    if (writable == (size_t) -1) {
        return 0;
    }

    // Our mixer buffer can only hold buffer_size bytes, the mixer works in whole frames
    const uint32 bytes = (uint32) oms_min(writable, (size_t) setting->buffer_size);

    return bytes - bytes % setting->sample_size;
}

inline
void pulse_audio_play_buffer(AudioSetting* __restrict setting, PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_PLAY_BUFFER);
    if (!api_setting->stream || setting->sample_buffer_size == 0) {
        return;
    }

    // free_cb = NULL -> the data is copied by pulse
    if (pPaStreamWrite(api_setting->stream, setting->buffer, setting->sample_buffer_size, NULL, 0, PULSE_SEEK_RELATIVE) < 0) {
        LOG_1("[ERROR] PulseAudio: pa_stream_write failed");
    }

    setting->sample_buffer_size = 0;

    // Sends the data to the server now instead of with the next audio update
    pulse_audio_iterate(api_setting->mainloop);
}

/**
 * Frames that are queued but not played yet incl. the latency of the server + device (= delay of the audio that is mixed now)
 */
inline
uint32 pulse_audio_buffer_delay(const AudioSetting* __restrict setting, const PulseAudioSetting* __restrict api_setting) NO_EXCEPT
{
    if (!api_setting->stream) {
        return 0;
    }

    uint64 latency_us = 0;
    int negative = 0;

    // Fails until the first timing update of the server arrived
    if (pPaStreamGetLatency(api_setting->stream, &latency_us, &negative) < 0 || negative) {
        return 0;
    }

    return (uint32) (latency_us * setting->sample_rate / 1000000ULL);
}

#endif
