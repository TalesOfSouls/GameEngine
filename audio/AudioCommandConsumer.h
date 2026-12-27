/**
 * Executes the commands for the audio mixers (only the thread that mixes)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_COMMAND_CONSUMER_H
#define COMS_AUDIO_COMMAND_CONSUMER_H

#include "../stdlib/Stdlib.h"
#include "../log/PerformanceProfiler.h"
#include "../memory/MPSCQueueT.cpp"
#include "../asset/AssetManagementSystem.cpp"
#include "../asset/AssetAudioLoad.cpp"
#include "AudioCommand.h"
#include "AudioMixer.cpp"
#include "SoundSet.h"

/**
 * Plays an audio asset
 *
 * A loaded (or already playable) asset plays immediately, otherwise the instance waits in the mixer
 * (AUDIO_INSTANCE_STATE_LOADING) while a worker loads the asset in chunks. The mixer starts it once the first chunk
 * is decoded.
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_play(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioMixer* const mixer = &commands->mixers[cmd->mixer_id];

    // 0 is an empty mixer slot -> the default id is the asset id + 1
    const int32 instance_id = cmd->instance_id ? cmd->instance_id : cmd->asset_id + 1;

    AudioInstance settings = {};
    settings.effect = cmd->effect;
    settings.volume = cmd->volume;
    settings.start_time = cmd->start_time;
    settings.pitch = cmd->pitch;
    settings.is_positional = cmd->is_positional;
    settings.position = cmd->position;
    settings.distance_min = cmd->distance_min;
    settings.distance_max = cmd->distance_max;

    if (cmd->replace) {
        audio_mixer_remove(mixer, instance_id);
    }

    char id_str[9];
    int_to_hex(cmd->asset_id, id_str);

    // Doesn't wait: an asset that is still reserved by another load (first chunk) isn't returned
    const Asset* const asset = ams_asset_get(commands->ams, id_str);
    if (asset) {
        // Asset::data_size = header + decoded size of the whole sound (the asset may still be loading in chunks)
        audio_mixer_play(
            mixer, instance_id, (const Audio *) asset->self,
            (uint32) asset->data_size - (uint32) AUDIO_HEADER_SIZE,
            &settings
        );

        return;
    }

    // All slots used by more important sounds: the sound is dropped (same as audio_mixer_play())
    AudioInstance* const instance = audio_mixer_play_loading(mixer, instance_id, &settings);
    if (!instance) {
        return;
    }

    // If the thread pool is full the instance stays in the mixer and audio_commands_loads_retry() starts the load
    asset_audio_load_start(
        commands->thread_pool,
        &instance->load,
        &commands->asset_archives[ARCHIVE_ID_FROM_ASSET_ID(cmd->asset_id)],
        cmd->asset_id,
        commands->ams,
        commands->mem
    );
}

/**
 * Changes the effects of all instances with the id
 * A loading instance keeps the effects for when it starts
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_effect(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioMixer* const mixer = &commands->mixers[cmd->mixer_id];

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == cmd->instance_id) {
            instance->effect = cmd->effect;
        }
    }
}

/**
 * Loads a sound set and all its sounds (thread pool job)
 *
 * The set is published after its sounds are loaded, a play command would load the same sound at the same time otherwise
 *
 * @param void* arg ThreadPoolJob (arg = AudioSoundSet*)
 *
 * @return void
 */
static
void audio_sound_set_load_work(void* arg) NO_EXCEPT
{
    AudioSoundSet* const slot = (AudioSoundSet *) ((ThreadPoolJob *) arg)->arg;

    const AssetArchive* const archive = &slot->asset_archives[ARCHIVE_ID_FROM_ASSET_ID(slot->set_id)];
    const uint32 raw_id = ASSET_RAW_ID_FROM_ID(slot->set_id);

    const Asset* asset = NULL;
    if (raw_id < archive->header.asset_count
        && archive->header.asset_element[raw_id].type == ASSET_TYPE_SOUND_SET
    ) {
        asset = asset_archive_asset_load(archive, slot->set_id, slot->ams, slot->mem, false);
    }

    const SoundSet* const set = asset ? (const SoundSet *) asset->self : NULL;
    if (!set || !set->count) {
        LOG_1("[ERROR] Couldn't load sound set %d", slot->set_id);
        atomic_set_release(&slot->state, (uint32) AUDIO_SOUND_SET_STATE_FAILED);

        return;
    }

    for (int32 i = 0; i < set->count; ++i) {
        const int32 sound_id = set->sounds[i].asset_id;
        const AssetArchive* const sound_archive = &slot->asset_archives[ARCHIVE_ID_FROM_ASSET_ID(sound_id)];

        // Nothing to continue if the sound is already loaded
        AssetArchiveAudioLoad load;
        asset_archive_audio_load_begin(sound_archive, sound_id, slot->ams, slot->mem, &load);
        while (asset_archive_audio_load_continue(sound_archive, slot->mem, &load)) {}
    }

    slot->set = set;
    atomic_set_release(&slot->state, (uint32) AUDIO_SOUND_SET_STATE_READY);
}

/**
 * Starts the job that loads a sound set, the set waits for the next mix if the thread pool is full
 *
 * @param ThreadPool*       pool    Thread pool
 * @param AudioSoundSet*    slot    Sound set (no job is running)
 *
 * @return bool false = the thread pool is full
 */
static inline
bool audio_sound_set_load_start(ThreadPool* const __restrict pool, AudioSoundSet* const __restrict slot) NO_EXCEPT
{
    ThreadPoolJob* const job = thread_pool_add_work_start(pool);
    if (!job) {
        slot->state = AUDIO_SOUND_SET_STATE_WAITING;

        return false;
    }

    slot->state = AUDIO_SOUND_SET_STATE_LOADING;
    job->func = audio_sound_set_load_work;
    job->arg = slot;
    thread_pool_add_work_end(pool, job);

    return true;
}

/**
 * Finds a sound set, starts to load it if it is used for the first time
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param int32                 set_id      Sound set
 *
 * @return AudioSoundSet* NULL if all slots are used by other sets
 */
static inline
AudioSoundSet* audio_sound_set_get(AudioCommandBuffer* const commands, int32 set_id) NO_EXCEPT
{
    // The sets are never removed -> the first free slot is behind all used slots
    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        AudioSoundSet* const slot = &commands->sound_sets[i];
        if (atomic_get_acquire(&slot->state) != AUDIO_SOUND_SET_STATE_NONE) {
            if (slot->set_id == set_id) {
                return slot;
            }

            continue;
        }

        slot->set_id = set_id;
        slot->asset_archives = commands->asset_archives;
        slot->ams = commands->ams;
        slot->mem = commands->mem;
        audio_sound_set_load_start(commands->thread_pool, slot);

        return slot;
    }

    LOG_1("[WARNING] Too many sound sets, dropped set %d", set_id);

    return NULL;
}

/**
 * Plays a random sound of a loaded set
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param AudioSoundSet*        slot        Loaded sound set
 * @param const AudioCommand*   cmd         Command (the volume + pitch are multiplied with the ones of the set)
 *
 * @return void
 */
static inline
void audio_sound_set_play(
    AudioCommandBuffer* const __restrict commands,
    AudioSoundSet* const __restrict slot,
    const AudioCommand* const __restrict cmd
) NO_EXCEPT
{
    const SoundSet* const set = slot->set;
    if (!set->count) {
        // Damaged by an asset reload
        return;
    }

    AudioCommand play = *cmd;
    play.type = AUDIO_COMMAND_PLAY;
    play.asset_id = set->sounds[sound_set_pick(set, &slot->play_state, &commands->rng)].asset_id;
    play.instance_id = cmd->instance_id ? cmd->instance_id : cmd->asset_id + 1;
    play.volume *= sound_set_random(&commands->rng, set->volume_min, set->volume_max);
    play.pitch *= sound_set_random(&commands->rng, set->pitch_min, set->pitch_max);

    audio_command_play(commands, &play);
}

/**
 * Plays a sound set once, immediately or as soon as it is loaded
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_set_play(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioSoundSet* const slot = audio_sound_set_get(commands, cmd->asset_id);
    if (!slot) {
        return;
    }

    const uint32 state = atomic_get_acquire(&slot->state);
    if (state == AUDIO_SOUND_SET_STATE_READY) {
        audio_sound_set_play(commands, slot, cmd);
    } else if (state != AUDIO_SOUND_SET_STATE_FAILED) {
        slot->pending = *cmd;
        slot->has_pending = true;
    }
}

/**
 * Starts the loads of the sound sets that found a full thread pool and plays the sets that were loaded in the meantime
 *
 * @param AudioCommandBuffer* commands Command buffer
 *
 * @return void
 */
static inline
void audio_sound_sets_update(AudioCommandBuffer* const commands) NO_EXCEPT
{
    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        AudioSoundSet* const slot = &commands->sound_sets[i];
        const uint32 state = atomic_get_acquire(&slot->state);

        if (state == AUDIO_SOUND_SET_STATE_NONE) {
            return;
        }

        if (state == AUDIO_SOUND_SET_STATE_WAITING) {
            audio_sound_set_load_start(commands->thread_pool, slot);
        } else if (slot->has_pending && state != AUDIO_SOUND_SET_STATE_LOADING) {
            slot->has_pending = false;
            if (state == AUDIO_SOUND_SET_STATE_READY) {
                audio_sound_set_play(commands, slot, &slot->pending);
            }
        }
    }
}

/**
 * Stops all instances with the id, incl. a sound set that is still loading
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_stop(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    audio_mixer_remove(&commands->mixers[cmd->mixer_id], cmd->instance_id, cmd->fade_ms);

    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        AudioSoundSet* const slot = &commands->sound_sets[i];
        const AudioCommand* const pending = &slot->pending;
        const int32 pending_id = pending->instance_id ? pending->instance_id : pending->asset_id + 1;
        if (slot->has_pending && pending->mixer_id == cmd->mixer_id && pending_id == cmd->instance_id) {
            slot->has_pending = false;
        }
    }
}

/**
 * Stops all sounds of a mixer, incl. the emitters and the sound sets that are still loading
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_stop_mixer(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioMixer* const mixer = &commands->mixers[cmd->mixer_id];

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        const AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id) {
            audio_mixer_remove(mixer, instance->id, cmd->fade_ms);
        }
    }

    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        AudioSoundSet* const slot = &commands->sound_sets[i];
        if (slot->has_pending && slot->pending.mixer_id == cmd->mixer_id) {
            slot->has_pending = false;
        }
    }

    for (int32 i = 0; i < commands->emitter_count; ++i) {
        AudioEmitter* const emitter = &commands->emitters[i];
        if (emitter->id && emitter->cmd.mixer_id == cmd->mixer_id) {
            emitter->id = 0;
        }
    }
}

/**
 * Mixer instance id of all sounds of an emitter, negative because the default ids of the sounds are positive
 *
 * @param const AudioEmitter* emitter Emitter
 *
 * @return int32
 */
static FORCE_INLINE
int32 audio_emitter_instance_id(const AudioEmitter* const emitter) NO_EXCEPT
{
    return -emitter->id;
}

/**
 * Applies the settings of an emitter to its repeated sound
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioEmitter*   emitter     Emitter
 *
 * @return void
 */
static inline
void audio_emitter_loop_update(AudioCommandBuffer* const __restrict commands, const AudioEmitter* const __restrict emitter) NO_EXCEPT
{
    AudioMixer* const mixer = &commands->mixers[emitter->cmd.mixer_id];

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == audio_emitter_instance_id(emitter)) {
            instance->volume = emitter->cmd.volume * emitter->loop_volume;
            instance->effect = emitter->cmd.effect | AUDIO_EFFECT_REPEAT;
            instance->is_positional = emitter->cmd.is_positional;
            instance->position = emitter->cmd.position;
            instance->distance_min = emitter->cmd.distance_min;
            instance->distance_max = emitter->cmd.distance_max;
        }
    }
}

/**
 * Starts the repeated sound of an emitter
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param AudioEmitter*         emitter     Emitter
 * @param AudioSoundSet*        slot        Loaded sound set of the emitter
 *
 * @return void
 */
static inline
void audio_emitter_loop_start(
    AudioCommandBuffer* const __restrict commands,
    AudioEmitter* const __restrict emitter,
    AudioSoundSet* const __restrict slot
) NO_EXCEPT
{
    const SoundSet* const set = slot->set;
    if (!set->count) {
        return;
    }

    emitter->loop_volume = sound_set_random(&commands->rng, set->volume_min, set->volume_max);

    AudioCommand play = emitter->cmd;
    play.type = AUDIO_COMMAND_PLAY;
    play.asset_id = set->sounds[sound_set_pick(set, &slot->play_state, &commands->rng)].asset_id;
    play.effect |= AUDIO_EFFECT_REPEAT;
    play.volume *= emitter->loop_volume;
    play.pitch *= sound_set_random(&commands->rng, set->pitch_min, set->pitch_max);

    audio_command_play(commands, &play);
}

/**
 * Starts an emitter or changes the emitter with the same id
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_emitter_start(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioEmitter* emitter = NULL;
    for (int32 i = 0; i < commands->emitter_count; ++i) {
        AudioEmitter* const current = &commands->emitters[i];
        if (current->id == cmd->instance_id) {
            emitter = current;
            break;
        }

        if (!current->id && !emitter) {
            emitter = current;
        }
    }

    if (!emitter) {
        LOG_1("[WARNING] Too many audio emitters, dropped emitter %d", cmd->instance_id);

        return;
    }

    const AudioCommand* const previous = &emitter->cmd;
    const bool is_same = emitter->id == cmd->instance_id
        && previous->asset_id == cmd->asset_id
        && previous->mixer_id == cmd->mixer_id
        && previous->is_loop == cmd->is_loop;

    if (!is_same) {
        if (emitter->id) {
            audio_mixer_remove(&commands->mixers[previous->mixer_id], audio_emitter_instance_id(emitter));
        }

        // The new set may still have to be loaded
        emitter->next_time = 0;
    }

    emitter->id = cmd->instance_id;
    emitter->cmd = *cmd;

    // Not the default id of the set, otherwise the sounds of another emitter with the same set would be stopped as well
    emitter->cmd.instance_id = audio_emitter_instance_id(emitter);

    if (is_same && cmd->is_loop) {
        audio_emitter_loop_update(commands, emitter);
    }
}

/**
 * Stops an emitter
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_emitter_stop(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    for (int32 i = 0; i < commands->emitter_count; ++i) {
        AudioEmitter* const emitter = &commands->emitters[i];
        if (emitter->id != cmd->instance_id) {
            continue;
        }

        audio_mixer_remove(&commands->mixers[emitter->cmd.mixer_id], audio_emitter_instance_id(emitter), cmd->fade_ms);
        emitter->id = 0;
    }
}

/**
 * Sets the attenuation of all sounds without the focus
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param f32                   duck        Attenuation (0.0 = none, 1.0 = silent)
 * @param uint32                fade_ms     Duration of the fade in milliseconds
 *
 * @return void
 */
static inline
void audio_focus_apply(AudioCommandBuffer* const commands, f32 duck, uint32 fade_ms) NO_EXCEPT
{
    for (int32 i = 0; i < commands->mixer_count; ++i) {
        AudioMixer* const mixer = &commands->mixers[i];

        // The fade always has the speed of the larger change (start or end of the focus)
        const f32 change = oms_max(duck, mixer->duck_target);
        const f32 fade_frames = (f32) fade_ms * 0.001f * (f32) mixer->settings.sample_rate;

        mixer->focus_id = i == commands->focus_mixer_id ? commands->focus_instance_id : 0;
        mixer->duck_target = duck;
        mixer->duck_step = fade_frames > 0.0f ? change / fade_frames : 0.0f;
    }
}

/**
 * Ends the focus once its sound isn't playing anymore
 *
 * @param AudioCommandBuffer* commands Command buffer
 *
 * @return void
 */
static inline
void audio_focus_update(AudioCommandBuffer* const commands) NO_EXCEPT
{
    const int32 id = commands->focus_instance_id;
    if (!id
        || audio_mixer_instance_state(&commands->mixers[commands->focus_mixer_id], id) != AUDIO_INSTANCE_STATE_NONE
    ) {
        return;
    }

    // The sound starts once its set is loaded
    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        const AudioSoundSet* const slot = &commands->sound_sets[i];
        const AudioCommand* const pending = &slot->pending;
        const int32 pending_id = pending->instance_id ? pending->instance_id : pending->asset_id + 1;
        if (slot->has_pending && pending->mixer_id == commands->focus_mixer_id && pending_id == id) {
            return;
        }
    }

    commands->focus_instance_id = 0;
    audio_focus_apply(commands, 0.0f, commands->focus_fade_ms);
}

/**
 * Plays the sounds of the emitters whose time has come, has to be called after audio_commands_execute()
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param uint64                time        Current time (time_mu())
 *
 * @return void
 */
inline
void audio_emitters_update(AudioCommandBuffer* const commands, uint64 time) NO_EXCEPT
{
    for (int32 i = 0; i < commands->emitter_count; ++i) {
        AudioEmitter* const emitter = &commands->emitters[i];
        if (!emitter->id || time < emitter->next_time) {
            continue;
        }

        AudioSoundSet* const slot = audio_sound_set_get(commands, emitter->cmd.asset_id);
        const uint32 state = slot ? atomic_get_acquire(&slot->state) : (uint32) AUDIO_SOUND_SET_STATE_FAILED;
        if (state == AUDIO_SOUND_SET_STATE_FAILED) {
            emitter->id = 0;
            continue;
        }

        if (state != AUDIO_SOUND_SET_STATE_READY) {
            continue;
        }

        if (emitter->cmd.is_loop) {
            // Not playing yet or no free slot in the mixer the last time
            const AudioMixer* const mixer = &commands->mixers[emitter->cmd.mixer_id];
            if (audio_mixer_instance_state(mixer, audio_emitter_instance_id(emitter)) == AUDIO_INSTANCE_STATE_NONE) {
                audio_emitter_loop_start(commands, emitter, slot);
            }

            continue;
        }

        AudioCommand play = emitter->cmd;

        if (!emitter->next_time) {
            // Random as well, otherwise emitters that are started together would start with a sound at the same time
            emitter->next_time = time
                + (uint64) sound_set_random(&commands->rng, 0.0f, (f32) play.interval_max) * MILLI_MICRO;
            continue;
        }

        emitter->next_time = time
            + (uint64) sound_set_random(&commands->rng, (f32) play.interval_min, (f32) play.interval_max) * MILLI_MICRO;

        if (play.spread_max > 0.0f) {
            if (!play.is_positional) {
                play.is_positional = true;
                play.position = commands->mixers[play.mixer_id].listener.position;
            }

            // Horizontal, the y axis points up
            const f32 distance = sound_set_random(&commands->rng, play.spread_min, play.spread_max);
            const f32 angle = sound_set_random(&commands->rng, 0.0f, OMS_TWO_PI_F32);

            f32 sin_angle;
            f32 cos_angle;
            SINCOSF(angle, sin_angle, cos_angle);
            play.position.x += distance * cos_angle;
            play.position.z += distance * sin_angle;
        }

        audio_sound_set_play(commands, slot, &play);
    }
}

/**
 * Moves all instances with the id
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_position(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    AudioMixer* const mixer = &commands->mixers[cmd->mixer_id];

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == cmd->instance_id && instance->is_positional) {
            instance->position = cmd->position;
        }
    }
}

/**
 * Moves the listener of all mixers
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_listener(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    for (int32 i = 0; i < commands->mixer_count; ++i) {
        commands->mixers[i].listener.position = cmd->position;
        commands->mixers[i].listener.right = cmd->right;
    }
}

/**
 * Subtracts the movement of the origin from a position
 *
 * @param v3_f32*   position    Position
 * @param v3_f32    movement    Movement of the origin
 *
 * @return void
 */
static FORCE_INLINE
void audio_position_shift(v3_f32* const position, v3_f32 movement) NO_EXCEPT
{
    position->x -= movement.x;
    position->y -= movement.y;
    position->z -= movement.z;
}

/**
 * Moves everything with a position, the sounds don't change because the listener moves as well
 *
 * @param AudioCommandBuffer*   commands    Command buffer
 * @param const AudioCommand*   cmd         Command
 *
 * @return void
 */
static inline
void audio_command_origin_shift(AudioCommandBuffer* const __restrict commands, const AudioCommand* const __restrict cmd) NO_EXCEPT
{
    for (int32 m = 0; m < commands->mixer_count; ++m) {
        AudioMixer* const mixer = &commands->mixers[m];
        audio_position_shift(&mixer->listener.position, cmd->position);

        for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
            AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
            audio_position_shift(&instance->position, cmd->position);
        }
    }

    for (int32 i = 0; i < commands->sound_set_count; ++i) {
        audio_position_shift(&commands->sound_sets[i].pending.position, cmd->position);
    }

    for (int32 i = 0; i < commands->emitter_count; ++i) {
        audio_position_shift(&commands->emitters[i].cmd.position, cmd->position);
    }
}

/**
 * Starts the loads that found a full thread pool
 *
 * The instances wait in the mixer instead of the command queue, otherwise they would block all commands behind them
 *
 * @param AudioCommandBuffer* commands Command buffer
 *
 * @return void
 */
static inline
void audio_commands_loads_retry(AudioCommandBuffer* const commands) NO_EXCEPT
{
    for (int32 m = 0; m < commands->mixer_count; ++m) {
        AudioMixer* const mixer = &commands->mixers[m];

        for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
            AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
            AssetAudioLoadRequest* const load = &instance->load;

            if (instance->state != AUDIO_INSTANCE_STATE_LOADING
                || instance->id == 0
                || atomic_get_acquire(&load->state) != ASSET_AUDIO_LOAD_NONE
            ) {
                continue;
            }

            if (!asset_audio_load_start(
                    commands->thread_pool, load, load->archive, load->asset_id, load->ams, load->mem, load->is_persistent
                )
            ) {
                // Still full, the other loads wouldn't get a slot either
                return;
            }
        }
    }
}

/**
 * Executes all queued commands in order, has to be called right before the mixers are mixed
 *
 * @param AudioCommandBuffer* commands Command buffer
 *
 * @return void
 */
inline
void audio_commands_execute(AudioCommandBuffer* const commands) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_AUDIO_COMMANDS);

    audio_commands_loads_retry(commands);
    audio_sound_sets_update(commands);

    // The limit prevents that threads that constantly queue new commands delay the mix
    AudioCommand cmd;
    for (int32 i = 0; i < commands->queue.capacity && queue_dequeue(&commands->queue, &cmd); ++i) {
        ASSERT_TRUE(cmd.mixer_id >= 0 && cmd.mixer_id < commands->mixer_count);

        switch (cmd.type) {
            case AUDIO_COMMAND_PLAY: {
                audio_command_play(commands, &cmd);
            } break;
            case AUDIO_COMMAND_STOP: {
                audio_command_stop(commands, &cmd);
            } break;
            case AUDIO_COMMAND_STOP_MIXER: {
                audio_command_stop_mixer(commands, &cmd);
            } break;
            case AUDIO_COMMAND_EFFECT: {
                audio_command_effect(commands, &cmd);
            } break;
            case AUDIO_COMMAND_POSITION: {
                audio_command_position(commands, &cmd);
            } break;
            case AUDIO_COMMAND_LISTENER: {
                audio_command_listener(commands, &cmd);
            } break;
            case AUDIO_COMMAND_ORIGIN_SHIFT: {
                audio_command_origin_shift(commands, &cmd);
            } break;
            case AUDIO_COMMAND_SET_LOAD: {
                audio_sound_set_get(commands, cmd.asset_id);
            } break;
            case AUDIO_COMMAND_SET_PLAY: {
                audio_command_set_play(commands, &cmd);
            } break;
            case AUDIO_COMMAND_EMITTER_START: {
                audio_command_emitter_start(commands, &cmd);
            } break;
            case AUDIO_COMMAND_EMITTER_STOP: {
                audio_command_emitter_stop(commands, &cmd);
            } break;
            case AUDIO_COMMAND_FOCUS_START: {
                commands->focus_mixer_id = cmd.mixer_id;
                commands->focus_instance_id = cmd.instance_id;
                commands->focus_fade_ms = cmd.fade_ms;
                audio_focus_apply(commands, 1.0f - oms_clamp(cmd.volume, 0.0f, 1.0f), cmd.fade_ms);
            } break;
            case AUDIO_COMMAND_FOCUS_STOP: {
                commands->focus_instance_id = 0;
                audio_focus_apply(commands, 0.0f, cmd.fade_ms);
            } break;
            default: {
                UNREACHABLE();
            }
        }
    }

    audio_focus_update(commands);
}

#endif
