/**
 * States of a figure (PARTICLE_STATUS): burning, frozen, poisoned, ...
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_STATUS_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_STATUS_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellParts.h"
#include "ParticleSpellTime.h"

inline
void particle_spell_status(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 height = state->height;
    const f32 radius = spell->radius;
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    ParticleSpellPart part;

    switch (state->variant) {
        case PARTICLE_STATUS_BURNING: {
                for (int32 i = 0; particle_spell_stream(
                    spell,
                    1,
                    4.0f * state->rate,
                    oms_min(0.7f * state->life, 1.4f),
                    i,
                    &part
                ); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    const f32 outside = 1.25f - 0.6f * part.t;
                    position = { position.x * outside, position.y + 0.7f * part.age, position.z * 1.5f * outside };
                    particle_spell_pen(spell, part.t);
                    particle_spell_flame(
                        spell, position, 1.7f * (state->size_start + (state->size_end - state->size_start) * part.t),
                        particle_spell_bell(part.t, 0.15f, 0.5f)
                    );
                }
                for (int32 i = 0; particle_spell_stream(spell, 2, 6.0f, 1.3f, i, &part); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        particle_random(part.hash, 6) * OMS_TWO_PI_F32,
                        0.5f * radius,
                        height + 0.7f * part.age
                    );
                    particle_spell_pen_lit(spell, 0x504844);
                    particle_spell_put(
                        spell,
                        position,
                        0.12f + 0.2f * part.t,
                        0.4f * particle_spell_bell(part.t, 0.2f, 0.6f)
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(
                    spell, { 0.0f, 0.6f * height, 0.0f },
                    1.0f + 0.15f * particle_wave(spell->time, 3.1f, 0.0f)
                        + 0.1f * particle_wave(spell->time, 7.3f, 0.3f)
                );
            } break;
        case PARTICLE_STATUS_FROZEN: {
                // Crystals around the feet + on the body
                CONSTEXPR int32 CRYSTALS = 16;
                for (int32 i = 0; i < CRYSTALS; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 angle = (f32) i * 2.39996f;
                    const f32 level = i < 9 ? 0.0f : particle_random(h, 5) * 0.75f * height;
                    const f32 length = (i < 9 ? 0.75f : 0.36f) * particle_spell_random(h, 1, 0.6f, 1.2f);
                    const v3_f32 base = vec3_cylindrical(angle, 0.75f * radius, level);
                    const v3_f32 tip = vec3_cylindrical(angle, 0.75f * radius + 0.55f * length, level + length);
                    particle_spell_pen(spell, 0.3f + 0.4f * particle_random(h, 7), 0.45f);
                    spell->pen_flags = 0;
                    particle_spell_segment(spell, base, tip, i < 9 ? 0.15f : 0.10f, 0.95f, PARTICLE_SPRITE_SPIKE);
                }
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.35f * state->rate, 1.8f, i, &part); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        particle_random(part.hash, 6) * OMS_TWO_PI_F32,
                        1.3f * radius,
                        height * particle_random(part.hash, 5) * (1.0f - 0.4f * part.t)
                    );
                    if (part.number & 1) {
                        particle_spell_pen(spell, 0.0f, 1.3f);
                        particle_spell_sprite(
                            spell,
                            position,
                            0.09f,
                            0.0f,
                            particle_spell_bell(part.t, 0.3f, 0.4f),
                            PARTICLE_SPRITE_STAR
                        );
                    } else {
                        particle_spell_pen_lit(spell, 0xE8F6FF);
                        particle_spell_put(spell, position, 0.22f, 0.25f * particle_spell_bell(part.t, 0.3f, 0.5f));
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.4f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_POISONED: {
                for (int32 i = 0; particle_spell_stream(
                    spell,
                    1,
                    0.5f * state->rate,
                    oms_min(1.4f * state->life, 3.0f),
                    i,
                    &part
                ); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        particle_random(part.hash, 6) * OMS_TWO_PI_F32,
                        radius * particle_spell_random(part.hash, 7, 0.6f, 1.2f),
                        height * (0.35f + 0.5f * particle_random(part.hash, 5)) + 0.5f * part.age
                    );
                    if (part.number % 3 == 0) {
                        particle_spell_pen_lit(spell, 0x5CA030);
                        particle_spell_put(
                            spell,
                            position,
                            0.16f + 0.14f * part.t,
                            0.4f * particle_spell_bell(part.t, 0.2f, 0.6f)
                        );
                    } else {
                        particle_spell_pen(spell, 1.0f, 1.2f);
                        spell->pen_flags = 0;
                        Particle* const bubble = particle_spell_put(
                            spell, position, 0.09f * particle_spell_random(part.hash, 1, 0.5f, 1.2f),
                            particle_spell_bell(part.t, 0.1f, 0.05f), PARTICLE_FLAG_BUBBLE
                        );
                        if (bubble) {
                            bubble->params[0] = particle_random(part.hash, 13);
                        }
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.6f * height, 0.0f }, 0.35f);
            } break;
        case PARTICLE_STATUS_STUNNED: {
                CONSTEXPR int32 STARS = 5;
                const f32 level = height + 0.15f;
                for (int32 i = 0; i < STARS; ++i) {
                    const f32 place = turn + (f32) i / (f32) STARS;
                    const v3_f32 position = vec3_cylindrical(
                        place * OMS_TWO_PI_F32, 0.9f * radius, level + 0.04f * sinf(place * 2.0f * OMS_TWO_PI_F32)
                    );
                    particle_spell_pen(spell, 0.3f, 1.2f);
                    particle_spell_sprite(
                        spell,
                        position,
                        0.20f,
                        2.0f * turn * OMS_TWO_PI_F32,
                        1.0f,
                        PARTICLE_SPRITE_STAR
                    );

                    // Trail along the circle
                    v3_f32 previous = position;
                    for (int32 k = 1; k <= 4; ++k) {
                        const f32 behind = place - 0.03f * (f32) k;
                        const v3_f32 point = vec3_cylindrical(
                            behind * OMS_TWO_PI_F32, 0.9f * radius, level + 0.04f * sinf(behind * 2.0f * OMS_TWO_PI_F32)
                        );
                        particle_spell_pen(spell, 1.0f);
                        particle_spell_segment(spell, previous, point, 0.035f, 0.6f * (1.0f - 0.22f * (f32) k));
                        previous = point;
                    }
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_BLESSED: {
                const f32 level = height + 0.18f + 0.03f * particle_wave(spell->time, 0.4f, 0.0f);
                particle_spell_pen(spell, 0.5f, 1.2f);
                particle_spell_circle(spell, level, 0.65f * radius, 0.0f, 0.0f, 1.0f, PARTICLE_SPRITE_RING);
                particle_spell_pen(spell, 1.0f);
                particle_spell_segment(
                    spell,
                    { 0.0f, 0.0f, 0.0f },
                    { 0.0f, height + 0.9f, 0.0f },
                    1.3f * radius,
                    0.3f,
                    PARTICLE_SPRITE_STRIP
                );
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.6f * state->rate, 1.5f, i, &part); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        (particle_random(part.hash, 6) + 0.15f * part.t) * OMS_TWO_PI_F32,
                        1.2f * radius,
                        (height + 0.2f) * (1.0f - 0.7f * part.t)
                    );
                    particle_spell_pen(spell, part.t, 1.2f);
                    particle_spell_sprite(
                        spell,
                        position,
                        0.10f,
                        0.0f,
                        particle_spell_bell(part.t, 0.2f, 0.5f),
                        PARTICLE_SPRITE_STAR
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.8f);
            } break;
        case PARTICLE_STATUS_CURSED: {
                const f32 level = height + 0.45f + 0.05f * particle_wave(spell->time, 0.35f, 0.0f);
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.8f * state->rate, 1.5f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position = { 1.4f * position.x, 0.5f * position.y + 0.8f * part.age, 1.8f * position.z };
                    if (MODULO_2(part.number, 4) == 0) {
                        particle_spell_pen(spell, part.t, 1.2f);
                        particle_spell_glow(spell, position, 0.06f, particle_spell_bell(part.t, 0.2f, 0.5f));
                    } else {
                        particle_spell_pen_lit(spell, 0x1A1024, 0.8f);
                        particle_spell_put(
                            spell,
                            position,
                            0.1f + 0.12f * part.t,
                            0.45f * particle_spell_bell(part.t, 0.2f, 0.6f)
                        );
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 0.3f, 0.9f + 0.2f * particle_wave(spell->time, 0.7f, 0.0f));
                particle_spell_sprite(spell, { 0.0f, level, 0.0f }, 0.32f, 0.0f, 1.0f, PARTICLE_SPRITE_SKULL);
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.4f);
            } break;
        case PARTICLE_STATUS_SLEEPING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 1.1f, 2.6f, i, &part); ++i) {
                    const v3_f32 position = {
                        0.15f + 0.3f * part.t + 0.08f * sinf(5.0f * part.t), height + 0.1f + 0.75f * part.t, 0.0f
                    };
                    particle_spell_pen(spell, part.t);
                    particle_spell_sprite(
                        spell, position, 0.12f + 0.14f * part.t, 0.25f * sinf(4.0f * part.t),
                        particle_spell_bell(part.t, 0.15f, 0.4f), PARTICLE_SPRITE_LETTER
                    );
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_BLEEDING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.8f * state->rate, 0.8f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, 0.8f * height);
                    position = {
                        1.2f * position.x,
                        position.y + 0.1f * height - 3.0f * part.age * part.age,
                        1.6f * position.z
                    };
                    if (position.y < 0.0f) {
                        // Stain on the ground
                        particle_spell_pen_lit(spell, 0x700810, 1.0f);
                        particle_spell_ground(
                            spell,
                            { position.x, 0.0f, position.z },
                            0.12f,
                            0.0f,
                            0.0f,
                            1.0f - part.t,
                            PARTICLE_SPRITE_SWIRL
                        );
                    } else {
                        particle_spell_pen_lit(spell, state->color_start);
                        particle_spell_line(
                            spell,
                            position,
                            { 0.0f, 0.015f + 0.05f * part.age, 0.0f },
                            0.035f,
                            1.0f,
                            PARTICLE_FLAG_SOLID
                        );
                    }
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_SHOCKED: {
                for (int32 i = 0; i < 5; ++i) {
                    const uint32 h = particle_spell_hash(
                        spell->emitter->seed + (uint32) (int64) floor(spell->time * 7.0),
                        i
                    );
                    v3_f32 from = particle_spell_body(h, height);
                    v3_f32 to = particle_spell_body(particle_spell_hash(h, 7), height);
                    from = { 1.7f * from.x, from.y, 2.2f * from.z };
                    to = { 1.7f * to.x, to.y, 2.2f * to.z };
                    particle_spell_bolt(spell, from, to, h, 0.022f, 1.0f);
                    particle_spell_pen(spell, 0.0f, 1.2f);
                    particle_spell_sprite(spell, to, 0.16f, particle_random(h, 3), 0.9f, PARTICLE_SPRITE_STAR);
                }
                particle_spell_light(
                    spell,
                    { 0.0f, 0.6f * height, 0.0f },
                    0.6f + 0.4f * particle_wave(spell->time, 6.0f, 0.0f)
                );
            } break;
        case PARTICLE_STATUS_ROOTED: {
                CONSTEXPR int32 POINTS = 10;
                for (int32 i = 0; i < 6; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 angle = ((f32) i + 0.5f * particle_random(h, 1)) / 6.0f * OMS_TWO_PI_F32;
                    v3_f32 points[POINTS];
                    for (int32 k = 0; k < POINTS; ++k) {
                        const f32 t = (f32) k / (f32) (POINTS - 1);
                        const f32 away = 1.0f - anim_ease_out_quad(particle_spell_ramp(t, 0.0f, 0.5f));
                        points[k] = vec3_cylindrical(
                            angle + (i & 1 ? 3.6f : -3.6f) * t, radius * (0.55f + 1.1f * away),
                            0.04f + 0.10f * sinf(6.0f * t) * away
                                + 0.55f * height * particle_spell_ramp(t, 0.35f, 1.0f)
                                * particle_spell_random(h, 2, 0.6f, 1.0f)
                        );
                    }
                    particle_spell_pen_lit(spell, i % 3 ? state->color_start : state->color_end);
                    particle_spell_rope(spell, points, POINTS, 0.06f, 0.02f, 1.0f);
                }
            } break;
        case PARTICLE_STATUS_SILENCED: {
                // Crossed out speech above the head
                const f32 level = height + 0.4f;
                particle_spell_pen(spell, 0.4f, 1.1f);
                for (int32 i = -1; i <= 1; ++i) {
                    particle_spell_glow(spell, { 0.12f * (f32) i, level, 0.0f }, 0.06f, 1.0f);
                }
                particle_spell_pen(spell, 1.0f, 1.2f + 0.2f * particle_wave(spell->time, 0.8f, 0.0f));
                for (int32 i = 0; i < 2; ++i) {
                    const f32 side = i ? 0.24f : -0.24f;
                    particle_spell_segment(
                        spell,
                        { -side, level - 0.2f, 0.0f },
                        { side, level + 0.2f, 0.0f },
                        0.05f,
                        1.0f
                    );
                    particle_spell_segment(
                        spell,
                        { 0.0f, level - 0.2f, -side },
                        { 0.0f, level + 0.2f, side },
                        0.05f,
                        0.35f
                    );
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_SLOWED: {
                // Slow rings sink to the ground, heavy chains around the feet
                for (int32 i = 0; i < 3; ++i) {
                    const f64 phase = spell->time * 0.45 + (f64) i / 3.0;
                    const f32 t = (f32) (phase - floor(phase));
                    particle_spell_pen(spell, t);
                    particle_spell_circle(
                        spell,
                        0.05f + 0.75f * height * (1.0f - t),
                        radius * (0.9f + 0.4f * t),
                        0.0f,
                        0.0f,
                        particle_spell_bell(t, 0.3f, 0.4f),
                        PARTICLE_SPRITE_RING
                    );
                }
                v3_f32 points[13];
                for (int32 k = 0; k < 13; ++k) {
                    points[k] = vec3_cylindrical((f32) k / 12.0f * OMS_TWO_PI_F32, 0.8f * radius, 0.10f);
                }
                particle_spell_pen_lit(spell, 0x8090A0);
                particle_spell_rope(spell, points, 13, 0.06f, 0.06f, 1.0f, PARTICLE_SPRITE_CHAIN);
                particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_HASTED: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.6f * state->rate, 0.5f, i, &part); ++i) {
                    const f32 level = height * particle_random(part.hash, 5);
                    const f32 angle = (particle_random(part.hash, 6) + 0.5f * part.t) * OMS_TWO_PI_F32;
                    const v3_f32 position = vec3_cylindrical(angle, 1.1f * radius, level);
                    const v3_f32 next = vec3_cylindrical(angle + 0.7f, 1.1f * radius, level + 0.12f);
                    particle_spell_pen(spell, part.t, 1.2f);
                    particle_spell_segment(
                        spell,
                        position,
                        next,
                        0.035f,
                        particle_spell_bell(part.t, 0.3f, 0.5f),
                        PARTICLE_SPRITE_STRIP
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 0.6f);
                particle_spell_circle(
                    spell,
                    PARTICLE_SPELL_GROUND,
                    1.5f * radius,
                    3.0f * turn,
                    0.5f,
                    0.8f,
                    PARTICLE_SPRITE_SLASH
                );
                particle_spell_circle(
                    spell,
                    2.0f * PARTICLE_SPELL_GROUND,
                    1.5f * radius,
                    3.0f * turn + 0.5f,
                    0.5f,
                    0.8f,
                    PARTICLE_SPRITE_SLASH
                );
                particle_spell_light(spell, { 0.0f, 0.3f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_ENRAGED: {
                const f32 beat = 0.75f + 0.25f * particle_wave(spell->time, 1.8f, 0.0f);
                for (int32 i = 0; particle_spell_stream(spell, 1, 1.6f * state->rate, 0.6f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position = { 1.4f * position.x, position.y + 0.9f * part.age, 1.9f * position.z };
                    particle_spell_pen(spell, part.t);
                    particle_spell_segment(
                        spell,
                        position,
                        { position.x, position.y + 0.25f, position.z },
                        0.07f,
                        0.8f * particle_spell_bell(part.t, 0.2f, 0.5f),
                        PARTICLE_SPRITE_STRIP
                    );
                }
                particle_spell_leave(spell, 0.0f);

                // Angry eyes
                particle_spell_pen(spell, 0.3f, 1.5f * beat);
                for (int32 i = 0; i < 2; ++i) {
                    const f32 side = i ? 0.09f : -0.09f;
                    particle_spell_segment(
                        spell,
                        { 0.4f * side, 0.885f * height, 0.2f },
                        { 1.5f * side, 0.92f * height, 0.2f },
                        0.035f,
                        1.0f
                    );
                }
                particle_spell_pen(spell, 1.0f, beat);
                particle_spell_circle(
                    spell,
                    PARTICLE_SPELL_GROUND,
                    1.6f * radius * beat,
                    0.0f,
                    0.0f,
                    0.8f,
                    PARTICLE_SPRITE_RING
                );
                particle_spell_light(spell, { 0.0f, 0.6f * height, 0.0f }, beat);
            } break;
        case PARTICLE_STATUS_PETRIFIED: {
                // Shell of stones, some dust trickles down
                for (int32 i = 0; i < 46; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    v3_f32 position = particle_spell_body(h, height);
                    position = { 1.15f * position.x, position.y, position.z + (i & 1 ? 0.13f : -0.13f) };
                    particle_spell_pen_lit(
                        spell,
                        i % 3 ? state->color_start : state->color_end,
                        particle_spell_random(h, 9, 1.0f, 1.5f)
                    );
                    particle_spell_cube(
                        spell,
                        position,
                        0.10f * particle_spell_random(h, 1, 0.7f, 1.3f),
                        h,
                        0.0f,
                        1.0f
                    );
                }
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.3f * state->rate, 0.9f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position.y = oms_max(position.y - 2.5f * part.age * part.age, 0.02f);
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_put(
                        spell,
                        { 1.3f * position.x, position.y, 1.6f * position.z },
                        0.02f,
                        1.0f - part.t,
                        PARTICLE_FLAG_SOLID
                    );
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_REGENERATING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.35f * state->rate, 1.5f, i, &part); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        (particle_random(part.hash, 6) + 0.3f * part.t) * OMS_TWO_PI_F32,
                        1.1f * radius,
                        0.1f + height * part.t
                    );
                    particle_spell_pen(spell, part.t, 1.1f);
                    particle_spell_sprite(
                        spell,
                        position,
                        part.number % 3 ? 0.07f : 0.14f,
                        0.0f,
                        particle_spell_bell(part.t, 0.2f, 0.4f),
                        part.number % 3 ? PARTICLE_SPRITE_STAR : PARTICLE_SPRITE_PLUS
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 1.0f, 0.9f + 0.1f * particle_wave(spell->time, 0.8f, 0.0f));
                particle_spell_circle(
                    spell,
                    PARTICLE_SPELL_GROUND,
                    1.4f * radius,
                    0.0f,
                    0.0f,
                    0.8f,
                    PARTICLE_SPRITE_RING
                );
                particle_spell_light(spell, { 0.0f, 0.5f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_MARKED: {
                // Target circle above the head, an arrow points at the figure
                const f32 level = height + 0.45f + 0.06f * particle_wave(spell->time, 1.2f, 0.0f);
                particle_spell_pen(spell, 0.4f, 1.2f);
                particle_spell_segment(
                    spell,
                    { 0.0f, level + 0.45f, 0.0f },
                    { 0.0f, level - 0.2f, 0.0f },
                    0.13f,
                    1.0f,
                    PARTICLE_SPRITE_SPIKE
                );
                particle_spell_pen(spell, 1.0f, 1.2f);
                particle_spell_circle(
                    spell,
                    PARTICLE_SPELL_GROUND,
                    1.5f * radius,
                    turn,
                    0.0f,
                    1.0f,
                    PARTICLE_SPRITE_RING
                );
                for (int32 i = 0; i < 4; ++i) {
                    const f32 angle = (turn + 0.25f * (f32) i) * OMS_TWO_PI_F32;
                    particle_spell_segment(
                        spell,
                        vec3_cylindrical(angle, 2.0f * radius, 0.05f),
                        vec3_cylindrical(angle, 1.2f * radius, 0.05f),
                        0.07f,
                        1.0f,
                        PARTICLE_SPRITE_SPIKE
                    );
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_CONFUSED: {
                const f32 level = height + 0.22f;
                particle_spell_pen(spell, 0.3f, 1.1f);
                particle_spell_circle(spell, level, 1.1f * radius, 2.0f * turn, 0.0f, 0.8f, PARTICLE_SPRITE_SWIRL);
                for (int32 i = 0; i < 4; ++i) {
                    const f32 place = (2.0f * turn + 0.25f * (f32) i) * OMS_TWO_PI_F32;
                    particle_spell_pen(spell, (f32) (i & 1), 1.2f);
                    particle_spell_glow(
                        spell,
                        vec3_cylindrical(place, radius, level + 0.12f + 0.08f * sinf(2.0f * place)),
                        0.08f,
                        1.0f
                    );
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_BLINDED: {
                // Dark cloud around the head
                for (int32 i = 0; i < 26; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 place = (particle_random(h, 1) + (i & 1 ? 0.35f : -0.25f) * (f32) (spell->time - floor(spell->time / 20.0) * 20.0)) * OMS_TWO_PI_F32;
                    const v3_f32 position = vec3_cylindrical(
                        place,
                        0.28f * particle_spell_random(h, 2, 0.6f, 1.2f),
                        height * particle_spell_random(h, 3, 0.80f, 1.02f)
                    );
                    particle_spell_pen_lit(spell, i % 3 ? 0x141018 : state->color_start, 0.8f);
                    particle_spell_put(spell, position, 0.17f, 0.7f);
                }
            } break;
        default: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.2f * state->rate, 1.7f, i, &part); ++i) {
                    const v3_f32 position = vec3_cylindrical(
                        (particle_random(part.hash, 6) + 0.2f * part.t) * OMS_TWO_PI_F32, 1.2f * radius,
                        height * (0.45f + 0.35f * particle_random(part.hash, 5)) + 0.6f * part.age
                    );
                    particle_spell_pen(spell, 1.0f - part.t);
                    particle_spell_sprite(
                        spell,
                        position,
                        0.16f * particle_spell_random(part.hash, 1, 0.6f, 1.2f),
                        0.2f * sinf(5.0f * part.age),
                        particle_spell_bell(part.t, 0.15f, 0.4f),
                        PARTICLE_SPRITE_HEART
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.8f * height, 0.0f }, 0.35f);
            } break;
    }
}

#endif
