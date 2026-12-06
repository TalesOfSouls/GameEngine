/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_APP_COMMAND_AUDIO_CONSUMER_H
#define COMS_APP_COMMAND_AUDIO_CONSUMER_H

#include "../stdlib/Stdlib.h"
#include "../memory/ThrdChunkMemoryT.cpp"
#include "../memory/ChunkMemory.cpp"
#include "../memory/QueueT.cpp"
#include "../audio/AudioMixer.cpp"
#include "../asset/Asset.h"
#include "../asset/AssetManagementSystem.cpp"
#include "../audio/Audio.h"
#include "AppCommand.h"
#include "CmdAssetProducer.h"

#include "../asset/AssetAudioLoad.cpp"

static inline
Asset* cmd_internal_audio_play_enqueue(
    AssetManagementSystem* const __restrict ams,
    AudioMixer* const __restrict mixer,
    const AppCommand* const __restrict cmd
) NO_EXCEPT
{
    char id_str[9];
    int_to_hex(cmd->audio_body.asset.asset_id, id_str);

    Asset* const asset = ams_asset_get_wait(ams, id_str);
    if (!asset) {
        return NULL;
    }

    // Asset::data_size = header + decoded size of the whole sound
    audio_mixer_play(
        &mixer[cmd->audio_body.mixer_id],
        asset->official_id + 1, // @bug + 1 necessary since it starts at 0, I think. we are still in the design phase
        (const Audio *) asset->self,
        (uint32) asset->data_size - (uint32) AUDIO_HEADER_SIZE
    );

    return asset;
}

/**
 * Plays an audio asset (CMD_AUDIO_PLAY, runs on the thread that mixes)
 *
 * Never waits for a file: a loaded (or already playable) asset plays immediately, otherwise the instance
 * waits in the mixer (AUDIO_INSTANCE_STATE_LOADING) while a worker loads the asset in chunks
 * (asset_audio_load_start()), the mixer starts it once the first chunk is decoded.
 *
 * @param AppCmdBuffer*     cb  Command buffer
 * @param const AppCommand* cmd Command
 *
 * @return bool The command is done (false = the thread pool queue is full, the command runs again)
 */
static inline
bool cmd_audio_play(
    AppCmdBuffer* const cb,
    const AppCommand* const __restrict cmd
) NO_EXCEPT
{
    const CmdAudioBody* const body = &cmd->audio_body;
    AudioMixer* const mixer = &cb->mixer[body->mixer_id];
    const int32 asset_id = body->asset.asset_id;

    // 0 is an empty mixer slot -> the default id is the asset id + 1
    const int32 instance_id = body->instance_id ? body->instance_id : asset_id + 1;

    AudioInstance settings = {};
    settings.effect = body->effect;
    settings.volume = body->volume;

    // Same command -> the stop always runs before the new instance is added
    if (body->replace) {
        audio_mixer_remove(mixer, instance_id);
    }

    char id_str[9];
    int_to_hex(asset_id, id_str);

    // Doesn't wait: an asset that is still reserved by another load (first chunk) isn't returned
    const Asset* const asset = ams_asset_get(cb->ams, id_str);
    if (asset) {
        // Asset::data_size = header + decoded size of the whole sound (the asset may still be loading in chunks)
        audio_mixer_play(
            mixer, instance_id, (const Audio *) asset->self,
            (uint32) asset->data_size - (uint32) AUDIO_HEADER_SIZE,
            &settings
        );

        return true;
    }

    // All slots used: the sound is dropped (same as audio_mixer_play())
    AudioInstance* const instance = audio_mixer_play_loading(mixer, instance_id, &settings);
    if (!instance) {
        return true;
    }

    // An asset that is already loading is found by the job (asset_archive_audio_load_begin() waits for it)
    // Queue full: the next mix releases the instance, the command runs again
    return asset_audio_load_start(
        cb->thread_pool,
        &instance->load,
        &cb->asset_archives[ARCHIVE_ID_FROM_ASSET_ID(asset_id)],
        asset_id,
        cb->ams,
        cb->mem
    );
}

/**
 * Stops all instances with the id (CMD_AUDIO_STOP, runs on the thread that mixes)
 *
 * @param AppCmdBuffer*     cb  Command buffer
 * @param const AppCommand* cmd Command
 *
 * @return void
 */
static inline
void cmd_audio_stop(AppCmdBuffer* const cb, const AppCommand* const __restrict cmd) NO_EXCEPT
{
    audio_mixer_remove(&cb->mixer[cmd->audio_body.mixer_id], cmd->audio_body.instance_id);
}

/**
 * Changes the effects of all instances with the id (CMD_AUDIO_EFFECT, runs on the thread that mixes)
 * A loading instance keeps the effects for when it starts
 *
 * @param AppCmdBuffer*     cb  Command buffer
 * @param const AppCommand* cmd Command
 *
 * @return void
 */
static inline
void cmd_audio_effect(AppCmdBuffer* const cb, const AppCommand* const __restrict cmd) NO_EXCEPT
{
    AudioMixer* const mixer = &cb->mixer[cmd->audio_body.mixer_id];
    const int32 instance_id = cmd->audio_body.instance_id;

    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == instance_id) {
            instance->effect = cmd->audio_body.effect;
        }
    }
}

/**
 * Loads (blocking) + plays an audio asset
 *
 * WARNING: Reads the whole file on the calling thread, never call it on the thread that mixes
 *          (use thrd_cmd_audio_play() instead)
 */
inline
Asset* cmd_audio_play(
    const AssetArchive* const __restrict asset_archives,
    AssetManagementSystem* const __restrict ams,
    AudioMixer* const __restrict mixer,
    ThrdChunkMemory* const __restrict mem,
    int32 asset_id
) NO_EXCEPT
{
    // Load asset if not loaded
    Asset* asset = asset_archive_asset_load(
        &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(asset_id)],
        asset_id,
        ams,
        mem
    );

    audio_mixer_play(
        &mixer[0], // @bug how to handle multiple mixers
        asset->official_id + 1, // @bug + 1 necessary since it starts at 0, I think. we are still in the design phase
        (const Audio *) asset->self,
        (uint32) asset->data_size - (uint32) AUDIO_HEADER_SIZE
    );

    return asset;
}

#endif
