/**
 * Skills of the water
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_WATER_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_WATER_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"

inline
void particle_skill_tidal_wave(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.8f);
    const f32 size = particle_spell_bell(cast->t, 0.25f, 0.25f);
    const f32 front = state->height * cast->t;
    const f32 top = 1.6f * spell->radius * 0.6f * size;
    const int32 columns = oms_clamp(particle_spell_amount(spell), 4, 40);
    for (int32 i = 0; i < columns; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = 2.0f * ((f32) i + 0.5f) / (f32) columns - 1.0f;
        const f32 x = place * spell->radius;
        const f32 level = top * (1.0f - 0.45f * place * place) * (0.92f + 0.08f * particle_wave(
            spell->time,
            0.9f,
            3.0f * place
        ));
        const f32 z = front - 0.7f * place * place;
        const f32 width = oms_max(2.4f * spell->radius / (f32) columns, 0.32f * level);

        // Back, front + the crest that breaks over: overlapping balls of water look like one surface
        const v3_f32 points[7] = {
            { x, 0.10f * level, z - 0.75f * level }, { x, 0.35f * level, z - 0.45f * level }, { x, 0.62f * level, z - 0.22f * level },
            { x, 0.12f * level, z - 0.10f * level }, { x, 0.38f * level, z - 0.02f * level },
            { x, 0.66f * level, z + 0.06f * level }, { x, 0.86f * level, z + 0.20f * level }
        };
        for (int32 k = 0; k < 7; ++k) {
            const uint32 ball = particle_spell_hash(h, k + 20);
            const f32 light = points[k].y / oms_max(level, 0.01f);
            particle_spell_pen(
                spell,
                1.0f - 0.75f * light * light,
                0.42f + 0.12f * particle_wave(spell->time, 0.7f, particle_random(ball, 1))
            );
            spell->pen_flags = 0;
            particle_spell_put(
                spell,
                points[k],
                width * particle_spell_random(ball, 2, 0.85f, 1.15f),
                0.9f * fade * oms_min(2.0f * size, 1.0f)
            );
        }
        particle_spell_pen_lit(spell, 0xF4FCFF, 1.7f);
        for (int32 k = 0; k < 4; ++k) {
            const uint32 foam = particle_spell_hash(h, k + (int32) (spell->time * 9.0 + (f64) i) % 64);
            particle_spell_put(
                spell, {
                    x + particle_spell_random(foam, 1, -0.15f, 0.15f),
                    points[6].y + particle_spell_random(foam, 2, -0.10f, 0.22f),
                    points[6].z + particle_spell_random(foam, 3, -0.1f, 0.2f)
                },
                0.16f, 0.75f * fade * size
            );
        }
        particle_spell_put(spell, { x, 0.15f, z + 0.25f * level }, 0.3f, 0.6f * fade * size);
    }
    for (int32 i = 0; i < 40; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 500);
        const f32 start = 0.9f * state->life * (f32) i / 40.0f;
        const f32 age = cast->age - start;
        if (age < 0.0f || age > 0.7f) {
            continue;
        }
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            {
                particle_spell_random(h, 1, -1.0f, 1.0f) * spell->radius,
                0.8f * top,
                state->height * start / state->life + 0.3f
            },
            { particle_spell_random(h, 2, -0.5f, 0.5f), 1.6f, 2.4f }, state->gravity, age, &flight
        );
        particle_spell_pen_lit(spell, 0xD8F2FF, 1.7f);
        particle_spell_put(spell, position, 0.04f, 1.0f - age / 0.7f, PARTICLE_FLAG_SOLID);
    }
}

inline
void particle_skill_geyser(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 warn = 0.18f * state->life;
    const f32 active = particle_spell_ramp(cast->age, warn, warn + 0.12f)
        * (1.0f - particle_spell_ramp(cast->t, 0.7f, 0.85f));
    const f32 level = state->height * active * (0.93f + 0.07f * particle_wave(spell->time, 2.7f, 0.0f));

    // Bubbling water before it
    particle_spell_pen(spell, 0.8f, 0.7f);
    particle_spell_ground(
        spell,
        {},
        spell->radius * particle_spell_bell(cast->t, 0.12f, 0.15f),
        0.5f * cast->age,
        0.0f,
        0.8f,
        PARTICLE_SPRITE_SWIRL
    );
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 0.6f - 0.3f * (f32) i, 0.75f);
        particle_spell_segment(
            spell,
            {},
            { 0.0f, level * (1.0f - 0.07f * (f32) i), 0.0f },
            spell->radius * (0.52f - 0.15f * (f32) i),
            active > 0.0f ? 0.85f : 0.0f,
            PARTICLE_SPRITE_PILLAR
        );
    }
    const int32 count = oms_min(particle_spell_amount(spell), 420);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - warn - 0.55f * state->life * (f32) i / (f32) count;
        if (age < 0.0f || age > 1.6f) {
            continue;
        }

        const v3_f32 side = vec3_cylindrical(
            particle_random(h, 1) * OMS_TWO_PI_F32,
            particle_spell_random(h, 2, 0.2f, 1.3f),
            0.0f
        );
        const f32 speed = sqrtf(2.0f * oms_max(state->gravity, 0.5f) * state->height)
            * particle_spell_random(h, 3, 0.75f, 1.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            { 0.1f * side.x, 0.05f, 0.1f * side.z },
            { side.x, speed, side.z },
            state->gravity,
            age,
            &flight
        );
        particle_spell_pen_lit(spell, i & 1 ? 0xD0F0FF : 0x90CCF0, 1.6f);
        particle_spell_line(
            spell,
            position,
            { 0.0f, 0.02f * (speed - state->gravity * age), 0.0f },
            state->size_start * particle_spell_random(h, 4, 0.6f, 1.2f),
            0.9f * (1.0f - particle_spell_ramp(age, 1.1f, 1.6f)),
            PARTICLE_FLAG_SOLID
        );
        if (i % 6 == 0) {
            particle_spell_pen_lit(spell, 0xF0FAFF);
            particle_spell_put(
                spell,
                { position.x, oms_max(position.y, 0.3f), position.z },
                0.3f + 0.3f * age,
                0.3f * (1.0f - age / 1.6f)
            );
        }
    }
}

inline
void particle_skill_whirlpool(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f))
        * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 1.0f - 0.4f * (f32) i, 0.6f);
        spell->pen_flags = 0;
        particle_spell_ground(
            spell,
            { 0.0f, 0.02f * (f32) i, 0.0f },
            spell->radius * open * (1.0f - 0.22f * (f32) i),
            (2.0f + (f32) i) * cast->age,
            0.0f,
            0.95f,
            PARTICLE_SPRITE_SWIRL
        );
    }

    // Arms of foam that run into the center
    for (int32 i = 0; i < 88; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 t = (f32) (i / 4) / 21.0f;
        const v3_f32 foam = vec3_cylindrical(
            3.2f * cast->age + 0.25f * (f32) (i % 4) * OMS_TWO_PI_F32 + 3.4f * t
                + particle_spell_random(h, 1, -0.1f, 0.1f),
            spell->radius * open * (1.0f - 0.9f * t), 0.08f + 0.10f * (1.0f - t)
        );
        particle_spell_pen_lit(spell, 0xF0FAFF, 1.7f);
        particle_spell_put(spell, foam, (0.16f - 0.11f * t) * particle_spell_random(h, 2, 0.7f, 1.3f), 0.6f * open);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
        const f32 distance = spell->radius * (1.1f - part.t);
        const v3_f32 position = vec3_cylindrical(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 4.0f * part.age + 2.0f * part.t * part.t, distance,
            0.15f + state->height * particle_random(part.hash, 2) * part.t * (1.0f - part.t) * 4.0f
        );
        particle_spell_pen_lit(spell, 0xD8F2FF, 1.7f);
        particle_spell_put(
            spell,
            position,
            state->size_start * particle_spell_random(part.hash, 3, 0.6f, 1.2f),
            0.9f * open * particle_spell_bell(part.t, 0.1f, 0.2f),
            PARTICLE_FLAG_SOLID
        );
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_skill_water_prison(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.4f));
    const f32 burst = 0.86f * state->life;
    const v3_f32 center = { 0.0f, 0.55f * state->height + 0.04f * particle_wave(spell->time, 0.5f, 0.0f), 0.0f };
    if (cast->age < burst) {
        const f32 size = spell->radius * grow * (1.0f + 0.03f * particle_wave(spell->time, 1.3f, 0.0f));
        particle_spell_pen(spell, 1.0f, 0.55f);
        spell->pen_flags = 0;
        particle_spell_put(spell, center, 1.02f * size, 0.38f, PARTICLE_FLAG_SOLID);
        particle_spell_pen(spell, 0.6f, 1.0f);
        spell->pen_flags = 0;
        particle_spell_put(spell, center, size, 1.0f, PARTICLE_FLAG_BUBBLE);

        // Currents on the surface
        CONSTEXPR int32 POINTS = 12;
        v3_f32 points[POINTS];
        for (int32 i = 0; i < 4; ++i) {
            const f32 level = 0.75f * (0.5f - (f32) i / 3.0f) * 1.6f;
            for (int32 k = 0; k < POINTS; ++k) {
                const f32 t = (f32) k / (f32) (POINTS - 1);
                const f32 y = oms_clamp(level + 0.15f * sinf(5.0f * t + (f32) i), -0.95f, 0.95f);
                points[k] = vec3_fma(
                    center,
                    vec3_cylindrical(
                        (i & 1 ? 1.8f : -1.5f) * cast->age + 2.4f * t + 1.7f * (f32) i,
                        sqrtf(1.0f - y * y),
                        y
                    ),
                    1.01f * size
                );
            }
            particle_spell_pen(spell, 0.0f, 0.8f);
            particle_spell_rope(spell, points, POINTS, 0.05f, 0.02f, 0.6f, PARTICLE_SPRITE_BEAM);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
            const v3_f32 side = vec3_cylindrical(
                particle_random(part.hash, 1) * OMS_TWO_PI_F32,
                0.55f * size * particle_random(part.hash, 2),
                0.0f
            );
            particle_spell_pen(spell, 0.0f, 0.8f);
            spell->pen_flags = 0;
            particle_spell_put(
                spell,
                { side.x, center.y + size * (1.3f * part.t - 0.65f), side.z },
                0.05f * particle_spell_random(part.hash, 3, 0.5f, 1.3f),
                particle_spell_bell(part.t, 0.2f, 0.1f),
                PARTICLE_FLAG_BUBBLE
            );
        }
        particle_spell_leave(spell, 0.0f);
    }
    const f32 age = cast->age - burst;
    for (int32 i = 0; i < 50 && age >= 0.0f; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 way = particle_random_direction(h, -1.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            vec3_fma(center, way, 0.9f * spell->radius),
            { 1.8f * way.x, 1.8f * way.y, 1.8f * way.z },
            state->gravity,
            age,
            &flight
        );
        particle_spell_pen_lit(spell, 0xB8E4FF, 1.7f);
        particle_spell_put(spell, position, 0.05f, 1.0f - age / (state->life - burst), PARTICLE_FLAG_SOLID);
    }
    particle_spell_light(spell, center, 0.4f);
}

#endif
