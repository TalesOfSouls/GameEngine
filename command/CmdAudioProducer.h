/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_BUFFER_AUDIO_PRODUCER_H
#define COMS_COMMAND_BUFFER_AUDIO_PRODUCER_H

#include "../stdlib/Stdlib.h"
#include "../memory/ThrdChunkMemoryT.cpp"
#include "AppCommand.h"
#include "CmdGeneralProducer.h"

/**
 * Plays an audio asset (any thread), the thread that mixes runs the command
 * An asset that isn't loaded yet is loaded by a worker (chunked), the sound starts once it is playable
 *
 * @param ThrdChunkMemoryT<AppCommand>* cb          Commands
 * @param int32                         asset_id    Audio asset
 * @param int32                         mixer_id    Mixer
 * @param uint64                        effect      AudioEffect flags
 * @param f32                           volume      Linear gain of the instance (0.0 - 1.0)
 * @param int32                         instance_id Mixer instance id (0 = asset id + 1), used by stop/effect commands
 * @param bool                          replace     Stops the instances with the same id first (restart)
 *
 * @return bool false = the command buffer is full, the command is dropped
 */
inline
bool thrd_cmd_audio_play(
    ThrdChunkMemoryT<AppCommand>* const cb,
    int32 asset_id,
    int32 mixer_id = 0,
    uint64 effect = 0,
    f32 volume = 1.0f,
    int32 instance_id = 0,
    bool replace = false
) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_AUDIO_PLAY;
    cmd.audio_body.asset.asset_id = asset_id;
    cmd.audio_body.mixer_id = mixer_id;
    cmd.audio_body.effect = effect;
    cmd.audio_body.volume = volume;
    cmd.audio_body.instance_id = instance_id;
    cmd.audio_body.replace = replace;

    return thrd_cmd_insert(cb, &cmd);
}

/**
 * Stops all instances with the id (any thread)
 *
 * @param ThrdChunkMemoryT<AppCommand>* cb          Commands
 * @param int32                         mixer_id    Mixer
 * @param int32                         instance_id Mixer instance id
 *
 * @return bool false = the command buffer is full, the command is dropped
 */
inline
bool thrd_cmd_audio_stop(
    ThrdChunkMemoryT<AppCommand>* const cb,
    int32 mixer_id,
    int32 instance_id
) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_AUDIO_STOP;
    cmd.audio_body.mixer_id = mixer_id;
    cmd.audio_body.instance_id = instance_id;

    return thrd_cmd_insert(cb, &cmd);
}

/**
 * Changes the effects of all instances with the id (any thread), heard immediately while the sound plays
 *
 * @param ThrdChunkMemoryT<AppCommand>* cb          Commands
 * @param int32                         mixer_id    Mixer
 * @param int32                         instance_id Mixer instance id
 * @param uint64                        effect      AudioEffect flags
 *
 * @return bool false = the command buffer is full, the command is dropped
 */
inline
bool thrd_cmd_audio_effect(
    ThrdChunkMemoryT<AppCommand>* const cb,
    int32 mixer_id,
    int32 instance_id,
    uint64 effect
) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_AUDIO_EFFECT;
    cmd.audio_body.mixer_id = mixer_id;
    cmd.audio_body.instance_id = instance_id;
    cmd.audio_body.effect = effect;

    return thrd_cmd_insert(cb, &cmd);
}

#endif