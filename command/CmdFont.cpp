/**
 * Loads font assets incl. their texture and setup for the gpu api (blocking, any thread)
 * The upload to the gpu is done by the render thread
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_FONT_C
#define COMS_COMMAND_FONT_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../log/PerformanceProfiler.h"
#include "../font/Font.cpp"
#include "../gpuapi/GpuApiType.h"
#include "../asset/Asset.h"
#include "../asset/AssetArchive.cpp"
#include "../asset/AssetManagementSystem.cpp"
#include "CmdTexture.cpp"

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