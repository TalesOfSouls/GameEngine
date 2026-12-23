/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_BUFFER_GENERAL_PRODUCER_H
#define COMS_COMMAND_BUFFER_GENERAL_PRODUCER_H

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../memory/ThrdChunkMemoryT.cpp"
#include "../thread/ThreadHelper.cpp"
#include "AppCommand.h"

// General purpose cmd command enqueue
// Returns false if the command buffer is full, the command is dropped and the caller has to decide if it tries again
inline
bool thrd_cmd_insert(ThrdChunkMemoryT<AppCommand>* const __restrict cb, const AppCommand* const __restrict cmd_temp) NO_EXCEPT
{
    if (!chunk_element_insert(cb, cmd_temp)) {
        LOG_1("[WARNING] The command buffer is full, dropped command type %d", (int32) cmd_temp->type);

        return false;
    }

    return true;
}

inline
bool thrd_cmd_insert(ThrdChunkMemoryT<AppCommand>* const cb, AppCommandFunction const func) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_FUNC_RUN;
    cmd.func_body.func = func;

    return thrd_cmd_insert(cb, &cmd);
}

#endif