/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_MIXER_H
#define COMS_AUDIO_MIXER_H

#include "../stdlib/Stdlib.h"
#include "Audio.h"
#include "AudioSetting.h"
#include "AudioWrapper.h"
#include "../memory/ChunkMemoryT.h"
#include "../asset/AssetAudioLoad.h"

/**
 * Effects of an audio instance (AudioInstance::effect, AudioMixer::effect applies to all instances of a mixer)
 *
 * The effects work on mono + stereo sounds. Delay based effects (echo, reverb, chorus, ...) read the delayed
 * samples directly from the sound data (the whole sound is in memory) -> they need no history buffer and
 * are continuous across the mixed chunks. The parameters are fixed (AUDIO_EFFECT_* defines in AudioMixer.cpp).
 */
enum AudioEffect {
    AUDIO_EFFECT_NONE,

    // Decaying repeats (250 ms apart)
    AUDIO_EFFECT_ECHO = 1 << 0,

    // Dense early reflections (small room)
    AUDIO_EFFECT_REVERB = 1 << 1,

    // Muffled + slightly wobbling (strong lowpass + vibrato)
    AUDIO_EFFECT_UNDERWATER = 1 << 2,

    // Long reflections + reverb
    AUDIO_EFFECT_CAVE = 1 << 3,
    AUDIO_EFFECT_LOWPASS = 1 << 4,
    AUDIO_EFFECT_HIGHPASS = 1 << 5,
    AUDIO_EFFECT_FLANGER = 1 << 6,

    // Volume modulation
    AUDIO_EFFECT_TREMOLO = 1 << 7,

    // Soft clipping
    AUDIO_EFFECT_DISTORTION = 1 << 8,
    AUDIO_EFFECT_CHORUS = 1 << 9,

    // Higher pitch, same speed
    AUDIO_EFFECT_PITCH_SHIFT = 1 << 10,

    // Short grains of the past mixed in
    AUDIO_EFFECT_GRANULAR_DELAY = 1 << 11,

    // Frequency modulation of the sound (vibrato)
    AUDIO_EFFECT_FM = 1 << 12,

    // The sound moves between the left and right speaker
    AUDIO_EFFECT_STEREO_PANNING = 1 << 13,

    // Fade in at the beginning / fade out at the end of the sound
    AUDIO_EFFECT_EASE_IN = 1 << 14,
    AUDIO_EFFECT_EASE_OUT = 1 << 15,

    // Faster playback (higher pitch as well)
    AUDIO_EFFECT_SPEED = 1 << 16,

    // Restarts the sound at its end (not a buffer effect)
    AUDIO_EFFECT_REPEAT = 1 << 17,
};

// AudioInstance::state
enum AudioInstanceState : int32 {
    // Free slot
    AUDIO_INSTANCE_STATE_NONE,

    // The asset is loaded by a worker (AudioInstance::load), the sound starts once it is playable
    AUDIO_INSTANCE_STATE_LOADING,

    AUDIO_INSTANCE_STATE_PLAYING,
};

/**
 * Sound in a mixer
 *
 * Only the thread that mixes (audio_mixer_mix()) changes the instances, other threads send commands
 * (CMD_AUDIO_PLAY/STOP/EFFECT) and may only read id + state (audio_mixer_instance_state())
 */
struct AudioInstance {
    // 0 = no id (free slot or removed while the asset is still loading)
    // Written with atomic_set_release() (read by other threads)
    int32 id;

    // @type AudioInstanceState
    // Written with atomic_set_release() (read by other threads)
    int32 state;

    // Decoded size of the whole sound (the end of the sound)
    uint32 audio_size;

    byte* audio_data;

    // Source of the loaded size (Audio::size), NULL = audio_size is completely loaded
    // An asset that is loaded in chunks (asset_archive_audio_load_begin()) grows while it plays,
    // the instance plays up to the loaded part and waits (silence) if it catches up with the loading
    const Audio* audio;

    uint64 effect;

    // Play position in frames (1 frame = 1 sample per channel)
    uint32 sample_index;

    // Fraction of the play position (AUDIO_EFFECT_SPEED reads between two frames)
    f32 sample_fraction;

    // Linear gain of this instance (0.0 - 1.0), applied on top of the mixer volume
    f32 volume;

    // Filter state of AUDIO_EFFECT_LOWPASS/HIGHPASS/UNDERWATER (last output per channel)
    f32 lowpass_left;
    f32 lowpass_right;
    f32 highpass_left;
    f32 highpass_right;
    f32 highpass_in_left;
    f32 highpass_in_right;

    sbyte channels;

    // Chunked loading of the asset (state LOADING)
    // The job writes into the request -> the instance is only freed once the request isn't RUNNING anymore
    AssetAudioLoadRequest load;
};

enum AudioMixerState {
    AUDIO_MIXER_STATE_UNINITIALIZED,
    AUDIO_MIXER_STATE_INACTIVE,
    AUDIO_MIXER_STATE_ACTIVE,

    // No audio API could be loaded (only used for state_old) -> the mixer stays silent
    AUDIO_MIXER_STATE_FAILED,
};

struct AudioMixer {
    // type is actually AudioMixerState
    atomic<int32> state_new;

    ChunkMemoryT<AudioInstance> audio_instances;
    AudioMixerState state_old;

    uint64 effect;

    AudioSetting settings;

    ApiAudioSetting api_setting;

    // Some platforms require the window data for audio
    void* platform_window;

    // Sum of all sounds before the master volume + clipping (interleaved stereo, same frame count as settings.buffer)
    // Size: settings.buffer_size / sizeof(int16) * sizeof(f32)
    f32* buffer_mix;

    // @todo add mutex for locking and create threaded functions
    // do we need a condition or semaphore?
    // Wait, why do we even need threading? Isn't the threading handled by the file loading
};

#endif