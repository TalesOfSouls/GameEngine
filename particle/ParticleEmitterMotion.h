/**
 * Random numbers, ways + planes that are used by several kinds of particles
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_MOTION_H
#define COMS_PARTICLE_EMITTER_MOTION_H

#include "../stdlib/Stdlib.h"
#include "../color/ColorSpace.h"
#include "../math/matrix/Quaternion.h"
#include "../utils/RandomUtils.h"
#include "Particle.h"
#include "ParticleArea.h"
#include "ParticleConfig.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterState.h"
#include "ParticleEmitterUtils.h"
#include "ParticleFlag.h"
#include "ParticleKind.h"
#include "ParticleSprite.h"
#include "ParticleVariantTypes.h"

/**
 * Random number of a particle
 *
 * @param uint32 hash   Seed of the particle
 * @param uint32 index  Number of the random value
 *
 * @return f32 0.0 - 1.0
 */
FORCE_INLINE
f32 particle_random(uint32 hash, uint32 index) NO_EXCEPT
{
    return rand_hash_percent(rand_hash(hash ^ (index * 0x9E3779B9U)));
}

/**
 * Random direction around the up axis
 *
 * @param uint32    hash        Seed of the particle
 * @param f32       cos_angle   Cosine of the max. angle to the up axis
 *
 * @return v3_f32 Normalized
 */
inline
v3_f32 particle_random_direction(uint32 hash, f32 cos_angle) NO_EXCEPT
{
    const f32 cos_t = 1.0f - particle_random(hash, 17) * (1.0f - cos_angle);
    const f32 sin_t = sqrtf(oms_max(1.0f - cos_t * cos_t, 0.0f));
    f32 sin_dir;
    f32 cos_dir;
    SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);

    return { sin_t * cos_dir, cos_t, sin_t * sin_dir };
}

/**
 * Sine of an endless movement, the time is too large for the precision of a f32
 *
 * @param f64 time      Time [s]
 * @param f32 frequency [1/s]
 * @param f32 offset    0.0 - 1.0
 *
 * @return f32 -1.0 - 1.0
 */
FORCE_INLINE
f32 particle_wave(f64 time, f32 frequency, f32 offset) NO_EXCEPT
{
    const f64 rounds = time * (f64) frequency;

    return sinf(((f32) (rounds - floor(rounds)) + offset) * OMS_TWO_PI_F32);
}

/**
 * Position of an animal of a flock or swarm
 *
 * @param const ParticleEmitterState*   state   Settings
 * @param uint32                        seed    Seed of the emitter, a flock stays together
 * @param uint32                        hash    Seed of the animal
 * @param f32                           height  Height of the area [world units]
 * @param f64                           time    Time [s]
 *
 * @return v3_f32 Relative to the emitter
 */
inline
v3_f32 particle_animal_position(
    const ParticleEmitterState* const state,
    uint32 seed,
    uint32 hash,
    f32 height,
    f64 time
) NO_EXCEPT
{
    const bool is_box = state->area == PARTICLE_AREA_BOX;
    f32 radius_x = is_box ? 0.5f * state->width : state->spread;
    f32 radius_z = is_box ? 0.5f * state->depth : state->spread;

    // They fly smaller circles instead of leaving the limit box, some of them are a bit outside of the radius
    radius_x = state->limit_width > 0.0f ? oms_min(radius_x, 0.4f * state->limit_width) : radius_x;
    radius_z = state->limit_depth > 0.0f ? oms_min(radius_z, 0.4f * state->limit_depth) : radius_z;
    const f32 radius = oms_max(0.5f * (radius_x + radius_z), 0.1f);
    const f32 speed = state->speed * (1.0f + 0.2f * (particle_random(hash, 1) - 0.5f) * state->variation);

    if (state->kind == PARTICLE_FLOCK) {
        // All of them have the same speed around the center, their places in the flock move slowly
        const f64 rounds = time * (f64) (state->speed / (radius * OMS_TWO_PI_F32));
        const f32 place = 0.3f * (particle_random(hash, 6) - 0.5f)
            + 0.02f * particle_wave(time, 0.11f, particle_random(hash, 8));
        f32 sin_a;
        f32 cos_a;
        SINCOSF(((f32) (rounds - floor(rounds)) + particle_random(seed, 1) + place) * OMS_TWO_PI_F32, sin_a, cos_a);

        const f32 distance = 0.75f + 0.4f * particle_random(hash, 7)
            + 0.08f * particle_wave(time, 0.09f, particle_random(hash, 9));
        v3_f32 position = {
            radius_x * distance * cos_a,
            height * (0.72f + 0.2f * particle_random(hash, 5) + 0.05f * particle_wave(
                time,
                0.13f,
                particle_random(hash, 10)
            )),
            radius_z * distance * sin_a
        };

        // Bats change their direction all the time
        if (state->flock == PARTICLE_FLOCK_BATS) {
            position.x += 0.12f * radius * particle_wave(time, 0.61f, particle_random(hash, 11));
            position.y += 0.06f * height * particle_wave(time, 0.83f, particle_random(hash, 12));
            position.z += 0.12f * radius * particle_wave(time, 0.71f, particle_random(hash, 13));
        }

        return position;
    }

    // Swarm: fast loops through the center
    const f32 frequency = speed / (radius * OMS_TWO_PI_F32) * (0.7f + 0.6f * particle_random(hash, 2));

    return {
        radius_x * (0.6f * particle_wave(time, frequency, particle_random(hash, 6)) + 0.35f * particle_wave(
            time,
            2.3f * frequency,
            particle_random(hash, 7)
        )),
        height * (0.6f + 0.22f * particle_wave(
            time,
            0.8f * frequency,
            particle_random(hash, 8)
        ) + 0.12f * particle_wave(time, 2.7f * frequency, particle_random(hash, 9))),
        radius_z * (0.6f * particle_wave(
            time,
            0.9f * frequency,
            particle_random(hash, 10)
        ) + 0.35f * particle_wave(time, 1.9f * frequency, particle_random(hash, 11)))
    };
}

/**
 * Corner of a lightning bolt
 *
 * @param uint32 hash   Seed of the shape
 * @param int32  index  Corner
 * @param int32  count  Number of parts, the first + last corner aren't moved
 * @param v3_f32 from   Start of the bolt
 * @param v3_f32 to     End of the bolt
 * @param f32    offset Max. sideways movement [world units]
 *
 * @return v3_f32
 */
inline
v3_f32 particle_bolt_corner(uint32 hash, int32 index, int32 count, v3_f32 from, v3_f32 to, f32 offset) NO_EXCEPT
{
    const f32 t = (f32) index / (f32) count;
    const bool is_end = index == 0 || index == count;
    const f32 x = is_end ? 0.0f : (particle_random(hash, 32 + (uint32) index) - 0.5f) * 2.0f * offset;
    const f32 z = is_end ? 0.0f : (particle_random(hash, 64 + (uint32) index) - 0.5f) * 2.0f * offset;

    return {
        from.x + (to.x - from.x) * t + x,
        from.y + (to.y - from.y) * t,
        from.z + (to.z - from.z) * t + z
    };
}

/**
 * Sets the plane of a particle (PARTICLE_FLAG_PLANE)
 *
 * @param Particle* particle    Particle, params y isn't changed
 * @param v3_f32    normal      Normalized
 * @param f32       rotation    [rad]
 *
 * @return void
 */
inline
void particle_plane_set(Particle* const particle, v3_f32 normal, f32 rotation) NO_EXCEPT
{
    // Both sides are visible, the y of the normal isn't stored
    const f32 side = normal.y < 0.0f ? -1.0f : 1.0f;
    particle->params[0] = rotation;
    particle->params[2] = normal.x * side;
    particle->params[3] = normal.z * side;
}

/**
 * Creates the disc of a portal or the runes, it exists all the time
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param f32                       fade    Visibility of the emitter
 * @param f64                       time    Time [s]
 * @param Particle*                 out     Output
 *
 * @return void
 */
inline
void particle_emitter_plane(
    const ParticleEmitter* const __restrict emitter,
    f32 fade,
    f64 time,
    Particle* const __restrict out
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    const bool is_portal = state->kind == PARTICLE_PORTAL;
    const f32 radius = particle_plane_radius(state);

    const v3_f32 center = {
        0.0f,
        particle_plane_height(state) + (is_portal ? radius : PARTICLE_EMITTER_PLANE_HEIGHT),
        0.0f
    };
    const quaternion rotation = {
        emitter->rotation[0],
        emitter->rotation[1],
        emitter->rotation[2],
        emitter->rotation[3]
    };
    const v3_f32 position = quat_rotate_vec3(rotation, center);
    out->position[0] = emitter->position[0] + position.x * emitter->scale;
    out->position[1] = emitter->position[1] + position.y * emitter->scale;
    out->position[2] = emitter->position[2] + position.z * emitter->scale;
    out->position[3] = radius * emitter->scale;

    f32 color_start[4];
    f32 color_end[4];
    srgb_color_to_linear(state->color_start, color_start);
    srgb_color_to_linear(state->color_end, color_end);
    const f32 pulse = 0.8f + 0.2f * particle_wave(time, state->blink, 0.0f);
    for (int32 i = 0; i < 3; ++i) {
        out->color[i] = 0.5f * (color_start[i] + color_end[i]) * state->brightness;
    }
    out->color[3] = state->opacity * fade * pulse;

    const f64 rounds = time * (f64) state->turns;
    particle_plane_set(
        out,
        quat_rotate_vec3(rotation, is_portal ? v3_f32 { 0.0f, 0.0f, 1.0f } : v3_f32 { 0.0f, 1.0f, 0.0f }),
        (f32) (rounds - floor(rounds)) * OMS_TWO_PI_F32
    );
    out->params[1] = (f32) (
        ((state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? (uint32) PARTICLE_FLAG_ADDITIVE : (uint32) PARTICLE_FLAG_LIT)
            | particle_sprite_flags(PARTICLE_FLAG_PLANE, is_portal ? PARTICLE_SPRITE_SWIRL : PARTICLE_SPRITE_RUNES)
    );
}

#endif
