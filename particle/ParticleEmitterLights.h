/**
 * Lights of a particle emitter: light of the flames + lights that move with the particles
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_LIGHTS_H
#define COMS_PARTICLE_EMITTER_LIGHTS_H

#include "../stdlib/Stdlib.h"
#include "../color/ColorSpace.h"
#include "../light/EmitterLight.h"
#include "../math/matrix/Quaternion.h"
#include "../physics/WindHistory.h"
#include "spell/ParticleSpellCreate.h"
#include "Particle.h"
#include "ParticleConfig.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterParticles.h"
#include "ParticleEmitterState.h"
#include "ParticleEmitterUtils.h"
#include "ParticleFlag.h"
#include "ParticleKind.h"

/**
 * Lights of fire + smoke
 *
 * The flames are a closed surface: one light for a small area, up to PARTICLE_EMITTER_FLAME_LIGHTS_MAX soft lights for a large one.
 * The lights move like flames + lean with the wind.
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const f32*                camera  Camera position, the light fades out with the particles
 * @param f64                       time    Time [s]
 * @param const WindHistory*        weather Wind of the weather at the same time, NULL = calm
 * @param EmitterLight*             lights  Output
 *
 * @return int32 Number of lights
 */
inline
int32 particle_emitter_flame_lights(
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3], f64 time,
    const WindHistory* const __restrict weather,
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX]
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    const f32 scale = emitter->scale;

    const f32 fade = particle_emitter_fade(emitter, camera);
    if (fade <= 0.0f) {
        return 0;
    }

    // Average height of the flames
    f32 size[3];
    particle_area_size(state, size);
    f32 height = size[1] * 0.5f + state->speed * state->life * 0.35f;
    if (state->limit_height > 0.0f) {
        height = oms_min(height, state->limit_height * 0.5f);
    }
    height = oms_max(height * scale, PARTICLE_EMITTER_LIGHT_HEIGHT);

    // Average way of the flames with the wind, they start upright + bend at the top
    f32 wind[2] = {};
    if (!(state->flags & PARTICLE_EMITTER_FLAG_WEATHER_WIND)) {
        particle_wind_own(state, wind);
        wind[0] *= scale;
        wind[1] *= scale;
    } else if (weather && weather->is_valid) {
        wind[0] = weather->now.velocity[0] * state->wind_influence;
        wind[1] = weather->now.velocity[1] * state->wind_influence;
    }
    wind[0] *= state->life * 0.25f;
    wind[1] *= state->life * 0.25f;

    // The longer side is split first
    const f32 width = size[0] * scale;
    const f32 depth = size[2] * scale;
    int32 cells_x = 1;
    int32 cells_z = 1;
    while (cells_x * cells_z * 2 <= PARTICLE_EMITTER_FLAME_LIGHTS_MAX
        && oms_max(width / (f32) cells_x, depth / (f32) cells_z) > PARTICLE_EMITTER_LIGHT_AREA
    ) {
        if (width / (f32) cells_x >= depth / (f32) cells_z) {
            cells_x *= 2;
        } else {
            cells_z *= 2;
        }
    }

    const f32 cell_x = width / (f32) cells_x;
    const f32 cell_z = depth / (f32) cells_z;
    const f32 radius = (cell_x + cell_z) * 0.25f;
    const f32 range = PARTICLE_EMITTER_LIGHT_RANGE * sqrtf(state->light_brightness);
    const bool is_flame = (PARTICLE_FLAME_BITS >> state->kind) & 1U;

    f32 color_start[4];
    f32 color_end[4];
    srgb_color_to_linear(state->color_start, color_start);
    srgb_color_to_linear(state->color_end, color_end);

    const quaternion rotation = {
        emitter->rotation[0],
        emitter->rotation[1],
        emitter->rotation[2],
        emitter->rotation[3]
    };
    const int32 count = cells_x * cells_z;
    for (int32 i = 0; i < count; ++i) {
        const v3_f32 offset = quat_rotate_vec3(rotation, {
            ((f32) (i % cells_x) + 0.5f) * cell_x - 0.5f * width,
            height,
            ((f32) (i / cells_x) + 0.5f) * cell_z - 0.5f * depth
        });

        // Large flames move more, every part of a large fire moves on its own
        f32 movement[3] = {};
        f32 intensity = state->light_brightness * fade;
        if (is_flame) {
            intensity *= light_flame(
                time + (f64) (emitter->seed & 1023) + (f64) i * 7.7,
                range * LIGHT_FLAME_MOVEMENT + radius * 0.15f, movement
            );
        }

        // Same brightness at the border of the area as a small light
        EmitterLight* const light = &lights[i];
        light->position[0] = emitter->position[0] + offset.x + movement[0] + wind[0];
        light->position[1] = oms_max(
            emitter->position[1] + offset.y + movement[1], emitter->position[1] + PARTICLE_EMITTER_LIGHT_HEIGHT * 0.5f
        );
        light->position[2] = emitter->position[2] + offset.z + movement[2] + wind[1];
        for (int32 j = 0; j < 3; ++j) {
            light->color[j] = 0.5f * (color_start[j] + color_end[j]) * intensity * (1.0f + radius * radius);
        }
        light->range = range + radius;
        light->softness = radius * radius;
    }

    return count;
}

// Do the settings allow lights
FORCE_INLINE
bool particle_emitter_has_lights(const ParticleEmitter* const emitter) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;

    return (state->flags & PARTICLE_EMITTER_FLAG_ILLUMINATING)
        && state->light_brightness > 0.0f
        && state->opacity > 0.0f
        && state->brightness > 0.0f;
}

/**
 * Lights of an emitter
 *
 * Fire + smoke: particle_emitter_flame_lights
 * All other kinds: every n-th particle has a light with its position, color + transparency -> the lights fly, blink + fade
 * together with the visible particles
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const f32*                camera  Camera position, the light fades out with the particles
 * @param f64                       time    Time [s]
 * @param const WindHistory*        weather Wind of the weather at the same time, NULL = calm
 * @param EmitterLight*             lights  Output
 *
 * @return int32 Number of lights, 0 = the particles don't illuminate
 */
inline
int32 particle_emitter_lights(
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3], f64 time,
    const WindHistory* const __restrict weather,
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX]
) NO_EXCEPT
{
    if (!particle_emitter_has_lights(emitter)) {
        return 0;
    }

    const ParticleEmitterState* const state = &emitter->state;
    if ((PARTICLE_SPELL_BITS >> state->kind) & 1U) {
        return particle_spell_lights(emitter, camera, time, lights);
    }

    if ((PARTICLE_COVER_BITS >> state->kind) & 1U) {
        return particle_emitter_flame_lights(emitter, camera, time, weather, lights);
    }

    // Particles that live at the same time, same limit as in particle_emitter_particles
    const f32 life_max = particle_life_max(state);
    const int32 parts = particle_group_size(state->kind);
    const f32 rate = oms_min(particle_rate(state) * (f32) parts, (f32) PARTICLE_EMITTER_PARTICLES_MAX / life_max);
    f32 alive = particle_kind_is_endless(state->kind) ? particle_rate(state) : rate * life_max;
    const f32 burst = particle_burst_interval(state);
    if (burst > 0.0f) {
        alive = rate * burst * (floorf(life_max / burst) + 1.0f);
    }

    // The selection only depends on the settings, otherwise the lights would jump from particle to particle
    // The first particle of a group is the glowing one
    const int32 stride = oms_max(
        (int32) ceilf(alive / (f32) (parts * PARTICLE_EMITTER_LIGHT_PARTICLES)) * parts,
        state->kind == PARTICLE_PORTAL || state->kind == PARTICLE_RUNES ? 2 : 1
    );

    Particle particles[PARTICLE_EMITTER_LIGHTS_MAX];
    int32 count = particle_emitter_particles(
        emitter, camera, time, particles, PARTICLE_EMITTER_LIGHTS_MAX, NULL, weather, stride
    );

    // Smoke + pieces of a glowing kind are lit themselves
    if (state->flags & PARTICLE_EMITTER_FLAG_GLOW) {
        int32 kept = 0;
        for (int32 i = 0; i < count; ++i) {
            if (!((uint32) particles[i].params[1] & PARTICLE_FLAG_LIT)) {
                particles[kept++] = particles[i];
            }
        }
        count = kept;
    }

    // The particles of a small area are close together -> they share the brightness, in a large area every light has all of it
    const f32 radius = particle_area_radius(state) * emitter->scale;
    const f32 others = oms_max(alive / (f32) stride - 1.0f, 0.0f);
    const f32 brightness = state->light_brightness / (1.0f + others / (1.0f + radius * radius));
    const f32 range = PARTICLE_EMITTER_LIGHT_RANGE * sqrtf(brightness);

    for (int32 i = 0; i < count; ++i) {
        const Particle* const particle = &particles[i];
        EmitterLight* const light = &lights[i];

        const f32 intensity = brightness * particle->color[3] / (state->opacity * state->brightness);
        for (int32 j = 0; j < 3; ++j) {
            light->position[j] = particle->position[j];
            light->color[j] = particle->color[j] * intensity;
        }
        light->range = range;
        light->softness = 0.0f;
    }

    return count;
}

#endif
