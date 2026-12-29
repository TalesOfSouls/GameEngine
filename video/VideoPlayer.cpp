/**
 * Plays a video: picture + sound (update thread + workers)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_PLAYER_C
#define COMS_VIDEO_PLAYER_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../thread/ThreadPool.cpp"
#include "../asset/AssetArchive.h"
#include "../asset/AssetType.h"
#include "../audio/AudioCommandProducer.h"
#include "VideoDecoder.cpp"
#include "VideoPlayer.h"

/**
 * Decodes frames until the ring is full
 *
 * @param VideoPlayer* player Player
 *
 * @return void
 */
static inline
void video_player_decode(VideoPlayer* const player) NO_EXCEPT
{
    VideoFrameRing* const ring = &player->ring;

    int32 slot;
    while ((slot = video_ring_slot_free(ring)) >= 0) {
        VideoFrame* const frame = &ring->frames[slot];

        // Ends of the previous frames: the last frame is shown as long as the frame before it
        const uint64 last_time = ring->write
            ? ring->frames[MODULO_2(ring->write - 1, VIDEO_FRAME_RING_SIZE)].time
            : 0;

        const VideoDecodeResult result = video_decoder_frame_next(&player->decoder, frame, slot);
        player->result = result;
        if (result != VIDEO_DECODE_RESULT_FRAME) {
            return;
        }

        player->duration = frame->time + (frame->time - last_time);
        video_ring_publish(ring);
    }
}

/**
 * Opens the video and decodes the first frames (thread pool job)
 *
 * @param void* arg ThreadPoolJob (arg = VideoPlayer*)
 *
 * @return void
 */
static
void video_player_open_work(void* arg) NO_EXCEPT
{
    VideoPlayer* const player = (VideoPlayer *) ((ThreadPoolJob *) arg)->arg;
    const AssetArchiveElement* const element = &player->archive->header.asset_element[player->asset_index];

    if (video_decoder_open(&player->decoder, player->archive->fd, element->start, element->length)) {
        video_player_decode(player);
    } else {
        player->result = VIDEO_DECODE_RESULT_FAILED;
    }

    atomic_set_release(&player->is_job_running, 0);
}

/**
 * Decodes the next frames (thread pool job)
 *
 * @param void* arg ThreadPoolJob (arg = VideoPlayer*)
 *
 * @return void
 */
static
void video_player_decode_work(void* arg) NO_EXCEPT
{
    VideoPlayer* const player = (VideoPlayer *) ((ThreadPoolJob *) arg)->arg;
    video_player_decode(player);
    atomic_set_release(&player->is_job_running, 0);
}

/**
 * Closes the decoder (thread pool job)
 *
 * @param void* arg ThreadPoolJob (arg = VideoPlayer*)
 *
 * @return void
 */
static
void video_player_close_work(void* arg) NO_EXCEPT
{
    VideoPlayer* const player = (VideoPlayer *) ((ThreadPoolJob *) arg)->arg;
    video_decoder_close(&player->decoder);
    atomic_set_release(&player->is_job_running, 0);
}

/**
 * Starts a job of the player, only one job runs at the same time
 *
 * @param VideoPlayer*      player  Player, no job is running
 * @param ThreadPool*       pool    Thread pool
 * @param ThreadPoolJobFunc func    Job
 *
 * @return bool false = the thread pool is full
 */
static inline
bool video_player_job_start(VideoPlayer* const __restrict player, ThreadPool* const __restrict pool, ThreadPoolJobFunc func) NO_EXCEPT
{
    ThreadPoolJob* const job = thread_pool_add_work_start(pool);
    if (!job) {
        return false;
    }

    player->is_job_running = 1;
    job->func = func;
    job->arg = player;
    thread_pool_add_work_end(pool, job);

    return true;
}

/**
 * Opens a video of an archive, it starts as soon as the first frames are decoded
 *
 * The first dependency of the video asset is its sound.
 *
 * @param VideoPlayer*          player      Player
 * @param ThreadPool*           pool        Thread pool
 * @param const AssetArchive*   archive     Archive, must stay open until the video is stopped
 * @param uint32                asset_index Raw asset id of the video
 * @param int32                 mixer_id    Mixer of the sound
 *
 * @return bool false = the previous video is still used, the archive has no such video or the thread pool is full
 */
static inline
bool video_player_open(
    VideoPlayer* const __restrict player,
    ThreadPool* const __restrict pool,
    const AssetArchive* const __restrict archive,
    uint32 asset_index,
    int32 mixer_id
) NO_EXCEPT
{
    const AssetArchiveHeader* const header = &archive->header;
    if (player->state != VIDEO_PLAYER_STATE_NONE
        || asset_index >= header->asset_count
        || header->asset_element[asset_index].type != ASSET_TYPE_VIDEO
    ) {
        return false;
    }

    const AssetArchiveElement* const element = &header->asset_element[asset_index];

    player->is_released = 0;
    player->result = VIDEO_DECODE_RESULT_FRAME;
    player->duration = 0;
    player->archive = archive;
    player->asset_index = asset_index;
    player->audio_id = element->dependency_count
        ? (int32) header->asset_dependencies[element->dependency_start]
        : -1;
    player->mixer_id = mixer_id;
    player->ring.write = 0;
    player->ring.read = 0;
    ++player->video_number;

    if (!video_player_job_start(player, pool, video_player_open_work)) {
        return false;
    }

    atomic_set_release(&player->state, (uint32) VIDEO_PLAYER_STATE_OPENING);

    return true;
}

/**
 * Stops the video, the player can be used again a few ticks later
 *
 * @param VideoPlayer*          player          Player, nothing happens if no video is active
 * @param AudioCommandBuffer*   audio_commands  Audio commands
 *
 * @return void
 */
static inline
void video_player_stop(VideoPlayer* const __restrict player, AudioCommandBuffer* const __restrict audio_commands) NO_EXCEPT
{
    if (!video_player_is_active(player)) {
        return;
    }

    if (player->state == VIDEO_PLAYER_STATE_PLAYING && player->audio_id >= 0) {
        thrd_cmd_audio_stop(audio_commands, player->mixer_id, player->audio_id + 1, VIDEO_STOP_FADE);
    }

    atomic_set_release(&player->state, (uint32) VIDEO_PLAYER_STATE_STOPPING);
}

/**
 * Starts the picture and the sound once the first frames are decoded
 *
 * @param VideoPlayer*          player          Player
 * @param AudioCommandBuffer*   audio_commands  Audio commands
 *
 * @return void
 */
static inline
void video_player_start(VideoPlayer* const __restrict player, AudioCommandBuffer* const __restrict audio_commands) NO_EXCEPT
{
    player->width = player->ring.frames[0].width;
    player->height = player->ring.frames[0].height;
    player->start_time = time_mu() + VIDEO_START_DELAY;

    if (player->audio_id >= 0) {
        thrd_cmd_audio_play(
            audio_commands,
            player->audio_id,
            player->mixer_id,
            0,
            1.0f,
            player->audio_id + 1,
            true,
            player->start_time
        );
    }

    atomic_set_release(&player->state, (uint32) VIDEO_PLAYER_STATE_PLAYING);
}

/**
 * Updates the player for one tick
 *
 * @param VideoPlayer*          player          Player
 * @param ThreadPool*           pool            Thread pool
 * @param AudioCommandBuffer*   audio_commands  Audio commands
 *
 * @return void
 */
static inline
void video_player_update(
    VideoPlayer* const __restrict player,
    ThreadPool* const __restrict pool,
    AudioCommandBuffer* const __restrict audio_commands
) NO_EXCEPT
{
    if (player->state == VIDEO_PLAYER_STATE_NONE) {
        return;
    }

    const bool is_job_running = atomic_get_acquire(&player->is_job_running) != 0;

    // A damaged file ends the video, the frames in front of the damage are still shown
    if (!is_job_running && player->result == VIDEO_DECODE_RESULT_FAILED) {
        LOG_1("[ERROR] Video: couldn't decode asset %d", (int32) player->asset_index);
        player->result = VIDEO_DECODE_RESULT_END;
    }

    switch (player->state) {
        case VIDEO_PLAYER_STATE_OPENING: {
            if (is_job_running) {
                return;
            }

            if (player->ring.write) {
                video_player_start(player, audio_commands);
            } else {
                video_player_stop(player, audio_commands);
            }
        } break;
        case VIDEO_PLAYER_STATE_PLAYING: {
            if (is_job_running) {
                return;
            }

            if (player->result == VIDEO_DECODE_RESULT_END) {
                if ((int64) (time_mu() - player->start_time) >= (int64) player->duration) {
                    video_player_stop(player, audio_commands);
                }
            } else if (video_ring_slot_free(&player->ring) >= 0) {
                // If the thread pool is full the next tick tries again
                video_player_job_start(player, pool, video_player_decode_work);
            }
        } break;
        case VIDEO_PLAYER_STATE_STOPPING: {
            if (!is_job_running
                && atomic_get_acquire(&player->is_released)
                && video_player_job_start(player, pool, video_player_close_work)
            ) {
                atomic_set_release(&player->state, (uint32) VIDEO_PLAYER_STATE_CLOSING);
            }
        } break;
        case VIDEO_PLAYER_STATE_CLOSING: {
            if (!is_job_running) {
                atomic_set_release(&player->state, (uint32) VIDEO_PLAYER_STATE_NONE);
            }
        } break;
        default: {}
    }
}

/**
 * Closes the video at the end of the application, the render thread and the thread pool must be stopped
 *
 * @param VideoPlayer* player Player
 *
 * @return void
 */
static inline
void video_player_cleanup(VideoPlayer* const player) NO_EXCEPT
{
    video_decoder_close(&player->decoder);
    player->state = VIDEO_PLAYER_STATE_NONE;
}

#endif
