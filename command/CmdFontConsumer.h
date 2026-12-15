/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_APP_COMMAND_FONT_CONSUMER_H
#define COMS_APP_COMMAND_FONT_CONSUMER_H

#include "../stdlib/Stdlib.h"
#include "../memory/QueueT.cpp"
#include "../font/Font.cpp"
#include "../asset/Asset.h"
#include "../asset/AssetArchive.cpp"
#include "../asset/AssetManagementSystem.cpp"
#include "../gpuapi/GpuApiType.h"
#include "AppCommand.h"
#include "CmdTextureConsumer.h"

static inline
Asset* cmd_internal_font_create(
    AppCmdBuffer* cb,
    AppCommand* const __restrict cmd
) NO_EXCEPT
{
    char id_str[9];
    int_to_hex(cmd->font_body.asset.asset_id, id_str);

    Asset* const asset = ams_asset_get_wait(cb->ams, id_str);
    if (!asset) {
        return asset;
    }

    Font* const font = (Font *) asset->self;
    if (cb->gpu_api_type == GPU_API_TYPE_OPENGL
        || cb->gpu_api_type == GPU_API_TYPE_VULKAN
        || cb->gpu_api_type == GPU_API_TYPE_DIRECTX_11
        || cb->gpu_api_type == GPU_API_TYPE_DIRECTX_12
        || cb->gpu_api_type == GPU_API_TYPE_SOFTWARE
    ) {
        font_invert_coordinates(font);
    }

    Asset* font_texture = cmd_texture_load_sync(
        cb->asset_archives,
        cb->ams,
        cb->mem,
        cb->gpu_api_type,
        asset->references[0]
    );

    font->texture = (Texture *) font_texture->self;

    return asset;
}

static inline
Asset* cmd_font_load(
    AppCmdBuffer* cb,
    AppCommand* const __restrict cmd
) NO_EXCEPT
{
    Asset* const asset = cmd_asset_load_sync(
        cb->asset_archives,
        cb->ams,
        cb->mem,
        cmd->font_body.asset.asset_id
    );

    //@performance The function call below also loads the asset again.
    //          That is unnecessary in this specific case
    //          Maybe we can pass the asset?
    cmd_internal_font_create(cb, cmd);

    return asset;
}

template <typename T>
inline
Asset* cmd_font_load_sync(
    const AssetArchive* const __restrict asset_archives,
    AssetManagementSystem* const __restrict ams,
    T* const __restrict mem,
    GpuApiType gpu_api_type,
    int32 asset_id
) NO_EXCEPT
{
    LOG_1("[INFO] Load font %d", asset_id);

    // Check if asset already loaded
    char id_str[9];
    int_to_hex(asset_id, id_str);

    PROFILE_DEBUG(PROFILE_CMD_FONT_LOAD_SYNC, id_str, PROFILE_FLAG_SHOULD_LOG);

    // Already loaded -> already set up (the setup below must only happen once, e.g. the coordinates are flipped)
    Asset* asset = ams_asset_get_wait(ams, id_str);
    if (asset) {
        asset->state &= ~ASSET_MEMORY_STATE_RAM_GC;

        return asset;
    }

    // Load asset if not loaded
    asset = asset_archive_asset_load(
        &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(asset_id)],
        asset_id,
        ams,
        mem
    );

    // Setup font
    Font* const font = (Font *) asset->self;
    if (gpu_api_type == GPU_API_TYPE_OPENGL
        || gpu_api_type == GPU_API_TYPE_VULKAN
        || gpu_api_type == GPU_API_TYPE_DIRECTX_11
        || gpu_api_type == GPU_API_TYPE_DIRECTX_12
        || gpu_api_type == GPU_API_TYPE_SOFTWARE
    ) {
        font_invert_coordinates(font);
    }

    Asset* font_texture = cmd_texture_load_sync(
        asset_archives,
        ams,
        mem,
        gpu_api_type,
        asset->references[0]
    );

    font->texture = (Texture *) font_texture->self;

    return asset;
}

#endif