/**
 * Magical places: wisps, aurora, shooting stars, corruption, light rays, stones, black hole, whirlwind
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_PLACE_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_PLACE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellTime.h"

inline
void particle_spell_glitter(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, state->height * particle_random(part.hash, 5));

        // Large for a short moment
        const f32 shine = powf(sinf(part.t * OMS_PI_F32), 3.0f);
        const f32 size = state->size_end
            + (state->size_start - state->size_end) * shine * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        particle_spell_pen(spell, particle_random(part.hash, 7), 1.0f + shine);
        particle_spell_sprite(spell, position, size, 0.6f * part.t, shine, PARTICLE_SPRITE_STAR);
        if (i < 2) {
            particle_spell_light(spell, position, shine);
        }
    }
    particle_spell_leave(spell, 0.0f);
}

// Way of a wisp
inline
v3_f32 particle_spell_wisp_at(const ParticleSpell* const spell, uint32 hash, f64 time) NO_EXCEPT
{
    const f32 radius = oms_max(spell->radius, 0.1f);
    const f32 frequency = spell->state->speed / (radius * OMS_TWO_PI_F32) * particle_spell_random(hash, 1, 0.7f, 1.2f);

    return {
        radius * (0.65f * particle_wave(time, frequency, particle_random(hash, 6)) + 0.3f * particle_wave(
            time,
            2.1f * frequency,
            particle_random(hash, 7)
        )),
        spell->state->height * (0.6f + 0.25f * particle_wave(time, 1.3f * frequency, particle_random(hash, 8))),
        radius * (0.65f * particle_wave(time, 0.8f * frequency, particle_random(hash, 9)) + 0.3f * particle_wave(
            time,
            1.9f * frequency,
            particle_random(hash, 10)
        ))
    };
}

inline
void particle_spell_wisps(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);
    CONSTEXPR int32 PARTS = 14;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 pulse = 0.8f + 0.2f * particle_wave(spell->time, 0.7f, particle_random(h, 11));
        v3_f32 previous = particle_spell_wisp_at(spell, h, spell->time);
        particle_spell_pen(spell, 0.7f);
        particle_spell_glow(spell, previous, 2.4f * state->size_start * pulse, 0.55f);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_glow(spell, previous, state->size_start, 1.0f);
        particle_spell_light(spell, previous, pulse);

        for (int32 k = 1; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 age = state->life * t;
            const v3_f32 point = particle_spell_wisp_at(spell, h, spell->time - (f64) age);
            particle_spell_pen(spell, t);
            particle_spell_segment(spell, previous, point, state->size_start * (0.7f - 0.6f * t), 0.7f * (1.0f - t));
            previous = point;
        }
    }
}

inline
void particle_spell_aurora(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_spell_amount(spell);
    const f32 width = spell->radius / (f32) count * 2.6f;
    for (int32 curtain = 0; curtain < 2; ++curtain) {
        for (int32 i = 0; i < count; ++i) {
            const f32 s = 2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f;
            const f32 offset = 0.37f * (f32) curtain;

            // Folds that move slowly along the curtain
            const f32 x = spell->radius * s
                + 0.4f * state->turbulence * particle_wave(spell->time, 0.3f * state->blink, 1.9f * s + offset);
            const f32 z = (f32) curtain * 0.35f * spell->radius
                + state->turbulence * (particle_wave(
                    spell->time,
                    0.45f * state->blink,
                    0.9f * s + offset
                ) + 0.4f * particle_wave(spell->time, -0.7f * state->blink, 2.7f * s));
            const f32 light = 0.45f + 0.35f * particle_wave(spell->time, state->blink, 1.3f * s + offset)
                + 0.2f * particle_wave(spell->time, -1.7f * state->blink, 4.1f * s + offset);
            const f32 length = 0.42f * state->height * (0.7f + 0.3f * particle_wave(
                spell->time,
                0.6f * state->blink,
                2.2f * s + offset
            ));
            const f32 bottom = state->height + 0.5f * particle_wave(spell->time, 0.5f * state->blink, s);
            particle_spell_pen(
                spell,
                oms_clamp(0.5f + 0.5f * particle_wave(spell->time, 0.4f * state->blink, 0.8f * s + offset), 0.0f, 1.0f)
            );
            particle_spell_segment(
                spell,
                { x, bottom, z },
                { x + 0.1f * length, bottom + length, z },
                width * oms_max(state->size_start, 0.1f),
                oms_max(light, 0.0f) * (1.0f - s * s) * (curtain ? 0.6f : 1.0f),
                PARTICLE_SPRITE_PILLAR
            );
        }
    }
}

inline
void particle_spell_shooting_stars(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        particle_spell_leave(spell, 0.0f);

        // They all come from about the same direction
        const v3_f32 direction = vec3_cylindrical(particle_spell_random(part.hash, 6, -0.3f, 0.3f), 0.94f, -0.34f);
        const v3_f32 middle = particle_spell_in_area(
            spell,
            part.hash,
            state->height * particle_spell_random(part.hash, 5, 0.85f, 1.15f)
        );
        const f32 way = state->speed * (part.age - 0.5f * state->life);
        const f32 tail = oms_min(0.2f * state->speed, state->speed * part.age);
        const v3_f32 head = vec3_fma(middle, direction, way);
        const f32 alpha = particle_spell_bell(part.t, 0.15f, 0.4f);

        v3_f32 previous = head;
        for (int32 k = 1; k <= 8; ++k) {
            const f32 t = (f32) k / 8.0f;
            const v3_f32 point = {
                head.x - direction.x * tail * t,
                head.y - direction.y * tail * t,
                head.z - direction.z * tail * t
            };
            particle_spell_pen(spell, t);
            particle_spell_segment(spell, previous, point, state->size_start * (1.2f - t), alpha * (1.0f - 0.95f * t));
            previous = point;
        }
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(spell, head, 5.0f * state->size_start, 0.0f, alpha, PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_corruption(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    CONSTEXPR int32 TENDRILS = 9;
    CONSTEXPR int32 PARTS = 16;
    for (int32 i = 0; i < TENDRILS; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 angle = ((f32) i + 0.6f * particle_random(h, 6)) / (f32) TENDRILS * OMS_TWO_PI_F32;

        // They creep forwards + back
        const f32 reach = spell->radius * particle_spell_random(h, 1, 0.7f, 1.0f)
            * (0.8f + 0.2f * particle_wave(spell->time, state->blink, particle_random(h, 8)));
        v3_f32 previous = {};
        for (int32 k = 0; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 bend = state->turbulence * t * (
                particle_wave(spell->time, 0.7f * state->blink, 1.1f * t + particle_random(h, 9))
                    + 0.5f * particle_wave(spell->time, -1.3f * state->blink, 2.3f * t + particle_random(h, 10))
            );
            f32 sin_a;
            f32 cos_a;
            SINCOSF(angle, sin_a, cos_a);
            const f32 size = state->size_start * (1.1f - t);
            const v3_f32 point = {
                sin_a * reach * t + cos_a * bend,
                0.4f * size + 0.12f * fabsf(sinf(7.0f * t + 6.0f * particle_random(h, 11))) * (1.0f - t),
                cos_a * reach * t - sin_a * bend
            };
            if (k > 0) {
                particle_spell_pen_lit(spell, 0x120A18, 0.7f);
                particle_spell_segment(spell, previous, point, 1.5f * size, 0.95f);

                // Glow that runs along the tendril
                const f32 glow = powf(
                    0.5f + 0.5f * particle_wave(spell->time, -0.35f, 0.8f * t + particle_random(h, 12)),
                    4.0f
                );
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_segment(
                    spell,
                    { previous.x, previous.y + 0.4f * size, previous.z },
                    { point.x, point.y + 0.4f * size, point.z },
                    0.35f * size,
                    glow
                );
            }
            previous = point;
        }
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + state->height * part.t);
        const f32 size = 0.3f + (state->size_end - 0.3f) * part.t;
        const f32 alpha = particle_spell_bell(part.t, 0.25f, 0.6f);
        if (part.number % 3 == 0) {
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_glow(spell, { position.x, position.y + 0.8f * part.t, position.z }, 0.03f, alpha);
        } else {
            particle_spell_pen_lit(spell, state->color_end, 0.7f);
            particle_spell_put(spell, position, size, 0.55f * alpha);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.7f);
}

inline
void particle_spell_light_rays(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);

    // Same direction as the light of a high sun
    CONSTEXPR f32 SLANT = 0.35f;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 ground = particle_spell_in_area(spell, h);
        const f32 light = 0.65f + 0.35f * particle_wave(
            spell->time,
            state->blink * particle_spell_random(h, 1, 0.6f, 1.4f),
            particle_random(h, 6)
        );
        particle_spell_pen(spell, particle_random(h, 7));
        particle_spell_segment(
            spell, { ground.x, -0.2f, ground.z }, { ground.x + SLANT * state->height, state->height, ground.z },
            state->size_start * particle_spell_random(h, 2, 0.4f, 1.0f), light, PARTICLE_SPRITE_STRIP
        );
        if (i < 2) {
            particle_spell_light(spell, { ground.x, 0.7f, ground.z }, light);
        }
    }

    // Dust in the light, brighter than the rays
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 12.0f, state->life, i, &part); ++i) {
        const f32 height = 0.7f * state->height * particle_random(part.hash, 5);
        v3_f32 position = particle_spell_in_area(spell, part.hash, height - 0.05f * part.age);
        position.x += SLANT * height + 0.2f * sinf(0.7f * part.age + 6.0f * particle_random(part.hash, 8));
        position.y = oms_max(position.y, 0.02f);
        position.z += 0.2f * sinf(0.5f * part.age + 6.0f * particle_random(part.hash, 9));
        particle_spell_pen(spell, 0.0f, 1.8f);
        particle_spell_glow(spell, position, state->size_end, 2.0f * particle_spell_bell(part.t, 0.25f, 0.3f));
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_stones(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 bob = particle_wave(spell->time, 0.22f, particle_random(h, 8));
        const v3_f32 position = vec3_cylindrical(
            (turn + (f32) i / (f32) count) * OMS_TWO_PI_F32,
            spell->radius,
            state->height * particle_spell_random(h, 5, 0.6f, 1.1f) + 0.12f * bob
        );
        const f32 size = state->size_start * particle_spell_random(h, 1, 0.7f, 1.4f);
        const f32 light = 0.7f + 0.3f * particle_wave(spell->time, state->blink, particle_random(h, 9));

        // A flat stone + a smaller one below it
        const f32 spin = 0.02f * (f32) fmod(spell->time, 5000.0) * particle_spell_random(h, 2, 0.4f, 1.0f);
        particle_spell_pen_lit(spell, 0x7C7A80, 1.4f);
        particle_spell_cube(spell, position, size, h, spin, 1.0f);
        particle_spell_cube(
            spell,
            { position.x + 0.5f * size, position.y - 1.1f * size, position.z },
            0.45f * size,
            h + 1,
            -spin,
            1.0f
        );

        // The rune looks to the outside
        const v3_f32 outside = vec3_cylindrical((turn + (f32) i / (f32) count) * OMS_TWO_PI_F32, 1.0f, 0.0f);
        particle_spell_pen(spell, 0.3f, light);
        particle_spell_plane(
            spell, { position.x + 1.05f * size * outside.x, position.y, position.z + 1.05f * size * outside.z },
            outside, { 0.0f, 1.0f, 0.0f }, 1.1f * size, 0.0f, light, PARTICLE_SPRITE_RUNES
        );
        particle_spell_pen(spell, 1.0f, light);
        particle_spell_segment(
            spell,
            { position.x, 0.02f, position.z },
            { position.x, position.y - size, position.z },
            0.6f * size,
            0.35f * light,
            PARTICLE_SPRITE_PILLAR
        );
        particle_spell_light(spell, position, 0.4f * light);
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 14.0f, state->life, i, &part); ++i) {
        const v3_f32 position = vec3_cylindrical(
            particle_random(part.hash, 6) * OMS_TWO_PI_F32,
            spell->radius * particle_spell_random(part.hash, 7, 0.7f, 1.2f),
            state->height * part.t
        );
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_glow(spell, position, state->size_end, particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_pen(spell, 1.0f, 0.8f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.2f * spell->radius, -turn, 0.0f, 0.7f, PARTICLE_SPRITE_RUNES);
}

inline
void particle_spell_black_hole(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const v3_f32 center = { 0.0f, state->height, 0.0f };
    const f32 core = state->size_start;
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));

    // Tilted disc
    static const v3_f32 NORMAL = { 0.0f, 0.866f, 0.5f };
    static const v3_f32 FORWARD = { 0.0f, -0.5f, 0.866f };
    static const v3_f32 SIDE = { 1.0f, 0.0f, 0.0f };
    f32 sin_a;
    f32 cos_a;
    SINCOSF(turn * OMS_TWO_PI_F32, sin_a, cos_a);
    const v3_f32 forward = {
        FORWARD.x * cos_a + SIDE.x * sin_a, FORWARD.y * cos_a + SIDE.y * sin_a, FORWARD.z * cos_a + SIDE.z * sin_a
    };
    particle_spell_pen(spell, 0.6f);
    particle_spell_plane(spell, center, NORMAL, forward, spell->radius, 0.0f, 0.8f, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_plane(spell, center, NORMAL, forward, 1.7f * core, 0.0f, 0.9f, PARTICLE_SPRITE_RING);

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        // Faster near the center
        const f32 distance = core + (1.5f * spell->radius - core) * powf(1.0f - part.t, 0.8f);
        const f32 angle = (particle_random(part.hash, 6) + 0.9f * part.t * part.t + 0.3f * part.t) * OMS_TWO_PI_F32;
        const f32 height = 0.25f * particle_spell_random(part.hash, 7, -1.0f, 1.0f) * (1.0f - part.t);
        SINCOSF(angle, sin_a, cos_a);
        const v3_f32 position = {
            center.x + (SIDE.x * sin_a + FORWARD.x * cos_a) * distance + NORMAL.x * height,
            center.y + (SIDE.y * sin_a + FORWARD.y * cos_a) * distance + NORMAL.y * height,
            center.z + (SIDE.z * sin_a + FORWARD.z * cos_a) * distance + NORMAL.z * height
        };
        const f32 stretch = 0.03f + 0.1f * part.t;
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, 1.0f - part.t, 1.2f);
        particle_spell_line(
            spell, position,
            {
                (SIDE.x * cos_a - FORWARD.x * sin_a) * stretch,
                (SIDE.y * cos_a - FORWARD.y * sin_a) * stretch,
                (SIDE.z * cos_a - FORWARD.z * sin_a) * stretch
            },
            state->size_end, particle_spell_ramp(part.t, 0.0f, 0.2f), PARTICLE_FLAG_FLAME
        );
    }

    // The bright border is behind the black sphere
    particle_spell_pen(spell, 0.0f, 0.9f);
    particle_spell_put(spell, center, 1.9f * core, 0.9f);
    for (int32 i = 0; i < 3; ++i) {
        spell->pen[i] = 0.0f;
    }
    spell->pen_flags = 0;
    Particle* const sphere = particle_spell_put(spell, center, core, 2.0f, PARTICLE_FLAG_SOLID);
    if (sphere) {
        // The particles are sorted by their distance
        for (int32 i = 0; i < 3; ++i) {
            sphere->position[i] += 0.02f * (spell->camera[i] - sphere->position[i]);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.4f * state->height, 0.0f }, 0.8f);
}

inline
void particle_spell_whirlwind(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 level = part.t;
        const f32 radius = spell->radius * (0.12f + 0.88f * powf(level, 1.4f))
            * particle_spell_random(part.hash, 7, 0.8f, 1.05f);

        // The foot turns faster, the whole funnel sways
        const f32 angle = (particle_random(part.hash, 6) + state->turns * part.age * (1.8f - level)) * OMS_TWO_PI_F32;
        const f32 sway = 0.18f * spell->radius * level;
        const v3_f32 position = vec3_cylindrical(angle, radius, 0.05f + state->height * level);
        const v3_f32 moved = {
            position.x + sway * particle_wave(spell->time, 0.31f, 0.6f * level), position.y,
            position.z + sway * particle_wave(spell->time, 0.23f, 0.6f * level + 0.3f)
        };
        if (part.number % 9 == 0) {
            particle_spell_pen_lit(spell, 0x7C6A50);
            particle_spell_cube(
                spell,
                moved,
                0.035f * particle_spell_random(part.hash, 1, 0.6f, 1.5f),
                part.hash,
                2.0f * part.age,
                1.0f
            );
        } else {
            particle_spell_pen(spell, particle_random(part.hash, 8));
            particle_spell_put(
                spell,
                moved,
                state->size_start + (state->size_end - state->size_start) * level,
                particle_spell_bell(level, 0.08f, 0.35f)
            );
        }
    }
    particle_spell_leave(spell, 0.0f);

    // Ribbons of wind around the funnel
    for (int32 ribbon = 0; ribbon < 3; ++ribbon) {
        v3_f32 previous = {};
        const f64 rounds = spell->time * (f64) state->turns;
        const f32 turn = (f32) (rounds - floor(rounds)) + (f32) ribbon / 3.0f;
        for (int32 k = 0; k <= 26; ++k) {
            const f32 level = (f32) k / 26.0f;
            const f32 sway = 0.18f * spell->radius * level;
            v3_f32 point = vec3_cylindrical(
                (turn - 1.3f * level) * OMS_TWO_PI_F32,
                1.08f * spell->radius * (0.12f + 0.88f * powf(level, 1.4f)),
                0.05f + state->height * level
            );
            point.x += sway * particle_wave(spell->time, 0.31f, 0.6f * level);
            point.z += sway * particle_wave(spell->time, 0.23f, 0.6f * level + 0.3f);
            if (k > 0) {
                particle_spell_pen(spell, 0.0f, 1.3f);
                particle_spell_segment(spell, previous, point, 0.06f, 0.6f * particle_spell_bell(level, 0.1f, 0.4f));
            }
            previous = point;
        }
    }

    // Dust at the foot
    for (int32 i = 0; particle_spell_stream(spell, 2, 14.0f, 0.9f, i, &part); ++i) {
        const f32 size = 0.18f + 0.2f * part.t;
        particle_spell_pen(spell, 1.0f);
        particle_spell_put(
            spell,
            vec3_cylindrical(
                (particle_random(part.hash, 6) + 0.4f * part.t) * OMS_TWO_PI_F32,
                0.3f + 0.6f * spell->radius * part.t,
                0.8f * size
            ),
            size,
            0.7f * particle_spell_bell(part.t, 0.15f, 0.6f)
        );
    }
    particle_spell_leave(spell, 0.0f);
}

#endif
