/**
 * Commands for the audio mixers
 *
 * Only the thread that mixes changes the mixers. All other threads describe what they want in a small command, the
 * mixing thread executes the commands in the order they were queued right before it mixes.
 *
 *      any thread:     thrd_cmd_audio_*() (AudioCommandProducer.h)
 *      mixing thread:  audio_commands_execute(), audio_emitters_update() (AudioCommandConsumer.h)
 *
 * The order matters: a stop must never overtake the play command it belongs to.
 * Executing a command never blocks. Files are loaded by the thread pool.
 *
 * Sound sets (SoundSet.h) are played once by a command or repeatedly by an emitter, which plays a random sound of its
 * set after a random interval (e.g. the birds of a forest) or repeats one sound (e.g. a river) until it is stopped.
 *
 * The focus attenuates all other sounds while one sound plays (e.g. the voice of an npc).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_COMMAND_H
#define COMS_AUDIO_COMMAND_H

#include "../stdlib/Stdlib.h"
#include "../memory/MPSCQueueT.h"
#include "../memory/ThrdChunkMemory.h"
#include "../asset/AssetArchive.h"
#include "../asset/AssetManagementSystem.h"
#include "../thread/ThreadPool.h"
#include "AudioMixer.h"
#include "SoundSet.h"

enum AudioCommandType : uint8 {
    AUDIO_COMMAND_PLAY,
    AUDIO_COMMAND_STOP,
    AUDIO_COMMAND_STOP_MIXER,
    AUDIO_COMMAND_EFFECT,

    // Moves the instances of a sound with a position
    AUDIO_COMMAND_POSITION,

    AUDIO_COMMAND_LISTENER,
    AUDIO_COMMAND_ORIGIN_SHIFT,

    AUDIO_COMMAND_SET_LOAD,
    AUDIO_COMMAND_SET_PLAY,

    AUDIO_COMMAND_EMITTER_START,
    AUDIO_COMMAND_EMITTER_STOP,

    AUDIO_COMMAND_FOCUS_START,
    AUDIO_COMMAND_FOCUS_STOP,
};

struct AudioCommand {
    // AudioEffect flags
    uint64 effect;

    // AUDIO_COMMAND_PLAY + SET_PLAY: time (time_mu()) the sound should be heard, 0 = as soon as possible
    uint64 start_time;

    // Linear gain of the instance (0.0 - 1.0)
    // AUDIO_COMMAND_FOCUS_START: linear gain of all other sounds
    f32 volume;

    // Playback rate, a set multiplies it with its random pitch
    f32 pitch;

    // Position of the sound, emitter or listener, AUDIO_COMMAND_ORIGIN_SHIFT: movement of the origin
    v3_f32 position;

    // AUDIO_COMMAND_LISTENER: direction of the right ear
    v3_f32 right;

    // Sounds with a position: see AudioInstance
    f32 distance_min;
    f32 distance_max;

    // AUDIO_COMMAND_EMITTER_START: see AudioEmitterInfo
    f32 spread_min;
    f32 spread_max;
    uint32 interval_min;
    uint32 interval_max;

    // Milliseconds of the fade: STOP, STOP_MIXER, EMITTER_STOP, FOCUS_START, FOCUS_STOP
    uint32 fade_ms;

    // Index in AudioCommandBuffer::mixers
    int32 mixer_id;

    // Audio asset or sound set
    int32 asset_id;

    // Mixer instance id (0 = asset id + 1) or id of the emitter
    int32 instance_id;

    AudioCommandType type;

    // The instances with the same id are stopped first (restart instead of a second instance)
    bool replace;

    // position is used, otherwise the sound is heard everywhere
    bool is_positional;

    // AUDIO_COMMAND_EMITTER_START: see AudioEmitterInfo
    bool is_loop;
};

// AudioSoundSet::state
enum AudioSoundSetState : uint32 {
    // Free slot
    AUDIO_SOUND_SET_STATE_NONE,

    // The thread pool was full, the load is started before the next mix
    AUDIO_SOUND_SET_STATE_WAITING,

    // The job is queued or loads the set + its sounds
    AUDIO_SOUND_SET_STATE_LOADING,

    // The set and all its sounds are loaded
    AUDIO_SOUND_SET_STATE_READY,

    AUDIO_SOUND_SET_STATE_FAILED,
};

// Sound set that was played or loaded once, stays loaded
struct AudioSoundSet {
    // @type AudioSoundSetState
    // Written by the job with atomic_set_release(), read with atomic_get_acquire()
    uint32 state;

    int32 set_id;

    // Valid once state is AUDIO_SOUND_SET_STATE_READY
    const SoundSet* set;

    // Input of the job
    const AssetArchive* asset_archives;
    AssetManagementSystem* ams;
    ThrdChunkMemory* mem;

    SoundSetPlayState play_state;

    // Last play command while the set was loading, executed once it is loaded
    bool has_pending;
    AudioCommand pending;
};

// Description of an emitter, belongs to a place in the world (thrd_cmd_audio_emitter_start())
struct AudioEmitterInfo {
    int32 set_id;

    // Index in AudioCommandBuffer::mixers
    int32 mixer_id;

    // false = the emitter follows the listener (e.g. ambience), position is ignored
    bool is_positional;
    v3_f32 position;

    // World units: the sounds play this far around the emitter in a random direction, max = 0: at the emitter
    f32 spread_min;
    f32 spread_max;

    // World units: full volume up to distance_min, silent at distance_max
    f32 distance_min;
    f32 distance_max;

    // One sound of the set repeats without a pause (e.g. river, wind), the spread and the interval are ignored
    bool is_loop;

    // Milliseconds between two sounds, max must not be 0
    uint32 interval_min;
    uint32 interval_max;

    // Linear gain on top of the volume of the set (0.0 - 1.0)
    f32 volume;

    // AudioEffect flags
    uint64 effect;
};

// Plays a sound set again and again
struct AudioEmitter {
    // 0 = free slot
    int32 id;

    // AUDIO_COMMAND_EMITTER_START, used to play the sounds
    AudioCommand cmd;

    // Time (time_mu()) of the next sound, 0 = not known yet (the set is still loading)
    uint64 next_time;

    // Random volume of the set for the repeated sound (AudioEmitterInfo::is_loop)
    f32 loop_volume;
};

struct AudioCommandBuffer {
    // Holds one command less than its capacity
    MPSCQueueT<AudioCommand> queue;

    // The following members are only used by the mixing thread
    AudioMixer* mixers;
    int32 mixer_count;

    // Sources of the sounds that are not loaded yet
    const AssetArchive* asset_archives;
    AssetManagementSystem* ams;
    ThreadPool* thread_pool;

    // Temporary memory of the file reads
    ThrdChunkMemory* mem;

    AudioSoundSet* sound_sets;
    int32 sound_set_count;

    AudioEmitter* emitters;
    int32 emitter_count;

    // Sound with the focus (thrd_cmd_audio_focus_start()), instance id 0 = no focus
    int32 focus_mixer_id;
    int32 focus_instance_id;
    uint32 focus_fade_ms;

    // Random number generator of the sound sets (not 0)
    // Not the generator of the thread: a reloaded library starts with an empty one
    uint32 rng;
};

#endif
