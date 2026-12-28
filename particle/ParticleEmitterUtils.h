/**
 * Values of an emitter that only depend on its settings: size of the area, rate, life time, wind
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_UTILS_H
#define COMS_PARTICLE_EMITTER_UTILS_H

#include "../stdlib/Stdlib.h"
#include "../physics/WindHistory.h"
#include "EmitterFade.h"
#include "ParticleArea.h"
#include "ParticleConfig.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterState.h"
#include "ParticleKind.h"

/**
 * Horizontal distance from the emitter to the border/corners of the area
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32 [world units]
 */
inline
f32 particle_area_radius(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->area == PARTICLE_AREA_BOX
        ? 0.5f * sqrtf(state->width * state->width + state->depth * state->depth)
        : state->spread;
}

/**
 * Time between two bursts of an emitter, all particles of a burst start together
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32 [s], 0 = the particles start one after another
 */
inline
f32 particle_burst_interval(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (particle_kind_is_step(state->kind)) {
        return oms_max(state->burst, PARTICLE_EMITTER_STEP_MIN);
    }

    if ((PARTICLE_BURST_BITS >> state->kind) & 1U) {
        return oms_max(state->burst, PARTICLE_EMITTER_BURST_MIN);
    }

    return state->kind == PARTICLE_SPARKS ? state->burst : 0.0f;
}

/**
 * Number of particles that belong together, the settings only count the groups
 *
 * @param int32 kind ParticleKind
 *
 * @return int32
 */
inline
int32 particle_group_size(int32 kind) NO_EXCEPT
{
    switch (kind) {
        case PARTICLE_DRIPS: return PARTICLE_EMITTER_DRIP_PARTS;
        case PARTICLE_LAVA_POPS: return PARTICLE_EMITTER_LAVA_PARTS;
        case PARTICLE_LIGHTNING: return PARTICLE_EMITTER_BOLT_PARTS + PARTICLE_EMITTER_BRANCH_PARTS;
        default: return 1;
    }
}

/**
 * Time until something that is thrown reaches the ground
 *
 * @param f32 speed     Upwards speed at the start [world units/s]
 * @param f32 height    Height of the start above the ground [world units]
 * @param f32 gravity   > 0 [world units/s^2]
 *
 * @return f32 [s]
 */
FORCE_INLINE
f32 particle_flight_time(f32 speed, f32 height, f32 gravity) NO_EXCEPT
{
    return (speed + sqrtf(speed * speed + 2.0f * gravity * height)) / gravity;
}

/**
 * Radius of the plane of a portal or of the runes, it fits into the limit box
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32 [world units]
 */
inline
f32 particle_plane_radius(const ParticleEmitterState* const state) NO_EXCEPT
{
    f32 radius = state->area == PARTICLE_AREA_BOX ? 0.5f * oms_min(state->width, state->depth) : state->spread;
    if (state->limit_width > 0.0f) {
        radius = oms_min(radius, 0.5f * state->limit_width);
    }

    // The portal stands upright
    const f32 limit = state->kind == PARTICLE_PORTAL ? state->limit_height : state->limit_depth;

    return limit > 0.0f ? oms_min(radius, 0.5f * limit) : radius;
}

/**
 * Height of the lowest point of a portal, the runes or the surface of a splash, it fits into the limit box
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32 [world units]
 */
inline
f32 particle_plane_height(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->limit_height <= 0.0f) {
        return state->area_height;
    }

    const f32 space = state->kind == PARTICLE_PORTAL
        ? state->limit_height - 2.0f * particle_plane_radius(state)
        : 0.5f * state->limit_height;

    return oms_clamp(state->area_height, 0.0f, oms_max(space, 0.0f));
}

/**
 * Size of the area in which the particles start, the fall of rain, snow + hail is part of the area
 *
 * @param const ParticleEmitterState*   state   Settings
 * @param f32*                          size    Output: width, height, depth [world units]
 *
 * @return void
 */
inline
void particle_area_size(const ParticleEmitterState* const __restrict state, f32 size[3]) NO_EXCEPT
{
    const bool is_box = state->area == PARTICLE_AREA_BOX;
    size[0] = is_box ? state->width : state->spread * 2.0f;
    size[1] = ((PARTICLE_VOLUME_BITS | PARTICLE_FALLING_BITS | PARTICLE_BIT(PARTICLE_DRIPS)) >> state->kind) & 1U
        ? state->height
        : state->area_height;
    size[2] = is_box ? state->depth : state->spread * 2.0f;
}

/**
 * Box in which the particles live
 *
 * @param const ParticleEmitterState*   state   Settings
 * @param f32*                          size    Output: width, height, depth [world units], sides without a limit = size of the area
 *
 * @return bool false = no limit
 */
inline
bool particle_limit_size(const ParticleEmitterState* const __restrict state, f32 size[3]) NO_EXCEPT
{
    particle_area_size(state, size);
    size[0] = state->limit_width > 0.0f ? state->limit_width : size[0];
    size[1] = state->limit_height > 0.0f ? state->limit_height : size[1];
    size[2] = state->limit_depth > 0.0f ? state->limit_depth : size[2];

    return state->limit_width > 0.0f || state->limit_height > 0.0f || state->limit_depth > 0.0f;
}

/**
 * Particles per second of the whole emitter without the limits
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32
 */
inline
f32 particle_rate(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (!(state->flags & PARTICLE_EMITTER_FLAG_PER_AREA) || ((PARTICLE_SPELL_BITS >> state->kind) & 1U)) {
        return state->rate;
    }

    const f32 area = state->area == PARTICLE_AREA_BOX
        ? state->width * state->depth
        : OMS_PI_F32 * state->spread * state->spread;

    return state->rate * oms_max(area, 1.0f);
}

/**
 * The amount depends on the area + the particles should cover it -> missing particles are compensated by their size
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return bool
 */
inline
bool particle_is_cover(const ParticleEmitterState* const state) NO_EXCEPT
{
    return (state->flags & PARTICLE_EMITTER_FLAG_PER_AREA) && ((PARTICLE_COVER_BITS >> state->kind) & 1U);
}

/**
 * Max. particles per second of an emitter that covers its area
 * The distance reduces the particles, how many remain depends on the camera -> uses the worst case (camera in the center),
 * otherwise the particles would change with every movement of the camera
 *
 * @param const ParticleEmitterState*   state       Settings
 * @param f32                           scale       Scale of the emitter
 * @param f32                           life_max    Max. life time of a particle [s]
 *
 * @return f32
 */
inline
f32 particle_cover_rate_max(const ParticleEmitterState* const state, f32 scale, f32 life_max) NO_EXCEPT
{
    const f32 rate = particle_rate(state);
    const f32 area = oms_max(rate / state->rate, 1.0f) * scale * scale;

    // All particles up to the lod distance, afterwards 1 / distance^2 until only the min. part remains
    const f32 near_area = OMS_PI_F32 * PARTICLE_EMITTER_LOD_DISTANCE * PARTICLE_EMITTER_LOD_DISTANCE;
    const f32 full_area = near_area * (1.0f - logf(PARTICLE_EMITTER_LOD_MIN));
    const f32 far_area = oms_max(area - near_area / PARTICLE_EMITTER_LOD_MIN, 0.0f);
    const f32 kept_area = oms_min(area, full_area + PARTICLE_EMITTER_LOD_MIN * far_area);

    // Reserve for the particles that are fading out because of the distance
    return 0.8f * (f32) PARTICLE_EMITTER_PARTICLES_MAX / life_max * area / kept_area;
}

/**
 * Visibility of an emitter at the end of its range
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const f32*                camera  Camera position, only used without a focus position
 *
 * @return f32 0.0 (out of range) - 1.0
 */
inline
f32 particle_emitter_fade(const ParticleEmitter* const __restrict emitter, const f32 camera[3]) NO_EXCEPT
{
    if (emitter->state.range <= 0.0f) {
        return 1.0f;
    }

    return emitter_fade(
        emitter->position,
        emitter->focus ? emitter->focus : camera,
        particle_area_radius(&emitter->state) * emitter->scale,
        emitter->state.range
    );
}

/**
 * Upwards speed with which hail leaves the ground
 *
 * @param f32 speed Speed of the fall [world units/s]
 *
 * @return f32 [world units/s]
 */
FORCE_INLINE
f32 particle_bounce_speed(f32 speed) NO_EXCEPT
{
    return oms_min(speed * PARTICLE_EMITTER_BOUNCE, PARTICLE_EMITTER_BOUNCE_MAX);
}

/**
 * Longest life time of the particles of an emitter
 *
 * @param const ParticleEmitterState* state Settings
 *
 * @return f32 [s]
 */
inline
f32 particle_life_max(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (!particle_kind_is_falling(state->kind)) {
        const f32 life = state->life * (1.0f + 0.5f * state->variation);
        const f32 gravity = oms_max(state->gravity, PARTICLE_EMITTER_GRAVITY_MIN);
        if (state->kind == PARTICLE_DRIPS) {
            return life + sqrtf(2.0f * state->height / gravity) + PARTICLE_EMITTER_DRIP_SPLASH;
        }
        if (state->kind == PARTICLE_LAVA_POPS) {
            return life + particle_flight_time(
                state->speed * (1.0f + 0.5f * state->variation),
                state->area_height,
                gravity
            );
        }

        return life;
    }

    const f32 fall = state->height / (state->speed * (1.0f - 0.5f * state->variation));
    if (state->kind == PARTICLE_LEAVES) {
        return fall + state->life;
    }

    return state->kind == PARTICLE_HAIL
        ? fall + 2.0f * PARTICLE_EMITTER_BOUNCE_MAX / PARTICLE_EMITTER_BOUNCE_GRAVITY
        : fall;
}

/**
 * Own wind of an emitter, it replaces the wind of the weather
 *
 * @param const ParticleEmitterState*   state   Settings
 * @param f32*                          wind    Output: x, z [world units/s]
 *
 * @return void
 */
inline
void particle_wind_own(const ParticleEmitterState* const __restrict state, f32 wind[2]) NO_EXCEPT
{
    // The sand moves only because of the wind -> its speed is the wind
    const f32 speed = state->kind == PARTICLE_SANDSTORM ? state->speed : state->wind;

    SINCOSF(state->wind_direction * (OMS_PI_F32 / 180.0f), wind[0], wind[1]);
    wind[0] *= speed;
    wind[1] *= speed;
}

/**
 * Fastest wind that moved the living particles of an emitter
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const WindHistory*        weather Wind of the weather, NULL = calm
 *
 * @return f32 [world units/s] without the scale of the emitter
 */
inline
f32 particle_wind_max(const ParticleEmitter* const emitter, const WindHistory* const weather) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    if (!((PARTICLE_WIND_BITS >> state->kind) & 1U)) {
        return 0.0f;
    }

    if (state->flags & PARTICLE_EMITTER_FLAG_WEATHER_WIND) {
        // There is no weather in a liquid, only the own wind (= current) moves the particles
        if (emitter->is_in_liquid && state->kind == PARTICLE_BUBBLES) {
            return 0.0f;
        }

        return weather ? weather->speed_max * state->wind_influence / emitter->scale : 0.0f;
    }

    return state->kind == PARTICLE_SANDSTORM ? state->speed : state->wind;
}

#endif
