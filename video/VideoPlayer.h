/**
 * Plays a video: picture + sound
 *
 *      update thread   video_player_open(), video_player_update() every tick, video_player_stop()
 *      thread pool     short jobs decode a few frames ahead and end, no thread waits for the video
 *      render thread   video_player_frame() every frame, shows the frame that is due
 *      audio thread    plays the audio asset, it gets the same start time as the picture
 *
 * The clock decides which frame is shown. The picture and the sound start at the same time, late frames are skipped.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_VIDEO_PLAYER_H
#define COMS_VIDEO_PLAYER_H

#include "../stdlib/Stdlib.h"
#include "../asset/AssetArchive.h"
#include "../utils/TimeUtils.h"
#include "VideoDecoder.h"
#include "VideoFrameRing.h"

#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

// Time between the first decoded frame and the start of the video in microseconds
// The sound has to be loaded and the audio device needs it early
#define VIDEO_START_DELAY 250000

// Milliseconds until the sound of a stopped video is silent
#define VIDEO_STOP_FADE 200

enum VideoPlayerState : uint32 {
    // No video, a new one can be opened
    VIDEO_PLAYER_STATE_NONE,

    // A worker opens the file and decodes the first frames
    VIDEO_PLAYER_STATE_OPENING,

    VIDEO_PLAYER_STATE_PLAYING,

    // The render thread may still use a frame
    VIDEO_PLAYER_STATE_STOPPING,

    // A worker closes the file
    VIDEO_PLAYER_STATE_CLOSING,
};

struct VideoPlayer {
    // @type VideoPlayerState
    // Only changed by the update thread
    uint32 state;

    // A worker uses the decoder, set by the update thread, cleared by the worker
    uint32 is_job_running;

    // The render thread saw VIDEO_PLAYER_STATE_STOPPING and doesn't use the frames anymore
    uint32 is_released;

    // Result of the last job, valid while is_job_running is not set
    // @type VideoDecodeResult
    uint32 result;

    // Increased with every opened video, the render thread notices a new video
    uint32 video_number;

    // Resolution of the video, valid once the state is VIDEO_PLAYER_STATE_PLAYING
    int32 width;
    int32 height;

    // Time (time_mu()) of the first frame
    uint64 start_time;

    // Microseconds from the start to the end of the last decoded frame
    uint64 duration;

    // Archive of the video and its raw asset id
    const AssetArchive* archive;
    uint32 asset_index;

    // Sound, -1 = silent
    int32 audio_id;
    int32 mixer_id;

    VideoDecoder decoder;
    VideoFrameRing ring;
};

/**
 * A video is opening or playing
 *
 * @param const VideoPlayer* player Player (update thread)
 *
 * @return bool
 */
FORCE_INLINE
bool video_player_is_active(const VideoPlayer* const player) NO_EXCEPT
{
    return player->state == VIDEO_PLAYER_STATE_OPENING || player->state == VIDEO_PLAYER_STATE_PLAYING;
}

/**
 * Frame that has to be shown now (render thread)
 *
 * Has to be called every frame, also if the video is not visible: a stopped video waits until the render thread
 * doesn't use its frames anymore.
 *
 * @param VideoPlayer*  player  Player
 * @param uint32*       number  Number of the frame, a frame with the same number was already returned before
 *
 * @return const VideoFrame* NULL = no video, valid until the next call
 */
static inline
const VideoFrame* video_player_frame(VideoPlayer* const __restrict player, uint32* const __restrict number) NO_EXCEPT
{
    const uint32 state = atomic_get_acquire(&player->state);
    if (state == VIDEO_PLAYER_STATE_STOPPING) {
        atomic_set_release(&player->is_released, 1);
    }

    if (state != VIDEO_PLAYER_STATE_PLAYING) {
        return NULL;
    }

    return video_ring_frame_due(&player->ring, (int64) (time_mu() - player->start_time), number);
}

#endif
