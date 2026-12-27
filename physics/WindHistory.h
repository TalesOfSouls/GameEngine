/**
 * Wind of the last seconds, used by effects whose position is a function of their age (particle/ParticleEmitterParticles.h)
 *
 * Multiplying the current wind with the age would move everything that is already flying with every gust. The history
 * stores the distance the wind has covered since the start -> the difference of two times is the way in between,
 * a change of the wind only changes the movement from now on.
 *
 * The time before the oldest sample counts as calm, the way of older effects only contains the part that is still known.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_WIND_HISTORY_H
#define COMS_PHYSICS_WIND_HISTORY_H

#include "../stdlib/Stdlib.h"
#include <math.h>

// Time between two samples [s] + their amount, longer than the life time of (almost) all particles
#define WIND_HISTORY_INTERVAL 0.1
#define WIND_HISTORY_SAMPLES 320

struct WindSample {
    // Covered distance (x, z) [world units]
    f64 distance[2];

    // [world units/s]
    f32 velocity[2];
};

struct WindHistory {
    bool is_valid;

    // Time of the current wind [s] + number of the last sample, sample k belongs to the time k * WIND_HISTORY_INTERVAL
    f64 time;
    int64 last;

    WindSample now;

    // Fastest wind of the history [world units/s]
    f32 speed_max;

    // Ring buffer, index = k % WIND_HISTORY_SAMPLES
    WindSample samples[WIND_HISTORY_SAMPLES];
};

/**
 * Adds the wind of the current frame
 *
 * @param WindHistory*  history History
 * @param f64           time    Time [s]
 * @param f32           x       Wind [world units/s]
 * @param f32           z       Wind [world units/s]
 *
 * @return void
 */
inline
void wind_history_update(WindHistory* const history, f64 time, f32 x, f32 z) NO_EXCEPT
{
    const int64 last = (int64) floor(time / WIND_HISTORY_INTERVAL);

    // First frame or a long break: the wind was always the same
    if (!history->is_valid || time < history->time || last - history->last >= WIND_HISTORY_SAMPLES) {
        history->is_valid = true;
        history->now = {};
        history->time = time;
        history->last = last - WIND_HISTORY_SAMPLES;

        const f64 past = time - (f64) (history->last + 1) * WIND_HISTORY_INTERVAL;
        history->now.distance[0] = -x * past;
        history->now.distance[1] = -z * past;
        history->time -= past;
    }

    const f64 distance[2] = { history->now.distance[0], history->now.distance[1] };
    for (int64 k = history->last + 1; k <= last; ++k) {
        const f64 step = (f64) k * WIND_HISTORY_INTERVAL - history->time;
        WindSample* const sample = &history->samples[k % WIND_HISTORY_SAMPLES];
        sample->distance[0] = distance[0] + x * step;
        sample->distance[1] = distance[1] + z * step;
        sample->velocity[0] = x;
        sample->velocity[1] = z;
    }

    history->now.distance[0] = distance[0] + x * (time - history->time);
    history->now.distance[1] = distance[1] + z * (time - history->time);
    history->now.velocity[0] = x;
    history->now.velocity[1] = z;
    history->time = time;
    history->last = last;

    f32 speed2 = x * x + z * z;
    for (int32 i = 0; i < WIND_HISTORY_SAMPLES; ++i) {
        const f32* const v = history->samples[i].velocity;
        speed2 = oms_max(speed2, v[0] * v[0] + v[1] * v[1]);
    }
    history->speed_max = sqrtf(speed2);
}

/**
 * Wind at a time, interpolated between the samples
 *
 * The velocity is up to one interval late: it only depends on samples that existed at this time already, the result
 * for a time in the past never changes. The next sample would move everything that depends on it.
 *
 * @param const WindHistory*    history History (at least one update)
 * @param f64                   time    Time [s], limited to the time of the history
 *
 * @return WindSample
 */
inline
WindSample wind_history_at(const WindHistory* const history, f64 time) NO_EXCEPT
{
    const int64 first = history->last - WIND_HISTORY_SAMPLES + 1;
    const f64 position = oms_max(oms_min(time, history->time) / WIND_HISTORY_INTERVAL, (f64) first);
    const int64 k = oms_min((int64) position, history->last);

    // The current wind follows on the last sample
    const WindSample* const a = &history->samples[k % WIND_HISTORY_SAMPLES];
    const WindSample* const previous = k > first ? &history->samples[(k - 1) % WIND_HISTORY_SAMPLES] : a;
    const WindSample* const b = k < history->last ? &history->samples[(k + 1) % WIND_HISTORY_SAMPLES] : &history->now;
    const f64 length = k < history->last ? 1.0 : history->time / WIND_HISTORY_INTERVAL - (f64) k;
    const f64 t = length > 0.0 ? oms_clamp((position - (f64) k) / length, 0.0, 1.0) : 0.0;

    WindSample result;
    for (int32 i = 0; i < 2; ++i) {
        result.distance[i] = a->distance[i] + (b->distance[i] - a->distance[i]) * t;
        result.velocity[i] = previous->velocity[i] + (a->velocity[i] - previous->velocity[i]) * (f32) (position - (f64) k);
    }

    return result;
}

#endif
