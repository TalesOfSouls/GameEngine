/**
 * Loads texture + texture atlas assets incl. their setup for the gpu api (blocking, any thread)
 * The upload to the gpu is done by the render thread
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_TEXTURE_C
#define COMS_COMMAND_TEXTURE_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../log/PerformanceProfiler.h"
#include "../gpuapi/GpuApiType.h"
#include "../image/Image.cpp"
#include "../object/Texture.h"
#include "../object/TextureAtlas.cpp"
#include "../asset/Asset.h"
#include "../asset/AssetArchive.cpp"
#include "../asset/AssetManagementSystem.cpp"

template <typename T>
inline
Asset* cmd_texture_load_sync(
    const AssetArchive* const __restrict asset_archives,
    AssetManagementSystem* const __restrict ams,
    T* const __restrict mem,
    GpuApiType gpu_api_type,
    int32 asset_id
) NO_EXCEPT
{
    LOG_1("[INFO] Load texture %d", asset_id);

    // Check if asset already loaded
    char id_str[9];
    int_to_hex(asset_id, id_str);
    PROFILE_DEBUG(PROFILE_CMD_ASSET_LOAD_SYNC, id_str, PROFILE_FLAG_SHOULD_LOG);

    // Load asset if not loaded
    Asset* asset = asset_archive_asset_load(
        &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(asset_id)],
        asset_id,
        ams,
        mem
    );

    // Setup basic texture
    Texture* const texture = (Texture *) asset->self;
    if ((gpu_api_type == GPU_API_TYPE_OPENGL
        || gpu_api_type == GPU_API_TYPE_VULKAN
        || gpu_api_type == GPU_API_TYPE_DIRECTX_11
        || gpu_api_type == GPU_API_TYPE_DIRECTX_12
        || gpu_api_type == GPU_API_TYPE_SOFTWARE
    )
        && !(texture->image.image_settings & IMAGE_SETTING_BOTTOM_TO_TOP)
    ) {
        image_flip_vertical(&texture->image);
    }

    // @question What about texture upload?

    return asset;
}

template <typename T>
inline
Asset* cmd_texture_atlas_load(
    const AssetArchive* const __restrict asset_archives,
    AssetManagementSystem* const __restrict ams,
    T* const __restrict mem,
    GpuApiType gpu_api_type,
    int32 asset_id
) NO_EXCEPT
{
    LOG_1("[INFO] Load texture %d", asset_id);

    // Check if asset already loaded
    char id_str[9];
    int_to_hex(asset_id, id_str);
    PROFILE_DEBUG(PROFILE_CMD_ASSET_LOAD_SYNC, id_str, PROFILE_FLAG_SHOULD_LOG);

    // Already loaded -> already set up (the setup below must only happen once, e.g. the coordinates are flipped)
    Asset* const loaded = ams_asset_get_wait(ams, id_str);
    if (loaded) {
        loaded->state &= ~ASSET_MEMORY_STATE_RAM_GC;

        return loaded;
    }

    // Load asset if not loaded
    Asset* const asset = asset_archive_asset_load(
        &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(asset_id)],
        asset_id,
        ams,
        mem
    );

    Asset* const texture_asset = cmd_texture_load_sync(
        asset_archives,
        ams,
        mem,
        gpu_api_type,
        asset->references[0]
    );

    TextureAtlas* atlas = (TextureAtlas*) asset->self;
    atlas->texture = (Texture*) texture_asset->self;

    if (gpu_api_type == GPU_API_TYPE_OPENGL
        || gpu_api_type == GPU_API_TYPE_VULKAN
        || gpu_api_type == GPU_API_TYPE_DIRECTX_11
        || gpu_api_type == GPU_API_TYPE_DIRECTX_12
        || gpu_api_type == GPU_API_TYPE_SOFTWARE
    ) {
        atlas_invert_coordinates(atlas);
    }

    return asset;
}

#endif