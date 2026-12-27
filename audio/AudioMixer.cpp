/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_MIXER_C
#define COMS_AUDIO_MIXER_C

#include "../stdlib/Stdlib.h"
#include "../stdlib/Simd.h"
#include "Audio.h"
#include "AudioSetting.h"
#include "AudioWrapper.h"
#include "../memory/ChunkMemoryT.cpp"
#include "../thread/Atomic.h"
#include "../thread/Thread.h"
#include "../utils/TimeUtils.h"
#include "../asset/Asset.h"
#include "AudioMixer.h"
#include "AudioWrapper.cpp"

// Plain integer atomics (Audio::size grows during the chunked loading of an asset)
#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

bool audio_mixer_is_active(AudioMixer* const mixer) NO_EXCEPT
{
    AudioMixerState mixer_state = (AudioMixerState) mixer->state_new.load();
    if (mixer->state_old == AUDIO_MIXER_STATE_ACTIVE
        && mixer_state == AUDIO_MIXER_STATE_ACTIVE
    ) {
        return true;
    }

    // We don't retry the load every update (the fallback APIs were already tried)
    if (mixer->state_old == AUDIO_MIXER_STATE_FAILED) {
        return false;
    }

    if (mixer_state != mixer->state_old) {
        if (mixer->state_old == AUDIO_MIXER_STATE_UNINITIALIZED) {
            if (!audio_load(
                    mixer->platform_window,
                    &mixer->settings,
                    &mixer->api_setting
                )
            ) {
                mixer->state_old = AUDIO_MIXER_STATE_FAILED;

                return false;
            }

            mixer->state_old = AUDIO_MIXER_STATE_INACTIVE;
        }

        if (mixer_state == AUDIO_MIXER_STATE_ACTIVE) {
            audio_play(&mixer->settings, &mixer->api_setting);
            mixer_state = AUDIO_MIXER_STATE_ACTIVE;
        }

        // I don't think we need atomics here
        mixer->state_old = mixer_state;
    }

    return mixer_state == AUDIO_MIXER_STATE_ACTIVE;
}

// A sound at the side is still quietly heard by the other ear (0.0 = no panning, 1.0 = only one ear)
#define AUDIO_POSITION_PAN 0.85f

/**
 * Gain per output channel of an instance (volume + position)
 *
 * @param const AudioListener*  listener    Listener
 * @param const AudioInstance*  instance    Instance
 * @param f32*                  left        Gain of the left channel
 * @param f32*                  right       Gain of the right channel
 *
 * @return void
 */
static inline
void audio_instance_gain(
    const AudioListener* const __restrict listener,
    const AudioInstance* const __restrict instance,
    f32* const __restrict left,
    f32* const __restrict right
) NO_EXCEPT
{
    *left = instance->volume;
    *right = instance->volume;

    if (!instance->is_positional) {
        return;
    }

    const f32 x = instance->position.x - listener->position.x;
    const f32 y = instance->position.y - listener->position.y;
    const f32 z = instance->position.z - listener->position.z;
    const f32 distance = sqrtf(x * x + y * y + z * z);

    if (distance >= instance->distance_max) {
        *left = 0.0f;
        *right = 0.0f;

        return;
    }

    if (distance <= 0.0f) {
        return;
    }

    if (distance > instance->distance_min) {
        const f32 fade = (instance->distance_max - distance) / (instance->distance_max - instance->distance_min);
        *left *= fade * fade;
        *right *= fade * fade;
    }

    f32 pan = (x * listener->right.x + y * listener->right.y + z * listener->right.z) / distance * AUDIO_POSITION_PAN;

    // Close sounds are heard on both sides, otherwise they would jump between the ears when the listener walks through
    if (distance < instance->distance_min) {
        pan *= distance / instance->distance_min;
    }

    // Only the opposite channel gets quieter -> a sound in the center is as loud as a sound without a position
    if (pan > 0.0f) {
        *left *= 1.0f - pan;
    } else {
        *right *= 1.0f + pan;
    }
}

/**
 * Copies the playback settings of an instance (everything the caller of a play function can choose)
 *
 * @param AudioInstance*        instance    Instance
 * @param const AudioInstance*  settings    Settings (NULL = full volume, no effects)
 *
 * @return void
 */
static inline
void audio_instance_settings_set(AudioInstance* const instance, const AudioInstance* const settings) NO_EXCEPT
{
    if (!settings) {
        instance->volume = 1.0f;

        return;
    }

    instance->effect = settings->effect;
    instance->volume = settings->volume;
    instance->start_time = settings->start_time;
    instance->pitch = settings->pitch;
    instance->is_positional = settings->is_positional;
    instance->position = settings->position;
    instance->distance_min = settings->distance_min;
    instance->distance_max = settings->distance_max;
}

/**
 * Releases an instance slot (only the thread that mixes)
 *
 * @param AudioMixer*       mixer       Mixer
 * @param AudioInstance*    instance    Instance
 * @param int32             index       Slot of the instance
 *
 * @return void
 */
static FORCE_INLINE
void audio_mixer_instance_free(AudioMixer* const mixer, AudioInstance* const instance, int32 index) NO_EXCEPT
{
    atomic_set_release(&instance->id, 0);
    atomic_set_release(&instance->state, (int32) AUDIO_INSTANCE_STATE_NONE);
    chunk_free_elements(&mixer->audio_instances, index);
}

/**
 * Frees the slot of the quietest playing sound for a new sound
 *
 * Repeated sounds (music, ambience), the sound with the focus and sounds that wait for their start time or asset are
 * never replaced.
 *
 * @param AudioMixer*           mixer       Mixer
 * @param const AudioInstance*  settings    Settings of the new sound (NULL = full volume)
 *
 * @return bool false = the new sound is quieter than all sounds that could be replaced
 */
static inline
bool audio_mixer_instance_replace(AudioMixer* const mixer, const AudioInstance* const settings) NO_EXCEPT
{
    f32 left = 1.0f;
    f32 right = 1.0f;
    if (settings) {
        audio_instance_gain(&mixer->listener, settings, &left, &right);
    }

    f32 quietest = oms_max(left, right);
    AudioInstance* replaced = NULL;
    int32 replaced_index = 0;

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->state != AUDIO_INSTANCE_STATE_PLAYING
            || instance->start_time
            || ((instance->effect & AUDIO_EFFECT_REPEAT) && !instance->fade_frames_total)
            || (instance->id && instance->id == mixer->focus_id)
        ) {
            continue;
        }

        audio_instance_gain(&mixer->listener, instance, &left, &right);
        const f32 gain = oms_max(left, right);
        if (gain < quietest || (gain == quietest && !replaced)) {
            quietest = gain;
            replaced = instance;
            replaced_index = i;
        }
    }

    if (!replaced) {
        return false;
    }

    audio_mixer_instance_free(mixer, replaced, replaced_index);

    return true;
}

/**
 * Reserves an instance slot, a new sound replaces a quieter one if all slots are used
 *
 * @param AudioMixer*           mixer       Mixer
 * @param const AudioInstance*  settings    Settings of the new sound (NULL = full volume)
 *
 * @return AudioInstance* NULL if all slots are used by more important sounds
 */
static inline
AudioInstance* audio_mixer_instance_reserve(AudioMixer* const mixer, const AudioInstance* const settings) NO_EXCEPT
{
    int32 index = chunk_reserve_one(&mixer->audio_instances);
    if (index < 0 && audio_mixer_instance_replace(mixer, settings)) {
        index = chunk_reserve_one(&mixer->audio_instances);
    }

    if (index < 0) {
        return NULL;
    }

    AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, index);

    // The chunk element may still contain data from a previously removed instance
    memset(instance, 0, sizeof(AudioInstance));

    return instance;
}

/**
 * Sets the audio of an instance (the instance plays from the beginning)
 *
 * @param AudioInstance*    instance    Instance
 * @param const Audio*      audio       Audio
 * @param uint32            total_size  Decoded size of the whole sound (> audio->size while the audio is still loading)
 *
 * @return void
 */
static FORCE_INLINE
void audio_instance_audio_set(AudioInstance* const instance, const Audio* const audio, uint32 total_size) NO_EXCEPT
{
    instance->audio_size = total_size;
    instance->audio_data = audio->data;
    instance->audio = audio;
    instance->channels = audio->channels;
    instance->sample_index = 0;
    instance->sample_fraction = 0.0f;
}

/**
 * Plays an audio
 *
 * @param AudioMixer*           mixer       Mixer
 * @param int32                 id          Instance id (0 = empty slot)
 * @param const Audio*          audio       Audio
 * @param uint32                total_size  Decoded size of the whole sound: audio->size for an audio that is completely
 *                                          in memory, Asset::data_size - AUDIO_HEADER_SIZE for an archive asset
 *                                          (> audio->size while the asset is still loading in chunks)
 * @param const AudioInstance*  settings    Playback settings, see audio_instance_settings_set() (NULL = full volume, no effects)
 *
 * @return void
 */
void audio_mixer_play(
    AudioMixer* const mixer, int32 id, const Audio* const audio, uint32 total_size,
    const AudioInstance* const settings = NULL
) NO_EXCEPT
{
    // The mixer doesn't resample -> the audio must have the output sample rate
    ASSERT_TRUE(!mixer->settings.sample_rate || audio->sample_rate == mixer->settings.sample_rate);

    AudioInstance* const instance = audio_mixer_instance_reserve(mixer, settings);
    if (!instance) {
        return;
    }

    audio_instance_audio_set(instance, audio, total_size);
    audio_instance_settings_set(instance, settings);

    // Published last: other threads only see complete instances
    atomic_set_release(&instance->id, id);
    atomic_set_release(&instance->state, (int32) AUDIO_INSTANCE_STATE_PLAYING);
}

void audio_mixer_play(AudioMixer* const mixer, const AudioInstance* const settings) NO_EXCEPT
{
    AudioInstance* const instance = audio_mixer_instance_reserve(mixer, settings);
    if (!instance) {
        return;
    }

    memcpy(instance, settings, sizeof(AudioInstance));
    instance->id = 0;
    instance->state = AUDIO_INSTANCE_STATE_NONE;
    instance->is_mixed = false;
    memset(&instance->load, 0, sizeof(instance->load));

    atomic_set_release(&instance->id, settings->id);
    atomic_set_release(&instance->state, (int32) AUDIO_INSTANCE_STATE_PLAYING);
}

/**
 * Adds an instance that waits for its asset (state LOADING), the mixer starts it once the asset is playable
 *
 * The caller starts the load into instance->load with asset_audio_load_start(). If the thread pool is full
 * (request state stays ASSET_AUDIO_LOAD_NONE) the instance keeps waiting and the caller has to start the load again.
 * Without any attempt to start the load the next audio_mixer_mix() releases the instance.
 *
 * @param AudioMixer*           mixer       Mixer
 * @param int32                 id          Instance id (0 = empty slot)
 * @param const AudioInstance*  settings    Playback settings, see audio_instance_settings_set() (NULL = full volume, no effects)
 *
 * @return AudioInstance* NULL if all slots are used by more important sounds
 */
AudioInstance* audio_mixer_play_loading(AudioMixer* const mixer, int32 id, const AudioInstance* const settings = NULL) NO_EXCEPT
{
    AudioInstance* const instance = audio_mixer_instance_reserve(mixer, settings);
    if (!instance) {
        return NULL;
    }

    audio_instance_settings_set(instance, settings);

    atomic_set_release(&instance->id, id);
    atomic_set_release(&instance->state, (int32) AUDIO_INSTANCE_STATE_LOADING);

    return instance;
}

// @param total_size Decoded size of the whole sound
void audio_mixer_play_unique(AudioMixer* mixer, int32 id, const Audio* audio, uint32 total_size, const AudioInstance* settings = NULL) NO_EXCEPT
{
    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        // @performance We are not really utilizing chunk memory.
        // Maybe a simple array would be better
        // Or we need to use more chunk functions / maybe even create a chunk_iterate() function?
        const AudioInstance* instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == id) {
            return;
        }
    }

    audio_mixer_play(mixer, id, audio, total_size, settings);
}

void audio_mixer_play_unique(AudioMixer* mixer, const AudioInstance* settings) NO_EXCEPT
{
    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        // @performance We are not really utilizing chunk memory.
        // Maybe a simple array would be better
        // Or we need to use more chunk functions / maybe even create a chunk_iterate() function?
        const AudioInstance* instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == settings->id) {
            return;
        }
    }

    audio_mixer_play(mixer, settings);
}

/**
 * Frames of an audio instance (1 frame = 1 sample per channel)
 *
 * @param const AudioInstance* sound Audio instance
 *
 * @return uint32
 */
static FORCE_INLINE
uint32 audio_instance_frame_count(const AudioInstance* const sound) NO_EXCEPT
{
    return sound->channels > 0
        ? sound->audio_size / (uint32) (sizeof(int16) * sound->channels)
        : 0;
}

/**
 * Frames of an audio instance that are loaded (<= audio_instance_frame_count())
 * Only smaller during the chunked loading of an asset (Audio::size grows)
 *
 * @param const AudioInstance* sound Audio instance
 *
 * @return uint32
 */
static FORCE_INLINE
uint32 audio_instance_loaded_frame_count(const AudioInstance* const sound) NO_EXCEPT
{
    if (sound->channels <= 0) {
        return 0;
    }

    // The loader writes the samples before the size (release) -> every sample below the size is valid
    const uint32 loaded = sound->audio
        ? oms_min(atomic_get_acquire(&sound->audio->size), sound->audio_size)
        : sound->audio_size;

    return loaded / (uint32) (sizeof(int16) * sound->channels);
}

/**
 * First instance of the mixer with the id
 *
 * @param AudioMixer*   mixer   Mixer
 * @param int32         id      Instance id (0 = empty slot)
 *
 * @return AudioInstance* NULL if no instance has the id
 */
AudioInstance* audio_mixer_get(AudioMixer* const mixer, int32 id) NO_EXCEPT
{
    ASSERT_TRUE(id);

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == id) {
            return instance;
        }
    }

    return NULL;
}

/**
 * Stops all instances with the id, the id can be used again immediately
 *
 * A sound that is already heard fades out, at least during the next mix, otherwise the cut would be heard as a click.
 *
 * An instance whose asset is still loaded by a worker keeps its slot (the job writes into the instance)
 * until the load ended, it is released by audio_mixer_mix()
 *
 * @param AudioMixer*   mixer   Mixer
 * @param int32         id      Instance id
 * @param uint32        fade_ms Duration of the fade out in milliseconds
 *
 * @return void
 */
void audio_mixer_remove(AudioMixer* mixer, int32 id, uint32 fade_ms = 0) NO_EXCEPT
{
    ASSERT_TRUE(id);

    const uint32 fade_frames = (uint32) oms_max((uint64) fade_ms * mixer->settings.sample_rate / 1000, (uint64) 1);

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id != id) {
            continue;
        }

        if (atomic_get_acquire(&instance->load.state) == ASSET_AUDIO_LOAD_RUNNING) {
            atomic_set_release(&instance->id, 0);
        } else if (instance->state == AUDIO_INSTANCE_STATE_PLAYING && instance->is_mixed) {
            instance->fade_frames = fade_frames;
            instance->fade_frames_total = fade_frames;
            atomic_set_release(&instance->id, 0);
        } else {
            audio_mixer_instance_free(mixer, instance, i);
        }
    }
}

/**
 * State of the first instance with the id (may be called by any thread)
 *
 * @param const AudioMixer* mixer   Mixer
 * @param int32             id      Instance id
 *
 * @return AudioInstanceState AUDIO_INSTANCE_STATE_NONE if no instance has the id (e.g. a sound that ended)
 */
AudioInstanceState audio_mixer_instance_state(const AudioMixer* const mixer, int32 id) NO_EXCEPT
{
    ASSERT_TRUE(id);

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        const AudioInstance* const instance = (const AudioInstance *) chunk_element_get(
            (ChunkMemoryT<AudioInstance> *) &mixer->audio_instances, i
        );

        if (atomic_get_acquire(&instance->id) == id) {
            return (AudioInstanceState) atomic_get_acquire(&instance->state);
        }
    }

    return AUDIO_INSTANCE_STATE_NONE;
}

/**
 * Starts a loading instance once its asset is playable, releases it if the load failed or it was removed
 *
 * @param AudioMixer*       mixer       Mixer
 * @param AudioInstance*    instance    Instance (state LOADING)
 * @param int32             index       Slot of the instance
 *
 * @return void
 */
static inline
void audio_mixer_instance_load_update(AudioMixer* const mixer, AudioInstance* const instance, int32 index) NO_EXCEPT
{
    const uint32 load_state = atomic_get_acquire(&instance->load.state);
    if (load_state == ASSET_AUDIO_LOAD_RUNNING) {
        return;
    }

    // The thread pool was full, the load is started again before the next mix
    if (load_state == ASSET_AUDIO_LOAD_NONE && instance->id != 0 && instance->load.archive) {
        return;
    }

    const Asset* const asset = instance->load.asset;
    if (load_state != ASSET_AUDIO_LOAD_READY || instance->id == 0 || !asset) {
        audio_mixer_instance_free(mixer, instance, index);

        return;
    }

    const Audio* const audio = (const Audio *) asset->self;

    // The mixer doesn't resample -> the audio must have the output sample rate
    ASSERT_TRUE(!mixer->settings.sample_rate || audio->sample_rate == mixer->settings.sample_rate);

    audio_instance_audio_set(instance, audio, (uint32) asset->data_size - (uint32) AUDIO_HEADER_SIZE);
    atomic_set_release(&instance->state, (int32) AUDIO_INSTANCE_STATE_PLAYING);
}

/**
 * Updates the instances that play an audio after the audio data changed in place (hot reload)
 * The instances are found by their data pointer, the play position is kept if it is still valid
 *
 * WARNING: The mixer must not mix during the update
 *
 * @param AudioMixer*  mixer Mixer
 * @param const Audio* audio Changed audio (same data pointer as before)
 *
 * @return int32 Amount of updated instances
 */
int32 audio_mixer_audio_update(AudioMixer* const mixer, const Audio* const audio) NO_EXCEPT
{
    int32 count = 0;
    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->state != AUDIO_INSTANCE_STATE_PLAYING
            || instance->audio_data != audio->data
        ) {
            continue;
        }

        // A reloaded asset is completely decoded
        instance->audio_size = audio->size;
        instance->channels = audio->channels;

        if (instance->sample_index >= audio_instance_frame_count(instance)) {
            instance->sample_index = 0;
            instance->sample_fraction = 0.0f;
        }

        ++count;
    }

    return count;
}

// Effect parameters
// Times in seconds, frequencies in Hz, gains linear
#define AUDIO_EFFECT_ECHO_DELAY 0.25f
#define AUDIO_EFFECT_ECHO_FEEDBACK 0.45f
#define AUDIO_EFFECT_ECHO_TAPS 3
#define AUDIO_EFFECT_CAVE_DELAY 0.12f
#define AUDIO_EFFECT_CAVE_FEEDBACK 0.5f
#define AUDIO_EFFECT_CAVE_TAPS 4
#define AUDIO_EFFECT_LOWPASS_CUTOFF 500.0f
#define AUDIO_EFFECT_UNDERWATER_CUTOFF 350.0f
#define AUDIO_EFFECT_HIGHPASS_CUTOFF 2000.0f
#define AUDIO_EFFECT_FLANGER_RATE 0.25f
#define AUDIO_EFFECT_FLANGER_MIN 0.001f
#define AUDIO_EFFECT_FLANGER_DEPTH 0.004f
#define AUDIO_EFFECT_CHORUS_RATE 0.8f
#define AUDIO_EFFECT_CHORUS_DELAY 0.025f
#define AUDIO_EFFECT_CHORUS_DEPTH 0.006f
#define AUDIO_EFFECT_FM_RATE 5.0f
#define AUDIO_EFFECT_FM_DEPTH 0.0015f
#define AUDIO_EFFECT_UNDERWATER_RATE 0.7f
#define AUDIO_EFFECT_UNDERWATER_DEPTH 0.002f
#define AUDIO_EFFECT_TREMOLO_RATE 5.0f
#define AUDIO_EFFECT_TREMOLO_DEPTH 0.8f
#define AUDIO_EFFECT_DISTORTION_GAIN 8.0f
#define AUDIO_EFFECT_PITCH_FACTOR 1.25f
#define AUDIO_EFFECT_PITCH_WINDOW 0.05f
#define AUDIO_EFFECT_GRANULAR_LENGTH 0.08f
#define AUDIO_EFFECT_GRANULAR_SPACING 0.1f
#define AUDIO_EFFECT_GRANULAR_GAIN 0.6f
#define AUDIO_EFFECT_PANNING_RATE 0.25f
#define AUDIO_EFFECT_EASE_DURATION 3.0f
#define AUDIO_EFFECT_SPEED_FACTOR 1.5

// Early reflections of the reverb (cave = twice as long), every second tap is mirrored (stereo width)
static const f32 AUDIO_EFFECT_REVERB_TIMES[] = { 0.023f, 0.031f, 0.041f, 0.053f, 0.067f, 0.079f };
static const f32 AUDIO_EFFECT_REVERB_GAINS[] = { 0.35f, 0.30f, 0.26f, 0.22f, 0.18f, 0.15f };

static_assert(AUDIO_CHANNELS == 2, "The mixer output is interleaved stereo");

// Everything the effects of one instance need while mixing
struct AudioEffectContext {
    const AudioInstance* sound;

    // Frames of the sound
    uint32 count;

    // Loaded frames of the sound (< count while the asset is still loading)
    uint32 loaded;

    uint64 effect;
    bool repeat;
    f32 rate;
};

/**
 * Low frequency oscillator
 *
 * @param f64 seconds   Time
 * @param f32 frequency Frequency [Hz]
 *
 * @return f32 -1.0 - 1.0
 */
static FORCE_INLINE
f32 audio_lfo(f64 seconds, f32 frequency) NO_EXCEPT
{
    f64 cycles = seconds * frequency;
    cycles -= (f64) (int64) cycles;
    if (cycles < 0.0) {
        cycles += 1.0;
    }

    // sin_approx only works on [-pi; pi]
    return sin_approx((f32) cycles * OMS_TWO_PI_F32 - OMS_PI_F32);
}

/**
 * Reads one frame of the sound
 * Outside of the sound = silence, a repeated sound wraps around
 *
 * @param const AudioEffectContext* ctx   Effect context
 * @param int64                     frame Frame index
 * @param f32*                      left  Left sample
 * @param f32*                      right Right sample
 *
 * @return void
 */
static FORCE_INLINE
void audio_frame_read(const AudioEffectContext* const ctx, int64 frame, f32* const left, f32* const right) NO_EXCEPT
{
    // One check for the common case (inside the loaded part), frame < 0 is a large unsigned value
    if ((uint64) frame >= ctx->loaded) {
        // Not loaded yet or outside of a sound that isn't repeated
        if ((frame >= 0 && frame < ctx->count) || !ctx->repeat || !ctx->count) {
            *left = 0.0f;
            *right = 0.0f;

            return;
        }

        frame %= (int64) ctx->count;
        if (frame < 0) {
            frame += ctx->count;
        }

        if (frame >= ctx->loaded) {
            *left = 0.0f;
            *right = 0.0f;

            return;
        }
    }

    const AudioInstance* const sound = ctx->sound;
    const int16* const data = (const int16 *) sound->audio_data;

    if (sound->channels == 1) {
        *left = (f32) data[frame];
        *right = *left;
    } else {
        *left = (f32) data[frame * sound->channels];
        *right = (f32) data[frame * sound->channels + 1];
    }
}

/**
 * Reads one frame between two frames (linear interpolation)
 *
 * @param const AudioEffectContext* ctx     Effect context
 * @param f64                       pos     Position in frames
 * @param f32*                      left    Left sample
 * @param f32*                      right   Right sample
 *
 * @return void
 */
static inline
void audio_frame_read_lerp(const AudioEffectContext* const ctx, f64 pos, f32* const left, f32* const right) NO_EXCEPT
{
    int64 frame = (int64) pos;
    if (pos < (f64) frame) {
        --frame;
    }

    const f32 t = (f32) (pos - (f64) frame);

    f32 l0, r0;
    audio_frame_read(ctx, frame, &l0, &r0);

    if (t == 0.0f) {
        *left = l0;
        *right = r0;

        return;
    }

    f32 l1, r1;
    audio_frame_read(ctx, frame + 1, &l1, &r1);

    *left = l0 + (l1 - l0) * t;
    *right = r0 + (r1 - r0) * t;
}

/**
 * Reads the sound with the effects that change the read position (vibrato, pitch shift)
 *
 * @param const AudioEffectContext* ctx     Effect context
 * @param f64                       pos     Position in frames
 * @param f32*                      left    Left sample
 * @param f32*                      right   Right sample
 *
 * @return void
 */
static inline
void audio_effect_source(const AudioEffectContext* const ctx, f64 pos, f32* const left, f32* const right) NO_EXCEPT
{
    const uint64 effect = ctx->effect;
    const f64 seconds = pos / ctx->rate;

    // Vibrato: the read position wobbles -> the frequency is modulated
    if (effect & AUDIO_EFFECT_FM) {
        pos -= AUDIO_EFFECT_FM_DEPTH * ctx->rate * (0.5f + 0.5f * audio_lfo(seconds, AUDIO_EFFECT_FM_RATE));
    }

    if (effect & AUDIO_EFFECT_UNDERWATER) {
        pos -= AUDIO_EFFECT_UNDERWATER_DEPTH * ctx->rate * (0.5f + 0.5f * audio_lfo(seconds, AUDIO_EFFECT_UNDERWATER_RATE));
    }

    if (!(effect & AUDIO_EFFECT_PITCH_SHIFT)) {
        audio_frame_read_lerp(ctx, pos, left, right);

        return;
    }

    // Delay line pitch shifter: two read heads slide through a short window faster than the sound plays,
    // the heads are crossfaded so the jump back at the end of the window can't be heard
    const f64 window = AUDIO_EFFECT_PITCH_WINDOW * ctx->rate;
    f64 phase = (AUDIO_EFFECT_PITCH_FACTOR - 1.0) * pos / window;
    phase -= (f64) (int64) phase;
    if (phase < 0.0) {
        phase += 1.0;
    }

    *left = 0.0f;
    *right = 0.0f;

    for (int32 head = 0; head < 2; ++head) {
        f64 head_phase = phase + 0.5 * head;
        if (head_phase >= 1.0) {
            head_phase -= 1.0;
        }

        // Triangle window: silent at the jump
        const f32 gain = 1.0f - fabsf(2.0f * (f32) head_phase - 1.0f);

        f32 l, r;
        audio_frame_read_lerp(ctx, pos - (1.0 - head_phase) * window, &l, &r);

        *left += l * gain;
        *right += r * gain;
    }
}

/**
 * Reads the sound with the modulated delay effects (flanger, chorus) on top of audio_effect_source()
 * The reflections of echo, reverb, ... are reads of this at earlier positions
 *
 * @param const AudioEffectContext* ctx     Effect context
 * @param f64                       pos     Position in frames
 * @param f32*                      left    Left sample
 * @param f32*                      right   Right sample
 *
 * @return void
 */
static inline
void audio_effect_voice(const AudioEffectContext* const ctx, f64 pos, f32* const left, f32* const right) NO_EXCEPT
{
    audio_effect_source(ctx, pos, left, right);

    const uint64 effect = ctx->effect;
    if (!(effect & (AUDIO_EFFECT_FLANGER | AUDIO_EFFECT_CHORUS))) {
        return;
    }

    const f64 seconds = pos / ctx->rate;
    f32 l, r;

    if (effect & AUDIO_EFFECT_FLANGER) {
        const f32 delay = AUDIO_EFFECT_FLANGER_MIN
            + AUDIO_EFFECT_FLANGER_DEPTH * (0.5f + 0.5f * audio_lfo(seconds, AUDIO_EFFECT_FLANGER_RATE));
        audio_effect_source(ctx, pos - delay * ctx->rate, &l, &r);

        *left = (*left + l) * 0.6f;
        *right = (*right + r) * 0.6f;
    }

    if (effect & AUDIO_EFFECT_CHORUS) {
        // Two voices with different modulation, one weighted to each side
        const f32 delay1 = AUDIO_EFFECT_CHORUS_DELAY + AUDIO_EFFECT_CHORUS_DEPTH * audio_lfo(seconds, AUDIO_EFFECT_CHORUS_RATE);
        const f32 delay2 = AUDIO_EFFECT_CHORUS_DELAY + AUDIO_EFFECT_CHORUS_DEPTH * audio_lfo(seconds + 0.37, AUDIO_EFFECT_CHORUS_RATE * 1.3f);

        f32 l2, r2;
        audio_effect_source(ctx, pos - delay1 * ctx->rate, &l, &r);
        audio_effect_source(ctx, pos - delay2 * ctx->rate, &l2, &r2);

        *left = *left * 0.6f + l * 0.4f + l2 * 0.2f;
        *right = *right * 0.6f + r * 0.2f + r2 * 0.4f;
    }
}

/**
 * Adds the reflections of a reverb
 *
 * @param const AudioEffectContext* ctx     Effect context
 * @param f64                       pos     Position in frames
 * @param f32                       scale   Time scale of the reflections
 * @param f32*                      left    Left sample
 * @param f32*                      right   Right sample
 *
 * @return void
 */
static inline
void audio_effect_reverb(const AudioEffectContext* const ctx, f64 pos, f32 scale, f32* const left, f32* const right) NO_EXCEPT
{
    for (int32 i = 0; i < ARRAY_COUNT(AUDIO_EFFECT_REVERB_TIMES); ++i) {
        f32 l, r;
        audio_effect_voice(ctx, pos - AUDIO_EFFECT_REVERB_TIMES[i] * scale * ctx->rate, &l, &r);

        const f32 gain = AUDIO_EFFECT_REVERB_GAINS[i];
        if (i & 1) {
            *left += r * gain;
            *right += l * gain;
        } else {
            *left += l * gain;
            *right += r * gain;
        }
    }
}

/**
 * One frame of the sound with all position based effects (everything except filters, volume + panning)
 *
 * @param const AudioEffectContext* ctx     Effect context
 * @param f64                       pos     Position in frames
 * @param f32*                      left    Left sample
 * @param f32*                      right   Right sample
 *
 * @return void
 */
static inline
void audio_effect_frame(const AudioEffectContext* const ctx, f64 pos, f32* const left, f32* const right) NO_EXCEPT
{
    audio_effect_voice(ctx, pos, left, right);

    const uint64 effect = ctx->effect;
    f32 l, r;

    if (effect & AUDIO_EFFECT_ECHO) {
        f32 gain = AUDIO_EFFECT_ECHO_FEEDBACK;
        for (int32 i = 1; i <= AUDIO_EFFECT_ECHO_TAPS; ++i) {
            audio_effect_voice(ctx, pos - i * AUDIO_EFFECT_ECHO_DELAY * ctx->rate, &l, &r);
            *left += l * gain;
            *right += r * gain;
            gain *= AUDIO_EFFECT_ECHO_FEEDBACK;
        }
    }

    if (effect & AUDIO_EFFECT_REVERB) {
        audio_effect_reverb(ctx, pos, 1.0f, left, right);
    }

    if (effect & AUDIO_EFFECT_CAVE) {
        f32 gain = AUDIO_EFFECT_CAVE_FEEDBACK;
        for (int32 i = 1; i <= AUDIO_EFFECT_CAVE_TAPS; ++i) {
            audio_effect_voice(ctx, pos - i * AUDIO_EFFECT_CAVE_DELAY * ctx->rate, &l, &r);
            *left += l * gain;
            *right += r * gain;
            gain *= AUDIO_EFFECT_CAVE_FEEDBACK;
        }

        audio_effect_reverb(ctx, pos, 2.0f, left, right);
    }

    if (effect & AUDIO_EFFECT_GRANULAR_DELAY) {
        // Every grain repeats a part of the past (1 - 4 grain delays back, pseudo random per grain)
        const f64 grains = pos / (AUDIO_EFFECT_GRANULAR_LENGTH * ctx->rate);
        int64 grain = (int64) grains;
        if (grains < (f64) grain) {
            --grain;
        }

        const uint32 hash = (uint32) grain * 2654435761U;
        const f32 delay = AUDIO_EFFECT_GRANULAR_SPACING * (f32) (1 + ((hash >> 28) & 3));

        // Grain envelope (sine window)
        const f32 envelope = sin_approx((f32) (grains - (f64) grain) * OMS_PI_F32);

        audio_effect_voice(ctx, pos - delay * ctx->rate, &l, &r);
        *left += l * AUDIO_EFFECT_GRANULAR_GAIN * envelope;
        *right += r * AUDIO_EFFECT_GRANULAR_GAIN * envelope;
    }
}

/**
 * One pole lowpass/highpass coefficients
 *
 * @param f32 cutoff    Cutoff frequency [Hz]
 * @param f32 rate      Sample rate [Hz]
 *
 * @return f32 alpha of the lowpass (the highpass uses rc / (rc + dt) = 1 - alpha)
 */
static FORCE_INLINE
f32 audio_filter_alpha(f32 cutoff, f32 rate) NO_EXCEPT
{
    const f32 rc = 1.0f / (OMS_TWO_PI_F32 * cutoff);
    const f32 dt = 1.0f / rate;

    return dt / (rc + dt);
}

/**
 * Adds stereo frames to the mix buffer
 *
 * @param f32*          mix     Mix buffer (interleaved stereo)
 * @param const int16*  data    Samples of the sound
 * @param uint32        frames  Frames to mix
 * @param int32         channels Channels of the sound (1 or 2), a mono sound is added to both channels
 * @param f32           left    Gain of the left output channel
 * @param f32           right   Gain of the right output channel
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
static
void audio_mix_frames(
    f32* const __restrict mix,
    const int16* const __restrict data,
    uint32 frames,
    int32 channels,
    f32 left,
    f32 right,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    uint32 j = 0;

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            const f32 gains[4] = { left, right, left, right };
            const float32x4_t gain_4 = vld1q_f32(gains);
            for (; j + 4 <= frames; j += 4) {
                int16x8_t samples;
                if (channels == 1) {
                    const int16x4_t mono = vld1_s16(data + j);
                    samples = vcombine_s16(vzip1_s16(mono, mono), vzip2_s16(mono, mono));
                } else {
                    samples = vld1q_s16(data + j * 2);
                }

                f32* const out = mix + j * 2;
                vst1q_f32(out, vaddq_f32(vld1q_f32(out), vmulq_f32(vcvtq_f32_s32(vmovl_s16(vget_low_s16(samples))), gain_4)));
                vst1q_f32(out + 4, vaddq_f32(vld1q_f32(out + 4), vmulq_f32(vcvtq_f32_s32(vmovl_s16(vget_high_s16(samples))), gain_4)));
            }
        }
    #else
        #if defined(__AVX512F__)
            if (steps >= 16) {
                const __m512 gain_16 = _mm512_broadcast_f32x4(_mm_setr_ps(left, right, left, right));
                for (; j + 8 <= frames; j += 8) {
                    __m256i samples;
                    if (channels == 1) {
                        const __m128i mono = _mm_loadu_si128((const __m128i *) (data + j));
                        samples = _mm256_set_m128i(_mm_unpackhi_epi16(mono, mono), _mm_unpacklo_epi16(mono, mono));
                    } else {
                        samples = _mm256_loadu_si256((const __m256i *) (data + j * 2));
                    }

                    f32* const out = mix + j * 2;
                    _mm512_storeu_ps(out, _mm512_add_ps(
                        _mm512_loadu_ps(out),
                        _mm512_mul_ps(_mm512_cvtepi32_ps(_mm512_cvtepi16_epi32(samples)), gain_16)
                    ));
                }
            }
        #endif

        #if defined(__AVX2__)
            if (steps >= 8) {
                const __m256 gain_8 = _mm256_setr_ps(left, right, left, right, left, right, left, right);
                for (; j + 4 <= frames; j += 4) {
                    __m128i samples;
                    if (channels == 1) {
                        samples = _mm_loadl_epi64((const __m128i *) (data + j));
                        samples = _mm_unpacklo_epi16(samples, samples);
                    } else {
                        samples = _mm_loadu_si128((const __m128i *) (data + j * 2));
                    }

                    f32* const out = mix + j * 2;
                    _mm256_storeu_ps(out, _mm256_add_ps(
                        _mm256_loadu_ps(out),
                        _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(samples)), gain_8)
                    ));
                }
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                const __m128 gain_4 = _mm_setr_ps(left, right, left, right);
                for (; j + 4 <= frames; j += 4) {
                    __m128i samples;
                    if (channels == 1) {
                        samples = _mm_loadl_epi64((const __m128i *) (data + j));
                        samples = _mm_unpacklo_epi16(samples, samples);
                    } else {
                        samples = _mm_loadu_si128((const __m128i *) (data + j * 2));
                    }

                    f32* const out = mix + j * 2;
                    _mm_storeu_ps(out, _mm_add_ps(
                        _mm_loadu_ps(out),
                        _mm_mul_ps(_mm_cvtepi32_ps(_mm_cvtepi16_epi32(samples)), gain_4)
                    ));
                    _mm_storeu_ps(out + 4, _mm_add_ps(
                        _mm_loadu_ps(out + 4),
                        _mm_mul_ps(_mm_cvtepi32_ps(_mm_cvtepi16_epi32(_mm_srli_si128(samples, 8))), gain_4)
                    ));
                }
            }
        #endif
    #endif

    for (; j < frames; ++j) {
        const f32 sample_left = (f32) data[j * channels];
        const f32 sample_right = channels == 1 ? sample_left : (f32) data[j * channels + 1];

        mix[j * 2] += sample_left * left;
        mix[j * 2 + 1] += sample_right * right;
    }
}

/**
 * Applies the master volume and converts the mix buffer to int16 (clipped)
 *
 * @param int16*        out     Output samples
 * @param const f32*    mix     Mix buffer
 * @param uint32        samples Number of samples (frames * channels)
 * @param f32           master  Master volume
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
static
void audio_mix_output(
    int16* const __restrict out,
    const f32* const __restrict mix,
    uint32 samples,
    f32 master,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    uint32 j = 0;

    // Clipped before the conversion: values outside of the int32 range would become INT32_MIN
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            const float32x4_t min_value = vdupq_n_f32(-32768.0f);
            const float32x4_t max_value = vdupq_n_f32(32767.0f);
            for (; j + 8 <= samples; j += 8) {
                const float32x4_t a = vminq_f32(vmaxq_f32(vmulq_n_f32(vld1q_f32(mix + j), master), min_value), max_value);
                const float32x4_t b = vminq_f32(vmaxq_f32(vmulq_n_f32(vld1q_f32(mix + j + 4), master), min_value), max_value);
                vst1q_s16(out + j, vcombine_s16(vmovn_s32(vcvtq_s32_f32(a)), vmovn_s32(vcvtq_s32_f32(b))));
            }
        }
    #else
        #if defined(__AVX512F__)
            if (steps >= 16) {
                const __m512 master_16 = _mm512_set1_ps(master);
                const __m512 min_value = _mm512_set1_ps(-32768.0f);
                const __m512 max_value = _mm512_set1_ps(32767.0f);
                for (; j + 16 <= samples; j += 16) {
                    const __m512 a = _mm512_min_ps(
                        _mm512_max_ps(_mm512_mul_ps(_mm512_loadu_ps(mix + j), master_16), min_value),
                        max_value
                    );
                    _mm256_storeu_si256((__m256i *) (out + j), _mm512_cvtepi32_epi16(_mm512_cvttps_epi32(a)));
                }
            }
        #endif

        #if defined(__AVX2__)
            if (steps >= 8) {
                const __m256 master_8 = _mm256_set1_ps(master);
                const __m256 min_value = _mm256_set1_ps(-32768.0f);
                const __m256 max_value = _mm256_set1_ps(32767.0f);
                for (; j + 16 <= samples; j += 16) {
                    const __m256 a = _mm256_min_ps(
                        _mm256_max_ps(_mm256_mul_ps(_mm256_loadu_ps(mix + j), master_8), min_value),
                        max_value
                    );
                    const __m256 b = _mm256_min_ps(
                        _mm256_max_ps(_mm256_mul_ps(_mm256_loadu_ps(mix + j + 8), master_8), min_value),
                        max_value
                    );

                    // The pack works per 128 bit lane -> restore the order
                    const __m256i packed = _mm256_packs_epi32(_mm256_cvttps_epi32(a), _mm256_cvttps_epi32(b));
                    _mm256_storeu_si256((__m256i *) (out + j), _mm256_permute4x64_epi64(packed, _MM_SHUFFLE(3, 1, 2, 0)));
                }
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                const __m128 master_4 = _mm_set1_ps(master);
                const __m128 min_value = _mm_set1_ps(-32768.0f);
                const __m128 max_value = _mm_set1_ps(32767.0f);
                for (; j + 8 <= samples; j += 8) {
                    const __m128 a = _mm_min_ps(_mm_max_ps(_mm_mul_ps(_mm_loadu_ps(mix + j), master_4), min_value), max_value);
                    const __m128 b = _mm_min_ps(_mm_max_ps(_mm_mul_ps(_mm_loadu_ps(mix + j + 4), master_4), min_value), max_value);
                    _mm_storeu_si128((__m128i *) (out + j), _mm_packs_epi32(_mm_cvttps_epi32(a), _mm_cvttps_epi32(b)));
                }
            }
        #endif
    #endif

    for (; j < samples; ++j) {
        out[j] = (int16) oms_clamp(mix[j] * master, -32768.0f, 32767.0f);
    }
}

/**
 * Mixes a sound without effects into the mix buffer (fast path)
 *
 * @param AudioMixer*       mixer       Mixer
 * @param AudioInstance*    sound       Sound
 * @param f32*              mix         First frame of the sound in the mix buffer
 * @param uint32            frames      Frames to mix
 * @param f32               gain_left   Gain of the left output channel
 * @param f32               gain_right  Gain of the right output channel
 * @param int32             steps       Runtime SIMD step size
 *
 * @return bool The sound ended
 */
static
bool audio_mixer_mix_plain(
    const AudioMixer* const mixer,
    AudioInstance* const sound,
    f32* const mix,
    uint32 frames,
    f32 gain_left,
    f32 gain_right,
    int32 steps
) NO_EXCEPT
{
    const uint32 count = audio_instance_frame_count(sound);
    const uint32 loaded = audio_instance_loaded_frame_count(sound);
    const bool repeat = (sound->effect | mixer->effect) & AUDIO_EFFECT_REPEAT;
    const int16* const data = (const int16 *) sound->audio_data;
    const int32 channels = sound->channels;

    // The SIMD paths only support mono and stereo
    const int32 mix_steps = channels <= 2 ? steps : 1;

    uint32 index = sound->sample_index;
    uint32 j = 0;
    while (j < frames) {
        if (index >= count) {
            if (!repeat || !count) {
                return true;
            }

            index = 0;
        }

        // The asset is still loading and the loading is behind -> silence, the position waits for the data
        if (index >= loaded) {
            STATS_INCREMENT_DEBUG(DEBUG_COUNTER_AUDIO_UNDERRUN);
            break;
        }

        // Continuous frames until the end of the sound/loaded data
        const uint32 segment = oms_min(frames - j, oms_min(count, loaded) - index);
        audio_mix_frames(mix + j * 2, data + (size_t) index * channels, segment, channels, gain_left, gain_right, mix_steps);

        index += segment;
        j += segment;
    }

    sound->sample_index = index;
    sound->sample_fraction = 0.0f;

    return false;
}

/**
 * Frames of the sound per output frame
 *
 * @param const AudioInstance*  sound   Sound
 * @param uint64                effect  Effects (sound + mixer)
 *
 * @return f64
 */
static FORCE_INLINE
f64 audio_instance_step(const AudioInstance* const sound, uint64 effect) NO_EXCEPT
{
    const f64 pitch = sound->pitch > 0.0f ? (f64) sound->pitch : 1.0;

    return (effect & AUDIO_EFFECT_SPEED) ? pitch * AUDIO_EFFECT_SPEED_FACTOR : pitch;
}

/**
 * Mixes a sound with a changed pitch but without other effects into the mix buffer (linear interpolation)
 *
 * Much cheaper than audio_mixer_mix_effects(), the short sounds of a sound set almost always have a random pitch
 *
 * @param AudioInstance*    sound       Sound
 * @param f32*              mix         First frame of the sound in the mix buffer
 * @param uint64            effect      Effects (sound + mixer), only AUDIO_EFFECT_REPEAT + AUDIO_EFFECT_SPEED
 * @param uint32            frames      Frames to mix
 * @param f32               gain_left   Gain of the left output channel
 * @param f32               gain_right  Gain of the right output channel
 *
 * @return bool The sound ended
 */
static
bool audio_mixer_mix_pitch(
    AudioInstance* const __restrict sound,
    f32* const __restrict mix,
    uint64 effect,
    uint32 frames,
    f32 gain_left,
    f32 gain_right
) NO_EXCEPT
{
    const uint32 count = audio_instance_frame_count(sound);
    const uint32 loaded = audio_instance_loaded_frame_count(sound);
    const bool repeat = (effect & AUDIO_EFFECT_REPEAT) != 0;
    const int16* const data = (const int16 *) sound->audio_data;
    const f64 step = audio_instance_step(sound, effect);

    const uint32 channels = (uint32) sound->channels;
    const uint32 right_channel = channels > 1 ? 1 : 0;

    f64 pos = (f64) sound->sample_index + sound->sample_fraction;
    bool ended = false;

    for (uint32 j = 0; j < frames; ++j) {
        if (pos >= (f64) count) {
            if (!repeat || !count) {
                ended = true;
                break;
            }

            pos -= (f64) count * (f64) (int64) (pos / (f64) count);
        }

        const uint32 index = (uint32) pos;

        // The asset is still loading and the loading is behind -> silence, the position waits for the data
        if (index >= loaded) {
            STATS_INCREMENT_DEBUG(DEBUG_COUNTER_AUDIO_UNDERRUN);
            break;
        }

        // The last frame is held, a repeated sound continues with its first frame
        uint32 next = index + 1;
        if (next >= loaded) {
            next = repeat && loaded == count ? 0 : index;
        }

        const int16* const a = data + (size_t) index * channels;
        const int16* const b = data + (size_t) next * channels;
        const f32 t = (f32) (pos - (f64) index);

        mix[j * 2] += ((f32) a[0] + (f32) (b[0] - a[0]) * t) * gain_left;
        mix[j * 2 + 1] += ((f32) a[right_channel] + (f32) (b[right_channel] - a[right_channel]) * t) * gain_right;

        pos += step;
    }

    if (repeat && count && pos >= (f64) count) {
        pos -= (f64) count * (f64) (int64) (pos / (f64) count);
    }

    sound->sample_index = (uint32) pos;
    sound->sample_fraction = (f32) (pos - (f64) sound->sample_index);

    return ended;
}

/**
 * Mixes a sound with effects into the mix buffer
 *
 * @param AudioMixer*       mixer       Mixer
 * @param AudioInstance*    sound       Sound
 * @param f32*              mix         First frame of the sound in the mix buffer
 * @param uint64            effect      Effects (sound + mixer)
 * @param uint32            frames      Frames to mix
 * @param f32               gain_left   Gain of the left output channel
 * @param f32               gain_right  Gain of the right output channel
 *
 * @return bool The sound ended
 */
static
bool audio_mixer_mix_effects(
    const AudioMixer* const mixer,
    AudioInstance* const sound,
    f32* const mix,
    uint64 effect,
    uint32 frames,
    f32 gain_left,
    f32 gain_right
) NO_EXCEPT
{
    AudioEffectContext ctx;
    ctx.sound = sound;
    ctx.count = audio_instance_frame_count(sound);
    ctx.loaded = audio_instance_loaded_frame_count(sound);
    ctx.effect = effect;
    ctx.repeat = (effect & AUDIO_EFFECT_REPEAT) != 0;
    ctx.rate = (f32) mixer->settings.sample_rate;

    const f64 count = (f64) ctx.count;
    const f64 step = audio_instance_step(sound, effect);
    const f32 ease_frames = AUDIO_EFFECT_EASE_DURATION * ctx.rate;

    // Both lowpass effects share the filter, the lower cutoff wins
    const bool lowpass = (effect & (AUDIO_EFFECT_LOWPASS | AUDIO_EFFECT_UNDERWATER)) != 0;
    const f32 lowpass_alpha = audio_filter_alpha(
        (effect & AUDIO_EFFECT_UNDERWATER) ? AUDIO_EFFECT_UNDERWATER_CUTOFF : AUDIO_EFFECT_LOWPASS_CUTOFF,
        ctx.rate
    );
    const f32 highpass_alpha = 1.0f - audio_filter_alpha(AUDIO_EFFECT_HIGHPASS_CUTOFF, ctx.rate);

    f32 lowpass_left = sound->lowpass_left;
    f32 lowpass_right = sound->lowpass_right;
    f32 highpass_left = sound->highpass_left;
    f32 highpass_right = sound->highpass_right;
    f32 highpass_in_left = sound->highpass_in_left;
    f32 highpass_in_right = sound->highpass_in_right;

    f64 pos = (f64) sound->sample_index + sound->sample_fraction;
    bool ended = false;

    for (uint32 j = 0; j < frames; ++j) {
        if (pos >= count) {
            if (!ctx.repeat || !ctx.count) {
                ended = true;
                break;
            }

            pos -= count * (f64) (int64) (pos / count);
        }

        // The asset is still loading and the loading is behind -> silence, the position waits for the data
        if (pos >= (f64) ctx.loaded) {
            STATS_INCREMENT_DEBUG(DEBUG_COUNTER_AUDIO_UNDERRUN);
            break;
        }

        f32 left, right;
        audio_effect_frame(&ctx, pos, &left, &right);

        if (lowpass) {
            lowpass_left += lowpass_alpha * (left - lowpass_left);
            lowpass_right += lowpass_alpha * (right - lowpass_right);
            left = lowpass_left;
            right = lowpass_right;
        }

        if (effect & AUDIO_EFFECT_HIGHPASS) {
            highpass_left = highpass_alpha * (highpass_left + left - highpass_in_left);
            highpass_right = highpass_alpha * (highpass_right + right - highpass_in_right);
            highpass_in_left = left;
            highpass_in_right = right;
            left = highpass_left;
            right = highpass_right;
        }

        f32 gain = 1.0f;
        const f64 seconds = pos / ctx.rate;

        if (effect & AUDIO_EFFECT_TREMOLO) {
            gain *= 1.0f - AUDIO_EFFECT_TREMOLO_DEPTH * (0.5f + 0.5f * audio_lfo(seconds, AUDIO_EFFECT_TREMOLO_RATE));
        }

        if (effect & AUDIO_EFFECT_EASE_IN) {
            gain *= oms_min((f32) pos / ease_frames, 1.0f);
        }

        if (effect & AUDIO_EFFECT_EASE_OUT) {
            gain *= oms_min((f32) (count - pos) / ease_frames, 1.0f);
        }

        if (effect & AUDIO_EFFECT_DISTORTION) {
            // Soft clipping x / (1 + |x|), normalized to full scale
            const f32 norm = (1.0f + AUDIO_EFFECT_DISTORTION_GAIN) / AUDIO_EFFECT_DISTORTION_GAIN * 32767.0f * 0.7f;
            const f32 l = left / 32768.0f * AUDIO_EFFECT_DISTORTION_GAIN;
            const f32 r = right / 32768.0f * AUDIO_EFFECT_DISTORTION_GAIN;
            left = l / (1.0f + fabsf(l)) * norm;
            right = r / (1.0f + fabsf(r)) * norm;
        }

        if (effect & AUDIO_EFFECT_STEREO_PANNING) {
            // Equal power panning, 1.0 in the center
            const f32 pan = (0.5f + 0.5f * audio_lfo(seconds, AUDIO_EFFECT_PANNING_RATE)) * OMS_PI_OVER_TWO_F32;
            left *= cos_approx(pan) * SQRT_2F;
            right *= sin_approx(pan) * SQRT_2F;
        }

        mix[j * 2] += left * gain * gain_left;
        mix[j * 2 + 1] += right * gain * gain_right;

        pos += step;
    }

    sound->lowpass_left = lowpass_left;
    sound->lowpass_right = lowpass_right;
    sound->highpass_left = highpass_left;
    sound->highpass_right = highpass_right;
    sound->highpass_in_left = highpass_in_left;
    sound->highpass_in_right = highpass_in_right;

    if (pos >= count && ctx.repeat && ctx.count) {
        pos -= count * (f64) (int64) (pos / count);
    }

    sound->sample_index = (uint32) pos;
    sound->sample_fraction = (f32) (pos - (f64) sound->sample_index);

    return ended;
}

// Measurements the clock is averaged over (~0.6 s with a mix every 10 ms)
#define AUDIO_MIXER_CLOCK_SAMPLES 64

// Larger differences are a gap in the output (e.g. new device, breakpoint) and not the noise of a measurement
#define AUDIO_MIXER_CLOCK_RESET (20 * MILLI_MICRO)

/**
 * Updates the output clock of the mixer, has to be called right before audio_mixer_mix()
 *
 * The delay of most audio APIs changes in steps of up to 10 ms. A start time that is converted with a single
 * measurement would have the same error, the average is precise and the same for all sounds.
 *
 * @param AudioMixer*   mixer   Mixer
 * @param uint64        time    Current time (time_mu())
 * @param uint32        delay   Frames that are heard before the next mix (audio_buffer_delay())
 *
 * @return void
 */
void audio_mixer_clock_update(AudioMixer* const mixer, uint64 time, uint32 delay) NO_EXCEPT
{
    const f64 frame_us = (f64) SEC_MICRO / (f64) mixer->settings.sample_rate;
    const f64 origin = (f64) time + ((f64) delay - (f64) mixer->frames_mixed) * frame_us;
    const f64 difference = origin - mixer->clock_origin;

    if (!mixer->clock_samples
        || difference > (f64) AUDIO_MIXER_CLOCK_RESET
        || difference < -((f64) AUDIO_MIXER_CLOCK_RESET)
    ) {
        mixer->clock_origin = origin;
        mixer->clock_samples = 1;

        return;
    }

    mixer->clock_samples = oms_min(mixer->clock_samples + 1, AUDIO_MIXER_CLOCK_SAMPLES);
    mixer->clock_origin += difference / (f64) mixer->clock_samples;
}

/**
 * Frames of the next mix before a start time
 *
 * @param const AudioMixer* mixer       Mixer
 * @param uint64            start_time  Time (time_mu()), 0 = as soon as possible
 * @param uint32            frames      Frames of the next mix
 *
 * @return uint32 0 = the time already passed, frames = the time isn't part of the next mix
 */
static inline
uint32 audio_mixer_start_offset(const AudioMixer* const mixer, uint64 start_time, uint32 frames) NO_EXCEPT
{
    if (!start_time || !mixer->clock_samples) {
        return 0;
    }

    const f64 start_frame = ((f64) start_time - mixer->clock_origin) * (f64) mixer->settings.sample_rate / (f64) SEC_MICRO;

    // + 0.5 = nearest frame
    const f64 offset = start_frame - (f64) mixer->frames_mixed + 0.5;
    if (offset < 1.0) {
        return 0;
    }

    return offset >= (f64) frames ? frames : (uint32) offset;
}

/**
 * Waits until the audio device needs the next mix
 *
 * All mixers play on the same device, it takes the data of all of them at the same time
 *
 * @param const AudioMixer* mixers      Mixers
 * @param int32             count       Mixers
 * @param uint32            interval_us Time to sleep if the audio API can't wake the thread
 *
 * @return void
 */
inline
void audio_mixers_wait(const AudioMixer* const mixers, int32 count, uint32 interval_us) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (mixers[i].state_old == AUDIO_MIXER_STATE_ACTIVE
            && audio_buffer_wait(&mixers[i].api_setting, mixers[i].settings.type, 2 * interval_us)
        ) {
            return;
        }
    }

    thread_usleep(interval_us);
}

/**
 * Has to be called by a reloaded library before it uses the mixers of the replaced version
 *
 * @param const AudioMixer* mixers  Mixers
 * @param int32             count   Mixers
 *
 * @return void
 */
inline
void audio_mixers_rebind(const AudioMixer* const mixers, int32 count) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (mixers[i].state_old == AUDIO_MIXER_STATE_ACTIVE || mixers[i].state_old == AUDIO_MIXER_STATE_INACTIVE) {
            audio_api_rebind(mixers[i].settings.type);
        }
    }
}

// Frames with a constant gain while the gain changes (volume, position), short enough that the steps can't be heard
#define AUDIO_MIXER_GAIN_FRAMES 32

/**
 * Mixes a sound into the mix buffer
 *
 * The gain changes continuously from the last to the current value, a moving sound or listener would crackle otherwise.
 * The fade out of a stopped sound and the attenuation by the focus are part of the gain.
 *
 * @param AudioMixer*       mixer   Mixer
 * @param AudioInstance*    sound   Sound
 * @param f32*              mix     First frame of the sound in the mix buffer
 * @param uint32            frames  Frames to mix
 * @param int32             steps   Runtime SIMD step size
 *
 * @return bool The sound ended
 */
static
bool audio_mixer_mix_sound(
    const AudioMixer* const mixer,
    AudioInstance* const sound,
    f32* const mix,
    uint32 frames,
    int32 steps
) NO_EXCEPT
{
    f32 left;
    f32 right;
    audio_instance_gain(&mixer->listener, sound, &left, &right);

    // A new sound doesn't fade to its attenuation
    const f32 duck = sound->id && sound->id == mixer->focus_id ? 0.0f : mixer->duck_target;
    const f32 duck_change = sound->is_mixed && mixer->duck_step > 0.0f ? mixer->duck_step * (f32) frames : 1.0f;
    sound->duck += oms_clamp(duck - sound->duck, -duck_change, duck_change);

    f32 gain = 1.0f - sound->duck;
    if (sound->fade_frames_total) {
        sound->fade_frames -= oms_min(sound->fade_frames, frames);
        gain *= (f32) sound->fade_frames / (f32) sound->fade_frames_total;
    }

    left *= gain;
    right *= gain;

    if (!sound->is_mixed) {
        sound->is_mixed = true;
        sound->gain_left = left;
        sound->gain_right = right;
    }

    const bool is_constant = sound->gain_left == left && sound->gain_right == right;
    const f32 step_left = (left - sound->gain_left) / (f32) frames;
    const f32 step_right = (right - sound->gain_right) / (f32) frames;

    // The repeat isn't an effect of the samples, the speed is only another pitch
    const uint64 effect = sound->effect | mixer->effect;
    const bool has_effects = (effect & ~((uint64) (AUDIO_EFFECT_REPEAT | AUDIO_EFFECT_SPEED))) != 0;
    const bool has_pitch = audio_instance_step(sound, effect) != 1.0;

    bool ended = false;
    uint32 j = 0;
    while (j < frames && !ended) {
        const uint32 segment = is_constant ? frames : oms_min(frames - j, (uint32) AUDIO_MIXER_GAIN_FRAMES);
        const f32 gain_left = sound->gain_left + step_left * (f32) (j + segment);
        const f32 gain_right = sound->gain_right + step_right * (f32) (j + segment);
        f32* const out = mix + j * 2;

        if (has_effects) {
            ended = audio_mixer_mix_effects(mixer, sound, out, effect, segment, gain_left, gain_right);
        } else if (has_pitch) {
            ended = audio_mixer_mix_pitch(sound, out, effect, segment, gain_left, gain_right);
        } else {
            ended = audio_mixer_mix_plain(mixer, sound, out, segment, gain_left, gain_right, steps);
        }

        j += segment;
    }

    sound->gain_left = left;
    sound->gain_right = right;

    return ended || (sound->fade_frames_total && !sound->fade_frames);
}

/**
 * Mixes all sounds of the mixer into the output buffer (mixer->settings.buffer)
 * Sounds that ended (no AUDIO_EFFECT_REPEAT) are removed from the mixer
 * Sounds with a start time begin at the exact frame of the mix
 *
 * The sounds are summed up in f32 (mixer->buffer_mix) without limit, the master volume and the clipping
 * to int16 are applied once at the end -> the result doesn't depend on the order of the sounds
 * (clipping after every sound would distort sums that only temporarily exceed the int16 range)
 *
 * @param AudioMixer*   mixer   Mixer
 * @param uint32        size    Output size in bytes
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
void audio_mixer_mix(AudioMixer* mixer, uint32 size, int32 steps = 16) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_MIXER_MIX);

    const uint32 frames = size / mixer->settings.sample_size;
    const uint32 samples = frames * AUDIO_CHANNELS;
    f32* const mix = mixer->buffer_mix;
    memset(mix, 0, samples * sizeof(f32));

    // We always output the full requested size (silence if no sound is playing)
    // Otherwise the audio API cursor and our write position drift apart and old buffer content gets replayed
    mixer->settings.sample_buffer_size = frames * mixer->settings.sample_size;

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const sound = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (sound->state == AUDIO_INSTANCE_STATE_NONE) {
            continue;
        }

        if (sound->state == AUDIO_INSTANCE_STATE_LOADING) {
            audio_mixer_instance_load_update(mixer, sound, i);
            if (sound->state != AUDIO_INSTANCE_STATE_PLAYING) {
                continue;
            }
        }

        uint32 offset = 0;
        if (sound->start_time) {
            offset = audio_mixer_start_offset(mixer, sound->start_time, frames);
            if (offset >= frames) {
                continue;
            }

            sound->start_time = 0;
        }

        // @bug This could result in invalid counts during the rendering since we may render
        //      after setting to 0 and before this loop finished
        STATS_INCREMENT_DEBUG(DEBUG_COUNTER_AUDIO_COUNT);

        if (audio_mixer_mix_sound(mixer, sound, mix + offset * 2, frames - offset, steps)) {
            audio_mixer_instance_free(mixer, sound, i);
        }
    }

    mixer->frames_mixed += frames;

    // Master volume + conversion to the int16 output, the only place where the signal is clipped
    const f32 master = mixer->settings.master_volume * mixer->settings.master_volume;
    audio_mix_output(mixer->settings.buffer, mix, samples, master, steps);
}

#endif