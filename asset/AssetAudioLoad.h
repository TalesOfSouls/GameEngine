/**
 * Asynchronous chunked loading of an audio asset (request data)
 *
 * The request is owned by the caller (e.g. AudioInstance::load) and must stay valid as long as the state is
 * ASSET_AUDIO_LOAD_RUNNING (the job no longer touches the request after it set READY or FAILED).
 * The implementation is in AssetAudioLoad.cpp.
 *
 * Plain data (no std::atomic) -> the request can be part of structs that are zeroed/copied with memset/memcpy
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ASSET_AUDIO_LOAD_H
#define COMS_ASSET_AUDIO_LOAD_H

#include "../stdlib/Stdlib.h"
#include "../memory/ThrdChunkMemory.h"
#include "Asset.h"
#include "AssetArchive.h"
#include "AssetManagementSystem.h"

// AssetAudioLoadRequest::state
enum AssetAudioLoadState : uint32 {
    ASSET_AUDIO_LOAD_NONE,

    // The job is queued or loads the first chunk
    ASSET_AUDIO_LOAD_RUNNING,

    // The asset can be played (the rest may still be loading, Audio::size grows until the whole sound is decoded)
    ASSET_AUDIO_LOAD_READY,

    ASSET_AUDIO_LOAD_FAILED,
};

struct AssetAudioLoadRequest {
    // @type AssetAudioLoadState
    // Written by the job with atomic_set_release(), read with atomic_get_acquire()
    uint32 state;

    // Valid once state is ASSET_AUDIO_LOAD_READY (published with release)
    Asset* asset;

    // Input, set by asset_audio_load_start()
    const AssetArchive* archive;
    AssetManagementSystem* ams;
    ThrdChunkMemory* mem;
    int32 asset_id;

    // The asset is never garbage collected (e.g. a mixer references the audio data directly)
    bool is_persistent;
};

#endif
