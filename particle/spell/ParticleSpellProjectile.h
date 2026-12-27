/**
 * Projectiles + beams (PARTICLE_PROJECTILE, PARTICLE_BEAM)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_PROJECTILE_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_PROJECTILE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../shape/ParticleShapeWayUtils.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellParts.h"
#include "ParticleSpellTime.h"

// Flight of a projectile
inline
v3_f32 particle_spell_projectile_at(const ParticleSpell* const spell, f32 way) NO_EXCEPT
{
    if (spell->way) {
        // The length of the settings belongs to the time of the way, the whole projectile is scaled
        const v3_f32 at = particle_way_at(
            spell->way,
            oms_max(way, 0.0f) / oms_max(spell->state->height, 0.1f) * particle_way_time(spell->way)
        );

        return { at.x / spell->size, at.y / spell->size, at.z / spell->size };
    }

    // An arrow flies in a flat arc
    const f32 t = way / oms_max(spell->state->height, 0.1f);
    const f32 arc = spell->state->variant == PARTICLE_PROJECTILE_ARROW
        ? 0.25f * spell->state->height * t * (1.0f - t) - 0.5f * t
        : 0.0f;

    return { 0.0f, 1.2f + arc, way };
}

// These projectiles don't glow
FORCE_INLINE
bool particle_spell_projectile_is_matter(int32 variant) NO_EXCEPT
{
    return variant == PARTICLE_PROJECTILE_ARROW
        || variant == PARTICLE_PROJECTILE_ROCK
        || variant == PARTICLE_PROJECTILE_BONE
        || variant == PARTICLE_PROJECTILE_WIND;
}

/**
 * Projectile in the air + what it leaves behind
 *
 * @param ParticleSpell*            spell   Spell (PARTICLE_PROJECTILE)
 * @param const ParticleSpellPart*  cast_   Current cast
 * @param f32                       flight  Time until it reaches the target [s]
 *
 * @return void
 */
inline
void particle_spell_projectile_flight(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast_,
    f32 flight
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleSpellPart cast = *cast_;
    const int32 variant = state->variant;
    const bool is_matter = particle_spell_projectile_is_matter(variant);
    const f32 size = state->size_start;

    if (cast.age < flight) {
        const f32 way = state->height * cast.age / flight;
        const v3_f32 head = particle_spell_projectile_at(spell, way);
        const v3_f32 before = particle_spell_projectile_at(spell, way - 0.35f);
        const v3_f32 direction = vec3_direction(before, head);
        const v3_f32 tip = {
            head.x + 0.4f * (head.x - before.x),
            head.y + 0.4f * (head.y - before.y),
            head.z + 0.4f * (head.z - before.z)
        };
        switch (variant) {
            case PARTICLE_PROJECTILE_FIREBALL: {
                    particle_spell_pen(spell, 0.6f);
                    particle_spell_flame(spell, head, 1.5f * size, 0.8f);
                    particle_spell_pen(spell, 0.0f, 1.5f);
                    particle_spell_flame(spell, head, size, 1.0f);
                } break;
            case PARTICLE_PROJECTILE_ICE: {
                    particle_spell_pen(spell, 0.3f, 0.6f);
                    particle_spell_segment(spell, before, tip, 0.8f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
                    particle_spell_pen(spell, 1.0f);
                    particle_spell_put(spell, head, 2.2f * size, 0.5f);
                } break;
            case PARTICLE_PROJECTILE_ARCANE: {
                    particle_spell_pen(spell, 1.0f, 1.3f);
                    particle_spell_glow(spell, head, 1.1f * size, 0.9f);
                    particle_spell_pen(spell, 0.0f, 1.5f);
                    particle_spell_sprite(spell, head, 1.9f * size, 6.0f * cast.age, 1.0f, PARTICLE_SPRITE_STAR);
                } break;
            case PARTICLE_PROJECTILE_ARROW: {
                    particle_spell_pen_lit(spell, 0xD8C8A0);
                    particle_spell_segment(spell, before, tip, 0.07f, 1.0f, PARTICLE_SPRITE_ARROW);
                } break;
            case PARTICLE_PROJECTILE_LIGHTNING: {
                    particle_spell_pen(spell, 1.0f, 1.2f);
                    particle_spell_glow(spell, head, 1.5f * size, 0.8f);
                    for (int32 i = 0; i < 4; ++i) {
                        const v3_f32 side = particle_random_direction(
                            particle_spell_hash(cast.hash, (int32) (cast.age * 18.0f) * 4 + i), -1.0f
                        );
                        particle_spell_bolt(
                            spell,
                            head,
                            { head.x + 0.5f * side.x, head.y + 0.5f * side.y, head.z + 0.5f * side.z },
                            cast.hash + (uint32) i,
                            0.018f,
                            1.0f
                        );
                    }
                } break;
            case PARTICLE_PROJECTILE_HOLY: {
                    particle_spell_pen(spell, 0.7f, 1.3f);
                    particle_spell_glow(spell, head, 1.3f * size, 0.8f);
                    particle_spell_sprite(spell, head, 3.0f * size, 0.0f, 1.0f, PARTICLE_SPRITE_STAR);
                    particle_spell_plane(
                        spell, head, direction, { 0.0f, 1.0f, 0.0f }, 1.7f * size, 0.0f, 0.8f, PARTICLE_SPRITE_RING
                    );
                } break;
            case PARTICLE_PROJECTILE_SHADOW: {
                    particle_spell_pen(spell, 0.5f, 1.2f);
                    particle_spell_glow(spell, head, 1.9f * size, 0.8f);
                    particle_spell_pen_lit(spell, 0x0C0414, 0.5f);
                    particle_spell_put(spell, head, 0.9f * size, 1.0f, PARTICLE_FLAG_SOLID);
                } break;
            case PARTICLE_PROJECTILE_ROCK: {
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_cube(spell, head, 1.6f * size, cast.hash, 1.5f * cast.age, 1.0f);
                } break;
            case PARTICLE_PROJECTILE_BONE: {
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_segment(
                        spell,
                        { before.x - 0.5f * direction.x, before.y - 0.5f * direction.y, before.z - 0.5f * direction.z },
                        tip,
                        0.13f,
                        1.0f,
                        PARTICLE_SPRITE_BONE
                    );
                } break;
            case PARTICLE_PROJECTILE_WIND: {
                    // Upright crescent
                    particle_spell_pen(spell, 0.4f);
                    const v3_f32 side = vec3_direction({ 0.0f, 0.0f, 0.0f }, { direction.z, 0.0f, -direction.x });
                    particle_spell_plane(
                        spell,
                        { head.x - 0.6f * direction.x, head.y - 0.6f * direction.y, head.z - 0.6f * direction.z },
                        side,
                        direction,
                        0.8f,
                        0.55f,
                        1.0f,
                        PARTICLE_SPRITE_SLASH
                    );
                    particle_spell_plane(
                        spell,
                        { head.x - 0.8f * direction.x, head.y - 0.8f * direction.y, head.z - 0.8f * direction.z },
                        { 0.0f, 1.0f, 0.0f },
                        direction,
                        0.6f,
                        0.55f,
                        0.5f,
                        PARTICLE_SPRITE_SLASH
                    );
                } break;
            default: {
                    particle_spell_pen(spell, 1.0f, 0.8f);
                    particle_spell_put(spell, head, size, 1.0f, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
                    particle_spell_pen(spell, 0.0f, 1.2f);
                    particle_spell_glow(spell, head, 0.7f * size, 1.0f);
                } break;
        }
        particle_spell_light(spell, head, is_matter ? 0.0f : 1.0f);
    }

    // Two ribbons around the way of an arcane bolt, all others leave a straight line
    const bool is_arcane = variant == PARTICLE_PROJECTILE_ARCANE;
    const f32 trail = is_arcane ? 0.35f : 0.22f;
    CONSTEXPR int32 PARTS = 32;
    for (int32 ribbon = 0; ribbon < (is_arcane ? 2 : 1); ++ribbon) {
        v3_f32 previous = {};
        for (int32 i = 0; i <= PARTS; ++i) {
            const f32 age = trail * (f32) i / (f32) PARTS;
            const f32 start = cast.age - age;
            if (start < 0.0f) {
                break;
            }

            v3_f32 point = particle_spell_projectile_at(spell, state->height * oms_min(start / flight, 1.0f));
            if (is_arcane) {
                f32 sin_a;
                f32 cos_a;
                SINCOSF(start * 22.0f + (f32) ribbon * OMS_PI_F32, sin_a, cos_a);
                point.x += 0.16f * cos_a;
                point.y += 0.16f * sin_a;
            }
            if (i > 0 && start < flight) {
                const f32 t = (f32) i / (f32) PARTS;
                particle_spell_pen(spell, t);
                particle_spell_segment(
                    spell, previous, point,
                    (is_matter ? 0.025f : 0.5f * size) * (1.0f - 0.8f * t),
                    (is_matter ? 0.35f : 0.7f) * (1.0f - t)
                );
            }
            previous = point;
        }
    }

    // Loose particles along the way
    const int32 count = is_matter ? 0 : particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 start = flight * ((f32) i + particle_random(h, 14)) / (f32) count;
        const f32 age = cast.age - start;
        const f32 life = 0.55f * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        const f32 t = age / life;
        const v3_f32 direction = particle_random_direction(h, -1.0f);
        const v3_f32 from = particle_spell_projectile_at(spell, state->height * start / flight);
        const bool is_liquid = variant == PARTICLE_PROJECTILE_POISON
            || variant == PARTICLE_PROJECTILE_WATER
            || variant == PARTICLE_PROJECTILE_BLOOD;
        const f32 fall = is_liquid
            ? -3.0f * age * age
            : 0.5f * age * (variant == PARTICLE_PROJECTILE_FIREBALL ? 1.0f : 0.0f);
        const v3_f32 position = {
            from.x + direction.x * (0.3f * size + 0.35f * age),
            from.y + direction.y * (0.3f * size + 0.35f * age) + fall,
            from.z + direction.z * 0.3f * size
        };
        const f32 own = size + (state->size_end - size) * t;
        particle_spell_pen(spell, t);
        if (variant == PARTICLE_PROJECTILE_FIREBALL) {
            particle_spell_flame(spell, position, own * 0.8f, 0.8f * (1.0f - t));
        } else if (is_liquid) {
            particle_spell_put(spell, position, 0.35f * own, 1.0f - t, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
        } else {
            particle_spell_sprite(spell, position, 0.45f * own, 3.0f * age, 1.0f - t, PARTICLE_SPRITE_STAR);
        }
    }

}

/**
 * Impact of a projectile
 *
 * @param ParticleSpell*    spell   Spell (PARTICLE_PROJECTILE)
 * @param v3_f32            target  Relative to the emitter [world units]
 * @param v3_f32            way     Last part of the flight, an arrow sticks in the target in this direction [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since the impact [s]
 * @param f32               left    Duration [s]
 *
 * @return void
 */
inline
void particle_spell_projectile_impact(
    ParticleSpell* const spell,
    v3_f32 target,
    v3_f32 way,
    uint32 hash,
    f32 age,
    f32 left
) NO_EXCEPT
{
    if (age < 0.0f || age >= left) {
        return;
    }

    const ParticleEmitterState* const state = spell->state;
    const int32 variant = state->variant;
    const bool is_matter = particle_spell_projectile_is_matter(variant);
    const f32 size = state->size_start;
    const f32 flash = 1.0f - particle_spell_ramp(age, 0.0f, 0.18f);
    switch (variant) {
        case PARTICLE_PROJECTILE_FIREBALL: {
                particle_spell_blast(spell, target, hash, 26, 2.0f * size, 4.0f * size, age, left);
                particle_spell_sparks(spell, target, hash, 18, 4.5f, age, 0.7f);
            } break;
        case PARTICLE_PROJECTILE_ICE: {
                particle_spell_pieces(spell, 0xBFE4FF, target, hash, 16, 3.0f, 0.045f, age, left);
                particle_spell_pen_lit(spell, 0xE4F4FF);
                for (int32 i = 0; i < 8 && age < 0.7f; ++i) {
                    const v3_f32 direction = particle_random_direction(particle_spell_hash(hash, i), -1.0f);
                    const f32 distance = 0.6f * particle_spell_ease(age / 0.7f);
                    particle_spell_put(
                        spell, vec3_fma(target, direction, distance),
                        0.3f, 0.35f * (1.0f - age / 0.7f)
                    );
                }
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_sprite(spell, target, 0.8f, 0.4f, flash, PARTICLE_SPRITE_STAR);
            } break;
        case PARTICLE_PROJECTILE_LIGHTNING:
        case PARTICLE_PROJECTILE_HOLY:
        case PARTICLE_PROJECTILE_SHADOW:
        case PARTICLE_PROJECTILE_WIND:
        case PARTICLE_PROJECTILE_ARCANE: {
                const f32 ring = particle_spell_ramp(age, 0.0f, 0.45f);
                particle_spell_pen(spell, 1.0f, 1.3f);
                particle_spell_plane(
                    spell, target, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f },
                    0.1f + 0.9f * particle_spell_ease(ring), 0.0f, 1.0f - ring, PARTICLE_SPRITE_RING
                );
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_sprite(spell, target, 1.1f, 0.0f, flash, PARTICLE_SPRITE_STAR);
                particle_spell_sparks(spell, target, hash, 24, 3.5f, age, 0.6f);
            } break;
        case PARTICLE_PROJECTILE_ARROW: {
                // Sticks in the target
                particle_spell_pen_lit(spell, 0xD8C8A0);
                particle_spell_segment(
                    spell, target - way,
                    { target.x + 0.4f * way.x, target.y + 0.4f * way.y, target.z + 0.4f * way.z }, 0.07f,
                    1.0f - particle_spell_ramp(age / left, 0.6f, 1.0f), PARTICLE_SPRITE_ARROW
                );
                particle_spell_pieces(spell, 0xA08058, target, hash, 6, 1.6f, 0.02f, age, 0.8f);
            } break;
        case PARTICLE_PROJECTILE_ROCK:
        case PARTICLE_PROJECTILE_BONE: {
                particle_spell_pieces(
                    spell,
                    state->color_start,
                    target,
                    hash,
                    18,
                    3.0f,
                    variant == PARTICLE_PROJECTILE_ROCK ? 0.08f : 0.04f,
                    age,
                    left
                );
                particle_spell_pen_lit(spell, state->color_end);
                for (int32 i = 0; i < 8 && age < 0.8f; ++i) {
                    const v3_f32 direction = particle_random_direction(particle_spell_hash(hash, i), -0.5f);
                    const f32 distance = 0.7f * particle_spell_ease(age / 0.8f);
                    particle_spell_put(
                        spell, vec3_fma(target, direction, distance),
                        0.3f, 0.4f * (1.0f - age / 0.8f)
                    );
                }
            } break;
        default: {
                particle_spell_pen_lit(spell, variant == PARTICLE_PROJECTILE_POISON ? 0x6CB830 : state->color_end);
                for (int32 i = 0; i < 12; ++i) {
                    const uint32 h = particle_spell_hash(hash, i);
                    const v3_f32 direction = particle_random_direction(h, -1.0f);
                    const f32 distance = 0.8f * (1.0f - expf(-age / 0.3f)) * particle_spell_random(h, 1, 0.5f, 1.0f);
                    particle_spell_put(
                        spell,
                        {
                            target.x + direction.x * distance,
                            target.y + direction.y * distance + 0.15f * age,
                            target.z + direction.z * distance
                        },
                        0.28f + 0.2f * age,
                        0.45f * (1.0f - age / left)
                    );
                }
                particle_spell_pen(spell, 1.0f);
                for (int32 i = 0; i < 14; ++i) {
                    const uint32 h = particle_spell_hash(hash, i + 40);
                    const v3_f32 direction = particle_random_direction(h, 0.0f);
                    f32 in_air;
                    const v3_f32 position = particle_spell_throw(
                        target,
                        { direction.x * 2.0f, direction.y * 2.0f, direction.z * 2.0f },
                        state->gravity,
                        age,
                        &in_air
                    );
                    particle_spell_put(
                        spell,
                        position,
                        0.03f,
                        1.0f - age / left,
                        PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME
                    );
                }
            } break;
    }
    particle_spell_light(spell, target, is_matter ? 0.0f : 1.5f * (1.0f - particle_spell_ramp(age, 0.0f, 0.5f)));
}

inline
void particle_spell_projectile(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 flight = oms_min(state->height / oms_max(state->speed, 0.1f), PARTICLE_PROJECTILE_FLIGHT_MAX);
    const v3_f32 target = particle_spell_projectile_at(spell, state->height);
    const v3_f32 before = particle_spell_projectile_at(spell, state->height - 0.35f);
    particle_spell_projectile_flight(spell, &cast, flight);
    particle_spell_projectile_impact(
        spell, target, target - before, cast.hash, cast.age - flight, state->life - flight
    );
}

inline
void particle_spell_beam(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 length = state->height;
    const f32 size = state->size_start;
    const int32 variant = state->variant;
    CONSTEXPR int32 PARTS = 20;

    if (variant == PARTICLE_BEAM_LIGHTNING) {
        const v3_f32 from = { 0.0f, 1.2f, 0.0f };
        const v3_f32 to = { 0.0f, 1.2f, length };

        // The way of a bolt is as wide as a part of its length -> a long beam consists of several short ones
        const int32 parts = oms_clamp((int32) ceilf(length / 1.8f), 1, 12);
        const uint32 frame = (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE);

        // A thick beam of a skill consists of more bolts, single thick ones would look like planks
        const f32 thin = size / oms_max(spell->size, 1.0f);
        const int32 bolts = 3 + (int32) oms_clamp(2.0f * (spell->size - 1.0f), 0.0f, 9.0f);
        const f32 wide = bolts > 3 ? 0.3f : 0.18f;
        for (int32 i = 0; i < bolts; ++i) {
            v3_f32 start = from;
            for (int32 k = 1; k <= parts; ++k) {
                const uint32 h = particle_spell_hash(spell->emitter->seed + frame, i * 16 + k);
                const f32 side = k < parts ? wide : 0.0f;
                const v3_f32 end = {
                    particle_spell_random(h, 1, -side, side),
                    from.y + particle_spell_random(h, 2, -side, side),
                    length * (f32) k / (f32) parts
                };
                particle_spell_bolt(
                    spell,
                    start,
                    end,
                    h,
                    (i ? 0.25f : 0.5f) * (i ? thin : size / sqrtf(oms_max(spell->size, 1.0f))),
                    i ? 0.6f : 1.0f
                );
                start = end;
            }
        }
        for (int32 i = 0; i < 2; ++i) {
            particle_spell_pen(spell, 0.0f, 1.3f);
            particle_spell_sprite(
                spell,
                i ? to : from,
                5.0f * size / sqrtf(oms_max(spell->size, 1.0f)),
                5.0f * (f32) (spell->time - floor(spell->time)),
                1.0f,
                PARTICLE_SPRITE_STAR
            );
            particle_spell_light(spell, i ? to : from, 0.8f + 0.2f * particle_wave(spell->time, 9.0f, 0.0f));
        }
        particle_spell_light(spell, { 0.0f, 1.2f, 0.5f * length }, 0.7f);

        return;
    }

    // Core + two ribbons around it, the drain is only one wavy ribbon
    const int32 ribbons = variant == PARTICLE_BEAM_DRAIN ? 2 : 3;
    for (int32 ribbon = 0; ribbon < ribbons; ++ribbon) {
        v3_f32 previous = {};
        for (int32 i = 0; i <= PARTS; ++i) {
            const f32 t = (f32) i / (f32) PARTS;

            // Both ends are fixed
            const f32 middle = oms_min(8.0f * t * (1.0f - t), 1.0f);
            const f32 offset = (f32) ribbon * 0.5f;
            const f32 wave = ribbon
                ? state->spread * 0.6f
                : state->turbulence * (variant == PARTICLE_BEAM_DRAIN ? 1.5f : 0.3f);
            const f32 turns = variant == PARTICLE_BEAM_DRAIN ? state->turns : -state->turns;
            const v3_f32 point = {
                wave * middle * particle_wave(spell->time, turns, 1.6f * t + offset),
                1.2f + wave * middle * particle_wave(spell->time, turns, 1.6f * t + offset + 0.25f),
                length * t
            };
            if (i > 0 && (ribbon || variant == PARTICLE_BEAM_DRAIN)) {
                const f32 pulse = 0.8f + 0.2f * particle_wave(spell->time, 3.0f * turns, 3.0f * t);
                particle_spell_pen(spell, ribbon ? 1.0f : 0.2f, ribbon ? 1.0f : 1.3f);
                particle_spell_segment(
                    spell,
                    previous,
                    point,
                    ribbon ? 0.35f * size : size * pulse,
                    ribbon ? 0.7f : 0.95f
                );
            }
            previous = point;
        }
    }

    // A straight core is one line, overlapping parts would be visible
    if (variant != PARTICLE_BEAM_DRAIN) {
        particle_spell_pen(spell, 0.2f, 1.3f);
        particle_spell_segment(
            spell,
            { 0.0f, 1.2f, 0.0f },
            { 0.0f, 1.2f, length },
            size * (0.9f + 0.1f * particle_wave(spell->time, 3.0f * state->turns, 0.0f)),
            0.95f
        );
    }

    // The drain flows back to the emitter
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 place = variant == PARTICLE_BEAM_DRAIN ? 1.0f - part.t : part.t;
        const v3_f32 position = vec3_cylindrical(
            (particle_random(part.hash, 6) + part.t) * OMS_TWO_PI_F32,
            state->spread * particle_spell_random(part.hash, 7, 0.3f, 1.0f),
            0.0f
        );
        const v3_f32 point = { position.x, 1.2f + position.z, length * place };
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, part.t, 1.2f);
        if (variant == PARTICLE_BEAM_HEALING) {
            particle_spell_sprite(
                spell,
                point,
                0.09f,
                0.0f,
                particle_spell_bell(part.t, 0.1f, 0.2f),
                PARTICLE_SPRITE_PLUS
            );
        } else {
            particle_spell_glow(
                spell,
                point,
                state->size_end * (variant == PARTICLE_BEAM_DRAIN ? 2.0f : 1.0f),
                particle_spell_bell(part.t, 0.1f, 0.2f)
            );
        }
    }

    // Both ends
    const f32 flicker = 0.85f + 0.15f * particle_wave(spell->time, 7.0f, 0.0f);
    particle_spell_pen(spell, 0.6f);
    particle_spell_glow(spell, { 0.0f, 1.2f, 0.0f }, 2.0f * size * flicker, 0.8f);
    particle_spell_glow(spell, { 0.0f, 1.2f, length }, 3.0f * size * flicker, 0.9f);
    if (variant == PARTICLE_BEAM_MAGIC) {
        const uint32 seed = spell->emitter->seed;
        for (int32 i = 0; particle_spell_stream(spell, 2, 24.0f, 0.4f, i, &part); ++i) {
            particle_spell_leave(spell, 0.0f);
            particle_spell_sparks(spell, { 0.0f, 1.2f, length }, part.hash ^ seed, 1, 3.0f, part.age, 0.4f);
        }
    }

    for (int32 i = 0; i < 3; ++i) {
        particle_spell_light(spell, { 0.0f, 1.2f, 0.5f * length * (f32) i }, i == 2 ? 1.0f : 0.5f);
    }
}

#endif
