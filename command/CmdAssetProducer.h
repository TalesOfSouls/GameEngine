/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_APP_COMMAND_ASSET_PRODUCER_H
#define COMS_APP_COMMAND_ASSET_PRODUCER_H

#include "../stdlib/Stdlib.h"
#include "../memory/ThrdChunkMemoryT.cpp"
#include "AppCommand.h"
#include "CmdGeneralProducer.h"

inline
bool thrd_cmd_asset_load(
    ThrdChunkMemoryT<AppCommand>* const cb,
    int32 asset_id
) NO_EXCEPT
{
    AppCommand cmd = {};
    cmd.type = CMD_ASSET_LOAD;
    cmd.asset_body.asset_id = asset_id;

    return thrd_cmd_insert(cb, &cmd);
}

#endif