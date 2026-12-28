/**
 * Things around a figure: shield, aura, orbiting things
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_AURA_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_AURA_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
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
void particle_spell_shield(ParticleSpell* const spell) NO_EXCEPT
{
    const v3_f32 center = { 0.0f, 0.75f * spell->radius, 0.0f };

    // Every hit comes from another direction, there is no hit until the first one
    ParticleSpellPart cast;
    const bool is_hit = particle_spell_cast(spell, &cast);
    const v3_f32 hit = vec3_cylindrical(particle_random(cast.hash, 6) * OMS_TWO_PI_F32, 0.94f, 0.34f);

    particle_spell_pen(spell, 0.7f);
    Particle* const sphere = particle_spell_put(
        spell, center, spell->radius, 1.0f, particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_SHIELD)
    );
    if (sphere) {
        const v3_f32 direction = quat_rotate_vec3(spell->rotation, hit);
        sphere->params[0] = is_hit ? 0.999f * cast.t : 0.999f;
        sphere->params[2] = direction.x;
        sphere->params[3] = direction.z;
    }

    if (is_hit) {
        const v3_f32 point = {
            center.x + hit.x * spell->radius, center.y + hit.y * spell->radius, center.z + hit.z * spell->radius
        };
        particle_spell_pen(spell, 0.0f, 1.5f);
        particle_spell_sprite(
            spell,
            point,
            0.45f,
            cast.t,
            1.0f - particle_spell_ramp(cast.age, 0.0f, 0.2f),
            PARTICLE_SPRITE_STAR
        );
        particle_spell_sparks(spell, point, cast.hash, particle_spell_amount(spell), 2.5f, cast.age, 0.5f);
        particle_spell_light(spell, point, 1.0f - particle_spell_ramp(cast.age, 0.0f, 0.3f));
    }
    particle_spell_light(spell, center, 0.4f);
}

inline
void particle_spell_aura(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 variant = state->variant;
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, state->blink, 0.0f);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));

    particle_spell_pen(spell, 0.6f, pulse);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius, turn, 0.0f, 0.9f, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f, pulse);
    particle_spell_circle(
        spell,
        2.0f * PARTICLE_SPELL_GROUND,
        1.12f * spell->radius,
        0.0f,
        0.0f,
        0.7f,
        PARTICLE_SPRITE_RING
    );

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 angle = (particle_random(part.hash, 6) + 0.25f * part.t) * OMS_TWO_PI_F32;
        const f32 rise = state->height * part.t * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        const v3_f32 position = vec3_cylindrical(angle, spell->radius * (1.0f - 0.25f * part.t), 0.05f + rise);
        const f32 alpha = particle_spell_bell(part.t, 0.15f, 0.5f);
        const f32 size = state->size_start + (state->size_end - state->size_start) * part.t;
        if (variant == PARTICLE_AURA_FIRE) {
            particle_spell_pen(spell, part.t);
            particle_spell_flame(spell, position, 1.6f * size, alpha);
        } else if (variant == PARTICLE_AURA_SHADOW) {
            particle_spell_pen_lit(spell, 0x181020, 0.8f);
            particle_spell_put(spell, position, 3.0f * size + 0.1f * part.t, 0.6f * alpha);
            if (part.number % 3 == 0) {
                particle_spell_pen(spell, part.t, 1.3f);
                particle_spell_glow(spell, position, 0.35f * size, alpha);
            }
        } else if (variant == PARTICLE_AURA_NATURE) {
            particle_spell_pen_lit(spell, part.number % 5 ? 0x7CB838 : 0xFFB0D0);
            Particle* const leaf = particle_spell_put(
                spell, position, 0.09f * particle_spell_random(part.hash, 2, 0.7f, 1.3f), alpha,
                PARTICLE_FLAG_LEAF | (part.number % 5 ? 0U : (uint32) PARTICLE_FLAG_LEAF_SHAPE * PARTICLE_LEAF_SHAPE_BLOSSOM)
            );
            if (leaf) {
                leaf->params[0] = angle + 1.5f;
                leaf->params[2] = 0.5f * sinf(5.0f * part.age + angle);
                leaf->params[3] = 3.0f * part.age;
            }
        } else if (variant == PARTICLE_AURA_BLOOD) {
            particle_spell_pen(spell, part.t, 0.8f);
            particle_spell_put(
                spell,
                position,
                0.8f * size,
                alpha,
                PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME | PARTICLE_FLAG_ROUND
            );
        } else {
            particle_spell_pen(spell, part.t);
            if (part.number % 3 == 0) {
                particle_spell_segment(
                    spell,
                    { position.x, 0.6f * position.y, position.z },
                    { position.x, 0.6f * position.y + 0.6f, position.z },
                    0.07f,
                    0.4f * alpha,
                    PARTICLE_SPRITE_STRIP
                );
            } else {
                particle_spell_sprite(spell, position, size, 0.0f, alpha, PARTICLE_SPRITE_STAR);
            }
        }
    }
    particle_spell_leave(spell, 0.0f);
    if (variant == PARTICLE_AURA_LIGHTNING) {
        for (int32 i = 0; i < 5; ++i) {
            const uint32 h = particle_spell_hash(spell->emitter->seed + (uint32) (int64) floor(spell->time * 6.0), i);
            const f32 angle = particle_random(h, 1) * OMS_TWO_PI_F32;
            particle_spell_bolt(
                spell,
                vec3_cylindrical(angle, spell->radius, 0.05f),
                vec3_cylindrical(angle + 1.1f, 0.8f * spell->radius, 0.2f + 0.8f * particle_random(h, 2)),
                h,
                0.02f,
                0.9f
            );
        }
    }
    particle_spell_light(spell, { 0.0f, 0.35f, 0.0f }, pulse);
}

inline
void particle_spell_orbit(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 32);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    const f32 size = state->size_start;
    CONSTEXPR int32 PARTS = 12;
    for (int32 i = 0; i < count; ++i) {
        const f32 place = turn + (f32) i / (f32) count;
        v3_f32 previous = {};
        for (int32 k = 0; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 behind = place - state->turns * state->life * t;
            const v3_f32 point = vec3_cylindrical(
                behind * OMS_TWO_PI_F32, spell->radius, state->height + 0.15f * sinf(2.0f * behind * OMS_TWO_PI_F32)
            );
            if (k > 0) {
                particle_spell_pen(spell, t);
                const bool has_trail = state->variant != PARTICLE_ORBIT_BONES
                    && state->variant != PARTICLE_ORBIT_LEAVES;
                particle_spell_segment(
                    spell,
                    previous,
                    point,
                    0.55f * size * (1.0f - 0.8f * t),
                    has_trail ? 0.75f * (1.0f - t) : 0.0f
                );
                if (k == 2 && state->variant == PARTICLE_ORBIT_SHARDS) {
                    // The shard points forwards
                    const v3_f32 tip = vec3_cylindrical(
                        (place + 0.05f) * OMS_TWO_PI_F32,
                        spell->radius,
                        state->height + 0.15f * sinf(2.0f * (place + 0.05f) * OMS_TWO_PI_F32)
                    );
                    particle_spell_pen(spell, 0.3f, 0.6f);
                    particle_spell_segment(spell, point, tip, 0.7f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
                }
            } else if (state->variant >= PARTICLE_ORBIT_SKULLS) {
                const v3_f32 ahead = vec3_cylindrical((place + 0.02f) * OMS_TWO_PI_F32, spell->radius, point.y);
                const v3_f32 way = { ahead.x - point.x, 0.0f, ahead.z - point.z };
                const f32 length = 1.0f / sqrtf(way.x * way.x + way.z * way.z);
                switch (state->variant) {
                    case PARTICLE_ORBIT_SKULLS: {
                            particle_spell_pen(spell, 0.6f);
                            particle_spell_glow(spell, point, 2.0f * size, 0.5f);
                            particle_spell_pen(spell, 0.1f);
                            particle_spell_sprite(spell, point, 1.6f * size, 0.0f, 1.0f, PARTICLE_SPRITE_SKULL);
                        } break;
                    case PARTICLE_ORBIT_SWORDS: {
                            // They point downwards
                            particle_spell_pen(spell, 0.2f, 0.6f);
                            spell->pen_flags = 0;
                            particle_spell_segment(
                                spell,
                                { point.x, point.y + 0.45f, point.z },
                                { point.x, point.y - 0.45f, point.z },
                                0.13f,
                                1.0f,
                                PARTICLE_SPRITE_SWORD
                            );
                        } break;
                    case PARTICLE_ORBIT_BONES: {
                            f32 sin_a;
                            f32 cos_a;
                            SINCOSF(9.0f * place, sin_a, cos_a);
                            const f32 half = 0.28f * length * cos_a;
                            particle_spell_pen_lit(spell, state->color_start);
                            particle_spell_segment(
                                spell,
                                { point.x - way.x * half, point.y - 0.28f * sin_a, point.z - way.z * half },
                                { point.x + way.x * half, point.y + 0.28f * sin_a, point.z + way.z * half },
                                0.09f,
                                1.0f,
                                PARTICLE_SPRITE_BONE
                            );
                        } break;
                    case PARTICLE_ORBIT_LEAVES: {
                            for (int32 n = 0; n < 6; ++n) {
                                const uint32 h = particle_spell_hash(spell->emitter->seed, i * 8 + n);
                                const f32 spin = 3.0f * (f32) (rounds - floor(rounds)) * OMS_TWO_PI_F32 + (f32) n;
                                particle_spell_pen_lit(spell, n & 1 ? state->color_start : state->color_end);
                                Particle* const leaf = particle_spell_put(
                                    spell, vec3_cylindrical(
                                        (place - 0.035f * (f32) n) * OMS_TWO_PI_F32,
                                        spell->radius * particle_spell_random(h, 1, 0.85f, 1.15f),
                                        point.y + particle_spell_random(h, 2, -0.25f, 0.25f)
                                    ), 0.11f, 1.0f, PARTICLE_FLAG_LEAF
                                );
                                if (leaf) {
                                    leaf->params[0] = place * OMS_TWO_PI_F32 + 1.57f;
                                    leaf->params[2] = 0.4f * sinf(spin);
                                    leaf->params[3] = spin;
                                }
                            }
                        } break;
                    default: {
                            particle_spell_pen(spell, 0.8f, 1.2f);
                            particle_spell_glow(spell, point, 1.5f * size, 0.9f);
                            particle_spell_bolt(
                                spell,
                                point,
                                vec3_cylindrical((place + 1.0f / (f32) count) * OMS_TWO_PI_F32, spell->radius, point.y),
                                particle_spell_hash(spell->emitter->seed, i),
                                0.02f,
                                0.9f
                            );
                        } break;
                }
            } else if (state->variant == PARTICLE_ORBIT_FIREBALLS) {
                particle_spell_pen(spell, 0.7f);
                particle_spell_flame(spell, point, 1.5f * size, 0.8f);
                particle_spell_pen(spell, 0.0f, 1.4f);
                particle_spell_flame(spell, point, 0.9f * size, 1.0f);
            } else if (state->variant == PARTICLE_ORBIT_STARS) {
                particle_spell_pen(spell, 0.2f, 1.3f);
                particle_spell_sprite(
                    spell,
                    point,
                    1.7f * size,
                    4.0f * turn * OMS_TWO_PI_F32,
                    1.0f,
                    PARTICLE_SPRITE_STAR
                );
            }
            previous = point;
        }
        if (i < 6 && state->variant != PARTICLE_ORBIT_BONES && state->variant != PARTICLE_ORBIT_LEAVES) {
            particle_spell_light(spell, vec3_cylindrical(place * OMS_TWO_PI_F32, spell->radius, state->height), 0.7f);
        }
    }

    // Sparks fall off the fireballs
    ParticleSpellPart part;
    for (int32 i = 0; state->variant == PARTICLE_ORBIT_FIREBALLS && particle_spell_stream(
        spell,
        1,
        30.0f,
        0.6f,
        i,
        &part
    ); ++i) {
        const f64 past = rounds - (f64) (state->turns * part.age);
        const f32 place = (f32) (past - floor(past)) + (f32) (part.number % (uint32) count) / (f32) count;
        v3_f32 position = vec3_cylindrical(
            place * OMS_TWO_PI_F32,
            spell->radius,
            state->height - 1.2f * part.age * part.age
        );
        position.x += 0.1f * particle_spell_random(part.hash, 7, -1.0f, 1.0f);
        position.z += 0.1f * particle_spell_random(part.hash, 8, -1.0f, 1.0f);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, position, state->size_end, 1.0f - part.t);
    }
    particle_spell_leave(spell, 0.0f);
}

#endif
