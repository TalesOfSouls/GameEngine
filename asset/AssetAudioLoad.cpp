/**
 * Asynchronous chunked loading of an audio asset into the AMS (thread pool job)
 *
 * A worker loads the first chunk, publishes the asset (state READY) and decodes
 * the rest while the sound may already play. The thread that mixes the audio never reads files.
 *
 *      AssetAudioLoadRequest request = {};
 *      asset_audio_load_start(&pool, &request, archive, id, &ams, &mem, true);
 *      ...
 *      if (atomic_get_acquire(&request.state) == ASSET_AUDIO_LOAD_READY) {
 *          audio_mixer_play(
 *              &mixer, instance_id, (const Audio *) request.asset->self,
 *              (uint32) request.asset->data_size - (uint32) AUDIO_HEADER_SIZE
 *          );
 *      }
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ASSET_AUDIO_LOAD_C
#define COMS_ASSET_AUDIO_LOAD_C

#include "../stdlib/Stdlib.h"
#include "../audio/Audio.h"
#include "../thread/ThreadPool.cpp"
#include "AssetArchive.cpp"
#include "AssetAudioLoad.h"

// Plain integer atomics (AssetAudioLoadRequest::state)
#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

/**
 * Loads the audio asset of a request (thread pool job)
 *
 * @param void* arg ThreadPoolJob (arg = AssetAudioLoadRequest*)
 *
 * @return void
 */
static
void asset_audio_load_work(void* arg) NO_EXCEPT
{
    AssetAudioLoadRequest* const request = (AssetAudioLoadRequest *) ((ThreadPoolJob *) arg)->arg;

    // The request may be released by its owner once it is READY -> the rest of the load only uses copies
    const AssetArchive* const archive = request->archive;
    ThrdChunkMemory* const mem = request->mem;
    const int32 asset_id = request->asset_id;

    AssetArchiveAudioLoad load;
    Asset* const asset = asset_archive_audio_load_begin(archive, asset_id, request->ams, mem, &load);

    // The whole sound may not be loaded yet -> the size of the whole sound is Asset::data_size
    const Audio* const audio = asset ? (const Audio *) asset->self : NULL;
    if (!audio || !audio->data || asset->data_size <= (int32) AUDIO_HEADER_SIZE) {
        LOG_1("[ERROR] Couldn't load audio asset %d", asset_id);
        atomic_set_release(&request->state, (uint32) ASSET_AUDIO_LOAD_FAILED);

        return;
    }

    if (request->is_persistent) {
        asset->is_persistent = true;
    }

    request->asset = asset;
    atomic_set_release(&request->state, (uint32) ASSET_AUDIO_LOAD_READY);

    // The rest of the sound while it may already play (no access to the request anymore)
    while (asset_archive_audio_load_continue(archive, mem, &load)) {}
}

/**
 * Starts the asynchronous loading of an audio asset (only once per request, a failed load is not retried)
 * Never blocks: if the job queue is full nothing happens and the next call tries again
 *
 * @param ThreadPool*               pool            Thread pool
 * @param AssetAudioLoadRequest*    request         Request (owned by the caller, valid until the load ended)
 * @param const AssetArchive*       archive         Archive of the asset
 * @param int32                     asset_id        Asset id (ASSET_TYPE_AUDIO)
 * @param AssetManagementSystem*    ams             AMS
 * @param ThrdChunkMemory*          mem             Temporary memory of the reads
 * @param bool                      is_persistent   The asset is never garbage collected
 *
 * @return bool The load is running or done (false = queue full, try again)
 */
bool asset_audio_load_start(
    ThreadPool* const pool,
    AssetAudioLoadRequest* const request,
    const AssetArchive* const archive,
    int32 asset_id,
    AssetManagementSystem* const ams,
    ThrdChunkMemory* const mem,
    bool is_persistent = false
) NO_EXCEPT
{
    if (atomic_compare_exchange_strong_acquire_release(
            &request->state, (uint32) ASSET_AUDIO_LOAD_NONE, (uint32) ASSET_AUDIO_LOAD_RUNNING
        ) != ASSET_AUDIO_LOAD_NONE
    ) {
        return true;
    }

    // Also filled if the queue is full, the owner of the request can try again with the values of the request
    request->asset = NULL;
    request->archive = archive;
    request->ams = ams;
    request->mem = mem;
    request->asset_id = asset_id;
    request->is_persistent = is_persistent;

    ThreadPoolJob* const job = thread_pool_add_work_start(pool);
    if (!job) {
        atomic_set_release(&request->state, (uint32) ASSET_AUDIO_LOAD_NONE);

        return false;
    }

    job->func = asset_audio_load_work;
    job->arg = request;
    thread_pool_add_work_end(pool, job);

    return true;
}

#endif
