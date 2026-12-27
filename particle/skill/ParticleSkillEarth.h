/**
 * Skills of the earth: earthquakes, stones, lava
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_EARTH_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_EARTH_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"

// Earth
inline
void particle_skill_earthquake(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.5f));

    // Dark cracks with a bit of light from below
    particle_spell_pen_lit(spell, 0x1C140E, 0.5f);
    particle_spell_ground(spell, {}, spell->radius * open, 0.4f, 1.0f, fade, PARTICLE_SPRITE_CRACKS);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.9f * spell->radius * open,
        1.9f,
        1.0f,
        fade,
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.02f, 0.0f },
        0.8f * spell->radius * open,
        3.0f,
        1.0f,
        0.55f * fade,
        PARTICLE_SPRITE_CRACKS
    );

    // Slabs that are pushed out of the ground
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    const f32 shocks = 2.2f;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 base = particle_spell_in_area(spell, h);
        const f32 distance = sqrtf(base.x * base.x + base.z * base.z) / spell->radius;
        const f32 start = 0.45f * distance;
        if (cast->age < start) {
            continue;
        }

        if (i % 4 == 0) {
            const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.15f)) * fade;
            const f32 length = state->height * particle_spell_random(h, 1, 0.4f, 1.0f);
            const v3_f32 lean = particle_random_direction(h, 0.0f);
            particle_spell_pen_lit(spell, i & 8 ? 0x8A7A64 : 0x6C5E4C);
            particle_spell_segment(
                spell,
                { base.x, length * (rise - 1.0f), base.z },
                { base.x + 0.5f * lean.x * length, length * rise, base.z + 0.5f * lean.z * length },
                state->size_start * particle_spell_random(h, 2, 0.8f, 1.4f),
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
        } else {
            // Stones jump with every shock
            const f32 beat = cast->age * shocks + particle_random(h, 3) * 0.35f;
            const f32 t = beat - floorf(beat);
            const f32 size = 0.07f * particle_spell_random(h, 4, 0.5f, 1.5f);
            particle_spell_pen_lit(spell, i & 1 ? 0x8A7A64 : 0x5E4E3C);
            particle_spell_cube(
                spell,
                {
                    base.x,
                    size * 0.6f + 1.6f * t * (1.0f - t) * particle_spell_random(h, 5, 0.3f, 1.0f) * fade,
                    base.z
                },
                size,
                h,
                0.5f * (floorf(beat) + t),
                fade
            );
        }
    }

    // Dust of every shock
    const f32 wave = cast->age * shocks;
    particle_spell_dust(
        spell,
        0x9A8468,
        particle_spell_hash(cast->hash, (int32) wave),
        18,
        1.1f * spell->radius,
        0.5f,
        oms_max(wave - floorf(wave), 0.01f),
        0.45f * fade
    );
    particle_spell_light(spell, { 0.0f, 0.2f, 0.0f }, 0.35f * open * fade);
}

inline
void particle_skill_fissure(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.8f);
    const int32 count = oms_clamp(particle_spell_amount(spell), 4, 40);
    v3_f32 previous = {};
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 t = ((f32) i + 1.0f) / (f32) count;
        const f32 start = 0.6f * t;
        const f32 age = cast->age - start;
        if (age < 0.0f) {
            break;
        }

        // The crack is a jagged line, the front runs away from the caster
        const v3_f32 position = { particle_spell_random(h, 1, -0.22f, 0.22f), 0.0f, state->height * t };
        const f32 open = particle_spell_ramp(age, 0.0f, 0.2f);
        const f32 width = spell->radius * open;
        const v3_f32 from = { previous.x, PARTICLE_SPELL_GROUND, previous.z };
        const v3_f32 to = { position.x, PARTICLE_SPELL_GROUND, position.z };
        particle_spell_pen(spell, 0.7f, 1.1f);
        particle_spell_segment(spell, from, to, 0.55f * width, fade);
        particle_spell_pen(spell, 0.1f, 1.5f);
        particle_spell_segment(
            spell,
            { from.x, from.y + 0.01f, from.z },
            { to.x, to.y + 0.01f, to.z },
            0.25f * width,
            fade
        );
        particle_spell_pen(spell, 0.9f);
        particle_spell_segment(
            spell,
            position,
            { position.x, 1.1f * particle_spell_random(h, 2, 0.6f, 1.0f), position.z },
            0.3f,
            0.6f * fade * open,
            PARTICLE_SPRITE_PILLAR
        );

        // Edges
        for (int32 side = -1; side <= 1; side += 2) {
            const f32 length = 0.55f * particle_spell_random(h, 5 + side, 0.6f, 1.2f);
            const f32 rise = particle_spell_ease(open) * fade;
            const f32 x = position.x + (f32) side * (0.3f + 0.3f * width);
            particle_spell_pen_lit(spell, side > 0 ? 0x5C4C40 : 0x4A3C34);
            particle_spell_segment(
                spell,
                { x, length * (rise - 1.0f), position.z },
                { x + (f32) side * 0.6f * length, length * rise, position.z + 0.15f },
                0.17f,
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
        }
        particle_spell_pieces(spell, 0x6A5848, position, h, 3, 2.6f, 0.05f, age, 1.1f);
        if (i % 3 == 0) {
            particle_spell_light(spell, { position.x, 0.4f, position.z }, 0.7f * fade);
        }
        previous = position;
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 40.0f, 0.9f, i, &part); ++i) {
        const f32 z = state->height * particle_random(part.hash, 1);
        const f32 alpha = cast->age > 0.6f * z / state->height ? fade : 0.0f;
        particle_spell_pen(spell, part.t);
        particle_spell_flame(
            spell,
            { particle_spell_random(part.hash, 2, -0.25f, 0.25f), 0.1f + 0.9f * part.t, z },
            0.16f * (1.1f - part.t),
            alpha * particle_spell_bell(part.t, 0.1f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_skill_ground_slam(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // The rocks run forwards in a cone, every row disappears after a short time
    CONSTEXPR int32 ROWS = 7;
    for (int32 row = 0; row < ROWS; ++row) {
        const f32 t = ((f32) row + 1.0f) / (f32) ROWS;
        const f32 age = cast->age - 0.55f * t;
        const f32 up = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.1f))
            * (1.0f - particle_spell_ramp(age, 0.5f, 0.9f));
        if (age < 0.0f) {
            break;
        }

        const int32 count = row + 2;
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, row * 16 + i);
            const f32 angle = 0.55f * (2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f)
                + particle_spell_random(h, 1, -0.05f, 0.05f);
            const v3_f32 base = vec3_cylindrical(angle, state->height * t, 0.0f);
            const v3_f32 out = vec3_cylindrical(angle + particle_spell_random(h, 4, -0.5f, 0.5f), 0.5f, 0.0f);
            const f32 length = spell->radius * (0.4f + 0.6f * t) * particle_spell_random(h, 2, 0.7f, 1.2f);
            if (up > 0.0f) {
                particle_spell_pen(spell, particle_random(h, 3));
                particle_spell_segment(
                    spell,
                    { base.x, length * (up - 1.0f), base.z },
                    { base.x + out.x * length, length * up, base.z + out.z * length },
                    state->size_start * (0.6f + 0.6f * t),
                    1.0f,
                    PARTICLE_SPRITE_SPIKE
                );
            }
            particle_spell_pieces(spell, 0x7A6A56, { base.x, 0.05f, base.z }, h, 3, 2.4f, 0.045f, age, 1.0f);
            particle_spell_pen_lit(spell, 0x9A8468);
            particle_spell_put(
                spell,
                { base.x, 0.25f + 0.5f * age, base.z },
                0.3f + 0.5f * age,
                0.45f * (1.0f - particle_spell_ramp(age, 0.0f, 0.9f))
            );
        }
    }
    particle_spell_pen_lit(spell, 0x1C140E, 0.5f);
    particle_spell_ground(spell, {}, 1.3f, 0.0f, 1.0f, particle_skill_fade(cast, 0.7f), PARTICLE_SPRITE_CRACKS);
}

inline
void particle_skill_boulder(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 roll = 0.65f * state->life;
    const f32 size = spell->radius;
    const f32 t = particle_spell_ramp(cast->age, 0.0f, roll);
    const v3_f32 position = { 0.0f, size * (0.95f + 0.12f * fabsf(sinf(7.0f * t * OMS_PI_F32))), state->height * t };
    if (cast->age < roll) {
        // One rock out of many stones, all of them turn around the x axis
        const f32 angle = position.z / size;
        f32 sin_a;
        f32 cos_a;
        SINCOSF(angle, sin_a, cos_a);
        const int32 count = oms_min(particle_spell_amount(spell), 80);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 y = 1.0f - 2.0f * ((f32) i + 0.5f) / (f32) count;
            const v3_f32 side = vec3_cylindrical((f32) i * 2.39996f, sqrtf(1.0f - y * y), y);
            const v3_f32 turned = { side.x, side.y * cos_a - side.z * sin_a, side.y * sin_a + side.z * cos_a };
            particle_spell_pen(spell, particle_random(h, 1), particle_spell_random(h, 2, 0.8f, 1.1f));
            Particle* const stone = particle_spell_put(
                spell,
                vec3_fma(position, turned, 0.62f * size),
                0.62f * size * particle_spell_random(h, 3, 0.8f, 1.1f),
                particle_spell_ramp(cast->age, 0.0f, 0.12f),
                particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE)
            );
            if (stone) {
                stone->params[0] = angle + particle_random(h, 4);
                stone->params[3] = 3.0f * particle_random(h, 5);
            }
        }
    }

    // Dust behind it
    for (int32 i = 0; i < 26; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 200);
        const f32 start = roll * (f32) i / 26.0f;
        const f32 age = cast->age - start;
        if (age >= 0.0f && age < 1.0f) {
            particle_spell_pen_lit(spell, 0x9A8468);
            particle_spell_put(
                spell,
                {
                    particle_spell_random(h, 1, -0.6f, 0.6f) * size,
                    0.15f + 0.5f * age,
                    state->height * start / roll - 0.3f
                },
                0.2f + 0.5f * age,
                0.45f * (1.0f - age)
            );
        }
    }
    const v3_f32 end = { 0.0f, size, state->height };
    particle_spell_pieces(
        spell,
        state->color_start,
        end,
        cast->hash,
        40,
        4.0f,
        0.28f * size,
        cast->age - roll,
        state->life - roll
    );
    particle_spell_pieces(
        spell,
        state->color_end,
        end,
        cast->hash + 7U,
        30,
        5.0f,
        0.12f * size,
        cast->age - roll,
        state->life - roll
    );
}

inline
void particle_skill_stone_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 edge = state->size_start;
    const int32 columns = oms_clamp((int32) (2.0f * spell->radius / edge), 1, 24);
    const int32 rows = oms_clamp((int32) (state->height / edge), 1, 12);
    const f32 sink = particle_spell_ramp(cast->t, 0.86f, 1.0f);
    for (int32 x = 0; x < columns; ++x) {
        const uint32 h = particle_spell_hash(cast->hash, x);
        const f32 away = fabsf((f32) x + 0.5f - 0.5f * (f32) columns) / (0.5f * (f32) columns);
        const f32 start = 0.35f * away;
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.3f)) * (1.0f - sink);
        const f32 left = ((f32) x + 0.5f - 0.5f * (f32) columns) * edge;
        const int32 own = rows - (away > 0.6f && (h & 1) ? 1 : 0);
        for (int32 y = 0; y < own && rise > 0.0f; ++y) {
            const uint32 stone = particle_spell_hash(h, y);
            const f32 level = ((f32) y + 0.5f) * edge - (1.0f - rise) * (f32) own * edge;
            if (level < -0.5f * edge) {
                continue;
            }
            particle_spell_pen(spell, particle_random(stone, 1), particle_spell_random(stone, 2, 1.2f, 1.5f));
            particle_skill_block(
                spell,
                { left, level, particle_spell_random(stone, 3, -0.06f, 0.06f) },
                1.02f * edge,
                1.0f
            );
        }
        particle_spell_pieces(spell, 0x6A5848, { left, 0.05f, 0.25f }, h, 5, 2.0f, 0.045f, cast->age - start, 0.9f);
        const f32 dust = particle_spell_ramp(cast->age, start, start + 0.9f);
        particle_spell_pen_lit(spell, 0x9A8468);
        particle_spell_put(
            spell,
            { left, 0.2f + 0.3f * dust, 0.35f },
            0.3f + 0.3f * dust,
            dust > 0.0f ? 0.5f * (1.0f - dust) : 0.0f
        );
        particle_spell_put(
            spell,
            { left, 0.2f + 0.3f * dust, -0.35f },
            0.3f + 0.3f * dust,
            dust > 0.0f ? 0.5f * (1.0f - dust) : 0.0f
        );
    }
}

inline
void particle_skill_volcano(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f))
        * (1.0f - particle_spell_ramp(cast->t, 0.9f, 1.0f));
    const f32 active = particle_spell_ramp(cast->t, 0.1f, 0.16f) * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.85f));
    const f32 top = 0.55f * state->height;

    // Cone out of rocks
    for (int32 i = 0; i < 26; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / 26.0f * OMS_TWO_PI_F32;
        const v3_f32 base = vec3_cylindrical(angle, 0.55f * spell->radius, -0.05f);
        const v3_f32 end = vec3_cylindrical(
            angle,
            0.16f * spell->radius,
            top * rise * particle_spell_random(h, 1, 0.85f, 1.1f)
        );
        particle_spell_pen_lit(spell, i & 1 ? 0x3C322C : 0x54463C);
        particle_spell_segment(
            spell,
            base,
            end,
            0.24f * spell->radius,
            rise > 0.0f ? 1.0f : 0.0f,
            PARTICLE_SPRITE_SPIKE
        );
        if (i % 5 == 0) {
            particle_spell_pen(spell, 0.6f, 1.2f);
            particle_spell_segment(
                spell,
                vec3_cylindrical(angle, 0.66f * spell->radius, 0.03f),
                vec3_cylindrical(angle, 0.24f * spell->radius, top * rise),
                0.05f,
                active
            );
        }
    }

    // Lava that is thrown out
    const int32 count = oms_min(particle_spell_amount(spell), 120);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 age = cast->age - state->life * (0.12f + 0.62f * (f32) i / (f32) count);
        if (age < 0.0f || age > 1.7f) {
            continue;
        }

        const v3_f32 side = vec3_cylindrical(
            particle_random(h, 1) * OMS_TWO_PI_F32,
            particle_spell_random(h, 2, 0.3f, 1.5f),
            0.0f
        );
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            { 0.0f, top, 0.0f },
            { side.x, particle_spell_random(h, 3, 3.5f, 5.5f), side.z },
            state->gravity,
            age,
            &flight
        );
        const f32 cool = particle_spell_ramp(age, 0.4f, 1.7f);
        particle_spell_pen(spell, cool);
        particle_spell_glow(
            spell,
            { position.x, position.y + 0.05f, position.z },
            state->size_start * (1.0f - 0.5f * cool),
            1.0f - cool
        );
    }
    particle_spell_pen(spell, 0.3f, 1.3f);
    particle_spell_segment(
        spell,
        { 0.0f, 0.9f * top, 0.0f },
        { 0.0f, top + 1.3f, 0.0f },
        0.35f,
        active,
        PARTICLE_SPRITE_PILLAR
    );
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 9.0f, 2.2f, i, &part); ++i) {
        particle_spell_pen_lit(spell, 0x3A3432, 1.1f);
        particle_spell_put(
            spell,
            {
                0.3f * particle_spell_random(part.hash, 1, -1.0f, 1.0f) * part.age,
                top + 0.9f * part.age,
                0.2f * part.age
            },
            0.2f + 0.3f * part.age,
            0.5f * active * particle_spell_bell(part.t, 0.1f, 0.6f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(
        spell,
        { 0.0f, top + 0.6f, 0.0f },
        active * (0.9f + 0.1f * particle_wave(spell->time, 5.0f, 0.0f))
    );
}

inline
void particle_skill_quagmire(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f))
        * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 0.5f * (f32) i, 0.9f);
        particle_spell_ground(
            spell,
            { 0.0f, 0.01f * (f32) i, 0.0f },
            spell->radius * open * (1.0f - 0.18f * (f32) i),
            (i & 1 ? -0.12f : 0.12f) * cast->age,
            0.0f,
            1.0f,
            PARTICLE_SPRITE_SWIRL
        );
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.3f, i, &part); ++i) {
        // Bubbles grow + burst
        const v3_f32 base = particle_spell_in_area(spell, part.hash);
        const f32 grow = particle_spell_ramp(part.t, 0.0f, 0.75f);
        const f32 size = state->size_start * particle_spell_random(part.hash, 1, 0.5f, 1.2f) * grow;
        if (part.t < 0.75f) {
            particle_spell_pen(spell, 0.3f, 1.1f);
            particle_spell_put(spell, { 0.85f * base.x, 0.4f * size, 0.85f * base.z }, size, open, PARTICLE_FLAG_SOLID);
        } else {
            particle_spell_pieces(
                spell,
                state->color_start,
                { 0.85f * base.x, 0.05f, 0.85f * base.z },
                part.hash,
                4,
                1.3f,
                0.02f,
                part.age - 0.975f,
                0.32f
            );
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_clouds(spell, 0x6C7048, cast->hash, 7, 0.2f, 0.5f, 0.18f * open);
}

inline
void particle_skill_rolling_magma(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // It jumps over the ground + explodes with every contact
    CONSTEXPR int32 JUMPS = 4;
    const f32 jump = 0.78f * state->life / (f32) JUMPS;
    const f32 step = state->height / (f32) JUMPS;
    const int32 index = (int32) (cast->age / jump);
    if (index < JUMPS) {
        const f32 t = cast->age / jump - (f32) index;
        const f32 top = 1.5f - 0.25f * (f32) index;
        const v3_f32 ball = {
            0.0f,
            0.4f + 4.0f * top * t * (1.0f - t) + (index ? 0.0f : 0.7f * (1.0f - t)),
            step * ((f32) index + t)
        };
        for (int32 i = 0; i < 16; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 way = particle_random_direction(h, -1.0f);
            particle_spell_pen_lit(spell, 0x40302C);
            particle_spell_cube(
                spell,
                vec3_fma(ball, way, 0.75f * state->size_start),
                0.42f * state->size_start,
                h,
                1.2f * cast->age,
                1.0f
            );
        }
        particle_spell_pen(spell, 0.6f, 1.2f);
        particle_spell_glow(spell, ball, 1.5f * state->size_start, 0.9f);
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.45f, i, &part); ++i) {
            const f32 before = cast->age - part.age;
            if (before < 0.0f) {
                break;
            }
            const int32 own = oms_min((int32) (before / jump), JUMPS - 1);
            const f32 u = before / jump - (f32) own;
            particle_spell_pen(spell, part.t);
            particle_spell_flame(
                spell,
                {
                    particle_spell_random(part.hash, 1, -0.12f, 0.12f),
                    0.4f + 4.0f * (1.5f - 0.25f * (f32) own) * u * (1.0f - u) + (own ? 0.0f : 0.7f * (1.0f - u)),
                    step * ((f32) own + u)
                },
                0.3f * (1.0f - 0.6f * part.t),
                0.8f * (1.0f - part.t)
            );
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_light(spell, ball, 1.0f);
    }
    for (int32 i = 1; i <= JUMPS; ++i) {
        const f32 age = cast->age - jump * (f32) i;
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const v3_f32 place = { 0.0f, 0.05f, step * (f32) i };
        particle_spell_blast(spell, place, h, i == JUMPS ? 34 : 14, 0.35f, i == JUMPS ? 1.6f : 0.9f, age, 0.7f);
        particle_skill_ring(spell, { 0.0f, 0.0f, place.z }, 1.1f, age, 0.4f);
        particle_spell_sparks(spell, place, h, 14, 4.0f, age, 0.7f);
        if (age >= 0.0f) {
            particle_spell_pen(spell, 0.8f, 1.1f);
            particle_spell_ground(
                spell,
                { 0.0f, 0.0f, place.z },
                0.8f,
                (f32) i,
                1.0f,
                0.9f * (1.0f - particle_spell_ramp(age, 0.3f, 1.4f)) * particle_skill_fade(cast, 0.9f),
                PARTICLE_SPRITE_CRACKS
            );
            particle_spell_light(spell, { 0.0f, 0.5f, place.z }, 1.2f * (1.0f - particle_spell_ramp(age, 0.0f, 0.4f)));
        }
    }
}

inline
void particle_skill_ravager(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.05f, 0.1f);
    const f32 level = 0.75f + 0.08f * particle_wave(spell->time, 0.8f, 0.0f);
    const v3_f32 center = { 0.0f, level, 0.0f };
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 8);

    // A star of blades turns so fast that it leaves a disc of light
    const f32 spin = 13.0f * cast->age;
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = spin + (f32) i / (f32) count * OMS_TWO_PI_F32;
        const v3_f32 grip = vec3_cylindrical(angle, 0.12f * spell->radius, level);
        const v3_f32 tip = vec3_cylindrical(angle, spell->radius, level);
        particle_spell_pen_lit(spell, 0xC8D0DC);
        particle_spell_segment(spell, grip, tip, state->size_start, fade, PARTICLE_SPRITE_SWORD);
        for (int32 k = 1; k < 7; ++k) {
            const f32 a = angle - 0.09f * (f32) k;
            particle_spell_pen(spell, (f32) k / 6.0f);
            particle_spell_segment(
                spell,
                vec3_cylindrical(a, 0.92f * spell->radius, level),
                vec3_cylindrical(a + 0.1f, 0.92f * spell->radius, level),
                0.1f,
                fade * (0.8f - 0.12f * (f32) k),
                PARTICLE_SPRITE_BEAM
            );
        }
    }
    particle_spell_pen(spell, 0.7f, 0.8f);
    particle_spell_circle(spell, level, spell->radius, 1.4f * cast->age, 0.0f, 0.6f * fade, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_glow(spell, center, 0.25f, fade);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 50.0f, 0.5f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32;
        const v3_f32 from = vec3_cylindrical(angle, spell->radius, 0.0f);
        const v3_f32 way = vec3_cylindrical(angle + 1.1f, 1.0f, 0.0f);
        const f32 r = 2.6f * part.age;
        const f32 y = oms_max(level + 0.8f * part.age - 5.0f * part.age * part.age, 0.02f);
        particle_spell_pen(spell, part.t, 1.4f);
        particle_spell_segment(
            spell,
            { from.x + way.x * r, y, from.z + way.z * r },
            { from.x + way.x * (r + 0.16f), y, from.z + way.z * (r + 0.16f) },
            0.03f,
            fade * (1.0f - part.t)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(
        spell,
        0xA09880,
        cast->hash,
        14,
        1.2f * spell->radius,
        0.3f,
        cast->age - floorf(cast->age),
        0.4f * fade
    );
    particle_spell_light(spell, center, 0.7f * fade);
}

#endif
