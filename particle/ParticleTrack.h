/**
 * Positions of a moving emitter during the last seconds
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TRACK_H
#define COMS_PARTICLE_TRACK_H

#include "../stdlib/Stdlib.h"
#include "ParticleConfig.h"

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

struct ParticleTracks {
    // Id of the emitter, 0 = unused
    uint32 ids[PARTICLE_TRACKS_MAX];
    ParticleTrack tracks[PARTICLE_TRACKS_MAX];
};

#endif
