/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_BUFFER_FONT_PRODUCER_H
#define COMS_COMMAND_BUFFER_FONT_PRODUCER_H

#include "../stdlib/Stdlib.h"
#include "../memory/ThrdChunkMemoryT.cpp"
#include "AppCommand.h"
#include "CmdGeneralProducer.h"

inline
bool thrd_cmd_font_load(
    ThrdChunkMemoryT<AppCommand>* const cb,
    int32 asset_id
) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_FONT_LOAD;
    cmd.font_body.asset.asset_id = asset_id;

    return thrd_cmd_insert(cb, &cmd);
}

#endif