/**
 * Calculates the particles of an emitter
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_PARTICLES_H
#define COMS_PARTICLE_EMITTER_PARTICLES_H

#include "../stdlib/Stdlib.h"
#include "../camera/ViewCone.h"
#include "../color/ColorSpace.h"
#include "../math/matrix/Quaternion.h"
#include "../physics/WindHistory.h"
#include "../utils/RandomUtils.h"
#include "spell/ParticleSpellCreate.h"
#include "Particle.h"
#include "ParticleArea.h"
#include "ParticleConfig.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterMotion.h"
#include "ParticleEmitterState.h"
#include "ParticleEmitterUtils.h"
#include "ParticleFlag.h"
#include "ParticleKind.h"
#include "ParticleSprite.h"
#include "ParticleVariantTypes.h"

/**
 * Calculates the particles of an emitter
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 * @param Particle*                 out     Output
 * @param int32                     max     Max. particles, the oldest particles are skipped
 * @param const ViewCone*           cone    Optional, fire + smoke with an amount per area skip the particles outside of the view
 * @param const WindHistory*        weather Wind of the weather at the same time, NULL = calm
 * @param int32                     stride  Only every n-th particle, always the same ones
 * @param f32                       density Factor of the number of particles (1.0 = amount of the emitter), skills are always complete
 *
 * @return int32 Number of particles
 */
inline
int32 particle_emitter_particles(
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3], f64 time,
    Particle* const __restrict out, int32 max,
    const ViewCone* const __restrict cone = NULL,
    const WindHistory* const __restrict weather = NULL,
    int32 stride = 1,
    f32 density = 1.0f
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    if ((PARTICLE_SPELL_BITS >> state->kind) & 1U) {
        return particle_spell_particles(emitter, camera, time, out, max);
    }

    const f32 scale = emitter->scale;

    const f32 camera_x = emitter->position[0] - camera[0];
    const f32 camera_y = emitter->position[1] - camera[1];
    const f32 camera_z = emitter->position[2] - camera[2];
    const f32 fade = particle_emitter_fade(emitter, camera);
    if (fade <= 0.0f) {
        return 0;
    }

    // Only the wind history needs the real time
    const f64 time_start = emitter->is_once ? emitter->start : 0.0;
    time -= time_start;

    f32 color_start[4];
    f32 color_end[4];
    srgb_color_to_linear(state->color_start, color_start);
    srgb_color_to_linear(state->color_end, color_end);

    // Current wind, the way of the particles is multiplied with the scale -> the weather is divided by it
    const bool has_wind = (PARTICLE_WIND_BITS >> state->kind) & 1U;
    const bool is_bubbles = state->kind == PARTICLE_BUBBLES;
    const bool is_weather = has_wind
        && (state->flags & PARTICLE_EMITTER_FLAG_WEATHER_WIND)
        && weather
        && weather->is_valid
        && !(is_bubbles && emitter->is_in_liquid);
    const f32 weather_factor = state->wind_influence / scale;
    const f32 wind_max = particle_wind_max(emitter, weather);
    f32 wind[2] = {};
    if (is_weather) {
        wind[0] = weather->now.velocity[0] * weather_factor;
        wind[1] = weather->now.velocity[1] * weather_factor;
    } else if (has_wind && !(state->flags & PARTICLE_EMITTER_FLAG_WEATHER_WIND)) {
        particle_wind_own(state, wind);
    }

    f32 area_size[3];
    particle_area_size(state, area_size);

    const bool is_rising = (PARTICLE_RISING_BITS >> state->kind) & 1U;
    const bool is_limited = state->limit_width > 0.0f
        || state->limit_depth > 0.0f
        || (state->limit_height > 0.0f && !is_rising);

    // Rising particles are fitted into the height: size + way, everything else fades out at the border
    const f32 rise_limit = is_rising && state->limit_height > 0.0f ? state->limit_height : 0.0f;
    if (rise_limit > 0.0f) {
        area_size[1] = oms_min(area_size[1], 0.5f * rise_limit);
    }

    const bool is_falling = particle_kind_is_falling(state->kind);
    const bool is_step = particle_kind_is_step(state->kind);
    const f32 cos_angle = cosf(state->angle * (OMS_PI_F32 / 180.0f));
    const quaternion rotation = {
        emitter->rotation[0],
        emitter->rotation[1],
        emitter->rotation[2],
        emitter->rotation[3]
    };

    const bool is_upright = quat_rotate_vec3(rotation, { 0.0f, 1.0f, 0.0f }).y > PARTICLE_EMITTER_FOG_UP;

    const f32 life_max = particle_life_max(state);
    const bool is_cover = particle_is_cover(state);

    // Lost part of the height of the particles
    f32 low_amount = 1.0f;
    f32 low_width = 1.0f;
    if (is_cover && state->limit_height > 0.0f) {
        const f32 half_height = oms_max(state->size_start, state->size_end)
            * (state->kind == PARTICLE_GROUND_FIRE ? 1.0f + PARTICLE_EMITTER_FLAME_STRETCH : 1.0f);
        const f32 lost = oms_max(half_height / (0.5f * state->limit_height), 1.0f);
        low_amount = oms_min(lost, PARTICLE_EMITTER_LOW_AMOUNT_MAX);
        low_width = lost / low_amount;
    }

    const int32 parts = particle_group_size(state->kind);
    const bool is_endless = particle_kind_is_endless(state->kind);
    const f32 gravity_min = oms_max(state->gravity, PARTICLE_EMITTER_GRAVITY_MIN);
    const f32 rate_wanted = particle_rate(state) * low_amount * (f32) parts;
    const f32 rate_max = is_cover
        ? particle_cover_rate_max(state, scale, life_max)
        : (f32) PARTICLE_EMITTER_PARTICLES_MAX / life_max;
    const f32 rate_drawn = oms_min(rate_wanted, rate_max) * density;

    // The particles of a cover are larger if some of them are missing, otherwise it would have holes
    // Additional particles keep their size
    const f32 rate_missing = is_cover ? oms_max(oms_max(rate_wanted / rate_max, 1.0f) / density, 1.0f) : 1.0f;

    // Camera relative to the emitter without its rotation + scale
    const v3_f32 camera_local = quat_rotate_vec3(
        { -rotation.x, -rotation.y, -rotation.z, rotation.w },
        { -camera_x / scale, -camera_y / scale, -camera_z / scale }
    );

    // View in the same space, the camera is often inside of a large area -> most of its particles aren't visible
    ViewCone cone_local = {};
    if (cone) {
        cone_local = *cone;
        cone_local.position = camera_local;
        cone_local.direction = quat_rotate_vec3({ -rotation.x, -rotation.y, -rotation.z, rotation.w }, cone->direction);
    }

    // Everything besides the rise that moves the border of a particle away from its start
    const f32 cover_margin = oms_max(state->size_start, state->size_end) * 1.5f
            * PARTICLE_EMITTER_COVER_SIZE_MAX * (1.0f + PARTICLE_EMITTER_FLAME_STRETCH)
        + state->turbulence * 2.0f + PARTICLE_EMITTER_DRIFT + state->area_height;

    // Cells of the area, a circle is cut out of its bounding box
    const bool is_box = state->area == PARTICLE_AREA_BOX;
    int32 cells_x = 1;
    int32 cells_z = 1;
    int32 groups = 1;
    if (is_cover) {
        cells_x = oms_clamp((int32) (area_size[0] * scale / PARTICLE_EMITTER_CELL_SIZE), 1, PARTICLE_EMITTER_CELLS_MAX);
        cells_z = oms_clamp((int32) (area_size[2] * scale / PARTICLE_EMITTER_CELL_SIZE), 1, PARTICLE_EMITTER_CELLS_MAX);
        groups = PARTICLE_EMITTER_CELL_GROUPS;
    }
    const f32 cell_x = area_size[0] / (f32) cells_x;
    const f32 cell_z = area_size[2] / (f32) cells_z;
    const f32 cell_radius = 0.5f * sqrtf(cell_x * cell_x + cell_z * cell_z);
    const f32 lod_distance = PARTICLE_EMITTER_LOD_DISTANCE / scale;

    // Highest possible flame
    const f32 rise_max = state->speed * (1.0f + 0.5f * state->variation)
        * (1.0f + PARTICLE_EMITTER_FLAME_WAVE) * life_max;

    const f64 rate = (f64) rate_drawn
        * (is_cover && !is_box ? 4.0 / (f64) OMS_PI_F32 : 1.0)
        / (f64) (cells_x * cells_z * groups);

    // All particles of a burst interval start at its beginning
    const f64 burst = (f64) particle_burst_interval(state);
    f64 first = time - (f64) life_max;
    f64 last = time;
    if (burst > 0.0) {
        first = floor(first / burst) * burst;
        last = (floor(time / burst) + 1.0) * burst;
    }

    // Numbers of the first (newest) + last particle
    int64 number_first = (int64) floor(last * rate);
    int64 number_last = (int64) ceil(first * rate) - 1;
    if (is_endless) {
        number_first = (int64) ceilf(oms_min(rate_wanted, (f32) PARTICLE_EMITTER_PARTICLES_MAX) * density) - 1;
        number_last = 0;
    } else if (parts > 1) {
        // Always whole groups
        number_first = ((int64) floor(last * rate / (f64) parts) + 1) * parts - 1;
        number_last = ((int64) ceil(first * rate / (f64) parts) - 1) * parts;
    }

    if (emitter->is_once) {
        // Only the particles of the burst that starts at 0
        number_first = oms_min(number_first, (int64) ceil(burst * rate) - 1);
        number_last = oms_max(number_last, (int64) 0);
    }

    int32 count = 0;
    for (int32 cell = 0; cell < cells_x * cells_z; ++cell) {
        const v3_f32 cell_center = {
            ((f32) (cell % cells_x) + 0.5f) * cell_x - 0.5f * area_size[0],
            0.0f,
            ((f32) (cell / cells_x) + 0.5f) * cell_z - 0.5f * area_size[2]
        };

        // Visible groups of the cell
        int32 cell_groups = 1;
        if (is_cover) {
            const v3_f32 middle = { cell_center.x, 0.5f * rise_max, cell_center.z };
            if (cone && !view_cone_sphere_is_visible(
                &cone_local, middle,
                cell_radius + 0.5f * rise_max + wind_max * life_max + cover_margin
            )) {
                continue;
            }

            const f32 x = cell_center.x - camera_local.x;
            const f32 z = cell_center.z - camera_local.z;
            const f32 near_distance = oms_max(sqrtf(x * x + z * z) - cell_radius, 0.001f);
            const f32 keep = oms_clamp(
                lod_distance * lod_distance / (near_distance * near_distance + camera_local.y * camera_local.y),
                PARTICLE_EMITTER_LOD_MIN, 1.0f
            );
            cell_groups = oms_min((int32) ceilf(1.25f * keep * (f32) groups), groups);
        }

        for (int32 group = 0; group < cell_groups; ++group) {
            const uint32 seed = emitter->seed + (uint32) (cell * groups + group) * 0x9E3779B9U;
            for (int64 k = number_first; k >= number_last && count < max; --k) {
                if (k % stride != 0) {
                    continue;
                }

                const uint32 hash = rand_hash(seed ^ rand_hash((uint32) k) ^ rand_hash((uint32) (k >> 32) + 0x68E31DA4U));

                // A random time before the next particle, otherwise a low amount would have a visible rhythm
                f64 start = burst > 0.0
                    ? floor((f64) k / rate / burst) * burst
                    : ((f64) k + (f64) particle_random(hash, 14)) / rate;

                // Position in the group, the whole group has the same random start, place, speed + life time
                const int32 part = (int32) (((k % parts) + parts) % parts);
                uint32 origin = hash;
                if (parts > 1) {
                    const int64 number = (k - part) / parts;
                    origin = rand_hash(seed ^ rand_hash((uint32) number) ^ rand_hash((uint32) (number >> 32) + 0x3C6EF372U));
                    start = ((f64) number + (f64) particle_random(origin, 14)) * (f64) parts / rate;
                }

                // Number within the burst
                const int64 burst_part = burst > 0.0 ? k - (int64) ceil(start * rate - 0.001) : 0;

                // Endless particles are always in the middle of their life
                const f32 age = is_endless ? 0.5f * state->life : (f32) (time - start);
                if (age < 0.0f) {
                    continue;
                }

                // Difference of the speed, life time + size
                f32 speed = state->speed * (1.0f + (particle_random(origin, 1) - 0.5f) * state->variation);
                f32 life = is_falling
                    ? state->height / speed
                    : state->life * (is_endless ? 1.0f : 1.0f + (particle_random(origin, 2) - 0.5f) * state->variation);

                // Time of the fall without the bounce
                const f32 fall = life;
                f32 bounce = 0.0f;
                if (state->kind == PARTICLE_HAIL) {
                    bounce = particle_bounce_speed(speed) * (0.3f + 0.7f * particle_random(hash, 19));
                    life += 2.0f * bounce / PARTICLE_EMITTER_BOUNCE_GRAVITY;
                }

                // The leaves lie on the ground, they don't disappear all after the same time
                f32 rest = 0.0f;
                if (state->kind == PARTICLE_LEAVES) {
                    rest = state->life * (0.5f + 0.5f * particle_random(hash, 19));
                    life += rest;
                }

                // Blobs + drops: time until they hit the ground
                f32 group_flight = 0.0f;
                v3_f32 launch = {};
                const f32 own_life = life;
                if (state->kind == PARTICLE_LAVA_POPS) {
                    launch = particle_random_direction(origin, cos_angle);
                    launch = { launch.x * speed, launch.y * speed, launch.z * speed };
                    group_flight = particle_flight_time(
                        launch.y,
                        area_size[1] * particle_random(origin, 5),
                        gravity_min
                    );
                    life += group_flight;
                } else if (state->kind == PARTICLE_DRIPS) {
                    group_flight = sqrtf(2.0f * state->height / gravity_min);
                    life += group_flight + PARTICLE_EMITTER_DRIP_SPLASH;
                }

                if (age >= life) {
                    continue;
                }

                const f32 t = age / life;

                // Way of the wind since the start, hail doesn't move with the wind anymore after it reached the ground
                // wind_start = wind at the start of the particle, the later wind isn't known when it starts
                const f32 wind_age = oms_min(age, fall);
                f32 blown[2] = { wind[0] * wind_age, wind[1] * wind_age };
                f32 wind_start[2] = { wind[0], wind[1] };
                if (is_weather) {
                    const WindSample from = wind_history_at(weather, time_start + start);
                    const WindSample to = wind_history_at(weather, time_start + start + (f64) wind_age);
                    for (int32 i = 0; i < 2; ++i) {
                        blown[i] = (f32) (to.distance[i] - from.distance[i]) * weather_factor;
                        wind_start[i] = from.velocity[i] * weather_factor;
                    }
                }

                // Start position in the area, rotated with the object
                v3_f32 local = {};
                f32 radius = state->spread * sqrtf(particle_random(origin, 3));
                f32 phi = particle_random(origin, 4) * OMS_TWO_PI_F32;
                if (is_box || is_cover) {
                    local.x = cell_center.x + (particle_random(origin, 3) - 0.5f) * cell_x;
                    local.z = cell_center.z + (particle_random(origin, 4) - 0.5f) * cell_z;
                    radius = 0.0f;

                    if (!is_box && local.x * local.x + local.z * local.z > state->spread * state->spread) {
                        continue;
                    }
                }

                f32 sin_phi = 0.0f;
                f32 cos_phi = 0.0f;
                if (radius > 0.0f) {
                    SINCOSF(phi, sin_phi, cos_phi);
                }

                // The height of rain, snow + hail is their path
                if (!is_falling) {
                    local.y = area_size[1] * particle_random(origin, 5);
                }

                // Slower particles reach the limit at the end of their life
                f32 height = state->height;
                if (rise_limit > 0.0f) {
                    const f32 way = rise_limit - local.y;
                    height = oms_min(height, way);
                    speed = oms_min(
                        speed,
                        way / (life * (state->kind == PARTICLE_GROUND_FIRE ? 1.0f + PARTICLE_EMITTER_FLAME_WAVE : 1.0f))
                    );
                }

                // Fewer but larger particles in the distance, the last kept ones fade out -> no visible change if the camera moves
                f32 cover_size = 1.0f;
                f32 cover_alpha = 1.0f;
                if (is_cover) {
                    const f32 rise = speed * age;
                    const v3_f32 center = { local.x, local.y + rise, local.z };
                    if (cone && !view_cone_sphere_is_visible(
                        &cone_local, center,
                        PARTICLE_EMITTER_FLAME_WAVE * rise + wind_max * age + cover_margin
                    )) {
                        continue;
                    }

                    const f32 x = center.x - camera_local.x;
                    const f32 z = center.z - camera_local.z;
                    const f32 keep = oms_clamp(
                        lod_distance * lod_distance / (x * x + camera_local.y * camera_local.y + z * z + 0.001f),
                        PARTICLE_EMITTER_LOD_MIN, 1.0f
                    );

                    cover_alpha = oms_min(
                        (1.25f * keep - ((f32) group + particle_random(hash, 18)) / (f32) groups) / (0.25f * keep),
                        1.0f
                    );
                    if (cover_alpha <= 0.0f) {
                        continue;
                    }

                    cover_size = oms_min(sqrtf(rate_missing / keep), PARTICLE_EMITTER_COVER_SIZE_MAX);
                }

                // Magic circles around the emitter, in a box around the start position
                if (state->kind == PARTICLE_MAGIC) {
                    radius = (is_box ? PARTICLE_EMITTER_ORBIT : state->spread)
                        * (0.6f + 0.4f * particle_random(hash, 15));
                    phi = (particle_random(hash, 16) + state->turns * age) * OMS_TWO_PI_F32;
                    SINCOSF(phi, sin_phi, cos_phi);
                }

                local.x += radius * cos_phi;
                local.z += radius * sin_phi;

                const f32 center_distance = sqrtf(local.x * local.x + local.z * local.z);
                const f32 drift = center_distance > 0.0001f
                    ? oms_min(center_distance, PARTICLE_EMITTER_DRIFT) / center_distance
                    : 0.0f;
                v3_f32 velocity = {};

                // Not rotated
                v3_f32 world = {};
                f32 sway = 0.0f;
                f32 blink = 1.0f;
                f32 heading = 0.0f;
                f32 wings = 0.0f;
                f32 pitch = 0.0f;
                f32 roll = 0.0f;
                f32 color = t;
                f32 fade_in = 0.1f;
                f32 fade_out = 0.3f;

                // Own look of some particles of a kind: factor of the size, transparency + brightness, gray smoke (< 0 = own colors)
                f32 size_factor = 1.0f;
                f32 alpha_factor = 1.0f;
                f32 brightness_factor = 1.0f;
                f32 gray = -1.0f;
                bool is_lit = !(state->flags & PARTICLE_EMITTER_FLAG_GLOW);
                bool is_solid = false;

                // Fades out right in front of the camera
                bool is_near_transparent = false;

                // The velocity already contains the gravity
                bool is_velocity_final = is_step;
                bool is_fireball = false;

                // PARTICLE_FLAG_SPRITE or PARTICLE_FLAG_PLANE + the shape, 0 = round particle
                uint32 sprite = 0;
                f32 sprite_params[3] = {};
                const bool is_cloud = state->kind == PARTICLE_SANDSTORM
                    && particle_random(hash, 19) < PARTICLE_EMITTER_CLOUD_AMOUNT;
                const bool is_step_cloud = is_step && state->kind != PARTICLE_FOOTSTEPS_MUD
                    && particle_random(hash, 19) < PARTICLE_EMITTER_STEP_CLOUD_AMOUNT;

                switch (state->kind) {
                    case PARTICLE_FIRE: {
                            // The flame gets thinner to the top
                            local.x *= 1.0f - 0.6f * t * drift;
                            local.z *= 1.0f - 0.6f * t * drift;
                            local.y += speed * age;
                            world.x = blown[0] * t;
                            world.z = blown[1] * t;
                            sway = state->turbulence * t;
                        } break;
                    case PARTICLE_GROUND_FIRE: {
                            // Slowly moving areas with higher + lower flames
                            const f32 wave = sinf(0.9f * local.x + 1.7f * sinf(0.6f * local.z + 0.5f * (f32) start))
                                * sinf(0.8f * local.z + 1.3f * sinf(0.7f * local.x - 0.4f * (f32) start));
                            speed *= 1.0f + PARTICLE_EMITTER_FLAME_WAVE * wave;

                            local.y += speed * age;
                            world.x = blown[0] * t;
                            world.z = blown[1] * t;
                            sway = state->turbulence * t;
                        } break;
                    case PARTICLE_SMOKE: {
                            // Slows down + spreads
                            local.x *= 1.0f + 0.5f * t * drift;
                            local.z *= 1.0f + 0.5f * t * drift;
                            local.y += speed * age * (1.0f - 0.3f * t);
                            world.x = blown[0];
                            world.z = blown[1];
                            sway = state->turbulence * t;
                        } break;
                    case PARTICLE_SPARKS:
                    case PARTICLE_FOUNTAIN: {
                            const f32 cos_t = 1.0f - particle_random(hash, 17) * (1.0f - cos_angle);
                            const f32 sin_t = sqrtf(oms_max(1.0f - cos_t * cos_t, 0.0f));
                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);

                            velocity = { sin_t * cos_dir * speed, cos_t * speed, sin_t * sin_dir * speed };
                            local.x += velocity.x * age;
                            local.y += velocity.y * age;
                            local.z += velocity.z * age;
                            world.x = blown[0] * t;
                            world.y = -0.5f * state->gravity * age * age;
                            world.z = blown[1] * t;
                            fade_in = 0.0f;
                        } break;
                    case PARTICLE_FOOTSTEPS:
                    case PARTICLE_FOOTSTEPS_MUD:
                    case PARTICLE_FOOTSTEPS_SNOW: {
                            // The figure looks into the direction +z, its feet alternate
                            const int64 step = (int64) floor((f64) k / rate / burst);
                            local.x += step & 1 ? PARTICLE_EMITTER_STEP_SIDE : -PARTICLE_EMITTER_STEP_SIDE;

                            const f32 cos_t = 1.0f - particle_random(hash, 17) * (1.0f - cos_angle);
                            const f32 sin_t = sqrtf(oms_max(1.0f - cos_t * cos_t, 0.0f));
                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);
                            velocity = {
                                sin_t * cos_dir * speed,
                                cos_t * speed,
                                (sin_t * sin_dir - PARTICLE_EMITTER_STEP_KICK) * speed
                            };

                            if (is_step_cloud) {
                                const f32 way = PARTICLE_EMITTER_STEP_CLOUD_DRAG
                                    * (1.0f - expf(-age / PARTICLE_EMITTER_STEP_CLOUD_DRAG));
                                local.x += velocity.x * way;
                                local.y = oms_max(local.y + velocity.y * way, 0.0f);
                                local.z += velocity.z * way;
                                velocity = {};
                                world.x = blown[0] * t;
                                world.z = blown[1] * t;
                                fade_in = 0.05f;
                            } else {
                                // Falls back to the ground on which the figure stands + stays there. The gravity follows the
                                // rotation of the emitter, this way the ground can also be a slope
                                const f32 gravity = state->gravity;
                                const f32 flight = gravity > 0.0f
                                    ? (velocity.y + sqrtf(velocity.y * velocity.y + 2.0f * gravity * local.y)) / gravity
                                    : life;
                                const f32 air = oms_min(age, flight);
                                local.x += velocity.x * air;
                                local.y = oms_max(local.y + (velocity.y - 0.5f * gravity * air) * air, 0.0f);
                                local.z += velocity.z * air;
                                velocity.y -= gravity * air;
                                if (age >= flight) {
                                    velocity = {};
                                }

                                fade_in = 0.0f;
                                color = particle_random(hash, 13);
                            }
                        } break;
                    case PARTICLE_MAGIC: {
                            local.y += height * t;
                        } break;
                    case PARTICLE_RAIN:
                    case PARTICLE_ASH:
                    case PARTICLE_SNOW: {
                            // The wind moves the start, the spread area is the area on the ground
                            world.x = local.x + blown[0] - wind_start[0] * life;
                            world.y = state->height - speed * age;
                            world.z = local.z + blown[1] - wind_start[1] * life;
                            local = {};
                            sway = state->kind == PARTICLE_RAIN ? 0.0f : state->turbulence;

                            if (state->kind == PARTICLE_ASH) {
                                // The first color is the ash, the second one the embers
                                const bool is_ember = particle_random(hash, 19) < PARTICLE_EMITTER_EMBER_AMOUNT;
                                color = is_ember ? 1.0f : 0.0f;
                                if (is_ember) {
                                    is_lit = false;
                                    is_solid = true;
                                    size_factor = 0.5f;
                                    brightness_factor = PARTICLE_EMITTER_EMBER_BRIGHTNESS
                                        * (0.6f + 0.4f * sinf((state->blink * age + particle_random(hash, 7)) * OMS_TWO_PI_F32));
                                } else {
                                    sprite = particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_FLAKE);
                                    sprite_params[0] = (particle_random(hash, 7) + (particle_random(hash, 8) - 0.5f) * 0.8f * age) * OMS_TWO_PI_F32;

                                    // Tumbles: narrower + wider, the number also decides the shape
                                    sprite_params[1] = fabsf(cosf((0.4f + particle_random(hash, 15)) * age * 3.0f));
                                    sprite_params[2] = 100.0f * particle_random(hash, 13);
                                }
                            }
                        } break;
                    case PARTICLE_HAIL: {
                            // Same as rain until it hits the ground
                            const f32 air = oms_min(age - fall, 0.0f);
                            world.x = local.x + blown[0] - wind_start[0] * fall;
                            world.y = -speed * air;
                            world.z = local.z + blown[1] - wind_start[1] * fall;
                            velocity = { wind[0], -speed, wind[1] };
                            local = {};

                            const f32 up = age - fall;
                            if (up > 0.0f) {
                                f32 sin_dir;
                                f32 cos_dir;
                                SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);
                                const f32 side = bounce * PARTICLE_EMITTER_BOUNCE_SIDE;

                                velocity = {
                                    cos_dir * side,
                                    bounce - PARTICLE_EMITTER_BOUNCE_GRAVITY * up,
                                    sin_dir * side
                                };
                                world.x += velocity.x * up;
                                world.y = (bounce - 0.5f * PARTICLE_EMITTER_BOUNCE_GRAVITY * up) * up;
                                world.z += velocity.z * up;
                            }
                        } break;
                    case PARTICLE_LEAVES: {
                            // Everything depends on the time in the air -> no movement after the landing
                            const f32 air_age = oms_min(age, fall);
                            const f32 air_left = fall - air_age;

                            const f32 swing = state->turbulence * (0.6f + 0.4f * particle_random(hash, 8));
                            const f32 phase = ((0.35f + 0.3f * particle_random(hash, 9)) * air_age
                                + particle_random(hash, 10)) * OMS_TWO_PI_F32;
                            const f32 swing_side = sinf(phase);
                            const f32 swing_cross = 0.35f * sinf(0.6f * phase + particle_random(hash, 11) * OMS_TWO_PI_F32);

                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);

                            world.x = local.x + blown[0] - wind_start[0] * fall
                                + swing * (cos_dir * swing_side - sin_dir * swing_cross);
                            world.z = local.z + blown[1] - wind_start[1] * fall
                                + swing * (sin_dir * swing_side + cos_dir * swing_cross);
                            local = {};

                            // Not above the start + exactly on the ground at the end
                            const f32 fallen = speed * air_age;
                            const f32 left = oms_max(state->height - fallen, 0.0f);
                            const f32 lift = oms_min(PARTICLE_EMITTER_LEAF_LIFT * swing, 0.5f * oms_min(fallen, left));
                            world.y = oms_max(left + lift * swing_side * swing_side, PARTICLE_EMITTER_LEAF_GROUND);

                            // The side in the direction of the swing is the higher one
                            f32 sin_heading;
                            f32 cos_heading;
                            heading = (particle_random(hash, 7) + 0.3f * (particle_random(hash, 15) - 0.5f) * air_age) * OMS_TWO_PI_F32;
                            SINCOSF(heading, sin_heading, cos_heading);
                            const f32 tilt = PARTICLE_EMITTER_LEAF_TILT * swing_side
                                * oms_min(air_left / PARTICLE_EMITTER_LEAF_LANDING, 1.0f);
                            pitch = tilt * (cos_dir * sin_heading + sin_dir * cos_heading);
                            roll = tilt * (cos_dir * cos_heading - sin_dir * sin_heading);

                            // Calculated from the landing -> it is flat on the ground
                            if (particle_random(hash, 16) < PARTICLE_EMITTER_LEAF_ROLL) {
                                roll += (particle_random(hash, 17) < 0.5f ? -1.0f : 1.0f) * state->blink
                                    * air_left * OMS_TWO_PI_F32;
                            }

                            color = particle_random(hash, 13);
                            fade_in = 0.05f;
                            fade_out = oms_max(0.5f * rest / life, 0.001f);
                        } break;
                    case PARTICLE_SANDSTORM: {
                            // The grains are faster than the clouds, the middle of the path is in the area
                            const f32 storm = speed / state->speed * (is_cloud ? 0.7f : 1.0f);

                            // Up + down with the gusts
                            const f32 frequency = (0.3f + 0.5f * particle_random(hash, 6)) * OMS_TWO_PI_F32;
                            const f32 phase = frequency * age + particle_random(hash, 8) * OMS_TWO_PI_F32;
                            const f32 wave = 0.5f * state->turbulence;

                            velocity = { wind[0] * storm, wave * frequency * cosf(phase), wind[1] * storm };
                            world.x = (blown[0] - 0.5f * life * wind_start[0]) * storm;
                            world.y = wave * (1.0f + sinf(phase));
                            world.z = (blown[1] - 0.5f * life * wind_start[1]) * storm;
                            sway = is_cloud ? state->turbulence : 0.0f;
                        } break;
                    case PARTICLE_FOG: {
                            // The middle of the path is in the area
                            world.x = blown[0] - 0.5f * life * wind_start[0];
                            world.z = blown[1] - 0.5f * life * wind_start[1];
                            sway = state->turbulence;
                            fade_in = 0.3f;
                        } break;
                    case PARTICLE_BUTTERFLIES: {
                            // Random loops: two waves per axis, the direction of the flight is the derivative of the path
                            const f32 flight = state->turbulence;
                            const f32 w = speed / oms_max(flight, 0.2f);
                            const f32 angle_x[2] = {
                                w * age + particle_random(hash, 8) * OMS_TWO_PI_F32,
                                2.3f * w * age + particle_random(hash, 9) * OMS_TWO_PI_F32
                            };
                            const f32 angle_z[2] = {
                                0.8f * w * age + particle_random(hash, 10) * OMS_TWO_PI_F32,
                                1.9f * w * age + particle_random(hash, 11) * OMS_TWO_PI_F32
                            };
                            world.x = flight * (sinf(angle_x[0]) + 0.35f * sinf(angle_x[1]));
                            world.z = flight * (sinf(angle_z[0]) + 0.35f * sinf(angle_z[1]));
                            world.y = 0.2f * flight * (1.0f + sinf(1.3f * w * age + particle_random(hash, 6) * OMS_TWO_PI_F32));
                            heading = atan2f(
                                cosf(angle_x[0]) + 0.35f * 2.3f * cosf(angle_x[1]),
                                0.8f * cosf(angle_z[0]) + 0.35f * 1.9f * cosf(angle_z[1])
                            );

                            // The body moves against the wings
                            const f32 beat = sinf((state->blink * age + particle_random(hash, 7)) * OMS_TWO_PI_F32);
                            wings = 0.35f + 0.85f * beat;
                            world.y -= 0.2f * state->size_start * beat;
                            color = particle_random(hash, 13);
                        } break;
                    case PARTICLE_ORBS: {
                            local.y += speed * age;
                            world.x = blown[0];
                            world.z = blown[1];
                            sway = state->turbulence;
                            blink = 0.65f + 0.35f * sinf((state->blink * age + particle_random(hash, 7)) * OMS_TWO_PI_F32);
                        } break;
                    case PARTICLE_BUBBLES: {
                            // They always rise straight up, a tilted emitter only tilts the area
                            world.x = blown[0];
                            world.y = speed * age;
                            world.z = blown[1];
                            sway = state->turbulence * oms_min(age / PARTICLE_EMITTER_BUBBLE_SPREAD_TIME, 1.0f);
                            fade_in = 0.05f;
                            fade_out = PARTICLE_EMITTER_BUBBLE_POP;
                        } break;
                    case PARTICLE_SPLASH: {
                            local = {};
                            fade_in = 0.0f;

                            if (burst_part < PARTICLE_EMITTER_SPLASH_RINGS) {
                                const f32 ring = age - (f32) burst_part * PARTICLE_EMITTER_SPLASH_RING_TIME;
                                if (ring < 0.0f) {
                                    continue;
                                }

                                local.y = particle_plane_height(state) + PARTICLE_EMITTER_PLANE_HEIGHT;
                                size_factor = -(state->spread + 0.35f * state->speed * ring);
                                alpha_factor = 0.45f * (1.0f - t);
                                sprite = particle_sprite_flags(PARTICLE_FLAG_PLANE, PARTICLE_SPRITE_RING);
                                break;
                            }

                            // The crown starts at the border, a few drops rise higher in the center
                            const bool is_jet = particle_random(hash, 19) < PARTICLE_EMITTER_SPLASH_JET;
                            const f32 angle = state->angle * (OMS_PI_F32 / 180.0f)
                                * (is_jet ? 0.25f * particle_random(hash, 17) : 0.75f + 0.25f * particle_random(hash, 17));
                            f32 sin_dir;
                            f32 cos_dir;
                            f32 sin_t;
                            f32 cos_t;
                            SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);
                            SINCOSF(angle, sin_t, cos_t);
                            if (is_jet) {
                                speed *= 1.25f;
                            } else {
                                local.x = state->spread * cos_dir;
                                local.z = state->spread * sin_dir;
                            }

                            velocity = { sin_t * cos_dir * speed, cos_t * speed, sin_t * sin_dir * speed };
                            local.x += velocity.x * age;
                            local.y = particle_plane_height(state) + velocity.y * age;
                            local.z += velocity.z * age;
                            world.y = -0.5f * state->gravity * age * age;
                            if (velocity.y < 0.5f * state->gravity * age) {
                                continue;
                            }
                            is_solid = true;
                            color = particle_random(hash, 13);
                        } break;
                    case PARTICLE_DRIPS: {
                            const f32 splash = age - own_life - group_flight;
                            local.y = 0.0f;
                            fade_in = 0.0f;
                            fade_out = 0.001f;
                            is_velocity_final = true;
                            is_solid = true;

                            if (!part) {
                                // Grows at the ceiling until it is too heavy
                                const f32 air = oms_max(age - own_life, 0.0f);
                                if (splash >= 0.0f) {
                                    continue;
                                }
                                size_factor = 0.3f + 0.7f * oms_min(age / own_life, 1.0f);
                                world.y = state->height - 0.5f * gravity_min * air * air;
                                velocity.y = -gravity_min * air;
                                break;
                            }

                            if (splash < 0.0f) {
                                continue;
                            }

                            const f32 end = splash / PARTICLE_EMITTER_DRIP_SPLASH;
                            if (part == 1) {
                                world.y = PARTICLE_EMITTER_PLANE_HEIGHT;
                                size_factor = 1.0f + 6.0f * end;
                                alpha_factor = 0.7f * (1.0f - end);
                                sprite = particle_sprite_flags(PARTICLE_FLAG_PLANE, PARTICLE_SPRITE_RING);
                                break;
                            }

                            velocity = particle_random_direction(hash, 0.5f);
                            const f32 kick = 0.7f + 0.8f * particle_random(hash, 1);
                            world.x = velocity.x * kick * splash;
                            world.y = (velocity.y * kick - 0.5f * gravity_min * splash) * splash;
                            world.z = velocity.z * kick * splash;
                            velocity = {
                                velocity.x * kick,
                                velocity.y * kick - gravity_min * splash,
                                velocity.z * kick
                            };
                            size_factor = 0.4f;
                            if (world.y < 0.0f) {
                                continue;
                            }
                        } break;
                    case PARTICLE_LAVA_POPS: {
                            // The smoke starts on the way of the blob
                            const f32 from = part ? group_flight * (f32) part / (f32) PARTICLE_EMITTER_LAVA_PARTS : age;
                            const f32 smoke = age - from;
                            if (smoke < 0.0f || smoke >= own_life || (!part && age >= group_flight)) {
                                continue;
                            }

                            local.x += launch.x * from;
                            local.y = oms_max(local.y + (launch.y - 0.5f * gravity_min * from) * from, 0.0f);
                            local.z += launch.z * from;
                            fade_in = 0.0f;
                            fade_out = 0.001f;
                            is_velocity_final = true;

                            if (part) {
                                const f32 end = smoke / own_life;
                                world.x = blown[0] * smoke / age;
                                world.y = PARTICLE_EMITTER_LAVA_SMOKE_RISE * smoke;
                                world.z = blown[1] * smoke / age;
                                size_factor = 0.8f + 3.0f * end;
                                alpha_factor = 0.45f * (1.0f - end) * oms_min(end * 8.0f, 1.0f);
                                gray = 0.10f;
                                is_lit = true;
                            } else {
                                velocity = { launch.x, launch.y - gravity_min * age, launch.z };
                                color = age / group_flight;
                                is_solid = true;
                            }
                        } break;
                    case PARTICLE_MIST: {
                            if (particle_random(hash, 19) < PARTICLE_EMITTER_MIST_DROPS) {
                                velocity = particle_random_direction(hash, cos_angle);
                                const f32 kick = speed * (3.0f + 3.0f * particle_random(hash, 8));
                                velocity = { velocity.x * kick, velocity.y * kick, velocity.z * kick };
                                local.x += velocity.x * age;
                                local.y += velocity.y * age;
                                local.z += velocity.z * age;
                                world.y = -0.5f * state->gravity * age * age;
                                if (local.y + world.y < 0.0f) {
                                    continue;
                                }
                                size_factor = PARTICLE_EMITTER_MIST_DROP_SIZE;
                                alpha_factor = oms_min(0.7f / oms_max(state->opacity, 0.01f), 1.0f);
                                fade_in = 0.0f;
                                break;
                            }

                            // Rises next to the fall + spreads above the surface
                            const f32 way = speed * age * (1.0f - 0.4f * t);
                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF(particle_random(hash, 6) * OMS_TWO_PI_F32, sin_dir, cos_dir);
                            local.x += cos_dir * way;
                            local.y += 0.6f * way;
                            local.z += sin_dir * way;
                            world.x = blown[0] * t;
                            world.z = blown[1] * t;
                            sway = state->turbulence * t;
                            fade_in = 0.2f;
                            fade_out = 0.7f;
                            is_near_transparent = true;
                        } break;
                    case PARTICLE_FLOCK:
                    case PARTICLE_SWARM: {
                            const f32 fly_height = state->limit_height > 0.0f
                                ? oms_min(state->height, state->limit_height)
                                : state->height;
                            local = particle_animal_position(state, emitter->seed, hash, fly_height, time);
                            const v3_f32 next = particle_animal_position(
                                state,
                                emitter->seed,
                                hash,
                                fly_height,
                                time + 0.02
                            );
                            const v3_f32 way = quat_rotate_vec3(rotation, next - local);
                            heading = atan2f(way.x, way.z);
                            color = particle_random(hash, 13);

                            // Birds glide between their wing beats
                            const f32 beat = particle_wave(
                                time,
                                state->blink * (0.85f + 0.3f * particle_random(hash, 15)),
                                particle_random(hash, 16)
                            );
                            wings = 0.15f + 0.75f * beat;
                            if (state->kind == PARTICLE_FLOCK && state->flock == PARTICLE_FLOCK_BIRDS) {
                                const f32 glide = particle_wave(time, 0.17f, particle_random(hash, 18));
                                wings = 0.15f + 0.6f * beat * oms_clamp(1.5f + 3.0f * glide, 0.0f, 1.0f);
                            }
                            is_solid = state->kind == PARTICLE_SWARM && state->swarm == PARTICLE_SWARM_FLIES;
                        } break;
                    case PARTICLE_POLLEN: {
                            // The middle of the path is in the area, it sinks slowly
                            world.x = blown[0] - 0.5f * life * wind_start[0];
                            world.z = blown[1] - 0.5f * life * wind_start[1];
                            local.y *= 1.0f - 0.6f * t;
                            sway = state->turbulence;
                            color = particle_random(hash, 13);
                            if (particle_random(hash, 19) < PARTICLE_EMITTER_SEED_AMOUNT) {
                                sprite = particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_SEED);
                                sprite_params[0] = 0.5f * sinf((0.2f * age + particle_random(hash, 7)) * OMS_TWO_PI_F32);
                            } else {
                                size_factor = PARTICLE_EMITTER_POLLEN_SIZE;
                                color = 1.0f;
                                is_solid = true;
                            }
                        } break;
                    case PARTICLE_PORTAL: {
                            // Faster towards the center
                            const f32 plane = particle_plane_radius(state);
                            const f32 distance = plane * powf(1.0f - t, 0.7f);
                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF(
                                (particle_random(hash, 6) + state->turns * age * (1.0f + 2.0f * t)) * OMS_TWO_PI_F32,
                                sin_dir,
                                cos_dir
                            );
                            local.x = distance * cos_dir;
                            local.y = particle_plane_height(state) + plane + distance * sin_dir;
                            local.z = 0.5f * (particle_random(hash, 7) - 0.5f) * distance;
                            fade_out = 0.1f;
                        } break;
                    case PARTICLE_RUNES: {
                            const f32 distance = particle_plane_radius(state)
                                * (0.8f + 0.2f * particle_random(hash, 7));
                            f32 sin_dir;
                            f32 cos_dir;
                            SINCOSF((particle_random(hash, 6) + state->turns * age) * OMS_TWO_PI_F32, sin_dir, cos_dir);
                            local.x = distance * cos_dir;
                            local.y += height * t;
                            local.z = distance * sin_dir;
                        } break;
                    case PARTICLE_HEALING: {
                            local.y += height * t;
                            sway = state->turbulence;
                            if (particle_random(hash, 19) < PARTICLE_EMITTER_PLUS_AMOUNT) {
                                sprite = particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_PLUS);
                            } else {
                                size_factor = 0.5f;
                            }
                        } break;
                    case PARTICLE_LIGHTNING: {
                            // The area is the place of the other end
                            const uint32 shape = origin ^ ((uint32) (t * (f32) PARTICLE_EMITTER_BOLT_SHAPES) * 0x9E3779B9U);
                            const v3_f32 end = { local.x, state->height, local.z };
                            v3_f32 a;
                            v3_f32 b;
                            if (part < PARTICLE_EMITTER_BOLT_PARTS) {
                                a = particle_bolt_corner(
                                    shape,
                                    part,
                                    PARTICLE_EMITTER_BOLT_PARTS,
                                    {},
                                    end,
                                    state->turbulence
                                );
                                b = particle_bolt_corner(
                                    shape,
                                    part + 1,
                                    PARTICLE_EMITTER_BOLT_PARTS,
                                    {},
                                    end,
                                    state->turbulence
                                );
                            } else {
                                const int32 fork = PARTICLE_EMITTER_BOLT_PARTS / 4
                                    + (int32) (particle_random(shape, 20) * (f32) PARTICLE_EMITTER_BOLT_PARTS * 0.4f);
                                const v3_f32 from = particle_bolt_corner(
                                    shape,
                                    fork,
                                    PARTICLE_EMITTER_BOLT_PARTS,
                                    {},
                                    end,
                                    state->turbulence
                                );
                                const f32 side = 0.25f * state->height;
                                const v3_f32 to = {
                                    from.x + (particle_random(shape, 21) - 0.5f) * 2.0f * side,
                                    from.y + side,
                                    from.z + (particle_random(shape, 22) - 0.5f) * 2.0f * side
                                };
                                const int32 i = part - PARTICLE_EMITTER_BOLT_PARTS;
                                a = particle_bolt_corner(
                                    shape + 1,
                                    i,
                                    PARTICLE_EMITTER_BRANCH_PARTS,
                                    from,
                                    to,
                                    0.5f * state->turbulence
                                );
                                b = particle_bolt_corner(
                                    shape + 1,
                                    i + 1,
                                    PARTICLE_EMITTER_BRANCH_PARTS,
                                    from,
                                    to,
                                    0.5f * state->turbulence
                                );
                                size_factor = 0.5f;
                                alpha_factor = 0.8f;
                            }

                            local = { 0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z) };
                            const v3_f32 half = quat_rotate_vec3(
                                rotation,
                                { 0.5f * (b.x - a.x), 0.5f * (b.y - a.y), 0.5f * (b.z - a.z) }
                            );
                            sprite_params[0] = half.x * scale;
                            sprite_params[1] = half.y * scale;
                            sprite_params[2] = half.z * scale;
                            sprite = particle_sprite_flags(
                                PARTICLE_FLAG_SPRITE,
                                PARTICLE_SPRITE_BEAM
                            ) | PARTICLE_FLAG_STREAK;

                            // The same brightness for the whole bolt
                            alpha_factor *= 0.6f + 0.4f * particle_random(shape, 23);
                            fade_in = 0.0f;
                            fade_out = 0.5f;
                        } break;
                    case PARTICLE_DEBRIS: {
                            // Falls to the ground, bounces once + lies there
                            local.y += state->height;
                            velocity = particle_random_direction(hash, cos_angle);
                            velocity = { velocity.x * speed, velocity.y * speed, velocity.z * speed };
                            const f32 fly = particle_flight_time(velocity.y, local.y, gravity_min);
                            const f32 hop_speed = PARTICLE_EMITTER_DEBRIS_BOUNCE
                                * oms_max(gravity_min * fly - velocity.y, 0.0f);
                            const f32 hop = oms_clamp(age - fly, 0.0f, 2.0f * hop_speed / gravity_min);
                            const f32 air = oms_min(age, fly);
                            local.x += velocity.x * (air + PARTICLE_EMITTER_DEBRIS_BOUNCE * hop);
                            local.z += velocity.z * (air + PARTICLE_EMITTER_DEBRIS_BOUNCE * hop);
                            local.y = age < fly
                                ? local.y + (velocity.y - 0.5f * gravity_min * air) * air
                                : (hop_speed - 0.5f * gravity_min * hop) * hop;

                            // Lies on the ground, not in it
                            local.y = oms_max(local.y, 0.0f) + 0.5f * state->size_start;
                            velocity = {};

                            const f32 spin = air + 0.5f * hop;
                            sprite = particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE);
                            for (uint32 i = 0; i < 3; ++i) {
                                sprite_params[i] = (particle_random(hash, 20 + i) + (particle_random(hash, 23 + i) - 0.5f) * 3.0f * spin) * OMS_TWO_PI_F32;
                            }
                            color = particle_random(hash, 13);
                            fade_in = 0.0f;
                            fade_out = 0.15f;
                        } break;
                    case PARTICLE_EXPLOSION: {
                            const f32 kind = particle_random(hash, 19);
                            const v3_f32 direction = particle_random_direction(hash, cos_angle);
                            const f32 way = PARTICLE_EMITTER_BLAST_DRAG * (1.0f - expf(-age / PARTICLE_EMITTER_BLAST_DRAG));
                            fade_in = 0.0f;

                            if (!burst_part) {
                                const f32 end = age / (state->life * PARTICLE_EMITTER_BLAST_FLASH_LIFE);
                                if (end >= 1.0f) {
                                    continue;
                                }
                                local.y += state->size_start;
                                size_factor = 5.0f + 3.0f * end;
                                alpha_factor = 1.0f - end;
                                color = 0.0f;
                            } else if (kind < PARTICLE_EMITTER_BLAST_FIRE) {
                                const f32 end = age / (life * PARTICLE_EMITTER_BLAST_FIRE_LIFE);
                                if (end >= 1.0f) {
                                    continue;
                                }
                                local.x += direction.x * speed * way;
                                local.y += direction.y * speed * way + 0.5f * state->size_start;
                                local.z += direction.z * speed * way;
                                size_factor = 0.7f + 0.6f * end;
                                alpha_factor = oms_min(1.0f - end, 0.8f);
                                color = oms_min(end * 1.4f, 1.0f);
                                is_fireball = true;
                            } else if (kind < PARTICLE_EMITTER_BLAST_FIRE + PARTICLE_EMITTER_BLAST_SMOKE) {
                                local.x += direction.x * speed * 0.9f * way;
                                local.y += direction.y * speed * way + 0.5f * state->size_start
                                    + 0.7f * age * (1.0f - 0.4f * t);
                                local.z += direction.z * speed * 0.9f * way;
                                world.x = blown[0] * t;
                                world.z = blown[1] * t;
                                gray = 0.03f + 0.10f * t;
                                alpha_factor = 0.65f;
                                fade_in = 0.12f;
                                fade_out = 0.75f;
                                is_lit = true;
                            } else {
                                // Sparks + pieces
                                const f32 fast = speed * (0.7f + 0.6f * particle_random(hash, 8));
                                velocity = { direction.x * fast, direction.y * fast, direction.z * fast };
                                local.x += velocity.x * age;
                                local.y += velocity.y * age;
                                local.z += velocity.z * age;
                                world.y = -0.5f * state->gravity * age * age;
                                if (local.y + world.y < 0.0f) {
                                    continue;
                                }

                                if (particle_random(hash, 9) < 0.4f) {
                                    size_factor = 0.14f;
                                    gray = 0.05f;
                                    is_lit = true;
                                    velocity = {};
                                    sprite = particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE);
                                    for (uint32 i = 0; i < 3; ++i) {
                                        sprite_params[i] = (particle_random(hash, 20 + i) + (particle_random(hash, 23 + i) - 0.5f) * 5.0f * age) * OMS_TWO_PI_F32;
                                    }
                                } else {
                                    size_factor = 0.06f;
                                    is_solid = true;
                                }
                            }
                        } break;
                    default: {
                            if (state->kind == PARTICLE_DUST) {
                                world.x = blown[0];
                                world.z = blown[1];
                            } else if (state->blink > 0.0f) {
                                const f32 wave = 0.5f + 0.5f * sinf((state->blink * age + particle_random(hash, 7)) * OMS_TWO_PI_F32);
                                blink = wave * wave;
                            }

                            sway = state->turbulence;
                            world.y = sway * sinf((0.2f * age + particle_random(hash, 8)) * OMS_TWO_PI_F32) * 0.5f;
                        }
                }

                if (sway > 0.0f) {
                    const f32 frequency = 0.15f + 0.35f * particle_random(hash, 9);
                    world.x += sway * sinf((frequency * age + particle_random(hash, 10)) * OMS_TWO_PI_F32);
                    world.z += sway * sinf((frequency * 1.3f * age + particle_random(hash, 11)) * OMS_TWO_PI_F32);
                }

                // Only the clouds of a step grow, not the grains + clumps
                const bool is_step_grain = is_step && !is_step_cloud && state->kind != PARTICLE_FOOTSTEPS_MUD;
                f32 size = (state->size_start + (state->size_end - state->size_start) * (is_step_grain ? 0.0f : t))
                    * (1.0f + (particle_random(hash, 12) - 0.5f) * state->variation) * cover_size * oms_max(size_factor, 0.0f);

                // Negative factor = size without the settings of the particles
                if (size_factor < 0.0f) {
                    size = -size_factor;
                }

                if (state->kind == PARTICLE_SANDSTORM && !is_cloud) {
                    size *= PARTICLE_EMITTER_GRAIN_SIZE;
                }
                if (is_step_grain) {
                    size *= state->kind == PARTICLE_FOOTSTEPS_SNOW
                        ? PARTICLE_EMITTER_STEP_CLUMP_SIZE
                        : PARTICLE_EMITTER_STEP_GRAIN_SIZE;
                }

                int32 leaf_shape = state->leaf;
                if (state->kind == PARTICLE_LEAVES && leaf_shape == PARTICLE_LEAF_CHERRY_BLOSSOM) {
                    if (particle_random(hash, 18) < PARTICLE_EMITTER_BLOSSOM_AMOUNT) {
                        leaf_shape = PARTICLE_LEAF_SHAPE_BLOSSOM;
                    } else {
                        size *= PARTICLE_EMITTER_PETAL_SIZE;
                    }
                }

                // Half of the visible height of the particle, flames are higher than wide
                f32 half_height = state->kind == PARTICLE_GROUND_FIRE
                    ? size * (1.0f + PARTICLE_EMITTER_FLAME_STRETCH)
                    : size;
                if (rise_limit > 0.0f) {
                    half_height = oms_min(half_height, 0.5f * rise_limit);
                    size = state->kind == PARTICLE_GROUND_FIRE
                        ? oms_min(size * low_width, PARTICLE_EMITTER_LOW_WIDTH_MAX * rise_limit)
                        : half_height;
                    local.y = oms_min(local.y, rise_limit - half_height);
                }

                local = quat_rotate_vec3(rotation, local);

                // The particles disappear at the sides + the top of the limit box, the bottom is open (e.g. for a fountain on a wall)
                f32 limit_alpha = 1.0f;
                if (is_limited) {
                    const v3_f32 position = quat_rotate_vec3(
                        { -rotation.x, -rotation.y, -rotation.z, rotation.w },
                        local + world
                    );

                    f32 border = size;
                    if (state->limit_width > 0.0f) {
                        border = oms_min(border, 0.5f * state->limit_width - fabsf(position.x));
                    }
                    if (state->limit_depth > 0.0f) {
                        border = oms_min(border, 0.5f * state->limit_depth - fabsf(position.z));
                    }
                    if (state->limit_height > 0.0f && !is_rising) {
                        border = oms_min(border, state->limit_height - position.y);
                    }
                    if (border <= 0.0f) {
                        continue;
                    }

                    limit_alpha = border / size;
                }

                // Distance to the surface of the liquid, negative = above it
                const f32 submerged = emitter->is_in_liquid
                    ? (emitter->liquid_surface - emitter->position[1]) / scale - local.y - world.y
                    : -1.0f;
                if (is_bubbles && emitter->is_in_liquid && (state->flags & PARTICLE_EMITTER_FLAG_SURFACE_LIMITED)) {
                    if (submerged <= size) {
                        continue;
                    }

                    // Pops within the last part of the way that is as long as its radius
                    limit_alpha *= oms_min((submerged - size) / oms_max(size, 0.0001f), 1.0f);
                }

                Particle* const particle = &out[count++];
                particle->position[0] = emitter->position[0] + (local.x + world.x) * scale;
                particle->position[1] = emitter->position[1] + (local.y + world.y) * scale;
                particle->position[2] = emitter->position[2] + (local.z + world.z) * scale;
                particle->position[3] = size * scale;

                for (int32 i = 0; i < 3; ++i) {
                    particle->color[i] = (gray >= 0.0f ? gray : color_start[i] + (color_end[i] - color_start[i]) * color)
                        * state->brightness * brightness_factor;
                }

                // No sudden start + end of a particle, rain ends at the ground
                f32 alpha = state->opacity * fade * blink * cover_alpha * limit_alpha * alpha_factor;
                if (state->kind == PARTICLE_HAIL) {
                    // Melts at the end of the bounce
                    alpha *= age > fall ? oms_min((life - age) / (0.3f * (life - fall)), 1.0f) : 1.0f;
                } else if (state->kind != PARTICLE_RAIN) {
                    alpha *= oms_min((1.0f - t) / fade_out, 1.0f);
                    alpha *= t < fade_in ? t / fade_in : 1.0f;
                }
                if (is_cloud || is_near_transparent || state->kind == PARTICLE_FOG) {
                    // The camera is often inside of the storm or the fog, a cloud right in front of it would cover the whole view
                    const f32 x = particle->position[0] - camera[0];
                    const f32 y = particle->position[1] - camera[1];
                    const f32 z = particle->position[2] - camera[2];
                    alpha *= (is_cloud ? PARTICLE_EMITTER_CLOUD_OPACITY : 1.0f)
                        * oms_min(
                            (x * x + y * y + z * z) / (4.0f * particle->position[3] * particle->position[3] + 0.0001f),
                            1.0f
                        );
                }
                if (is_step_cloud) {
                    alpha *= PARTICLE_EMITTER_STEP_CLOUD_OPACITY;
                }
                particle->color[3] = alpha;

                uint32 flags = is_lit
                    ? (uint32) PARTICLE_FLAG_LIT
                    : ((state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? (uint32) PARTICLE_FLAG_ADDITIVE : 0U);
                particle->params[0] = phi + age * (particle_random(hash, 13) - 0.5f);
                particle->params[2] = 0.0f;
                particle->params[3] = 0.0f;

                // The blobs cover the background, additive ones would be transparent
                if (state->kind == PARTICLE_LAVA_POPS) {
                    flags &= ~(uint32) PARTICLE_FLAG_ADDITIVE;
                }

                if (is_solid || state->kind == PARTICLE_HAIL || (is_step && !is_step_cloud)) {
                    flags |= PARTICLE_FLAG_SOLID;
                }

                if (state->streak > 0.0f
                    && !is_cloud
                    && (state->kind == PARTICLE_RAIN || velocity.y != 0.0f || velocity.x != 0.0f)
                ) {
                    if (state->kind == PARTICLE_RAIN) {
                        velocity = { wind[0], -speed, wind[1] };
                    } else if (state->kind != PARTICLE_HAIL && state->kind != PARTICLE_SANDSTORM) {
                        velocity = quat_rotate_vec3(rotation, velocity);
                        velocity.y -= is_velocity_final ? 0.0f : state->gravity * age;
                    }

                    const f32 half = 0.5f * state->streak * scale;
                    particle->params[0] = velocity.x * half;
                    particle->params[2] = velocity.y * half;
                    particle->params[3] = velocity.z * half;
                    flags |= PARTICLE_FLAG_STREAK;
                }

                // Flames are higher than wide and bent by the wind
                if (state->kind == PARTICLE_GROUND_FIRE) {
                    const f32 half = half_height * scale;
                    const f32 bend = half / (oms_max(speed, 0.1f) * life);
                    particle->params[0] = blown[0] * bend;
                    particle->params[2] = half;
                    particle->params[3] = blown[1] * bend;
                    flags |= PARTICLE_FLAG_STREAK | PARTICLE_FLAG_FLAME;
                }

                if (is_fireball) {
                    particle->params[0] = 0.0f;
                    particle->params[2] = particle->position[3];
                    particle->params[3] = 0.0f;
                    flags |= PARTICLE_FLAG_STREAK | (is_lit ? 0U : (uint32) PARTICLE_FLAG_FLAME);
                }

                if (sprite & PARTICLE_FLAG_PLANE) {
                    particle_plane_set(particle, quat_rotate_vec3(rotation, { 0.0f, 1.0f, 0.0f }), 0.0f);
                    flags |= sprite;
                } else if (sprite) {
                    particle->params[0] = sprite_params[0];
                    particle->params[2] = sprite_params[1];
                    particle->params[3] = sprite_params[2];
                    flags |= sprite;
                }

                if (state->kind == PARTICLE_FLOCK || (state->kind == PARTICLE_SWARM && !is_solid)) {
                    const uint32 wing = state->kind == PARTICLE_SWARM
                        ? (uint32) PARTICLE_WING_BEE
                        : (state->flock == PARTICLE_FLOCK_BATS ? (uint32) PARTICLE_WING_BAT : (uint32) PARTICLE_WING_BIRD);
                    particle->params[0] = heading;
                    particle->params[2] = wings;
                    flags |= PARTICLE_FLAG_BUTTERFLY | wing * PARTICLE_FLAG_LEAF_SHAPE;
                }

                if (state->kind == PARTICLE_BUTTERFLIES) {
                    particle->params[0] = heading;
                    particle->params[2] = wings;
                    flags |= PARTICLE_FLAG_BUTTERFLY;
                }

                if (state->kind == PARTICLE_LEAVES) {
                    particle->params[0] = heading;
                    particle->params[2] = pitch;
                    particle->params[3] = roll;
                    flags |= PARTICLE_FLAG_LEAF | ((uint32) leaf_shape * PARTICLE_FLAG_LEAF_SHAPE);
                }

                if (state->kind == PARTICLE_FOG) {
                    particle->params[0] = 100.0f * particle_random(hash, 13);
                    particle->params[2] = is_upright
                        ? particle->position[1] - emitter->position[1]
                        : PARTICLE_EMITTER_FOG_NO_GROUND;
                    particle->params[3] = PARTICLE_EMITTER_FOG_HEIGHT;
                    flags |= PARTICLE_FLAG_FOG;
                }

                if (is_bubbles) {
                    // Air in water has no soap film
                    particle->params[0] = particle_random(hash, 13);
                    particle->params[2] = submerged > 0.0f ? 0.0f : 1.0f;
                    flags |= PARTICLE_FLAG_BUBBLE;
                }

                if (submerged > 0.0f) {
                    flags |= PARTICLE_FLAG_SUBMERGED;
                }

                particle->params[1] = (f32) flags;
            }
        }
    }

    // Not for the lights (stride), they belong to the flying particles
    if ((state->kind == PARTICLE_PORTAL || state->kind == PARTICLE_RUNES) && stride == 1 && count < max) {
        particle_emitter_plane(emitter, fade, time, &out[count++]);
    }

    return count;
}

#endif
