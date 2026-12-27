/**
 * Parts that are used by several spells: ropes, bolts, sparks, dust, pieces, blasts
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_PARTS_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_PARTS_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../utils/RandomUtils.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellTime.h"

/**
 * Adds a curved rope, root, trail, ...
 *
 * @param ParticleSpell*    spell   Spell
 * @param const v3_f32*     points  Relative to the emitter [world units]
 * @param int32             count   Number of points
 * @param f32               from    Width at the first point [world units]
 * @param f32               to      Width at the last point [world units]
 * @param f32               alpha   0.0 - 1.0
 * @param ParticleSprite    shape   PARTICLE_SPRITE_ROPE, _CHAIN or _BEAM
 *
 * @return void
 */
inline
void particle_spell_rope(
    ParticleSpell* const __restrict spell,
    const v3_f32* const __restrict points,
    int32 count,
    f32 from,
    f32 to,
    f32 alpha,
    ParticleSprite shape = PARTICLE_SPRITE_ROPE
) NO_EXCEPT
{
    for (int32 i = 1; i < count; ++i) {
        const f32 t = (f32) i / (f32) (count - 1);

        // The parts overlap a bit, otherwise there are gaps in the curves
        const v3_f32 a = points[i - 1];
        const v3_f32 b = points[i];
        const f32 more = shape == PARTICLE_SPRITE_CHAIN ? 0.0f : (shape == PARTICLE_SPRITE_BEAM ? 0.2f : 0.12f);
        particle_spell_segment(
            spell, { a.x - more * (b.x - a.x), a.y - more * (b.y - a.y), a.z - more * (b.z - a.z) },
            { b.x + more * (b.x - a.x), b.y + more * (b.y - a.y), b.z + more * (b.z - a.z) },
            from + (to - from) * t, alpha, shape
        );
    }
}

/**
 * Adds a bolt of lightning, it changes several times per second
 *
 * @param ParticleSpell*    spell   Spell, uses the colors of the settings
 * @param v3_f32            from    Relative to the emitter [world units]
 * @param v3_f32            to      Relative to the emitter [world units]
 * @param uint32            hash    Seed
 * @param f32               size    Width [world units]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_bolt(ParticleSpell* const spell, v3_f32 from, v3_f32 to, uint32 hash, f32 size, f32 alpha) NO_EXCEPT
{
    if (alpha <= 0.0f) {
        return;
    }

    const v3_f32 way = to - from;
    const f32 offset = 0.13f * vec3_length(way);
    const uint32 frame = rand_hash(hash + (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE));
    v3_f32 points[PARTICLE_SPELL_BOLT_PARTS + 1];
    for (int32 i = 0; i <= PARTICLE_SPELL_BOLT_PARTS; ++i) {
        const f32 t = (f32) i / (f32) PARTICLE_SPELL_BOLT_PARTS;
        const uint32 h = particle_spell_hash(frame, i);

        // Both ends are fixed
        const f32 side = i == 0 || i == PARTICLE_SPELL_BOLT_PARTS ? 0.0f : offset;
        points[i] = {
            from.x + way.x * t + particle_spell_random(h, 1, -side, side),
            oms_max(from.y + way.y * t + particle_spell_random(h, 2, -side, side), 0.0f),
            from.z + way.z * t + particle_spell_random(h, 3, -side, side)
        };
    }

    particle_spell_pen(spell, 1.0f);
    particle_spell_rope(
        spell,
        points,
        PARTICLE_SPELL_BOLT_PARTS + 1,
        2.6f * size,
        1.6f * size,
        0.45f * alpha,
        PARTICLE_SPRITE_BEAM
    );
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_rope(spell, points, PARTICLE_SPELL_BOLT_PARTS + 1, size, 0.5f * size, alpha, PARTICLE_SPRITE_BEAM);
}

/**
 * Random point in the body of a figure
 *
 * @param uint32    hash    Seed of the point
 * @param f32       height  Height of the figure [world units]
 *
 * @return v3_f32
 */
inline
v3_f32 particle_spell_body(uint32 hash, f32 height) NO_EXCEPT
{
    // Head, body, legs: part of the points, bottom, height, half width, half depth
    static const f32 PARTS[3][5] = {
        {0.18f, 1.35f, 0.40f, 0.19f, 0.19f},
        {0.62f, 0.72f, 0.63f, 0.36f, 0.14f},
        {1.00f, 0.00f, 0.72f, 0.20f, 0.12f},
    };
    const f32 pick = particle_random(hash, 20);
    const f32* const part = PARTS[pick < PARTS[0][0] ? 0 : (pick < PARTS[1][0] ? 1 : 2)];
    const f32 scale = height / PARTICLE_SPELL_FIGURE_HEIGHT;

    return {
        particle_spell_random(hash, 21, -part[3], part[3]) * scale,
        (part[1] + part[2] * particle_random(hash, 22)) * scale,
        particle_spell_random(hash, 23, -part[4], part[4]) * scale
    };
}

/**
 * Sparks that fly away from a point
 *
 * @param ParticleSpell*    spell   Spell, uses the colors of the settings
 * @param v3_f32            from    Start [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of sparks
 * @param f32               speed   [world units/s]
 * @param f32               age     Time since their start [s]
 * @param f32               life    [s]
 *
 * @return void
 */
inline
void particle_spell_sparks(
    ParticleSpell* const spell,
    v3_f32 from,
    uint32 hash,
    int32 count,
    f32 speed,
    f32 age,
    f32 life
) NO_EXCEPT
{
    life = oms_min(life, PARTICLE_SPELL_SPARK_LIFE_MAX);
    if (age < 0.0f || age >= life) {
        return;
    }

    count = oms_max((int32) ((f32) count * spell->detail), 2);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 100);
        const f32 own = life * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age >= own) {
            continue;
        }

        const v3_f32 direction = particle_random_direction(h, -0.3f);
        const f32 v = speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        const f32 fall = 0.5f * spell->state->gravity * age;
        const v3_f32 velocity = { direction.x * v, direction.y * v - 2.0f * fall, direction.z * v };
        const f32 half = 0.5f * spell->state->streak;
        particle_spell_pen(spell, age / own, 1.4f);
        particle_spell_line(
            spell,
            { from.x + direction.x * v * age, oms_max(
                from.y + (direction.y * v - fall) * age,
                0.02f
            ), from.z + direction.z * v * age },
            { velocity.x * half, velocity.y * half, velocity.z * half },
            0.025f, 1.0f - age / own, PARTICLE_FLAG_FLAME
        );
    }
}

/**
 * Clouds that spread over the ground
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            color   sRGB 0xRRGGBB
 * @param uint32            hash    Seed
 * @param int32             count   Number of clouds
 * @param f32               radius  Distance at the end [world units]
 * @param f32               size    Radius of a cloud [world units]
 * @param f32               t       Part of the duration 0.0 - 1.0
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_dust(
    ParticleSpell* const spell, uint32 color, uint32 hash, int32 count, f32 radius, f32 size, f32 t, f32 alpha
) NO_EXCEPT
{
    if (t <= 0.0f || t >= 1.0f) {
        return;
    }

    particle_spell_pen_lit(spell, color);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 300);
        const f32 angle = ((f32) i + particle_random(h, 6)) / (f32) count * OMS_TWO_PI_F32;
        const f32 own = size * particle_spell_random(h, 1, 0.6f, 1.2f) * (0.5f + 0.8f * t);
        particle_spell_put(
            spell,
            vec3_cylindrical(
                angle,
                radius * particle_spell_ease(t) * particle_spell_random(h, 2, 0.75f, 1.0f),
                0.7f * own + 0.3f * t
            ),
            own,
            alpha * (1.0f - t) * oms_min(t * 12.0f, 1.0f)
        );
    }
}

/**
 * Pieces that are thrown away + lie on the ground
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            color   sRGB 0xRRGGBB
 * @param v3_f32            from    Start [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of pieces
 * @param f32               speed   [world units/s]
 * @param f32               size    [world units]
 * @param f32               age     Time since their start [s]
 * @param f32               life    [s]
 *
 * @return void
 */
inline
void particle_spell_pieces(
    ParticleSpell* const spell,
    uint32 color,
    v3_f32 from,
    uint32 hash,
    int32 count,
    f32 speed,
    f32 size,
    f32 age,
    f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    particle_spell_pen_lit(spell, color);
    count = oms_max((int32) ((f32) count * spell->detail), 2);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 500);
        const v3_f32 direction = particle_random_direction(h, 0.35f);
        const f32 v = speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        const f32 own = size * particle_spell_random(h, 2, 0.5f, 1.2f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            from, { direction.x * v, direction.y * v, direction.z * v }, spell->state->gravity, age, &flight
        );
        position.y += own;
        particle_spell_cube(
            spell, position, own, h, flight * particle_spell_random(h, 5, 0.5f, 2.0f),
            1.0f - particle_spell_ramp(age / life, 0.75f, 1.0f)
        );
    }
}

/**
 * Fire + smoke of an impact
 *
 * @param ParticleSpell*    spell   Spell
 * @param v3_f32            from    Center [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of flames
 * @param f32               size    Radius of a flame [world units]
 * @param f32               radius  Radius of the fire [world units]
 * @param f32               age     Time since the impact [s]
 * @param f32               life    Duration of the smoke [s]
 *
 * @return void
 */
inline
void particle_spell_blast(
    ParticleSpell* const spell, v3_f32 from, uint32 hash, int32 count, f32 size, f32 radius, f32 age, f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 fire = 0.4f * life;
    const f32 way = 1.0f - expf(-age / 0.12f);
    count = oms_max((int32) ((f32) count * spell->detail), 2);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 700);
        const v3_f32 direction = particle_random_direction(h, 0.0f);
        const f32 distance = radius * way * particle_spell_random(h, 1, 0.3f, 1.0f);
        const v3_f32 position = {
            from.x + direction.x * distance,
            from.y + direction.y * distance + size * 0.5f + 0.7f * age * particle_random(h, 5),
            from.z + direction.z * distance
        };
        const f32 own = size * particle_spell_random(h, 2, 0.6f, 1.2f) * (0.6f + 0.7f * way);
        const bool is_smoke = (i & 1) != 0;
        if (is_smoke) {
            const f32 t = age / life;
            particle_spell_pen_lit(spell, 0x4A4440, 1.2f);
            particle_spell_put(spell, position, own * (1.0f + t), 0.55f * particle_spell_bell(t, 0.25f, 0.7f));
        } else if (age < fire) {
            particle_spell_pen(spell, age / fire);
            particle_spell_flame(spell, position, own, 1.0f - age / fire);
        }
    }

    if (age < 0.12f) {
        particle_spell_pen(spell, 0.0f, 2.0f);
        particle_spell_flame(spell, from, radius * 1.3f, 1.0f - age / 0.12f);
    }
}

#endif
