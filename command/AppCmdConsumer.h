/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_APP_COMMAND_CONSUMER_H
#define COMS_APP_COMMAND_CONSUMER_H

/**
 * The AppCmdBuffer by itself doesn't do much, it simply takes in commands and executes them.
 * The actual execution depends on the implementation of the underlying systems like:
 *      ECS, AMS, AudioMixer, ...
 * The AppCmdBuffer simplifies the interaction with those systems since the caller has to care less
 * about the information flow, function structure etc.
 * On the other hand the caller loses some control:
 *      No control over the execution order, unless additional overhead like priority gets introduced
 *      No control over what type of command are executed, unless additional overhead like command type checks get introduced
 *      ...
 * In many cases you don't need this type of control, but when you need it you should probably look at how
 * this AppCmdBuffer interacts with the individual systems and manually call those
 *
 *
 * Single threaded (_sync) vs. Multi threaded (no suffix) vs. Multi level multi threaded (_async)
 * -------------------------------------------------------------------------------------------------------------
 *
 * Some of the functions are suffixed with "_async", this means they may have to perform additional steps at a
 * later point in time. E.g. before playing audio it may have to load the audio data.
 * However the audio data loading will happen at an arbitrary point in time later and depends on the
 * amount of commands that are in the command buffer and the iteration speed of the command buffer (thread).
 *
 * Functions that don't have this suffix will perform the loading immediately and
 * then immediately issue the original command (e.g. play sound).
 * Of course there may be still some delay between the producer issuing the command and the consumer running it
 * due to the time it takes to iterate and find unhandled commands.
 * The thread loop that handles this iteration may even perform other tasks that add additional delay.
 *
 * Only functions that have the "_sync" suffix will immediately be run in a single threaded fashion but of course block.
 *
 * Functions with _internal_ in their name are intended only as internal helper functions.
 *
 *
 * Consumer vs. Producer
 * -------------------------------------------------------------------------------------------------------------
 *
 * The Command Buffer is split into consumers and producers and into different categories like Audio, Texture etc.
 * The reason for this is that if we have multiple libraries that have specific purposes, we don't have to load
 * all the code, apis etc. when we don't really use that part in that specific library.
 *
 * Of course the overall consumer needs everything because it needs to handle all the different commands.
 */
#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../thread/ThreadDefines.h"
#include "../thread/ThreadPool.cpp"
#include "../memory/ChunkMemory.cpp"

#include "AppCmdBuffer.h"

#include "CmdGeneralProducer.h"
#include "CmdFileProducer.h"
#include "CmdAudioProducer.h"
#include "CmdFontProducer.h"
#include "CmdTextureProducer.h"
#include "CmdUiProducer.h"

#include "CmdAssetConsumer.h"
#include "CmdFileConsumer.h"
#include "CmdAudioConsumer.h"
#include "CmdFontConsumer.h"
#include "CmdTextureConsumer.h"
#include "CmdUiConsumer.h"
#include "CmdGpuApi.h"

inline
void cmd_buffer_create(AppCmdBuffer* const cb, BufferMemory* const buf, int32 command_capacity) NO_EXCEPT
{
    chunk_init(&cb->commands, buf, command_capacity, ASSUMED_CACHE_LINE_SIZE);
    DEBUG_MEMORY_SUBREGION(
        (uintptr_t) cb->commands.memory,
        command_capacity * sizeof(AppCommand)
    );

    LOG_1("[INFO] Created AppCmdBuffer: %n", cb->commands.capacity);
}

inline
void cmd_buffer_alloc(AppCmdBuffer* const cb, int32 command_capacity) NO_EXCEPT
{
    chunk_alloc(&cb->commands, command_capacity, command_capacity, ASSUMED_CACHE_LINE_SIZE);

    LOG_1("[INFO] Created AppCmdBuffer: %n", cb->commands.capacity);
}

inline
void cmd_buffer_free(AppCmdBuffer* const cb) NO_EXCEPT
{
    chunk_free(&cb->commands);
}

static inline
void* cmd_func_run(AppCommand* const cmd) NO_EXCEPT
{
    return cmd->func_body.func(cmd);
}

inline
void* cmd_func_run(AppCommandFunction func) NO_EXCEPT
{
    return func(NULL);
}

static inline void thrd_cmd_group_execute(void*);
inline bool cmd_execute(AppCmdBuffer* const cb, AppCommand* cmd) NO_EXCEPT;

/**
 * Runs a group of commands each in their own worker thread
 */
static inline
void cmd_group_async(
    AppCmdBuffer* cb,
    AppCommand* const __restrict cmd
) NO_EXCEPT
{
    ASSERT_TRUE(cmd->group_async_body.count);

    const int32 element_count = chunk_element_count(cb->mem, cmd->group_async_body.count * sizeof(AppCommandPool));
    const int32 element_id = chunk_reserve(cb->mem, element_count);
    if (element_id < 0) {
        // Without memory for the thread pool arguments we run the commands in this thread
        for (int32 i = 0; i < cmd->group_async_body.count; ++i) {
            cmd_execute(cb, &cmd->group_async_body.commands[i]);
        }

        chunk_free_elements(
            cb->mem,
            (byte *) cmd->group_async_body.commands,
            chunk_element_count(cb->mem, cmd->group_async_body.count * sizeof(AppCommand))
        );
        cmd->group_async_body.state->store(1);

        return;
    }

    AppCommandPool* pool_args = (AppCommandPool *) chunk_element_get(cb->mem, element_id);
    for (int32 i = 0; i < element_count; ++i) {
        chunk_mark_complete(cb->mem, element_id + i);
    }

    atomic<int32> remaining;
    remaining.store(cmd->group_async_body.count);

    for (int32 i = 0; i < cmd->group_async_body.count; ++i) {
        pool_args[i].cb = cb;
        // This makes it clear that every command in the group is run async
        pool_args[i].commands = &cmd->group_async_body.commands[i];
        pool_args[i].count = 1;

        const ThreadPoolJob job = {
            SMN(id) 0,
            SMN(mem_size) 0,
            SMN(arg_size) 0,
            SMN(arg) &pool_args[i],
            SMN(func) thrd_cmd_group_execute,
            SMN(callback) thread_pool_complete_counter,
            SMN(sink) &remaining,
            SMN(state_external) NULL,
            SMN(mem) NULL
        };
        thread_pool_add_work_wait(cb->thread_pool, &job);
    }

    const bool group_done = thread_pool_wait(
        &remaining,
        cb->thread_pool,
        100, cmd->group_async_body.count * 3 * SEC_MICRO // @todo This should probably depend on the command type?
    );
    ASSERT_TRUE(group_done);

    // Release the commands memory
    const int32 cmd_element_count = chunk_element_count(
        cb->mem,
        cmd->group_async_body.count * sizeof(AppCommand)
    );
    chunk_free_elements(cb->mem, (byte *) cmd->group_async_body.commands, cmd_element_count);

    // Release the args memory used for the thread pool args
    chunk_free_elements(cb->mem, element_id, element_count);

    cmd->group_async_body.state->store((uint32) group_done);
}

inline
bool cmd_execute(AppCmdBuffer* const cb, AppCommand* cmd) NO_EXCEPT
{
    // Could the command be completed or did it queue subsequent commands that still need to run?
    bool completed = true;

    switch (cmd->type) {
        case CMD_FUNC_RUN: {
                cmd_func_run(cmd);
            } break;
        case CMD_ASSET_LOAD: {
                cmd_asset_load(cb->asset_archives, cb->ams, cb->mem, cmd);
            } break;
        case CMD_FILE_LOAD: {
                cmd_file_load(cb->mem, cmd);
            } break;
        case CMD_TEXTURE_ATLAS_LOAD: {
                completed = cmd_texture_atlas_load(cb, cmd) != NULL;
            } break;
        case CMD_TEXTURE_LOAD: {
                completed = cmd_texture_load(
                    cb,
                    cb->gpu_api_type,
                    cmd
                ) != NULL;
            } break;
        case CMD_FONT_LOAD: {
                completed = cmd_font_load(cb, cmd) != NULL;
            } break;
        case CMD_INTERNAL_FONT_CREATE: {
                cmd_internal_font_create(cb, cmd);
            } break;
        case CMD_AUDIO_PLAY: {
                completed = cmd_audio_play(cb, cmd);
            } break;
        case CMD_AUDIO_STOP: {
                cmd_audio_stop(cb, cmd);
            } break;
        case CMD_AUDIO_EFFECT: {
                cmd_audio_effect(cb, cmd);
            } break;
        case CMD_INTERNAL_AUDIO_ENQUEUE: {
                completed = cmd_internal_audio_play_enqueue(cb->ams, cb->mixer, cmd) != NULL;
            } break;
        case CMD_SHADER_LOAD: {
                completed = cmd_shader_load(cb, cmd) != NULL;
            } break;
        case CMD_UI_LOAD: {
                cmd_ui_load(cb, cmd);
            } break;
        case CMD_GROUP_ASYNC: {
                // @question Shouldn't this "container" function run in its own thread?
                cmd_group_async(cb, cmd);
            } break;
        default: {
            UNREACHABLE();
        }
    }

    return completed;
}

/**
 * Runs a command in a worker thread
 *
 * The command belongs to this thread until it is either removed or marked as complete again
 *
 * @param void* data ThreadPoolJob (arg = AppCommandPool*)
 *
 * @return void
 */
static inline
void thrd_cmd_pool_execute(void* data) {
    const ThreadPoolJob* const job = (const ThreadPoolJob *) data;
    AppCommandPool* const pool_cmd = (AppCommandPool *) job->arg;

    // The arguments are released before the command, afterwards cmd_iterate() may already reuse the command
    AppCmdBuffer* const cb = pool_cmd->cb;
    AppCommand* const cmd = pool_cmd->commands;
    const uint32 chunk_id = (uint32) pool_cmd->chunk_id;
    chunk_free_elements(cb->mem, (byte *) pool_cmd, chunk_element_count(cb->mem, sizeof(AppCommandPool)));

    if (!cmd_execute(cb, cmd)) {
        // Not finished yet, the next cmd_iterate() starts it again
        chunk_mark_complete(&cb->commands, chunk_id);

        return;
    }

    if (cmd->callback) {
        cmd->callback(cmd);
    }

    chunk_free_element(&cb->commands, chunk_id);
}

// Almost the same as pool_execute with the exception that
// we don't have to free the chunk element since the parent element is getting automatically removed
static inline
void thrd_cmd_group_execute(void* data) {
    const ThreadPoolJob* const job = (const ThreadPoolJob *) data;
    const AppCommandPool* const pool_cmd = (const AppCommandPool *) job->arg;

    cmd_execute(pool_cmd->cb, pool_cmd->commands);
}

// Single threaded consumer that may dispatch work to multiple threads
// @todo We need a function that allows us to forcefully run every command in its own worker thread
void cmd_iterate(AppCmdBuffer* const cb) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_ITERATE);
    int32 chunk_id = 0;
    static const int32 element_count = chunk_element_count(cb->mem, sizeof(AppCommandPool));

    thrd_chunk_iterate_start(&cb->commands, chunk_id) {
        AppCommand* cmd = (AppCommand *) chunk_element_get(&cb->commands, chunk_id);

        // This allows the command itself to decide if it wants to run async or not
        if (cmd->run_in_pool) {
            const int32 pool_cmd_id = chunk_reserve(cb->mem, element_count);
            if (pool_cmd_id < 0) {
                // No memory available right now, the command stays in the buffer for the next iteration
                thrd_chunk_iterate_continue;
            }

            AppCommandPool* pool_cmd = (AppCommandPool *) chunk_element_get(cb->mem, pool_cmd_id);

            pool_cmd->cb = cb;
            pool_cmd->count = 1;
            pool_cmd->chunk_id = chunk_id;
            pool_cmd->commands = cmd;
            chunk_mark_complete(cb->mem, pool_cmd_id);

            // Hides the command from the next iterations while the worker thread is using it
            chunk_clear_complete(&cb->commands, chunk_id);

            const ThreadPoolJob job = {
                SMN(id) 0,
                SMN(mem_size) 0,
                SMN(arg_size) 0,
                SMN(arg) pool_cmd,
                SMN(func) thrd_cmd_pool_execute,
                SMN(callback) NULL,
                SMN(sink) NULL,
                SMN(state_external) NULL,
                SMN(mem) NULL
            };
            thread_pool_add_work_wait(cb->thread_pool, &job);
        } else {
            bool remove = cmd_execute(cb, cmd);
            if (!remove) {
                thrd_chunk_iterate_continue;
            }

            if (cmd->callback) {
                cmd->callback(cmd);
            }

            chunk_free_element(&cb->commands, chunk_id);
        }
    } thrd_chunk_iterate_end;
}

#endif