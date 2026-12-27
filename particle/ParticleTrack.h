/**
 * Way of a moving emitter (e.g. an effect on a walking figure)
 *
 * The particles aren't simulated, their start position is only known if the emitter knows where it was at that time.
 * The positions of the last seconds are stored in a ring buffer, the oldest one is used for everything before it.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TRACK_H
#define COMS_PARTICLE_TRACK_H

#include "../stdlib/Stdlib.h"

// Time between two samples [s] + their amount
#define PARTICLE_TRACK_INTERVAL 0.05
#define PARTICLE_TRACK_SAMPLES 48

// A longer way since the last update is a teleport, the particles don't fly there [world units]
#define PARTICLE_TRACK_JUMP 3.0f

// Fastest figure with a visible trail, only for the culling [world units/s]
#define PARTICLE_SHAPE_TRAIL_SPEED_MAX 12.0f

struct ParticleTrack {
    bool is_valid;

    // Time of the current position [s] + number of the last sample, sample k belongs to the time k * PARTICLE_TRACK_INTERVAL
    f64 time;
    int64 last;

    // [world units]
    f32 now[3];

    // Ring buffer, index = k % PARTICLE_TRACK_SAMPLES
    f32 samples[PARTICLE_TRACK_SAMPLES][3];
};

/**
 * Adds the current position
 *
 * @param ParticleTrack*    track       Track
 * @param f64               time        Time [s]
 * @param const f32*        position    Position [world units]
 *
 * @return void
 */
inline
void particle_track_update(ParticleTrack* const __restrict track, f64 time, const f32 position[3]) NO_EXCEPT
{
    const int64 number = (int64) floor(time / PARTICLE_TRACK_INTERVAL);
    const f32 x = position[0] - track->now[0];
    const f32 y = position[1] - track->now[1];
    const f32 z = position[2] - track->now[2];

    const bool is_new = !track->is_valid || time < track->time || number - track->last >= PARTICLE_TRACK_SAMPLES
        || x * x + y * y + z * z > PARTICLE_TRACK_JUMP * PARTICLE_TRACK_JUMP;
    const int64 first = is_new ? number - PARTICLE_TRACK_SAMPLES + 1 : track->last + 1;
    for (int64 k = first; k <= number; ++k) {
        memcpy(track->samples[k % PARTICLE_TRACK_SAMPLES], position, sizeof(track->now));
    }

    memcpy(track->now, position, sizeof(track->now));
    track->time = time;
    track->last = number;
    track->is_valid = true;
}

/**
 * Position at a time
 *
 * @param const ParticleTrack*  track       Valid track
 * @param f64                   time        Time [s]
 * @param f32*                  position    Output [world units]
 *
 * @return void
 */
inline
void particle_track_at(const ParticleTrack* const __restrict track, f64 time, f32 position[3]) NO_EXCEPT
{
    if (time >= track->time) {
        memcpy(position, track->now, sizeof(track->now));

        return;
    }

    const int64 oldest = track->last - PARTICLE_TRACK_SAMPLES + 1;
    const int64 number = (int64) floor(time / PARTICLE_TRACK_INTERVAL);
    if (number < oldest) {
        memcpy(position, track->samples[oldest % PARTICLE_TRACK_SAMPLES], sizeof(track->now));

        return;
    }

    // The time after the last sample ends at the current position
    const bool is_last = number >= track->last;
    const f64 start = (f64) number * PARTICLE_TRACK_INTERVAL;
    const f64 duration = is_last ? track->time - start : PARTICLE_TRACK_INTERVAL;
    const f32 t = duration > 0.0 ? (f32) ((time - start) / duration) : 1.0f;
    const f32* const from = track->samples[number % PARTICLE_TRACK_SAMPLES];
    const f32* const to = is_last ? track->now : track->samples[(number + 1) % PARTICLE_TRACK_SAMPLES];
    for (int32 i = 0; i < 3; ++i) {
        position[i] = from[i] + (to[i] - from[i]) * t;
    }
}

// Max. moving emitters around the camera
#define PARTICLE_TRACKS_MAX 64

struct ParticleTracks {
    // Id of the emitter, 0 = unused
    uint32 ids[PARTICLE_TRACKS_MAX];
    ParticleTrack tracks[PARTICLE_TRACKS_MAX];
};

/**
 * Track of an emitter with its current position, replaces the one that wasn't used for the longest time
 *
 * @param ParticleTracks*   tracks      Tracks
 * @param uint32            id          Id of the emitter (> 0)
 * @param f64               time        Time [s]
 * @param const f32*        position    Position [world units]
 *
 * @return const ParticleTrack*
 */
inline
const ParticleTrack* particle_tracks_update(
    ParticleTracks* const __restrict tracks, uint32 id, f64 time, const f32 position[3]
) NO_EXCEPT
{
    int32 slot = 0;
    for (int32 i = 0; i < PARTICLE_TRACKS_MAX; ++i) {
        if (tracks->ids[i] == id) {
            slot = i;
            break;
        }

        if (tracks->tracks[i].time < tracks->tracks[slot].time) {
            slot = i;
        }
    }

    if (tracks->ids[slot] != id) {
        tracks->ids[slot] = id;
        tracks->tracks[slot].is_valid = false;
    }
    particle_track_update(&tracks->tracks[slot], time, position);

    return &tracks->tracks[slot];
}

#endif
