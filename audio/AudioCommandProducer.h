/**
 * Queues commands for the audio mixers (any thread, never blocks)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_COMMAND_PRODUCER_H
#define COMS_AUDIO_COMMAND_PRODUCER_H

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../memory/MPSCQueueT.cpp"
#include "AudioCommand.h"

/**
 * Queues a command
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command, copied
 *
 * @return bool false = the queue is full, the command is dropped and the caller has to decide if it tries again
 */
static inline
bool thrd_cmd_audio_insert(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    if (!queue_enqueue(&commands->queue, cmd)) {
        LOG_1("[WARNING] The audio command queue is full, dropped command type %d", (int32) cmd->type);

        return false;
    }

    return true;
}

/**
 * Plays an audio asset
 * An asset that isn't loaded yet is loaded by a worker (chunked), the sound starts once it is playable
 *
 * Without a start time the sound starts with the next mix, its delay varies by up to one mix (~10 ms).
 * With a start time it starts at the exact frame. The time must be further in the future than the delay of the output
 * (WASAPI ~40 ms, other APIs up to 100 ms, see DEBUG_COUNTER_AUDIO_DELAY), otherwise the sound starts with the next mix.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 asset_id    Audio asset
 * @param int32                 mixer_id    Mixer
 * @param uint64                effect      AudioEffect flags
 * @param f32                   volume      Linear gain of the instance (0.0 - 1.0)
 * @param int32                 instance_id Mixer instance id (0 = asset id + 1), used by stop/effect commands
 * @param bool                  replace     Stops the instances with the same id first (restart),
 *                                          immediately and not at the start time
 * @param uint64                start_time  Time (time_mu()) the sound should be heard (0 = as soon as possible)
 * @param f32                   pitch       Playback rate (2.0 = twice as fast + one octave higher)
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_play(
    AudioCommandBuffer* const commands,
    int32 asset_id,
    int32 mixer_id = 0,
    uint64 effect = 0,
    f32 volume = 1.0f,
    int32 instance_id = 0,
    bool replace = false,
    uint64 start_time = 0,
    f32 pitch = 1.0f
) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_PLAY;
    cmd.asset_id = asset_id;
    cmd.mixer_id = mixer_id;
    cmd.effect = effect;
    cmd.volume = volume;
    cmd.instance_id = instance_id;
    cmd.replace = replace;
    cmd.start_time = start_time;
    cmd.pitch = pitch;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Plays an audio asset at a position in the world (see thrd_cmd_audio_play())
 *
 * @param AudioCommandBuffer*   commands        Command buffer
 * @param int32                 asset_id        Audio asset
 * @param int32                 mixer_id        Mixer
 * @param v3_f32                position        Position
 * @param f32                   distance_min    Full volume up to this distance to the listener
 * @param f32                   distance_max    Silent at this distance (> distance_min)
 * @param uint64                effect          AudioEffect flags
 * @param f32                   volume          Linear gain of the instance (0.0 - 1.0)
 * @param int32                 instance_id     Mixer instance id (0 = asset id + 1)
 * @param bool                  replace         Stops the instances with the same id first
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_play_at(
    AudioCommandBuffer* const commands,
    int32 asset_id,
    int32 mixer_id,
    v3_f32 position,
    f32 distance_min,
    f32 distance_max,
    uint64 effect = 0,
    f32 volume = 1.0f,
    int32 instance_id = 0,
    bool replace = false
) NO_EXCEPT
{
    ASSERT_TRUE(distance_min < distance_max);

    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_PLAY;
    cmd.asset_id = asset_id;
    cmd.mixer_id = mixer_id;
    cmd.effect = effect;
    cmd.volume = volume;
    cmd.pitch = 1.0f;
    cmd.instance_id = instance_id;
    cmd.replace = replace;
    cmd.is_positional = true;
    cmd.position = position;
    cmd.distance_min = distance_min;
    cmd.distance_max = distance_max;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Loads a sound set and all its sounds
 *
 * Without it the first sounds of a set start late because they have to be loaded.
 * Has to be called before a sound that must not be late is played, e.g. during the setup of a scene for footsteps.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 set_id      Sound set
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_set_load(AudioCommandBuffer* const commands, int32 set_id) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_SET_LOAD;
    cmd.asset_id = set_id;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Plays one sound of a sound set, the audio thread selects the sound, its volume and its pitch
 *
 * While the set is loading only the last play command of the set is kept.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 set_id      Sound set
 * @param int32                 mixer_id    Mixer
 * @param uint64                effect      AudioEffect flags
 * @param f32                   volume      Linear gain on top of the volume of the set (0.0 - 1.0)
 * @param int32                 instance_id Mixer instance id (0 = set id + 1), used by the other commands
 * @param bool                  replace     Stops the instances with the same id first
 * @param uint64                start_time  Time (time_mu()) the sound should be heard (0 = as soon as possible)
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_set_play(
    AudioCommandBuffer* const commands,
    int32 set_id,
    int32 mixer_id = 0,
    uint64 effect = 0,
    f32 volume = 1.0f,
    int32 instance_id = 0,
    bool replace = false,
    uint64 start_time = 0
) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_SET_PLAY;
    cmd.asset_id = set_id;
    cmd.mixer_id = mixer_id;
    cmd.effect = effect;
    cmd.volume = volume;
    cmd.pitch = 1.0f;
    cmd.instance_id = instance_id;
    cmd.replace = replace;
    cmd.start_time = start_time;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Plays one sound of a sound set at a position in the world (see thrd_cmd_audio_set_play())
 *
 * @param AudioCommandBuffer*   commands        Command buffer
 * @param int32                 set_id          Sound set
 * @param int32                 mixer_id        Mixer
 * @param v3_f32                position        Position
 * @param f32                   distance_min    Full volume up to this distance to the listener
 * @param f32                   distance_max    Silent at this distance (> distance_min)
 * @param uint64                effect          AudioEffect flags
 * @param f32                   volume          Linear gain on top of the volume of the set (0.0 - 1.0)
 * @param int32                 instance_id     Mixer instance id (0 = set id + 1)
 * @param bool                  replace         Stops the instances with the same id first
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_set_play_at(
    AudioCommandBuffer* const commands,
    int32 set_id,
    int32 mixer_id,
    v3_f32 position,
    f32 distance_min,
    f32 distance_max,
    uint64 effect = 0,
    f32 volume = 1.0f,
    int32 instance_id = 0,
    bool replace = false
) NO_EXCEPT
{
    ASSERT_TRUE(distance_min < distance_max);

    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_SET_PLAY;
    cmd.asset_id = set_id;
    cmd.mixer_id = mixer_id;
    cmd.effect = effect;
    cmd.volume = volume;
    cmd.pitch = 1.0f;
    cmd.instance_id = instance_id;
    cmd.replace = replace;
    cmd.is_positional = true;
    cmd.position = position;
    cmd.distance_min = distance_min;
    cmd.distance_max = distance_max;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Starts an emitter: plays a sound of the set after every random interval or repeats one sound until it is stopped
 *
 * An emitter with the same id is changed, e.g. to move it. The next sound still plays at its planned time, a repeated
 * sound continues with the new settings.
 *
 * @param AudioCommandBuffer*       commands    Command buffer
 * @param int32                     emitter_id  Emitter (not 0), chosen by the caller
 * @param const AudioEmitterInfo*   info        Description of the emitter, copied
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_emitter_start(
    AudioCommandBuffer* const __restrict commands,
    int32 emitter_id,
    const AudioEmitterInfo* const __restrict info
) NO_EXCEPT
{
    ASSERT_TRUE(emitter_id);

    // Without an interval the emitter would play a sound with every mix
    ASSERT_TRUE(info->is_loop || (info->interval_max > 0 && info->interval_min <= info->interval_max));
    ASSERT_TRUE(info->distance_min < info->distance_max);
    ASSERT_TRUE(info->spread_min <= info->spread_max);

    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_EMITTER_START;
    cmd.instance_id = emitter_id;
    cmd.asset_id = info->set_id;
    cmd.mixer_id = info->mixer_id;
    cmd.is_positional = info->is_positional;
    cmd.is_loop = info->is_loop;
    cmd.position = info->position;
    cmd.spread_min = info->spread_min;
    cmd.spread_max = info->spread_max;
    cmd.distance_min = info->distance_min;
    cmd.distance_max = info->distance_max;
    cmd.interval_min = info->interval_min;
    cmd.interval_max = info->interval_max;
    cmd.effect = info->effect;
    cmd.volume = info->volume;
    cmd.pitch = 1.0f;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Stops an emitter and its sounds
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 emitter_id  Emitter
 * @param uint32                fade_ms     Duration of the fade out in milliseconds (0 = immediately, without a click)
 *
 * @return bool false = the queue is full, the command is dropped and the emitter continues
 */
inline
bool thrd_cmd_audio_emitter_stop(AudioCommandBuffer* const commands, int32 emitter_id, uint32 fade_ms = 0) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_EMITTER_STOP;
    cmd.instance_id = emitter_id;
    cmd.fade_ms = fade_ms;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Moves the listener of all mixers
 *
 * The mixes interpolate the movement, more than one command per mix (~10 ms) only fills the queue.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param v3_f32                position    Position, usually of the camera
 * @param v3_f32                right       Direction of the right ear (normalized)
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_listener(AudioCommandBuffer* const commands, v3_f32 position, v3_f32 right) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_LISTENER;
    cmd.position = position;
    cmd.right = right;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Moves all instances with the id, only sounds that were started with a position
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 mixer_id    Mixer
 * @param int32                 instance_id Mixer instance id
 * @param v3_f32                position    New position
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_position(
    AudioCommandBuffer* const commands,
    int32 mixer_id,
    int32 instance_id,
    v3_f32 position
) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_POSITION;
    cmd.mixer_id = mixer_id;
    cmd.instance_id = instance_id;
    cmd.position = position;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * The origin of the world moved: subtracts the movement from all positions (sounds, emitters, listener)
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param v3_f32                movement    Movement of the origin
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_origin_shift(AudioCommandBuffer* const commands, v3_f32 movement) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_ORIGIN_SHIFT;
    cmd.position = movement;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Stops all instances with the id, no matter if they already play or are still queued: waiting for their start time,
 * for their asset or for their sound set
 *
 * An instance id of its own is required to stop one of several sounds that use the same asset.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 mixer_id    Mixer
 * @param int32                 instance_id Mixer instance id
 * @param uint32                fade_ms     Duration of the fade out in milliseconds (0 = immediately, without a click)
 *
 * @return bool false = the queue is full, the command is dropped and the sound keeps playing
 */
inline
bool thrd_cmd_audio_stop(AudioCommandBuffer* const commands, int32 mixer_id, int32 instance_id, uint32 fade_ms = 0) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_STOP;
    cmd.mixer_id = mixer_id;
    cmd.instance_id = instance_id;
    cmd.fade_ms = fade_ms;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Stops all sounds of a mixer: playing + queued sounds and the emitters
 * The emitters don't start again by themselves
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 mixer_id    Mixer
 * @param uint32                fade_ms     Duration of the fade out in milliseconds (0 = immediately, without a click)
 *
 * @return bool false = the queue is full, the command is dropped and the sounds keep playing
 */
inline
bool thrd_cmd_audio_stop_mixer(AudioCommandBuffer* const commands, int32 mixer_id, uint32 fade_ms = 0) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_STOP_MIXER;
    cmd.mixer_id = mixer_id;
    cmd.fade_ms = fade_ms;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Focuses on one sound (e.g. the voice of an npc): all other sounds of all mixers get quieter, incl. new ones
 *
 * The focus ends when the sound ends or is stopped, the other sounds fade back to their volume. Only one sound can have
 * the focus, a new focus replaces the previous one.
 *
 * Has to be queued after the play command of the sound, otherwise there is nothing to focus on.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 mixer_id    Mixer of the sound
 * @param int32                 instance_id Mixer instance id of the sound (not 0)
 * @param f32                   volume      Linear gain of all other sounds (0.0 = silent, 1.0 = unchanged)
 * @param uint32                fade_ms     Duration of the fade at the start and at the end in milliseconds
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_focus_start(
    AudioCommandBuffer* const commands,
    int32 mixer_id,
    int32 instance_id,
    f32 volume = 0.25f,
    uint32 fade_ms = 300
) NO_EXCEPT
{
    ASSERT_TRUE(instance_id);

    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_FOCUS_START;
    cmd.mixer_id = mixer_id;
    cmd.instance_id = instance_id;
    cmd.volume = volume;
    cmd.fade_ms = fade_ms;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Ends the focus while its sound is still playing (e.g. the player walks away)
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param uint32                fade_ms     Duration of the fade in milliseconds
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_focus_stop(AudioCommandBuffer* const commands, uint32 fade_ms = 300) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_FOCUS_STOP;
    cmd.fade_ms = fade_ms;

    return thrd_cmd_audio_insert(commands, &cmd);
}

/**
 * Changes the effects of all instances with the id, heard immediately while the sound plays
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 mixer_id    Mixer
 * @param int32                 instance_id Mixer instance id
 * @param uint64                effect      AudioEffect flags
 *
 * @return bool false = the queue is full, the command is dropped
 */
inline
bool thrd_cmd_audio_effect(AudioCommandBuffer* const commands, int32 mixer_id, int32 instance_id, uint64 effect) NO_EXCEPT
{
    AudioCommand cmd = {};
    cmd.type = AUDIO_COMMAND_EFFECT;
    cmd.mixer_id = mixer_id;
    cmd.instance_id = instance_id;
    cmd.effect = effect;

    return thrd_cmd_audio_insert(commands, &cmd);
}

#endif
