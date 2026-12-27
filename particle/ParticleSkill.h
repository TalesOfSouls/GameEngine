/**
 * Skills of figures: types of PARTICLE_SKILL (ParticleSkill), the effects that are too different for the other kinds of spells
 *
 * Every skill is a function of the time since its cast, nothing is simulated. The settings of a type are in
 * PARTICLE_SKILL_LOOKS: spread = radius of the area or of the body it belongs to, height = height or length of the effect.
 * Everything is relative to the emitter: +y = up, +z = direction in which it looks.
 *
 * Included by ParticleSpell.h, it needs the spell + its helpers.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_H
#define COMS_PARTICLE_SKILL_H

#include "../stdlib/Stdlib.h"
#include "../utils/RandomUtils.h"
#include "Particle.h"
#include "ParticleEmitterState.h"

// Height of the chest of a figure [world units]
#define PARTICLE_SKILL_CHEST 1.2f

// Largest own radius of the orbs that fly at this height, a scaled one must not touch the ground [world units]
#define PARTICLE_SKILL_ORB_RADIUS 0.52f

// Helpers

/**
 * Height of the chest of the figure in the space of a skill whose size was changed
 *
 * The figure isn't scaled -> the hands stay at the same place until the projectile is so large that it has to fly higher
 *
 * @param const ParticleSpell* spell Spell (PARTICLE_SKILL)
 *
 * @return f32 [world units]
 */
FORCE_INLINE
f32 particle_skill_chest(const ParticleSpell* const spell) NO_EXCEPT
{
    return spell->size == 1.0f ? PARTICLE_SKILL_CHEST : oms_max(PARTICLE_SKILL_CHEST / spell->size, PARTICLE_SKILL_ORB_RADIUS);
}

FORCE_INLINE
v3_f32 particle_skill_between(v3_f32 from, v3_f32 to, f32 t) NO_EXCEPT
{
    return { from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t };
}

FORCE_INLINE
v3_f32 particle_skill_offset(v3_f32 from, v3_f32 direction, f32 way) NO_EXCEPT
{
    return { from.x + direction.x * way, from.y + direction.y * way, from.z + direction.z * way };
}

// Visible until this part of the life, fades out until the end
FORCE_INLINE
f32 particle_skill_fade(const ParticleSpellPart* const cast, f32 from) NO_EXCEPT
{
    return 1.0f - particle_spell_ramp(cast->t, from, 1.0f);
}

/**
 * Adds a cube that isn't rotated
 *
 * @param ParticleSpell*    spell       Spell, the color has to be lit
 * @param v3_f32            position    Center relative to the emitter [world units]
 * @param f32               edge        Length of an edge [world units]
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_skill_block(ParticleSpell* const spell, v3_f32 position, f32 edge, f32 alpha) NO_EXCEPT
{
    // Same value as in cube_pattern (particle.fs)
    particle_spell_put(spell, position, edge / 1.12f, alpha, particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE));
}

/**
 * Adds a leaf or a blossom
 *
 * @param ParticleSpell*    spell       Spell, the color has to be lit
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               direction   [rad]
 * @param f32               pitch       [rad]
 * @param f32               roll        [rad]
 * @param f32               alpha       0.0 - 1.0
 * @param uint32            shape       ParticleLeaf or PARTICLE_LEAF_SHAPE_BLOSSOM
 *
 * @return void
 */
inline
void particle_skill_leaf(
    ParticleSpell* const spell, v3_f32 position, f32 size, f32 direction, f32 pitch, f32 roll, f32 alpha, uint32 shape
) NO_EXCEPT
{
    Particle* const leaf = particle_spell_put(spell, position, size, alpha, PARTICLE_FLAG_LEAF | (uint32) PARTICLE_FLAG_LEAF_SHAPE * shape);
    if (leaf) {
        leaf->params[0] = direction;
        leaf->params[2] = pitch;
        leaf->params[3] = roll;
    }
}

/**
 * Adds a bright flash
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               age         Time since its start [s]
 * @param f32               life        [s]
 *
 * @return void
 */
inline
void particle_skill_flash(ParticleSpell* const spell, v3_f32 position, f32 size, f32 age, f32 life) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 t = age / life;
    particle_spell_pen(spell, 0.0f, 1.5f);
    particle_spell_sprite(spell, position, size * (0.6f + 0.4f * particle_spell_ease(t)), 0.4f * t, 1.0f - t, PARTICLE_SPRITE_STAR);
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_glow(spell, position, 0.6f * size, 0.7f * (1.0f - t));
}

/**
 * Adds a ring that runs along the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        Radius at the end [world units]
 * @param f32               age         Time since its start [s]
 * @param f32               life        [s]
 *
 * @return void
 */
inline
void particle_skill_ring(ParticleSpell* const spell, v3_f32 position, f32 size, f32 age, f32 life) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 t = age / life;
    particle_spell_pen(spell, t, 1.2f);
    particle_spell_ground(spell, position, 0.1f + size * particle_spell_ease(t), 0.0f, 0.0f, 1.0f - t, PARTICLE_SPRITE_RING);
}

/**
 * Adds clouds in the whole area
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            color   sRGB 0xRRGGBB
 * @param uint32            hash    Seed
 * @param int32             count   Number of clouds
 * @param f32               height  Height of the area [world units]
 * @param f32               size    Radius of a cloud [world units]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_skill_clouds(
    ParticleSpell* const spell, uint32 color, uint32 hash, int32 count, f32 height, f32 size, f32 alpha
) NO_EXCEPT
{
    particle_spell_pen_lit(spell, color);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 900);
        v3_f32 position = particle_spell_in_area(spell, h, size * 0.6f + height * particle_random(h, 5));
        position.x += 0.25f * size * particle_wave(spell->time, 0.13f, particle_random(h, 7));
        position.z += 0.25f * size * particle_wave(spell->time, 0.11f, particle_random(h, 8));
        particle_spell_put(spell, position, size * particle_spell_random(h, 1, 0.7f, 1.2f), alpha * particle_spell_random(h, 2, 0.6f, 1.0f));
    }
}

/**
 * Adds two wings that stand upright, their back is turned to -z
 *
 * @param ParticleSpell*    spell   Spell
 * @param v3_f32            center  Between the wings [world units]
 * @param f32               length  Length of the longest feather [world units]
 * @param f32               open    0.0 = folded, 1.0 = spread out
 * @param f32               lift    Angle of the flapping [rad]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_skill_wings(ParticleSpell* const spell, v3_f32 center, f32 length, f32 open, f32 lift, f32 alpha) NO_EXCEPT
{
    CONSTEXPR int32 FEATHERS = 9;
    for (int32 side = -1; side <= 1; side += 2) {
        for (int32 i = 0; i < FEATHERS; ++i) {
            const f32 t = (f32) i / (f32) (FEATHERS - 1);

            // From the top to the bottom, the feathers start along the bone of the wing
            const f32 angle = (1.05f - 1.9f * t) * open - 1.2f * (1.0f - open) + lift;
            f32 sin_a;
            f32 cos_a;
            SINCOSF(angle, sin_a, cos_a);
            const f32 own = length * (1.0f - 0.55f * t);
            const f32 root = 0.35f * length * (1.0f - t) * open;
            const v3_f32 from = {
                center.x + (f32) side * (0.12f + 0.75f * root), center.y + root * 0.75f, center.z - 0.12f
            };
            const v3_f32 to = {
                from.x + (f32) side * cos_a * own, from.y + sin_a * own, from.z - 0.25f * own * (1.0f - 0.5f * open)
            };
            particle_spell_pen(spell, 0.2f + 0.8f * t);
            particle_spell_segment(spell, from, to, 0.17f * length, 0.75f * alpha, PARTICLE_SPRITE_PILLAR);
            particle_spell_pen(spell, 0.0f, 1.2f);
            particle_spell_segment(spell, from, to, 0.05f * length, alpha, PARTICLE_SPRITE_PILLAR);
        }
    }
}

/**
 * Adds flames in a circle or along a line, they burn as long as the cast
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            stream  Number of the stream
 * @param f32               rate    Flames per second
 * @param f32               width   0.0 = in the circle of the area, otherwise along the x axis [world units]
 * @param f32               height  Way to the top [world units]
 * @param f32               size    [world units]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_skill_flames(
    ParticleSpell* const spell, uint32 stream, f32 rate, f32 width, f32 height, f32 size, f32 alpha
) NO_EXCEPT
{
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, stream, rate, 0.8f, i, &part); ++i) {
        v3_f32 position = particle_spell_in_area(spell, part.hash);
        if (width > 0.0f) {
            position = { particle_spell_random(part.hash, 3, -0.5f, 0.5f) * width, 0.0f, particle_spell_random(part.hash, 4, -0.15f, 0.15f) };
        }
        position.y = 0.4f * size + height * part.t * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, position, size * (1.1f - 0.7f * part.t), alpha * particle_spell_bell(part.t, 0.15f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
}

// Nature + things that hold a figure

inline
void particle_skill_entangle(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    CONSTEXPR int32 POINTS = 15;
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 24);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.35f * particle_random(h, 1);
        const f32 grow = particle_spell_ramp(cast->age, start, start + 0.55f) * (1.0f - particle_spell_ramp(cast->t, 0.85f, 1.0f));
        if (grow <= 0.0f) {
            continue;
        }

        // They creep to the center + wind around the figure
        const f32 angle = ((f32) i + 0.6f * particle_random(h, 2)) / (f32) count * OMS_TWO_PI_F32;
        const f32 turn = (i & 1 ? 1.0f : -1.0f) * particle_spell_random(h, 3, 3.5f, 6.0f);
        const f32 top = state->height * particle_spell_random(h, 4, 0.45f, 1.0f);
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 t = grow * (f32) k / (f32) (POINTS - 1);
            const f32 creep = particle_spell_ramp(t, 0.0f, 0.4f);
            const f32 climb = particle_spell_ramp(t, 0.35f, 1.0f);
            points[k] = particle_spell_at_angle(
                angle + turn * climb + 0.4f * sinf(5.0f * creep + (f32) i), spell->radius + (0.34f - spell->radius) * particle_spell_ease(creep),
                0.03f + 0.10f * sinf(creep * OMS_PI_F32) + top * climb
            );
        }

        const f32 size = state->size_start * particle_spell_random(h, 5, 0.7f, 1.2f);
        particle_spell_pen(spell, particle_random(h, 6));
        particle_spell_rope(spell, points, POINTS, size, 0.3f * size, 1.0f);

        for (int32 k = 3; k < POINTS; k += 3) {
            const uint32 leaf = particle_spell_hash(h, k);
            particle_spell_pen_lit(spell, k & 1 ? 0x6CA838 : 0x4C8428);
            particle_skill_leaf(
                spell, points[k], 0.10f * oms_min(2.0f * grow, 1.0f) * particle_spell_random(leaf, 1, 0.7f, 1.2f),
                particle_random(leaf, 2) * OMS_TWO_PI_F32, 0.6f, particle_spell_random(leaf, 3, -0.5f, 0.5f), 1.0f, 0
            );
        }
        particle_spell_pieces(
            spell, 0x6A4C30, { points[0].x, 0.02f, points[0].z }, h, 3, 1.6f, 0.035f, cast->age - start, 1.0f
        );
    }
    particle_spell_dust(spell, 0x8A7050, cast->hash, 10, spell->radius, 0.3f, particle_spell_ramp(cast->age, 0.0f, 0.9f), 0.35f);
}

inline
void particle_skill_ensnare(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);

    // The net falls down, afterwards ropes pull it tight
    const f32 fall = particle_spell_ramp(cast->age, 0.0f, 0.35f);
    if (fall < 1.0f) {
        particle_spell_pen(spell, 0.0f, 1.0f);
        const f32 level = state->height + 1.8f * (1.0f - fall * fall);
        particle_spell_plane(
            spell, { 0.0f, level, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, spell->radius * (0.4f + 0.6f * fall), 1.0f, 1.0f, PARTICLE_SPRITE_WEB
        );

        return;
    }

    const f32 pull = particle_spell_ease(particle_spell_ramp(cast->age, 0.35f, 0.6f));
    const f32 struggle = 0.02f * particle_wave(spell->time, 4.0f, 0.0f) * particle_spell_ramp(cast->age, 0.6f, 0.8f);

    // Loops around the body
    CONSTEXPR int32 POINTS = 13;
    v3_f32 points[POINTS];
    for (int32 i = 0; i < 4; ++i) {
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 angle = (f32) k / (f32) (POINTS - 1) * OMS_TWO_PI_F32;
            points[k] = particle_spell_at_angle(
                angle, 0.95f + (0.36f - 0.95f) * pull + struggle, state->height * (0.25f + 0.17f * (f32) i) + 0.09f * sinf(angle + 1.7f * (f32) i)
            );
        }
        particle_spell_pen(spell, 0.3f * (f32) (i & 1));
        particle_spell_rope(spell, points, POINTS, state->size_start, state->size_start, fade);
    }

    // Ropes to the pegs in the ground
    const int32 ropes = oms_clamp(particle_spell_amount(spell), 3, 12);
    for (int32 i = 0; i < ropes; ++i) {
        const f32 angle = (f32) i / (f32) ropes * OMS_TWO_PI_F32;
        const v3_f32 peg = particle_spell_at_angle(angle, spell->radius, 0.12f);
        const v3_f32 body = particle_spell_at_angle(angle, 0.36f + struggle, state->height * (i & 1 ? 0.76f : 0.42f));
        for (int32 k = 0; k < 6; ++k) {
            const f32 t = (f32) k / 5.0f;
            points[k] = particle_skill_between(body, peg, t);
            points[k].y -= 0.35f * (1.0f - pull) * 4.0f * t * (1.0f - t);
        }
        particle_spell_pen(spell, 0.6f);
        particle_spell_rope(spell, points, 6, 0.8f * state->size_start, 0.8f * state->size_start, fade);
        particle_spell_pen_lit(spell, 0x7A5A38);
        particle_spell_segment(
            spell, particle_spell_at_angle(angle, spell->radius + 0.08f, 0.2f), particle_spell_at_angle(angle, spell->radius - 0.08f, -0.1f),
            0.05f, fade, PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_dust(spell, 0x9A8468, cast->hash, 12, spell->radius, 0.3f, particle_spell_ramp(cast->age, 0.35f, 1.0f), 0.4f);
}

inline
void particle_skill_web(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.35f));
    particle_spell_pen(spell, 0.0f);
    particle_spell_ground(spell, {}, spell->radius, 0.3f, 1.08f * grow, fade, PARTICLE_SPRITE_WEB);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, { 0.0f, 0.02f, 0.0f }, 0.8f * spell->radius, 1.1f, 1.08f * grow, 0.7f * fade, PARTICLE_SPRITE_WEB);

    // Threads from the ground to the body
    const int32 count = oms_clamp(particle_spell_amount(spell), 4, 64);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = particle_random(h, 1) * OMS_TWO_PI_F32;
        const v3_f32 body = particle_spell_at_angle(angle + 0.4f, 0.3f, state->height * particle_spell_random(h, 2, 0.2f, 0.9f));
        const v3_f32 ground = particle_spell_at_angle(angle, spell->radius * particle_spell_random(h, 3, 0.4f, 0.95f), 0.02f);
        const f32 stick = particle_spell_ramp(cast->age, 0.25f * particle_random(h, 4), 0.25f * particle_random(h, 4) + 0.2f);
        particle_spell_pen(spell, 0.4f);
        particle_spell_segment(spell, ground, particle_skill_between(ground, body, stick), 0.016f, stick > 0.0f ? 0.8f * fade : 0.0f, PARTICLE_SPRITE_ROPE);
    }

    // Threads around the body
    v3_f32 points[11];
    for (int32 i = 0; i < 4; ++i) {
        for (int32 k = 0; k < 11; ++k) {
            const f32 angle = (f32) k * 0.1f * OMS_TWO_PI_F32;
            points[k] = particle_spell_at_angle(angle, 0.33f, state->height * (0.2f + 0.2f * (f32) i) + 0.12f * sinf(angle + 2.0f * (f32) i));
        }
        particle_spell_pen(spell, 0.0f);
        particle_spell_rope(spell, points, 11, 0.022f, 0.022f, fade * grow);
    }
}

inline
void particle_skill_tentacles(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f)) * particle_skill_fade(cast, 0.9f);
    particle_spell_pen_lit(spell, 0x120A1C, 0.7f);
    particle_spell_ground(spell, {}, 1.15f * spell->radius * open, 0.8f * cast->age, 0.0f, 1.0f, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 1.2f * spell->radius * open, 0.0f, 0.0f, 0.8f, PARTICLE_SPRITE_RING);

    CONSTEXPR int32 POINTS = 13;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 20);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.08f + 0.1f * particle_random(h, 1);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.15f)) * (1.0f - particle_spell_ramp(cast->t, 0.82f, 0.95f));
        if (grow <= 0.0f) {
            continue;
        }

        const f32 angle = (f32) i * 2.39996f;
        const f32 length = state->height * particle_spell_random(h, 2, 0.7f, 1.0f);
        const f32 phase = particle_random(h, 3);
        v3_f32 points[POINTS];
        points[0] = particle_spell_at_angle(angle, spell->radius * 0.75f * sqrtf(((f32) i + 0.5f) / (f32) count), 0.0f);
        const f32 step = grow * length / (f32) (POINTS - 1);
        for (int32 k = 1; k < POINTS; ++k) {
            // Every part bends a bit more than the one below it
            const f32 t = (f32) k / (f32) (POINTS - 1);
            const f32 bend = 1.7f * t * particle_wave(spell->time, 0.45f, phase - 0.35f * t);
            const f32 side = 1.1f * t * particle_wave(spell->time, 0.31f, phase + 0.4f - 0.3f * t);
            const v3_f32 out = particle_spell_at_angle(angle, 1.0f, 0.0f);
            points[k] = {
                points[k - 1].x + step * (out.x * sinf(bend) + out.z * sinf(side) * 0.6f), points[k - 1].y + step * cosf(bend) * cosf(side),
                points[k - 1].z + step * (out.z * sinf(bend) - out.x * sinf(side) * 0.6f)
            };
            points[k].y = oms_max(points[k].y, 0.05f);
        }
        particle_spell_pen_lit(spell, i & 1 ? 0x4A2860 : 0x38204C);
        particle_spell_rope(spell, points, POINTS, state->size_start, 0.2f * state->size_start, 1.0f);

        // Glowing suckers
        for (int32 k = 2; k < POINTS; k += 2) {
            particle_spell_pen(spell, 0.3f, 1.1f);
            particle_spell_glow(spell, points[k], 0.35f * state->size_start * (1.2f - (f32) k / (f32) POINTS), 0.8f);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, open);
}

inline
void particle_skill_lash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.7f);
    const f32 swing = -1.3f + 2.6f * particle_spell_ease(particle_spell_ramp(cast->t, 0.05f, 0.55f));
    const f32 length = state->height * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.2f)) * (0.3f + 0.7f * fade);

    // The end of the vine follows its start
    CONSTEXPR int32 POINTS = 18;
    v3_f32 points[POINTS];
    for (int32 k = 0; k < POINTS; ++k) {
        const f32 t = (f32) k / (f32) (POINTS - 1);
        const f32 late = 1.6f * t * t * (1.0f - particle_spell_ramp(cast->t, 0.3f, 0.7f));
        points[k] = particle_spell_at_angle(swing - late, length * t, particle_skill_chest(spell) - 0.6f * t + 0.12f * sinf(9.0f * t + 12.0f * cast->t));
    }
    particle_spell_pen(spell, 0.3f);
    particle_spell_rope(spell, points, POINTS, state->size_start, 0.25f * state->size_start, fade);
    for (int32 k = 2; k < POINTS; ++k) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, k);
        const v3_f32 side = particle_random_direction(h, -1.0f);
        particle_spell_pen_lit(spell, 0xA8B070);
        particle_spell_segment(spell, points[k], particle_skill_offset(points[k], side, 0.16f), 0.035f, fade, PARTICLE_SPRITE_SPIKE);
        if (k % 3 == 0) {
            particle_spell_pen_lit(spell, 0x5C9A30);
            particle_skill_leaf(spell, points[k], 0.11f, particle_random(h, 2) * OMS_TWO_PI_F32, 0.5f, 0.3f, fade, 0);
        }
    }
    particle_spell_pieces(spell, 0x5C8C34, points[POINTS - 1], cast->hash, 10, 2.0f, 0.03f, cast->age - 0.5f * state->life, 0.7f);
}

inline
void particle_skill_chains(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);
    CONSTEXPR int32 LINKS = 9;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 12);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.25f));
        const f32 angle = ((f32) i + 0.3f * particle_random(h, 2)) / (f32) count * OMS_TWO_PI_F32;
        const v3_f32 from = particle_spell_at_angle(angle, spell->radius, 0.0f);
        const v3_f32 to = particle_spell_at_angle(angle, 0.28f, state->height * particle_spell_random(h, 3, 0.35f, 0.8f));

        v3_f32 points[LINKS + 1];
        for (int32 k = 0; k <= LINKS; ++k) {
            const f32 t = (f32) k / (f32) LINKS;
            points[k] = particle_skill_between(from, to, t * grow);
            points[k].y += 0.03f * particle_wave(spell->time, 7.0f, t + particle_random(h, 4)) * 4.0f * t * (1.0f - t);
        }
        particle_spell_pen_lit(spell, 0x9098A8);
        particle_spell_rope(spell, points, LINKS + 1, state->size_start, state->size_start, grow > 0.0f ? fade : 0.0f, PARTICLE_SPRITE_CHAIN);
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_ground(spell, from, 0.42f, 0.5f * cast->age, 0.0f, fade * grow, PARTICLE_SPRITE_RUNES);
        particle_spell_glow(spell, from, 0.14f, 0.8f * fade * grow);
    }

    // Loops around the body
    v3_f32 points[11];
    const f32 tight = particle_spell_ramp(cast->age, 0.45f, 0.65f);
    for (int32 i = 0; i < 2; ++i) {
        for (int32 k = 0; k < 11; ++k) {
            const f32 angle = (f32) k * 0.1f * OMS_TWO_PI_F32;
            points[k] = particle_spell_at_angle(angle, 0.6f - 0.25f * tight, state->height * (0.42f + 0.2f * (f32) i) + 0.08f * sinf(angle + 3.0f * (f32) i));
        }
        particle_spell_pen_lit(spell, 0xA0A8B8);
        particle_spell_rope(spell, points, 11, state->size_start, state->size_start, tight * fade, PARTICLE_SPRITE_CHAIN);
    }
    particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, fade);
}

inline
void particle_skill_grapple(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Flies to the target, holds it for a moment + pulls it back
    const f32 out = particle_spell_ramp(cast->t, 0.0f, 0.25f);
    const f32 back = particle_spell_ramp(cast->t, 0.4f, 0.85f);
    const f32 length = state->height * out * (1.0f - 0.85f * back * back);
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 slack = 0.10f * (1.0f - particle_spell_ramp(cast->t, 0.2f, 0.4f));

    CONSTEXPR int32 LINKS_MAX = 40;
    const int32 links = oms_clamp((int32) (length / 0.24f) + 1, 1, LINKS_MAX);
    v3_f32 points[LINKS_MAX + 1];
    for (int32 k = 0; k <= links; ++k) {
        const f32 t = (f32) k / (f32) links;
        points[k] = { slack * sinf(9.0f * t + 20.0f * cast->t) * t * (1.0f - t) * 4.0f, particle_skill_chest(spell), length * t };
    }
    particle_spell_pen_lit(spell, 0x98A0B0);
    particle_spell_rope(spell, points, links + 1, state->size_start, state->size_start, fade, PARTICLE_SPRITE_CHAIN);

    // Hook with three arms
    const v3_f32 head = points[links];
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 arm = particle_spell_at_angle((f32) i / 3.0f * OMS_TWO_PI_F32, 0.24f, 0.0f);
        const v3_f32 end = { head.x + arm.x, head.y + arm.z, head.z + 0.16f };
        particle_spell_segment(spell, { head.x, head.y, head.z - 0.05f }, end, 0.05f, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_segment(spell, end, { head.x + 0.75f * arm.x, head.y + 0.75f * arm.z, head.z - 0.14f }, 0.05f, fade, PARTICLE_SPRITE_SPIKE);
    }
    const f32 hit = cast->age - 0.25f * state->life;
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    particle_skill_flash(spell, target, 0.8f, hit, 0.2f);
    particle_spell_sparks(spell, target, cast->hash, 16, 3.0f, hit, 0.5f);
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(spell, { 0.0f, particle_skill_chest(spell), 0.0f }, head, 0.18f, 0.35f * fade, PARTICLE_SPRITE_STRIP);
    particle_spell_light(spell, head, 0.6f * fade);
}

inline
void particle_skill_hands(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ramp(cast->t, 0.0f, 0.1f) * particle_skill_fade(cast, 0.88f);
    particle_spell_pen_lit(spell, 0x181410, 0.8f);
    particle_spell_ground(spell, {}, 1.2f * spell->radius, 0.3f * cast->age, 0.0f, 0.9f * open, PARTICLE_SPRITE_SWIRL);

    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.12f)) * (1.0f - particle_spell_ramp(cast->t, 0.8f, 0.95f));
        if (rise <= 0.0f) {
            continue;
        }

        const v3_f32 base = particle_spell_at_angle((f32) i * 2.39996f, spell->radius * sqrtf(((f32) i + 0.5f) / (f32) count), 0.0f);
        const f32 length = state->height * particle_spell_random(h, 2, 0.65f, 1.0f);
        const f32 sway = 0.22f * particle_wave(spell->time, 0.7f, particle_random(h, 3));

        // They reach for the center
        const v3_f32 top = {
            base.x * (1.0f - 0.25f / spell->radius) + sway * length, length * rise, base.z * (1.0f - 0.25f / spell->radius) + 0.6f * sway * length
        };
        particle_spell_pen(spell, particle_random(h, 4), 0.55f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, { base.x, length * (rise - 1.0f), base.z }, top, 0.24f * length, 1.0f, PARTICLE_SPRITE_HAND);
        particle_spell_pieces(spell, 0x4A3828, { base.x, 0.02f, base.z }, h, 2, 1.4f, 0.03f, cast->age - start * state->life, 0.9f);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 14.0f, 1.4f, i, &part); ++i) {
        particle_spell_pen(spell, part.t);
        particle_spell_glow(spell, particle_spell_in_area(spell, part.hash, 1.1f * part.t), 0.05f, open * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.8f * open);
}

inline
void particle_skill_trap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.9f);
    const f32 snap = 0.3f * state->life;

    // Angle of the jaws: flat on the ground -> closed
    const f32 close = particle_spell_ramp(cast->age, snap, snap + 0.07f);
    f32 sin_a;
    f32 cos_a;
    SINCOSF(0.12f + 1.25f * close, sin_a, cos_a);

    CONSTEXPR int32 TEETH = 9;
    v3_f32 points[TEETH];
    for (int32 side = -1; side <= 1; side += 2) {
        for (int32 k = 0; k < TEETH; ++k) {
            const f32 angle = (f32) k / (f32) (TEETH - 1) * OMS_PI_F32;
            const f32 away = spell->radius * sinf(angle);
            points[k] = { spell->radius * cosf(angle), 0.06f + away * sin_a, (f32) side * away * cos_a };
        }
        particle_spell_pen(spell, 0.7f);
        particle_spell_rope(spell, points, TEETH, state->size_start, state->size_start, fade);
        for (int32 k = 1; k < TEETH - 1; ++k) {
            // The teeth point at the other jaw
            const v3_f32 tip = { points[k].x * 0.95f, points[k].y + 0.16f * cos_a, points[k].z - (f32) side * 0.16f * sin_a };
            particle_spell_pen(spell, 0.0f, 1.2f);
            particle_spell_segment(spell, points[k], tip, 0.045f, fade, PARTICLE_SPRITE_SPIKE);
        }
    }
    particle_spell_pen(spell, 0.8f);
    particle_skill_block(spell, { 0.0f, 0.05f, 0.0f }, 0.18f, fade);
    points[0] = { spell->radius, 0.05f, 0.0f };
    for (int32 k = 1; k < 7; ++k) {
        points[k] = { spell->radius + 0.11f * (f32) k, 0.04f, 0.08f * sinf((f32) k * 1.4f) };
    }
    particle_spell_rope(spell, points, 7, 0.04f, 0.04f, fade, PARTICLE_SPRITE_CHAIN);

    particle_spell_pieces(spell, 0x8A7050, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 2.2f, 0.03f, cast->age - snap, 0.9f);
    particle_spell_dust(spell, 0x9A8468, cast->hash, 8, 1.6f * spell->radius, 0.2f, particle_spell_ramp(cast->age, snap, snap + 0.7f), 0.5f);
}

inline
void particle_skill_bone_prison(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 40);
    const f32 sink = particle_spell_ramp(cast->t, 0.88f, 1.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.4f * (f32) i / (f32) count;
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.18f));
        if (rise <= 0.0f) {
            continue;
        }

        // Ribs: two bones that lean towards the center
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 down = state->height * ((1.0f - rise) + sink);
        const f32 level = state->height * particle_spell_random(h, 1, 0.92f, 1.08f);
        const v3_f32 base = particle_spell_at_angle(angle, spell->radius, -0.1f - down);
        const v3_f32 middle = particle_spell_at_angle(angle, 1.08f * spell->radius, 0.55f * level - down);
        const v3_f32 top = particle_spell_at_angle(angle, 0.45f * spell->radius, level - down);
        particle_spell_pen(spell, particle_random(h, 2));
        particle_spell_segment(spell, base, middle, state->size_start, 1.0f - sink, PARTICLE_SPRITE_BONE);
        particle_spell_segment(spell, middle, top, 0.8f * state->size_start, 1.0f - sink, PARTICLE_SPRITE_BONE);
        particle_spell_pieces(spell, 0x6A5840, { base.x, 0.02f, base.z }, h, 3, 1.6f, 0.03f, cast->age - start, 0.8f);
    }
    const f32 cap = particle_spell_ramp(cast->age, 0.5f, 0.7f) * (1.0f - sink);
    particle_spell_pen(spell, 0.0f, 1.1f);
    particle_spell_sprite(spell, { 0.0f, state->height + 0.15f, 0.0f }, 0.26f, 0.0f, cap, PARTICLE_SPRITE_SKULL);
}

inline
void particle_skill_insects(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.15f);
    const int32 count = oms_min(particle_spell_amount(spell), 400);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 turns = particle_spell_random(h, 1, 0.5f, 1.3f) * (i & 1 ? 1.0f : -1.0f);
        const f32 angle = (particle_random(h, 2) + turns * cast->age) * OMS_TWO_PI_F32;
        const f32 distance = spell->radius * particle_spell_random(h, 3, 0.15f, 1.0f) * (0.8f + 0.2f * sinf(7.0f * cast->age + 9.0f * particle_random(h, 4)));
        const f32 level = state->height * (0.5f + 0.45f * sinf(particle_spell_random(h, 5, 2.0f, 6.0f) * cast->age + 6.0f * particle_random(h, 6)));
        const v3_f32 position = particle_spell_at_angle(angle, distance, level + 0.05f);
        const v3_f32 way = particle_spell_at_angle(angle + (turns > 0.0f ? 1.57f : -1.57f), 0.03f, 0.0f);
        particle_spell_pen(spell, particle_random(h, 7), 0.8f);
        particle_spell_line(spell, position, way, state->size_start, alpha, PARTICLE_FLAG_SOLID);
    }
    particle_skill_clouds(spell, 0x3C4420, cast->hash, 10, state->height, 0.6f, 0.18f * alpha);
}

inline
void particle_skill_bloom(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    static const uint32 COLORS[4] = { 0xFFC0D8, 0xFFF0A0, 0xE0C0FF, 0xFFFFFF };
    const f32 fade = particle_skill_fade(cast, 0.8f);
    const int32 count = oms_min(particle_spell_amount(spell), 90);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.5f * place, 0.5f * place + 0.35f)) * fade;
        const v3_f32 base = particle_spell_at_angle((f32) i * 2.39996f, spell->radius * place, 0.0f);
        const f32 level = 0.32f * grow * particle_spell_random(h, 1, 0.5f, 1.0f);
        const v3_f32 top = { base.x + 0.05f * particle_wave(spell->time, 0.4f, particle_random(h, 2)), level, base.z };
        particle_spell_pen_lit(spell, 0x4C8C2C);
        particle_spell_segment(spell, base, top, 0.015f, grow > 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_ROPE);
        particle_spell_pen_lit(spell, COLORS[h & 3]);
        particle_skill_leaf(spell, top, 0.15f * grow, particle_random(h, 3) * OMS_TWO_PI_F32, 0.25f, 0.2f, 1.0f, PARTICLE_LEAF_SHAPE_BLOSSOM);
    }

    // Petals + healing light rise from the flowers
    ParticleSpellPart part;
    const f32 alpha = particle_spell_ramp(cast->t, 0.08f, 0.2f) * fade;
    for (int32 i = 0; particle_spell_stream(spell, 1, 22.0f, 1.8f, i, &part); ++i) {
        v3_f32 position = particle_spell_in_area(spell, part.hash, 0.3f + state->height * part.t);
        position.x += 0.2f * sinf(3.0f * part.age + 6.0f * particle_random(part.hash, 7));
        const f32 own = alpha * particle_spell_bell(part.t, 0.15f, 0.4f);
        if (i % 3 == 0) {
            particle_spell_pen(spell, part.t, 1.1f);
            particle_spell_sprite(spell, position, 0.13f, 0.0f, own, PARTICLE_SPRITE_PLUS);
        } else {
            particle_spell_pen_lit(spell, COLORS[part.hash & 3]);
            particle_skill_leaf(spell, position, 0.05f, 3.0f * part.age, 0.4f, 4.0f * part.age, own, PARTICLE_LEAF_CHERRY_BLOSSOM);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_pen(spell, 1.0f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.1f * spell->radius, 0.0f, 0.0f, 0.6f * alpha, PARTICLE_SPRITE_RING);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, alpha);
}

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
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.9f * spell->radius * open, 1.9f, 1.0f, fade, PARTICLE_SPRITE_CRACKS);
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, { 0.0f, 0.02f, 0.0f }, 0.8f * spell->radius * open, 3.0f, 1.0f, 0.55f * fade, PARTICLE_SPRITE_CRACKS);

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
                spell, { base.x, length * (rise - 1.0f), base.z }, { base.x + 0.5f * lean.x * length, length * rise, base.z + 0.5f * lean.z * length },
                state->size_start * particle_spell_random(h, 2, 0.8f, 1.4f), 1.0f, PARTICLE_SPRITE_SPIKE
            );
        } else {
            // Stones jump with every shock
            const f32 beat = cast->age * shocks + particle_random(h, 3) * 0.35f;
            const f32 t = beat - floorf(beat);
            const f32 size = 0.07f * particle_spell_random(h, 4, 0.5f, 1.5f);
            particle_spell_pen_lit(spell, i & 1 ? 0x8A7A64 : 0x5E4E3C);
            particle_spell_cube(
                spell, { base.x, size * 0.6f + 1.6f * t * (1.0f - t) * particle_spell_random(h, 5, 0.3f, 1.0f) * fade, base.z }, size, h,
                0.5f * (floorf(beat) + t), fade
            );
        }
    }

    // Dust of every shock
    const f32 wave = cast->age * shocks;
    particle_spell_dust(
        spell, 0x9A8468, particle_spell_hash(cast->hash, (int32) wave), 18, 1.1f * spell->radius, 0.5f, oms_max(wave - floorf(wave), 0.01f), 0.45f * fade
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
        particle_spell_segment(spell, { from.x, from.y + 0.01f, from.z }, { to.x, to.y + 0.01f, to.z }, 0.25f * width, fade);
        particle_spell_pen(spell, 0.9f);
        particle_spell_segment(
            spell, position, { position.x, 1.1f * particle_spell_random(h, 2, 0.6f, 1.0f), position.z }, 0.3f, 0.6f * fade * open, PARTICLE_SPRITE_PILLAR
        );

        // Edges
        for (int32 side = -1; side <= 1; side += 2) {
            const f32 length = 0.55f * particle_spell_random(h, 5 + side, 0.6f, 1.2f);
            const f32 rise = particle_spell_ease(open) * fade;
            const f32 x = position.x + (f32) side * (0.3f + 0.3f * width);
            particle_spell_pen_lit(spell, side > 0 ? 0x5C4C40 : 0x4A3C34);
            particle_spell_segment(
                spell, { x, length * (rise - 1.0f), position.z }, { x + (f32) side * 0.6f * length, length * rise, position.z + 0.15f },
                0.17f, 1.0f, PARTICLE_SPRITE_SPIKE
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
            spell, { particle_spell_random(part.hash, 2, -0.25f, 0.25f), 0.1f + 0.9f * part.t, z }, 0.16f * (1.1f - part.t), alpha * particle_spell_bell(part.t, 0.1f, 0.5f)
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
        const f32 up = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.1f)) * (1.0f - particle_spell_ramp(age, 0.5f, 0.9f));
        if (age < 0.0f) {
            break;
        }

        const int32 count = row + 2;
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, row * 16 + i);
            const f32 angle = 0.55f * (2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f) + particle_spell_random(h, 1, -0.05f, 0.05f);
            const v3_f32 base = particle_spell_at_angle(angle, state->height * t, 0.0f);
            const v3_f32 out = particle_spell_at_angle(angle + particle_spell_random(h, 4, -0.5f, 0.5f), 0.5f, 0.0f);
            const f32 length = spell->radius * (0.4f + 0.6f * t) * particle_spell_random(h, 2, 0.7f, 1.2f);
            if (up > 0.0f) {
                particle_spell_pen(spell, particle_random(h, 3));
                particle_spell_segment(
                    spell, { base.x, length * (up - 1.0f), base.z }, { base.x + out.x * length, length * up, base.z + out.z * length },
                    state->size_start * (0.6f + 0.6f * t), 1.0f, PARTICLE_SPRITE_SPIKE
                );
            }
            particle_spell_pieces(spell, 0x7A6A56, { base.x, 0.05f, base.z }, h, 3, 2.4f, 0.045f, age, 1.0f);
            particle_spell_pen_lit(spell, 0x9A8468);
            particle_spell_put(spell, { base.x, 0.25f + 0.5f * age, base.z }, 0.3f + 0.5f * age, 0.45f * (1.0f - particle_spell_ramp(age, 0.0f, 0.9f)));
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
            const v3_f32 side = particle_spell_at_angle((f32) i * 2.39996f, sqrtf(1.0f - y * y), y);
            const v3_f32 turned = { side.x, side.y * cos_a - side.z * sin_a, side.y * sin_a + side.z * cos_a };
            particle_spell_pen(spell, particle_random(h, 1), particle_spell_random(h, 2, 0.8f, 1.1f));
            Particle* const stone = particle_spell_put(
                spell, particle_skill_offset(position, turned, 0.62f * size), 0.62f * size * particle_spell_random(h, 3, 0.8f, 1.1f),
                particle_spell_ramp(cast->age, 0.0f, 0.12f), particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE)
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
                spell, { particle_spell_random(h, 1, -0.6f, 0.6f) * size, 0.15f + 0.5f * age, state->height * start / roll - 0.3f }, 0.2f + 0.5f * age, 0.45f * (1.0f - age)
            );
        }
    }
    const v3_f32 end = { 0.0f, size, state->height };
    particle_spell_pieces(spell, state->color_start, end, cast->hash, 40, 4.0f, 0.28f * size, cast->age - roll, state->life - roll);
    particle_spell_pieces(spell, state->color_end, end, cast->hash + 7U, 30, 5.0f, 0.12f * size, cast->age - roll, state->life - roll);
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
            particle_skill_block(spell, { left, level, particle_spell_random(stone, 3, -0.06f, 0.06f) }, 1.02f * edge, 1.0f);
        }
        particle_spell_pieces(spell, 0x6A5848, { left, 0.05f, 0.25f }, h, 5, 2.0f, 0.045f, cast->age - start, 0.9f);
        const f32 dust = particle_spell_ramp(cast->age, start, start + 0.9f);
        particle_spell_pen_lit(spell, 0x9A8468);
        particle_spell_put(spell, { left, 0.2f + 0.3f * dust, 0.35f }, 0.3f + 0.3f * dust, dust > 0.0f ? 0.5f * (1.0f - dust) : 0.0f);
        particle_spell_put(spell, { left, 0.2f + 0.3f * dust, -0.35f }, 0.3f + 0.3f * dust, dust > 0.0f ? 0.5f * (1.0f - dust) : 0.0f);
    }
}

inline
void particle_skill_volcano(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f)) * (1.0f - particle_spell_ramp(cast->t, 0.9f, 1.0f));
    const f32 active = particle_spell_ramp(cast->t, 0.1f, 0.16f) * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.85f));
    const f32 top = 0.55f * state->height;

    // Cone out of rocks
    for (int32 i = 0; i < 26; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / 26.0f * OMS_TWO_PI_F32;
        const v3_f32 base = particle_spell_at_angle(angle, 0.55f * spell->radius, -0.05f);
        const v3_f32 end = particle_spell_at_angle(angle, 0.16f * spell->radius, top * rise * particle_spell_random(h, 1, 0.85f, 1.1f));
        particle_spell_pen_lit(spell, i & 1 ? 0x3C322C : 0x54463C);
        particle_spell_segment(spell, base, end, 0.24f * spell->radius, rise > 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_SPIKE);
        if (i % 5 == 0) {
            particle_spell_pen(spell, 0.6f, 1.2f);
            particle_spell_segment(
                spell, particle_spell_at_angle(angle, 0.66f * spell->radius, 0.03f), particle_spell_at_angle(angle, 0.24f * spell->radius, top * rise), 0.05f, active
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

        const v3_f32 side = particle_spell_at_angle(particle_random(h, 1) * OMS_TWO_PI_F32, particle_spell_random(h, 2, 0.3f, 1.5f), 0.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            { 0.0f, top, 0.0f }, { side.x, particle_spell_random(h, 3, 3.5f, 5.5f), side.z }, state->gravity, age, &flight
        );
        const f32 cool = particle_spell_ramp(age, 0.4f, 1.7f);
        particle_spell_pen(spell, cool);
        particle_spell_glow(spell, { position.x, position.y + 0.05f, position.z }, state->size_start * (1.0f - 0.5f * cool), 1.0f - cool);
    }
    particle_spell_pen(spell, 0.3f, 1.3f);
    particle_spell_segment(spell, { 0.0f, 0.9f * top, 0.0f }, { 0.0f, top + 1.3f, 0.0f }, 0.35f, active, PARTICLE_SPRITE_PILLAR);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 9.0f, 2.2f, i, &part); ++i) {
        particle_spell_pen_lit(spell, 0x3A3432, 1.1f);
        particle_spell_put(
            spell, { 0.3f * particle_spell_random(part.hash, 1, -1.0f, 1.0f) * part.age, top + 0.9f * part.age, 0.2f * part.age }, 0.2f + 0.3f * part.age,
            0.5f * active * particle_spell_bell(part.t, 0.1f, 0.6f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, top + 0.6f, 0.0f }, active * (0.9f + 0.1f * particle_wave(spell->time, 5.0f, 0.0f)));
}

inline
void particle_skill_quagmire(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f)) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 0.5f * (f32) i, 0.9f);
        particle_spell_ground(
            spell, { 0.0f, 0.01f * (f32) i, 0.0f }, spell->radius * open * (1.0f - 0.18f * (f32) i), (i & 1 ? -0.12f : 0.12f) * cast->age, 0.0f, 1.0f, PARTICLE_SPRITE_SWIRL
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
            particle_spell_pieces(spell, state->color_start, { 0.85f * base.x, 0.05f, 0.85f * base.z }, part.hash, 4, 1.3f, 0.02f, part.age - 0.975f, 0.32f);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_clouds(spell, 0x6C7048, cast->hash, 7, 0.2f, 0.5f, 0.18f * open);
}

// Water + ice

inline
void particle_skill_frost_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.75f);
    particle_skill_ring(spell, {}, 1.15f * spell->radius, cast->age, 0.55f);
    particle_skill_ring(spell, { 0.0f, 0.3f, 0.0f }, spell->radius, cast->age - 0.06f, 0.5f);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 1.4f, cast->age, 0.25f);

    // Ice stays on the ground
    particle_spell_pen(spell, 0.4f, 0.8f);
    particle_spell_ground(
        spell, {}, 1.05f * spell->radius * particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.45f)), 0.7f, 1.0f, 0.9f * fade, PARTICLE_SPRITE_CRACKS
    );
    const int32 count = oms_min(particle_spell_amount(spell), 150);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = particle_spell_random(h, 1, 0.35f, 1.0f);
        const f32 start = 0.35f * place;
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.15f)) * fade;
        const f32 angle = (f32) i * 2.39996f;
        const f32 length = state->height * particle_spell_random(h, 2, 0.4f, 1.0f) * place * grow;
        particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 3), 0.45f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell, particle_spell_at_angle(angle, spell->radius * place, -0.03f), particle_spell_at_angle(angle, spell->radius * place + 0.8f * length, length),
            state->size_start * particle_spell_random(h, 4, 0.7f, 1.2f), length > 0.01f ? 1.0f : 0.0f, PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_dust(spell, 0xE8F6FF, cast->hash, 22, 1.1f * spell->radius, 0.5f, particle_spell_ramp(cast->age, 0.0f, 1.3f), 0.5f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.4f + 0.8f * (1.0f - particle_spell_ramp(cast->age, 0.0f, 0.5f)) * fade);
}

inline
void particle_skill_ice_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 breaks = 0.8f * state->life;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = 2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f;
        const f32 start = 0.4f * fabsf(place);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.2f));
        const f32 length = state->height * particle_spell_random(h, 1, 0.7f, 1.1f) * (1.0f - 0.25f * place * place) * rise;
        const v3_f32 base = { place * spell->radius, -0.05f, i & 1 ? 0.16f : -0.10f };
        const v3_f32 top = { base.x + particle_spell_random(h, 2, -0.12f, 0.12f), length, base.z + particle_spell_random(h, 3, -0.1f, 0.1f) };
        if (cast->age < breaks) {
            particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 4), 0.42f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, base, top, state->size_start * particle_spell_random(h, 5, 0.8f, 1.2f), rise > 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_SPIKE);
        } else {
            particle_spell_pieces(spell, 0xC4E6FF, { base.x, 0.45f * length, base.z }, h, 9, 2.0f, 0.07f, cast->age - breaks, state->life - breaks);
        }
        const f32 mist = particle_spell_ramp(cast->age, start, start + 1.2f);
        particle_spell_pen_lit(spell, 0xE8F6FF);
        particle_spell_put(spell, { base.x, 0.25f + 0.3f * mist, 0.4f * (i & 1 ? 1.0f : -1.0f) }, 0.4f, mist > 0.0f ? 0.4f * (1.0f - mist) : 0.0f);
    }
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.5f * (1.0f - particle_spell_ramp(cast->age, breaks, state->life)));
}

inline
void particle_skill_blizzard(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.15f);

    particle_spell_pen(spell, 0.5f);
    particle_spell_ground(spell, {}, 1.05f * spell->radius, 0.0f, 0.0f, 0.8f * alpha, PARTICLE_SPRITE_RING);
    particle_spell_pen_lit(spell, 0xE8F4FF);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, spell->radius, 0.2f * cast->age, 0.0f, 0.5f * alpha, PARTICLE_SPRITE_SWIRL);

    // Clouds at the top
    particle_spell_pen_lit(spell, 0x8C9CB4);
    for (int32 i = 0; i < 22; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 position = particle_spell_at_angle((f32) i * 2.39996f + 0.3f * cast->age, spell->radius * sqrtf(((f32) i + 0.5f) / 22.0f), state->height + 0.3f * particle_random(h, 1));
        particle_spell_put(spell, position, 0.75f, 0.65f * alpha);
    }

    // The flakes whirl around the center
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 4) * OMS_TWO_PI_F32 + 2.2f * part.age;
        const f32 distance = spell->radius * sqrtf(particle_random(part.hash, 3));
        const v3_f32 position = particle_spell_at_angle(angle, distance, state->height * (1.0f - part.t));
        const v3_f32 way = particle_spell_at_angle(angle + 1.57f, 0.05f, -0.09f);
        particle_spell_pen_lit(spell, 0xF4FAFF, 1.8f);
        particle_spell_line(spell, position, way, state->size_start, alpha * particle_spell_bell(part.t, 0.1f, 0.1f), PARTICLE_FLAG_SOLID);
    }
    for (int32 i = 0; particle_spell_stream(spell, 2, 9.0f, 0.9f, i, &part); ++i) {
        const v3_f32 target = particle_spell_in_area(spell, part.hash);
        const f32 level = state->height * (1.0f - part.age / 0.45f);
        if (level > 0.0f) {
            particle_spell_pen(spell, 0.4f, 0.5f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, { target.x, level + 0.7f, target.z }, { target.x, level, target.z }, 0.09f, alpha, PARTICLE_SPRITE_SPIKE);
        } else {
            particle_spell_pieces(spell, 0xC8E8FF, { target.x, 0.03f, target.z }, part.hash, 5, 2.0f, 0.035f, part.age - 0.45f, 0.45f);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_frozen_orb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.8f * state->life;
    const f32 size = spell->radius;
    const int32 count = oms_min(particle_spell_amount(spell), 120);

    // Shards fly to all sides while the orb moves on
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = flight * (f32) i / (f32) count;
        const f32 age = cast->age - start;
        if (age < 0.0f || age > 0.55f) {
            continue;
        }

        const v3_f32 from = { 0.0f, particle_skill_chest(spell), state->height * start / flight };
        const v3_f32 way = particle_spell_at_angle((f32) i * 2.39996f, 1.0f, particle_spell_random(h, 1, -0.25f, 0.15f));
        particle_spell_pen(spell, 0.35f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell, particle_skill_offset(from, way, size + 4.0f * age), particle_skill_offset(from, way, size + 0.35f + 4.0f * age), state->size_start,
            1.0f - particle_spell_ramp(age, 0.35f, 0.55f), PARTICLE_SPRITE_SPIKE
        );
        particle_spell_pen(spell, 0.8f);
        particle_spell_segment(
            spell, particle_skill_offset(from, way, size + 4.0f * age), particle_skill_offset(from, way, size + 2.8f * age), 0.03f, 0.5f * (1.0f - age / 0.55f)
        );
    }

    const v3_f32 position = { 0.0f, particle_skill_chest(spell), state->height * oms_min(cast->age / flight, 1.0f) };
    if (cast->age < flight) {
        particle_spell_pen(spell, 1.0f, 0.9f);
        particle_spell_glow(spell, position, 2.1f * size, 0.7f);
        for (int32 i = 0; i < 14; ++i) {
            const v3_f32 way = particle_random_direction(particle_spell_hash(cast->hash, i + 300), -1.0f);
            particle_spell_pen(spell, 0.3f, 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, position, particle_skill_offset(position, way, 1.2f * size), 0.4f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
        }
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_sprite(spell, position, 2.4f * size, 3.0f * cast->age, 0.9f, PARTICLE_SPRITE_STAR);
        particle_spell_light(spell, position, 1.0f);
    }
    particle_skill_flash(spell, position, 2.0f, cast->age - flight, 0.25f);
    particle_spell_pieces(spell, 0xC4E6FF, position, cast->hash, 40, 4.0f, 0.06f, cast->age - flight, state->life - flight);
}

/**
 * Cone out of the mouth of a dragon
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleSpellPart*  cast    Cast
 * @param bool                      is_fire false = frost
 *
 * @return void
 */
inline
void particle_skill_breath(ParticleSpell* const spell, const ParticleSpellPart* const cast, bool is_fire) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 420);
    const f32 flight = 0.75f;
    const f32 duration = state->life - flight;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - duration * ((f32) i + particle_random(h, 1)) / (f32) count;
        if (age < 0.0f || age >= flight) {
            continue;
        }

        const f32 t = age / flight;
        const f32 way = state->height * (1.0f - (1.0f - t) * sqrtf(1.0f - t));
        const v3_f32 direction = { particle_spell_random(h, 2, -0.42f, 0.42f), particle_spell_random(h, 3, -0.22f, 0.16f), 1.0f };
        const v3_f32 position = {
            direction.x * way, oms_max(particle_skill_chest(spell) + 0.25f + direction.y * way - (is_fire ? 0.0f : 0.2f * t), 0.1f), 0.25f + way
        };
        const f32 alpha = particle_spell_bell(t, 0.08f, 0.6f);
        if (is_fire) {
            if (i % 5 == 0) {
                particle_spell_pen_lit(spell, 0x403834);
                particle_spell_put(spell, { position.x, position.y + 0.4f * t, position.z }, 0.15f + 0.5f * t, 0.35f * alpha * t);
            } else {
                particle_spell_pen(spell, t, 1.1f);
                particle_spell_glow(spell, position, 0.10f + 0.5f * t * particle_spell_random(h, 4, 0.6f, 1.1f), alpha);
            }
        } else if (i % 4 == 0) {
            particle_spell_pen(spell, 0.3f, 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell, position, { position.x + 0.22f * direction.x, position.y + 0.22f * direction.y, position.z + 0.22f }, state->size_start, alpha, PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pen(spell, t, 0.7f);
            particle_spell_glow(spell, position, 0.08f + 0.42f * t * particle_spell_random(h, 4, 0.6f, 1.1f), 0.55f * alpha);
        }
    }
    const f32 active = 1.0f - particle_spell_ramp(cast->age, duration, state->life);
    particle_spell_light(spell, { 0.0f, particle_skill_chest(spell), 0.3f * state->height }, active);
    particle_spell_light(spell, { 0.0f, particle_skill_chest(spell), 0.7f * state->height }, active * particle_spell_ramp(cast->age, 0.2f, 0.6f));
}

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
        const f32 level = top * (1.0f - 0.45f * place * place) * (0.92f + 0.08f * particle_wave(spell->time, 0.9f, 3.0f * place));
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
            particle_spell_pen(spell, 1.0f - 0.75f * light * light, 0.42f + 0.12f * particle_wave(spell->time, 0.7f, particle_random(ball, 1)));
            spell->pen_flags = 0;
            particle_spell_put(spell, points[k], width * particle_spell_random(ball, 2, 0.85f, 1.15f), 0.9f * fade * oms_min(2.0f * size, 1.0f));
        }
        particle_spell_pen_lit(spell, 0xF4FCFF, 1.7f);
        for (int32 k = 0; k < 4; ++k) {
            const uint32 foam = particle_spell_hash(h, k + (int32) (spell->time * 9.0 + (f64) i) % 64);
            particle_spell_put(
                spell, {
                    x + particle_spell_random(foam, 1, -0.15f, 0.15f), points[6].y + particle_spell_random(foam, 2, -0.10f, 0.22f),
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
            { particle_spell_random(h, 1, -1.0f, 1.0f) * spell->radius, 0.8f * top, state->height * start / state->life + 0.3f },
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
    const f32 active = particle_spell_ramp(cast->age, warn, warn + 0.12f) * (1.0f - particle_spell_ramp(cast->t, 0.7f, 0.85f));
    const f32 level = state->height * active * (0.93f + 0.07f * particle_wave(spell->time, 2.7f, 0.0f));

    // Bubbling water before it
    particle_spell_pen(spell, 0.8f, 0.7f);
    particle_spell_ground(spell, {}, spell->radius * particle_spell_bell(cast->t, 0.12f, 0.15f), 0.5f * cast->age, 0.0f, 0.8f, PARTICLE_SPRITE_SWIRL);
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 0.6f - 0.3f * (f32) i, 0.75f);
        particle_spell_segment(
            spell, {}, { 0.0f, level * (1.0f - 0.07f * (f32) i), 0.0f }, spell->radius * (0.52f - 0.15f * (f32) i), active > 0.0f ? 0.85f : 0.0f, PARTICLE_SPRITE_PILLAR
        );
    }
    const int32 count = oms_min(particle_spell_amount(spell), 420);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - warn - 0.55f * state->life * (f32) i / (f32) count;
        if (age < 0.0f || age > 1.6f) {
            continue;
        }

        const v3_f32 side = particle_spell_at_angle(particle_random(h, 1) * OMS_TWO_PI_F32, particle_spell_random(h, 2, 0.2f, 1.3f), 0.0f);
        const f32 speed = sqrtf(2.0f * oms_max(state->gravity, 0.5f) * state->height) * particle_spell_random(h, 3, 0.75f, 1.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw({ 0.1f * side.x, 0.05f, 0.1f * side.z }, { side.x, speed, side.z }, state->gravity, age, &flight);
        particle_spell_pen_lit(spell, i & 1 ? 0xD0F0FF : 0x90CCF0, 1.6f);
        particle_spell_line(
            spell, position, { 0.0f, 0.02f * (speed - state->gravity * age), 0.0f }, state->size_start * particle_spell_random(h, 4, 0.6f, 1.2f),
            0.9f * (1.0f - particle_spell_ramp(age, 1.1f, 1.6f)), PARTICLE_FLAG_SOLID
        );
        if (i % 6 == 0) {
            particle_spell_pen_lit(spell, 0xF0FAFF);
            particle_spell_put(spell, { position.x, oms_max(position.y, 0.3f), position.z }, 0.3f + 0.3f * age, 0.3f * (1.0f - age / 1.6f));
        }
    }
}

inline
void particle_skill_whirlpool(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f)) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    for (int32 i = 0; i < 3; ++i) {
        particle_spell_pen(spell, 1.0f - 0.4f * (f32) i, 0.6f);
        spell->pen_flags = 0;
        particle_spell_ground(
            spell, { 0.0f, 0.02f * (f32) i, 0.0f }, spell->radius * open * (1.0f - 0.22f * (f32) i), (2.0f + (f32) i) * cast->age, 0.0f, 0.95f, PARTICLE_SPRITE_SWIRL
        );
    }

    // Arms of foam that run into the center
    for (int32 i = 0; i < 88; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 t = (f32) (i / 4) / 21.0f;
        const v3_f32 foam = particle_spell_at_angle(
            3.2f * cast->age + 0.25f * (f32) (i % 4) * OMS_TWO_PI_F32 + 3.4f * t + particle_spell_random(h, 1, -0.1f, 0.1f),
            spell->radius * open * (1.0f - 0.9f * t), 0.08f + 0.10f * (1.0f - t)
        );
        particle_spell_pen_lit(spell, 0xF0FAFF, 1.7f);
        particle_spell_put(spell, foam, (0.16f - 0.11f * t) * particle_spell_random(h, 2, 0.7f, 1.3f), 0.6f * open);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
        const f32 distance = spell->radius * (1.1f - part.t);
        const v3_f32 position = particle_spell_at_angle(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 4.0f * part.age + 2.0f * part.t * part.t, distance,
            0.15f + state->height * particle_random(part.hash, 2) * part.t * (1.0f - part.t) * 4.0f
        );
        particle_spell_pen_lit(spell, 0xD8F2FF, 1.7f);
        particle_spell_put(spell, position, state->size_start * particle_spell_random(part.hash, 3, 0.6f, 1.2f), 0.9f * open * particle_spell_bell(part.t, 0.1f, 0.2f), PARTICLE_FLAG_SOLID);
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
                points[k] = particle_skill_offset(
                    center, particle_spell_at_angle((i & 1 ? 1.8f : -1.5f) * cast->age + 2.4f * t + 1.7f * (f32) i, sqrtf(1.0f - y * y), y), 1.01f * size
                );
            }
            particle_spell_pen(spell, 0.0f, 0.8f);
            particle_spell_rope(spell, points, POINTS, 0.05f, 0.02f, 0.6f, PARTICLE_SPRITE_BEAM);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
            const v3_f32 side = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32, 0.55f * size * particle_random(part.hash, 2), 0.0f);
            particle_spell_pen(spell, 0.0f, 0.8f);
            spell->pen_flags = 0;
            particle_spell_put(
                spell, { side.x, center.y + size * (1.3f * part.t - 0.65f), side.z }, 0.05f * particle_spell_random(part.hash, 3, 0.5f, 1.3f), particle_spell_bell(part.t, 0.2f, 0.1f),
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
            particle_skill_offset(center, way, 0.9f * spell->radius), { 1.8f * way.x, 1.8f * way.y, 1.8f * way.z }, state->gravity, age, &flight
        );
        particle_spell_pen_lit(spell, 0xB8E4FF, 1.7f);
        particle_spell_put(spell, position, 0.05f, 1.0f - age / (state->life - burst), PARTICLE_FLAG_SOLID);
    }
    particle_spell_light(spell, center, 0.4f);
}

// Fire

inline
void particle_skill_fire_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 width = 2.0f * spell->radius * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f));
    const f32 fade = particle_skill_fade(cast, 0.82f);
    particle_skill_flames(spell, 1, state->rate, width, state->height, state->size_start, fade);

    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_segment(spell, { -0.5f * width, 0.05f, 0.0f }, { 0.5f * width, 0.05f, 0.0f }, 0.22f, fade);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 2, 24.0f, 1.3f, i, &part); ++i) {
        const f32 x = particle_spell_random(part.hash, 1, -0.5f, 0.5f) * width;
        particle_spell_pen(spell, part.t, 1.3f);
        particle_spell_glow(
            spell, { x + 0.12f * sinf(6.0f * part.age + 9.0f * particle_random(part.hash, 2)), 0.3f + (state->height + 0.6f) * part.t, 0.0f }, 0.03f,
            fade * particle_spell_bell(part.t, 0.1f, 0.4f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    for (int32 i = -1; i <= 1; ++i) {
        particle_spell_light(spell, { 0.35f * (f32) i * width, 0.6f, 0.0f }, fade * (0.9f + 0.1f * particle_wave(spell->time, 6.0f, 0.3f * (f32) i)));
    }
}

inline
void particle_skill_fire_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(cast->t);
    const int32 count = oms_min(particle_spell_amount(spell), 200);

    // Two waves of flames
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = ((f32) i + particle_random(h, 1)) / (f32) count * OMS_TWO_PI_F32;
        const f32 late = 0.25f * particle_random(h, 2);
        const f32 t = particle_spell_ramp(cast->t, late * 0.5f, 1.0f);
        if (t <= 0.0f) {
            continue;
        }
        const v3_f32 position = particle_spell_at_angle(angle, spell->radius * particle_spell_ease(t) * (1.0f - late), 0.12f + state->height * t * particle_random(h, 3));
        particle_spell_pen(spell, t);
        particle_spell_flame(spell, position, state->size_start * particle_spell_random(h, 4, 0.7f, 1.3f) * (1.0f - 0.4f * t), 1.0f - t);
    }
    particle_skill_ring(spell, {}, 1.1f * spell->radius, cast->age, 0.7f * state->life);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 2.0f, cast->age, 0.25f);
    particle_spell_sparks(spell, { 0.0f, 0.4f, 0.0f }, cast->hash, 40, 5.0f, cast->age, 0.9f);
    particle_spell_pen_lit(spell, 0x181210, 0.6f);
    particle_spell_ground(spell, {}, spell->radius * way, 0.0f, 1.0f, 0.7f * (1.0f - cast->t), PARTICLE_SPRITE_CRACKS);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.6f * (1.0f - cast->t));
}

inline
void particle_skill_flame_pillar(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 warn = 0.25f * state->life;
    const f32 active = particle_spell_ramp(cast->age, warn, warn + 0.1f) * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.95f));

    particle_spell_pen(spell, 0.7f, 1.1f);
    particle_spell_ground(spell, {}, 1.25f * spell->radius, cast->age, 0.0f, particle_spell_bell(cast->t, 0.15f, 0.2f), PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.8f);
    particle_spell_segment(spell, {}, { 0.0f, state->height, 0.0f }, 0.85f * spell->radius, 0.7f * active, PARTICLE_SPRITE_PILLAR);
    particle_spell_pen(spell, 0.1f, 1.3f);
    particle_spell_segment(spell, {}, { 0.0f, 0.9f * state->height, 0.0f }, 0.4f * spell->radius, 0.9f * active, PARTICLE_SPRITE_PILLAR);

    // Flames wind upwards
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const v3_f32 position = particle_spell_at_angle(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 5.0f * part.age, spell->radius * particle_spell_random(part.hash, 2, 0.4f, 0.9f) * (1.0f - 0.4f * part.t),
            0.2f + state->height * 0.9f * part.t
        );
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, position, state->size_start * particle_spell_random(part.hash, 3, 0.6f, 1.2f), active * particle_spell_bell(part.t, 0.1f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_ring(spell, {}, 2.0f * spell->radius, cast->age - warn, 0.5f);
    particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 30, 5.0f, cast->age - warn, 0.9f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.2f + 1.4f * active);
    particle_spell_light(spell, { 0.0f, 0.7f * state->height, 0.0f }, active);
}

inline
void particle_skill_phoenix(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.75f * state->life;
    const f32 t = particle_spell_ramp(cast->age, 0.0f, flight);
    const f32 fade = 1.0f - particle_spell_ramp(cast->age, flight, flight + 0.15f);
    const v3_f32 center = { 0.0f, 1.0f + 0.9f * sinf(t * OMS_PI_F32), state->height * t };
    const f32 flap = 0.55f * particle_wave(spell->time, 2.2f, 0.0f);

    particle_skill_wings(spell, center, spell->radius, 0.75f + 0.25f * particle_spell_ramp(t, 0.0f, 0.2f), flap, fade);

    // Body, head with a beak + a long tail
    for (int32 i = 0; i < 9 && fade > 0.0f; ++i) {
        const f32 k = (f32) i / 8.0f;
        particle_spell_pen(spell, k, 1.2f);
        particle_spell_glow(
            spell, { 0.05f * sinf(6.0f * k + 9.0f * cast->age), center.y + 0.22f - 0.4f * k, center.z + 0.45f * spell->radius * (1.0f - 2.6f * k) }, 0.22f * spell->radius * (1.1f - 0.7f * k), fade
        );
    }
    particle_spell_pen(spell, 0.0f, 1.5f);
    particle_spell_segment(
        spell, { 0.0f, center.y + 0.24f, center.z + 0.5f * spell->radius }, { 0.0f, center.y + 0.14f, center.z + 0.78f * spell->radius }, 0.07f, fade, PARTICLE_SPRITE_SPIKE
    );

    // Flames that stay behind
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = flight * (f32) i / (f32) count;
        const f32 age = cast->age - start;
        if (age < 0.0f || age > 0.7f) {
            continue;
        }
        const f32 then = start / flight;
        particle_spell_pen(spell, age / 0.7f);
        particle_spell_flame(
            spell, { particle_spell_random(h, 1, -0.9f, 0.9f) * spell->radius, 1.0f + 0.9f * sinf(then * OMS_PI_F32) + particle_spell_random(h, 2, -0.2f, 0.3f), state->height * then - 0.3f },
            state->size_start * particle_spell_random(h, 3, 0.5f, 1.1f), 0.8f * (1.0f - age / 0.7f)
        );
    }
    const v3_f32 end = { 0.0f, 1.0f, state->height };
    particle_spell_blast(spell, end, cast->hash, 26, 0.3f, 1.1f, cast->age - flight, state->life - flight);
    particle_spell_sparks(spell, end, cast->hash, 26, 5.0f, cast->age - flight, 0.8f);
    particle_spell_light(spell, center, 1.0f + 0.5f * (1.0f - fade));
}

inline
void particle_skill_fire_trap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 trigger = 0.5f * state->life;

    // It blinks faster until it explodes
    const f32 wait = particle_spell_ramp(cast->age, 0.0f, trigger);
    const f32 blink = 0.55f + 0.45f * sinf(wait * wait * 45.0f);
    const f32 visible = 1.0f - particle_spell_ramp(cast->age, trigger, trigger + 0.1f);
    particle_spell_pen(spell, 0.8f, 0.6f + 0.8f * blink);
    particle_spell_ground(spell, {}, 0.55f * spell->radius, 0.7f * cast->age, 0.0f, visible, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.3f, 0.5f + blink);
    particle_spell_glow(spell, { 0.0f, 0.12f, 0.0f }, 0.14f + 0.05f * blink, visible);
    for (int32 i = 0; i < 3; ++i) {
        const f32 angle = (f32) i / 3.0f * OMS_TWO_PI_F32;
        particle_spell_pen_lit(spell, 0x6C6058);
        particle_spell_segment(spell, particle_spell_at_angle(angle, 0.26f, 0.0f), particle_spell_at_angle(angle, 0.12f, 0.2f), 0.06f, visible, PARTICLE_SPRITE_SPIKE);
    }

    const f32 age = cast->age - trigger;
    particle_spell_blast(spell, { 0.0f, 0.3f, 0.0f }, cast->hash, oms_min(particle_spell_amount(spell), 120), state->size_start, 0.9f * spell->radius, age, state->life - trigger);
    particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 40, 6.0f, age, 0.9f);
    particle_spell_pieces(spell, 0x4A4038, { 0.0f, 0.1f, 0.0f }, cast->hash, 16, 4.0f, 0.05f, age, state->life - trigger);
    particle_skill_ring(spell, {}, 1.3f * spell->radius, age, 0.45f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, age < 0.0f ? 0.4f * blink : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f)));
}

// Lightning

inline
void particle_skill_chain_lightning(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    v3_f32 from = { 0.0f, particle_skill_chest(spell), 0.0f };
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 to = {
            (i & 1 ? 1.0f : -1.0f) * spell->radius * particle_spell_random(h, 1, 0.5f, 1.0f), particle_spell_random(h, 2, 0.7f, 1.3f),
            state->height * ((f32) i + 1.0f) / (f32) count
        };
        const f32 age = cast->age - 0.12f * state->life * (f32) i;
        if (age < 0.0f) {
            break;
        }

        const f32 alpha = 1.0f - particle_spell_ramp(age, 0.3f, 0.6f);
        particle_spell_bolt(spell, from, to, h, state->size_start, alpha);
        particle_spell_bolt(spell, from, to, h + 9U, 0.4f * state->size_start, 0.6f * alpha);
        particle_skill_flash(spell, to, 0.9f, age, 0.35f);
        particle_spell_sparks(spell, to, h, 9, 3.0f, age, 0.6f);
        particle_spell_light(spell, to, alpha);
        from = to;
    }
}

inline
void particle_skill_thunderstorm(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.12f);

    // A new bolt after every interval
    const f32 interval = 0.36f;
    const f32 number = floorf(cast->age / interval);
    const f32 age = cast->age - number * interval;
    const uint32 h = particle_spell_hash(cast->hash, (int32) number);
    const v3_f32 target = particle_spell_in_area(spell, h);
    const f32 flash = cast->t > 0.12f ? alpha * (1.0f - particle_spell_ramp(age, 0.08f, 0.26f)) : 0.0f;

    for (int32 i = 0; i < 34; ++i) {
        const uint32 cloud = particle_spell_hash(cast->hash, i + 100);
        const v3_f32 position = particle_spell_at_angle(
            (f32) i * 2.39996f + 0.15f * cast->age, 1.1f * spell->radius * sqrtf(((f32) i + 0.5f) / 34.0f), state->height + 0.45f * particle_random(cloud, 1)
        );
        particle_spell_pen_lit(spell, i & 1 ? 0x3A4050 : 0x505868, 1.0f + 2.0f * flash);
        particle_spell_put(spell, position, 0.75f, 0.8f * alpha);
    }
    particle_spell_bolt(spell, { 0.6f * target.x, state->height, 0.6f * target.z }, target, h, state->size_start, flash);
    particle_spell_bolt(spell, { 0.6f * target.x, state->height, 0.6f * target.z }, { 1.3f * target.x, 0.4f * state->height, 1.2f * target.z }, h + 5U, 0.5f * state->size_start, 0.8f * flash);
    if (flash > 0.0f) {
        particle_skill_flash(spell, { target.x, 0.1f, target.z }, 1.1f, age, 0.3f);
        particle_spell_pen(spell, 0.5f, 1.2f);
        particle_spell_ground(spell, target, 0.8f, particle_random(h, 5), 1.0f, flash, PARTICLE_SPRITE_CRACKS);
        particle_spell_sparks(spell, { target.x, 0.05f, target.z }, h, 14, 3.5f, age, 0.5f);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.45f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, state->height * (1.0f - part.t));
        particle_spell_pen_lit(spell, 0xA8C0E0);
        particle_spell_line(spell, position, { 0.0f, 0.14f, 0.0f }, 0.010f, 0.6f * alpha, PARTICLE_FLAG_SOLID);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { target.x, 0.6f, target.z }, 1.6f * flash);
    particle_spell_light(spell, { 0.0f, state->height - 0.4f, 0.0f }, flash);
}

inline
void particle_skill_static_field(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    particle_spell_pen(spell, 0.8f, 1.1f);
    particle_spell_ground(spell, {}, 1.05f * spell->radius, 0.0f, 0.0f, alpha, PARTICLE_SPRITE_RING);
    particle_spell_pen(spell, 0.7f, 0.7f);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.9f * spell->radius, 0.6f * cast->age, 0.0f, 0.7f * alpha, PARTICLE_SPRITE_RUNES);

    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 16);
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 next = ((f32) i + 1.0f) / (f32) count * OMS_TWO_PI_F32;
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 post = particle_spell_at_angle(angle, spell->radius, state->height);
        particle_spell_bolt(spell, post, particle_spell_at_angle(next, spell->radius, state->height * particle_spell_random(h, 1, 0.3f, 1.0f)), h, state->size_start, alpha);
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(spell, { post.x, 0.0f, post.z }, post, 0.07f, 0.8f * alpha, PARTICLE_SPRITE_PILLAR);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_sprite(spell, post, 0.25f, 3.0f * cast->age, alpha, PARTICLE_SPRITE_STAR);
    }

    // Arcs through the field
    const uint32 frame = particle_spell_hash(cast->hash, 50 + (int32) (cast->age * 5.0f));
    for (int32 i = 0; i < 3; ++i) {
        const f32 angle = particle_random(frame, (uint32) i + 1U) * OMS_TWO_PI_F32;
        particle_spell_bolt(
            spell, particle_spell_at_angle(angle, spell->radius, 0.1f), particle_spell_at_angle(angle + 2.6f, spell->radius, 0.1f), frame + (uint32) i, 0.7f * state->size_start, 0.8f * alpha
        );
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, alpha * (0.8f + 0.2f * particle_wave(spell->time, 8.0f, 0.0f)));
}

inline
void particle_skill_ball_lightning(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.06f, 0.08f);
    const f32 size = spell->radius;
    const v3_f32 position = {
        0.25f * particle_wave(spell->time, 0.6f, 0.0f), particle_skill_chest(spell) + 0.12f * particle_wave(spell->time, 0.9f, 0.2f), state->height * cast->t
    };
    particle_spell_pen(spell, 1.0f, 0.9f);
    particle_spell_glow(spell, position, 2.4f * size, 0.6f * fade);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_glow(spell, position, 1.1f * size, fade);

    const uint32 frame = particle_spell_hash(cast->hash, (int32) (cast->age * 9.0f));
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 20);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(frame, i);
        const v3_f32 way = particle_random_direction(h, -0.8f);
        const f32 length = i % 3 == 0 ? 1.4f : 1.5f * size;

        // Every third one hits the ground
        v3_f32 end = particle_skill_offset(position, way, length);
        end.y = i % 3 == 0 ? 0.03f : end.y;
        particle_spell_bolt(spell, position, end, h, state->size_start, fade);
        particle_spell_pen(spell, 0.0f, 1.2f);
        particle_spell_sprite(spell, end, i % 3 == 0 ? 0.3f : 0.12f, particle_random(h, 5), fade, PARTICLE_SPRITE_STAR);
    }
    particle_spell_light(spell, position, 1.2f * fade);
}

inline
void particle_skill_lightning_strike(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Two bolts, the second one is weaker
    const f32 age = cast->age - 0.12f;
    const f32 first = age < 0.0f ? 0.0f : 1.0f - particle_spell_ramp(age, 0.10f, 0.28f);
    const f32 second = age < 0.32f ? 0.0f : 0.8f * (1.0f - particle_spell_ramp(age, 0.40f, 0.62f));
    const f32 flash = oms_max(first, second);
    const v3_f32 top = { particle_spell_random(cast->hash, 1, -0.8f, 0.8f), state->height, particle_spell_random(cast->hash, 2, -0.8f, 0.8f) };
    particle_spell_bolt(spell, top, {}, cast->hash, state->size_start, flash);
    for (int32 i = 0; i < 4; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 branch = particle_skill_between(top, {}, 0.2f + 0.17f * (f32) i);
        const v3_f32 side = particle_spell_at_angle(particle_random(h, 1) * OMS_TWO_PI_F32, 1.2f, 0.0f);
        particle_spell_bolt(spell, branch, { branch.x + side.x, oms_max(branch.y - 1.3f, 0.1f), branch.z + side.z }, h, 0.35f * state->size_start, 0.7f * flash);
    }
    particle_skill_flash(spell, { 0.0f, 0.2f, 0.0f }, 2.4f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.5f);
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_ground(spell, {}, spell->radius, 0.0f, 1.0f, age < 0.0f ? 0.0f : particle_skill_fade(cast, 0.4f), PARTICLE_SPRITE_CRACKS);
    particle_spell_sparks(spell, { 0.0f, 0.1f, 0.0f }, cast->hash, oms_min(particle_spell_amount(spell), 100), 5.5f, age, 0.9f);
    particle_spell_pieces(spell, 0x5A4C40, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 3.4f, 0.045f, age, 1.2f);
    particle_spell_dust(spell, 0x6C6460, cast->hash, 10, 1.1f * spell->radius, 0.35f, particle_spell_ramp(age, 0.0f, 1.1f), 0.4f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 2.0f * flash);
}

// Light

inline
void particle_skill_consecration(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.06f, 0.15f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.4f));
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, 1.0f, 0.0f);
    particle_spell_pen(spell, 0.7f, 0.9f * pulse);
    particle_spell_ground(spell, {}, spell->radius * open, 0.0f, 1.0f, alpha, PARTICLE_SPRITE_CRACKS);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.85f * spell->radius * open, 1.3f, 1.0f, alpha, PARTICLE_SPRITE_CRACKS);
    particle_spell_pen(spell, 1.0f, pulse);
    particle_spell_ground(spell, { 0.0f, 0.02f, 0.0f }, 1.08f * spell->radius * open, 0.0f, 0.0f, alpha, PARTICLE_SPRITE_RING);

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.1f, i, &part); ++i) {
        const v3_f32 base = particle_spell_in_area(spell, part.hash);
        const f32 own = alpha * particle_spell_bell(part.t, 0.25f, 0.5f);
        particle_spell_pen(spell, 0.7f);
        if (i & 1) {
            particle_spell_segment(spell, base, { base.x, state->height * particle_spell_random(part.hash, 1, 0.5f, 1.0f), base.z }, 0.13f, 0.75f * own, PARTICLE_SPRITE_PILLAR);
        } else {
            particle_spell_sprite(spell, { base.x, state->height * part.t, base.z }, 0.12f, 0.0f, own, PARTICLE_SPRITE_STAR);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.2f * alpha * pulse);
}

inline
void particle_skill_healing_circle(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.15f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.35f * cast->age, 0.0f, 0.9f * alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 1.1f * spell->radius, 0.0f, 0.0f, 0.8f * alpha, PARTICLE_SPRITE_RING);
    const f32 beat = cast->age - floorf(cast->age);
    particle_skill_ring(spell, { 0.0f, 0.02f, 0.0f }, spell->radius, beat, 0.95f);

    // Curtain of light at the border
    for (int32 i = 0; i < 24; ++i) {
        const f32 angle = (f32) i / 24.0f * OMS_TWO_PI_F32 + 0.3f * cast->age;
        const v3_f32 base = particle_spell_at_angle(angle, spell->radius, 0.0f);
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(
            spell, base, { base.x, 0.5f * state->height * (0.7f + 0.3f * particle_wave(spell->time, 0.6f, 3.0f * (f32) i / 24.0f)), base.z }, 0.2f, 0.45f * alpha, PARTICLE_SPRITE_PILLAR
        );
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.6f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + state->height * part.t);
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell, position, i % 3 ? 0.08f : 0.17f, 0.0f, alpha * particle_spell_bell(part.t, 0.15f, 0.4f), i % 3 ? PARTICLE_SPRITE_STAR : PARTICLE_SPRITE_PLUS
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, alpha);
}

inline
void particle_skill_hammer(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 hover = 0.3f * state->life;
    const f32 hit = hover + 0.16f;
    const f32 fall = particle_spell_ramp(cast->age, hover, hit);
    const f32 alpha = particle_spell_ramp(cast->age, 0.0f, 0.2f) * (1.0f - particle_spell_ramp(cast->age, hit + 0.5f, hit + 0.9f));

    // It turns around the end of its handle
    const f32 angle = 0.35f + 1.22f * fall * fall;
    const f32 length = 0.75f * state->height;
    const v3_f32 grip = { 0.0f, 0.45f * state->height * (1.0f - fall) + 0.32f * length * 0.5f, -length };
    const v3_f32 head = { 0.0f, grip.y + length * cosf(angle), grip.z + length * sinf(angle) };
    particle_spell_pen(spell, 1.0f, 0.9f);
    particle_spell_segment(spell, grip, head, 0.42f * length, 0.45f * alpha, PARTICLE_SPRITE_STRIP);
    particle_spell_pen(spell, 0.6f, 0.7f);
    spell->pen_flags = 0;
    particle_spell_segment(spell, grip, head, 0.30f * length, alpha, PARTICLE_SPRITE_HAMMER);

    const f32 age = cast->age - hit;
    particle_skill_flash(spell, { 0.0f, 0.3f, 0.0f }, 2.6f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.55f);
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_ground(spell, {}, spell->radius, 0.0f, 1.0f, age < 0.0f ? 0.0f : particle_skill_fade(cast, 0.6f), PARTICLE_SPRITE_CRACKS);
    particle_spell_sparks(spell, { 0.0f, 0.1f, 0.0f }, cast->hash, oms_min(particle_spell_amount(spell), 100), 5.0f, age, 0.9f);
    particle_spell_pieces(spell, 0x7A6A56, { 0.0f, 0.05f, 0.0f }, cast->hash, 16, 3.6f, 0.055f, age, 1.2f);
    particle_spell_dust(spell, 0xB0A080, cast->hash, 14, 1.2f * spell->radius, 0.4f, particle_spell_ramp(age, 0.0f, 1.0f), 0.5f);
    particle_spell_light(spell, age < 0.0f ? head : v3_f32 { 0.0f, 0.6f, 0.0f }, age < 0.0f ? 0.8f * alpha : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f)));
}

inline
void particle_skill_swords(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 24);
    const f32 fade = particle_skill_fade(cast, 0.85f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, 1.15f * spell->radius, 0.3f * cast->age, 0.0f, 0.9f * particle_spell_ramp(cast->t, 0.0f, 0.12f) * fade, PARTICLE_SPRITE_RUNES);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = state->life * (0.3f + 0.3f * (f32) i / (f32) count);
        const f32 age = cast->age - start - 0.12f;
        const f32 fall = particle_spell_ramp(cast->age, start, start + 0.12f);
        const v3_f32 base = particle_spell_at_angle((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f);
        const f32 level = (state->height + 0.08f * particle_wave(spell->time, 0.8f, (f32) i * 0.2f)) * (1.0f - fall * fall) - 0.15f * fall;
        const f32 alpha = particle_spell_ramp(cast->age, 0.04f * (f32) i, 0.04f * (f32) i + 0.25f) * fade;
        const v3_f32 tip = { base.x, level, base.z };
        const v3_f32 top = { base.x, level + 1.3f, base.z };
        particle_spell_pen(spell, 1.0f, 0.8f);
        particle_spell_segment(spell, top, tip, 0.3f, 0.5f * alpha, PARTICLE_SPRITE_STRIP);
        particle_spell_pen(spell, 0.2f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, top, tip, state->size_start, alpha, PARTICLE_SPRITE_SWORD);
        particle_skill_ring(spell, base, 0.8f, age, 0.4f);
        particle_spell_sparks(spell, { base.x, 0.05f, base.z }, h, 6, 2.6f, age, 0.5f);
    }
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, fade);
}

inline
void particle_skill_angel_wings(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.15f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.05f, 0.25f));
    particle_skill_wings(
        spell, { 0.0f, 0.72f * state->height, 0.0f }, spell->radius, open, 0.10f * particle_wave(spell->time, 0.5f, 0.0f) * open, alpha
    );
    particle_spell_pen(spell, 0.6f, 1.1f);
    particle_spell_circle(spell, state->height + 0.2f, 0.24f, 0.0f, 0.0f, alpha * open, PARTICLE_SPRITE_RING);

    // Loose feathers
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.8f, i, &part); ++i) {
        const v3_f32 position = {
            particle_spell_random(part.hash, 1, -1.0f, 1.0f) * spell->radius + 0.15f * sinf(3.0f * part.age),
            (0.4f + particle_random(part.hash, 2)) * state->height * (1.0f - 0.7f * part.t), particle_spell_random(part.hash, 3, -0.4f, 0.1f)
        };
        particle_spell_pen(spell, part.t);
        if (i & 1) {
            particle_spell_sprite(spell, position, 0.1f, 0.0f, alpha * open * particle_spell_bell(part.t, 0.2f, 0.5f), PARTICLE_SPRITE_STAR);
        } else {
            particle_spell_pen_lit(spell, 0xFFF8E0, 1.7f);
            particle_skill_leaf(spell, position, 0.09f, 2.0f * part.age, 0.3f, 1.2f * sinf(3.0f * part.age), alpha * open * particle_spell_bell(part.t, 0.2f, 0.5f), 0);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f * state->height, 0.0f }, alpha * open);
}

inline
void particle_skill_resurrection(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.1f, 0.25f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, 1.4f * spell->radius, 0.5f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(spell, { 0.0f, state->height, 0.0f }, {}, spell->radius, 0.55f * alpha, PARTICLE_SPRITE_STRIP);
    particle_spell_segment(spell, {}, { 0.0f, state->height, 0.0f }, 0.7f * spell->radius, 0.6f * alpha, PARTICLE_SPRITE_PILLAR);

    // Two ribbons wind around the light
    CONSTEXPR int32 POINTS = 26;
    v3_f32 points[POINTS];
    const f32 rise = particle_spell_ramp(cast->t, 0.05f, 0.5f);
    for (int32 i = 0; i < 2; ++i) {
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 t = (f32) k / (f32) (POINTS - 1) * rise;
            points[k] = particle_spell_at_angle(
                9.0f * t + (f32) i * OMS_PI_F32 - 2.0f * cast->age, 0.75f * spell->radius * (1.0f - 0.4f * t), 0.1f + 0.7f * state->height * t
            );
        }
        particle_spell_pen(spell, 0.3f, 1.1f);
        particle_spell_rope(spell, points, POINTS, 0.07f, 0.02f, alpha, PARTICLE_SPRITE_BEAM);
    }

    // The soul comes back
    const f32 back = particle_spell_ramp(cast->t, 0.3f, 0.65f);
    const v3_f32 soul = { 0.0f, 0.75f * state->height + (1.0f - 0.75f * state->height) * back * back, 0.0f };
    particle_spell_pen(spell, 0.1f, 1.3f);
    particle_spell_glow(spell, soul, 0.3f, back < 1.0f ? alpha : 0.0f);
    particle_spell_sprite(spell, soul, 0.75f, cast->age, back < 1.0f ? alpha : 0.0f, PARTICLE_SPRITE_STAR);
    const f32 age = cast->age - 0.65f * state->life;
    particle_skill_flash(spell, { 0.0f, 1.0f, 0.0f }, 2.4f, age, 0.4f);
    particle_skill_ring(spell, {}, 2.0f * spell->radius, age, 0.7f);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.5f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell, particle_spell_in_area(spell, part.hash, 0.6f * state->height * part.t), 0.10f, 0.0f, alpha * particle_spell_bell(part.t, 0.15f, 0.5f), PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, alpha * (1.0f + back));
}

inline
void particle_skill_sanctuary(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 size = spell->radius * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f));
    const f32 hit = cast->age * 0.9f;
    particle_spell_pen(spell, 0.7f, 0.9f);
    Particle* const dome = particle_spell_put(spell, { 0.0f, 0.05f, 0.0f }, size, 0.9f * alpha, particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_SHIELD));
    if (dome) {
        const v3_f32 way = particle_random_direction(particle_spell_hash(cast->hash, (int32) hit), 0.2f);
        dome->params[0] = hit - floorf(hit);
        dome->params[2] = way.x;
        dome->params[3] = way.z;
    }
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, {}, 1.04f * size, 0.0f, 0.0f, alpha, PARTICLE_SPRITE_RING);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.9f * size, 0.2f * cast->age, 0.0f, 0.6f * alpha, PARTICLE_SPRITE_RUNES);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.8f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell, particle_spell_in_area(spell, part.hash, 0.6f * state->height * part.t), 0.09f, 0.0f, alpha * particle_spell_bell(part.t, 0.2f, 0.5f), PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, alpha);
}

// Shadow + death

inline
void particle_skill_soul_reap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const v3_f32 center = { 0.0f, particle_skill_chest(spell), 0.0f };
    const int32 count = oms_min(particle_spell_amount(spell), 40);
    CONSTEXPR int32 POINTS = 9;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.55f * state->life * (f32) i / (f32) count;
        const f32 t = (cast->age - start) / (0.35f * state->life);
        if (t < 0.0f || t > 1.0f) {
            continue;
        }

        // From the ground in a curve to the caster
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 past = oms_max(t - 0.035f * (f32) k, 0.0f);
            const f32 way = past * past;
            points[k] = particle_spell_at_angle(
                particle_random(h, 1) * OMS_TWO_PI_F32 + 1.6f * way, spell->radius * (1.0f - way) * particle_spell_random(h, 2, 0.7f, 1.0f),
                center.y * way + (0.2f + state->height * particle_random(h, 3)) * 4.0f * past * (1.0f - past)
            );
        }
        particle_spell_pen(spell, 0.7f);
        particle_spell_rope(spell, points, POINTS, 0.11f, 0.02f, 0.7f, PARTICLE_SPRITE_BEAM);
        particle_spell_pen(spell, 0.6f);
        particle_spell_glow(spell, points[0], 0.24f, 0.6f);
        particle_spell_pen(spell, 0.0f);
        particle_spell_sprite(spell, points[0], state->size_start, 0.0f, particle_spell_bell(t, 0.1f, 0.1f), PARTICLE_SPRITE_SKULL);
    }
    const f32 full = particle_spell_ramp(cast->t, 0.3f, 0.85f);
    particle_spell_pen(spell, 0.8f, 1.1f);
    particle_spell_glow(spell, center, 0.2f + 0.45f * full, fade * particle_spell_ramp(cast->t, 0.2f, 0.4f));
    particle_skill_flash(spell, center, 1.6f, cast->age - 0.88f * state->life, 0.12f * state->life);
    particle_spell_light(spell, center, fade * (0.3f + 0.9f * full));
}

inline
void particle_skill_corpse_explosion(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 swell = 0.45f;
    const f32 age = cast->age - swell;
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, swell);
    particle_spell_pen(spell, 0.7f, 0.8f + grow);
    particle_spell_glow(spell, { 0.0f, 0.3f, 0.0f }, 0.2f + 0.45f * grow + 0.04f * sinf(50.0f * grow), age < 0.0f ? 0.9f : 0.0f);

    const f32 left = state->life - swell;
    if (age < 0.0f) {
        return;
    }
    const f32 fade = 1.0f - particle_spell_ramp(age / left, 0.7f, 1.0f);
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 way = particle_random_direction(h, 0.3f);
        const f32 speed = 5.0f * particle_spell_random(h, 1, 0.4f, 1.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw({ 0.0f, 0.3f, 0.0f }, { way.x * speed, way.y * speed, way.z * speed }, state->gravity, age, &flight);
        if (i % 4 == 0) {
            // Bones turn while they fly
            f32 sin_a;
            f32 cos_a;
            SINCOSF(8.0f * flight + (f32) i, sin_a, cos_a);
            const f32 half = 0.14f * particle_spell_random(h, 2, 0.6f, 1.2f);
            const v3_f32 end = { half * way.z, position.y < 0.05f ? 0.0f : half * sin_a, half * cos_a };
            particle_spell_pen_lit(spell, 0xE8DCC0);
            particle_spell_segment(
                spell, { position.x - end.x, position.y + 0.05f - end.y, position.z - end.z }, { position.x + end.x, position.y + 0.05f + end.y, position.z + end.z },
                0.05f, fade, PARTICLE_SPRITE_BONE
            );
        } else {
            particle_spell_pen_lit(spell, i & 1 ? 0xA01018 : 0x6C0810);
            particle_spell_put(spell, { position.x, position.y + 0.02f, position.z }, state->size_start * particle_spell_random(h, 3, 0.5f, 1.3f), fade, PARTICLE_FLAG_SOLID);
        }
    }
    particle_skill_flash(spell, { 0.0f, 0.5f, 0.0f }, 2.0f, age, 0.2f);
    particle_skill_ring(spell, {}, 1.3f * spell->radius, age, 0.5f);
    particle_spell_dust(spell, 0x701018, cast->hash, 16, spell->radius, 0.5f, particle_spell_ramp(age, 0.0f, 1.0f), 0.6f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 1.4f * (1.0f - particle_spell_ramp(age, 0.0f, 0.6f)));
}

inline
void particle_skill_plague(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.15f, 0.2f);
    particle_skill_clouds(spell, 0x6C8C2C, cast->hash, 26, 0.8f * state->height, 0.75f, 0.38f * alpha);
    particle_skill_clouds(spell, 0x405818, cast->hash + 3U, 14, 0.4f * state->height, 0.65f, 0.4f * alpha);
    particle_spell_pen(spell, 1.0f, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.25f * cast->age, 0.0f, 0.5f * alpha, PARTICLE_SPRITE_SWIRL);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 2.0f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.2f + state->height * part.t);
        const f32 own = alpha * particle_spell_bell(part.t, 0.2f, 0.4f);
        if (i % 6 == 0) {
            particle_spell_pen(spell, 0.2f, 0.8f);
            particle_spell_sprite(spell, position, 0.3f + 0.15f * part.t, 0.15f * sinf(3.0f * part.age), 0.8f * own, PARTICLE_SPRITE_SKULL);
        } else {
            particle_spell_pen(spell, part.t);
            particle_spell_glow(spell, position, state->size_start * particle_spell_random(part.hash, 1, 0.5f, 1.2f), own);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_evil_eye(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.12f);
    const v3_f32 center = { 0.0f, state->height + 0.08f * particle_wave(spell->time, 0.4f, 0.0f), 0.0f };
    for (int32 i = 0; i < 18; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (particle_random(h, 1) + 0.12f * cast->age) * OMS_TWO_PI_F32;
        particle_spell_pen_lit(spell, 0x140C1C, 0.7f);
        particle_spell_put(
            spell, { 0.9f * spell->radius * sinf(angle), center.y + 0.45f * spell->radius * cosf(angle), -0.1f }, 0.45f * spell->radius, 0.6f * alpha
        );
    }

    // It looks around + blinks once
    const f32 blink = 1.0f - particle_spell_ramp(cast->t, 0.45f, 0.48f) + particle_spell_ramp(cast->t, 0.49f, 0.52f);
    particle_spell_pen(spell, 0.5f, 1.1f + 0.2f * particle_wave(spell->time, 0.9f, 0.0f));
    particle_spell_sprite(spell, center, spell->radius * (0.9f + 0.1f * alpha), 0.06f * particle_wave(spell->time, 0.3f, 0.0f), alpha * blink, PARTICLE_SPRITE_EYE);

    // Waves of fear
    for (int32 i = 0; i < 3; ++i) {
        const f32 phase = 0.7f * cast->age + (f32) i / 3.0f;
        const f32 t = phase - floorf(phase);
        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(spell, center.y * (1.0f - t) + 0.05f, spell->radius * (0.3f + 1.2f * t), 0.0f, 0.0f, 0.6f * alpha * particle_spell_bell(t, 0.2f, 0.4f), PARTICLE_SPRITE_RING);
    }
    particle_spell_segment(spell, {}, { 0.0f, center.y - 0.4f * spell->radius, 0.0f }, 0.9f * spell->radius, 0.35f * alpha, PARTICLE_SPRITE_STRIP);
    particle_spell_light(spell, { 0.0f, center.y, 0.4f }, alpha);
}

inline
void particle_skill_death_mark(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 strike = 0.7f * state->life;
    const f32 age = cast->age - strike;
    const f32 beat = cast->age * (1.0f + 1.6f * cast->t);
    const f32 pulse = 1.0f + 0.18f * (1.0f - (beat - floorf(beat)));
    const f32 before = particle_spell_ramp(cast->age, 0.0f, 0.3f) * (1.0f - particle_spell_ramp(age, 0.0f, 0.15f));
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, {}, spell->radius, -0.8f * cast->age, 0.0f, before, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.4f, 1.1f);
    particle_spell_sprite(spell, { 0.0f, state->height + 0.55f, 0.0f }, 0.42f * pulse, 0.0f, before, PARTICLE_SPRITE_SKULL);
    for (int32 i = 0; i < 12; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 phase = 0.8f * cast->age + particle_random(h, 1);
        const f32 t = phase - floorf(phase);
        particle_spell_pen_lit(spell, 0x181018, 0.8f);
        particle_spell_put(spell, particle_spell_at_angle(particle_random(h, 2) * OMS_TWO_PI_F32, 0.8f * spell->radius * (1.0f - 0.5f * t), 1.3f * t), 0.16f + 0.15f * t, 0.5f * before * particle_spell_bell(t, 0.2f, 0.5f));
    }

    // Two crossed blades end it
    if (age >= 0.0f) {
        const f32 t = particle_spell_ramp(age, 0.0f, 0.45f);
        const v3_f32 center = { 0.0f, 0.55f * state->height, 0.25f };
        for (int32 i = 0; i < 2; ++i) {
            const f32 side = i ? 0.75f : -0.75f;
            const f32 grow = particle_spell_ramp(age, 0.08f * (f32) i, 0.08f * (f32) i + 0.1f);
            const v3_f32 from = { -side, center.y + 0.85f, center.z };
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_segment(spell, from, particle_skill_between(from, { side, center.y - 0.85f, center.z }, grow), 0.13f * (1.0f - t), 1.0f - t);
        }
        particle_skill_flash(spell, center, 1.8f, age - 0.08f, 0.3f);
        particle_spell_sparks(spell, center, cast->hash, oms_min(particle_spell_amount(spell), 100), 4.5f, age, 0.8f);
        particle_spell_dust(spell, 0x201424, cast->hash, 14, 1.3f * spell->radius, 0.4f, particle_spell_ramp(age, 0.0f, 0.8f), 0.7f);
    }
    particle_spell_light(spell, { 0.0f, 0.8f * state->height, 0.0f }, 0.6f * before + (age < 0.0f ? 0.0f : 1.6f * (1.0f - particle_spell_ramp(age, 0.0f, 0.5f))));
}

inline
void particle_skill_void_rift(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.15f)) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    const f32 middle = 0.62f * state->height;

    // Tear with a bright border, black inside. Two shapes that are tilted a bit look uneven
    // The particles are sorted by their distance -> the black part exists on both sides
    for (int32 i = 0; i < 8; ++i) {
        const int32 layer = i / 2;
        const f32 tilt = (i & 1 ? 0.13f : -0.10f) + 0.03f * particle_wave(spell->time, 0.8f, 0.5f * (f32) (i & 1));
        const f32 length = 0.5f * state->height * open * (i & 1 ? 0.86f : 1.0f) * (1.0f - 0.04f * (f32) oms_min(layer, 2));
        const v3_f32 middle_part = { i & 1 ? 0.07f : -0.05f, middle, layer < 2 ? 0.0f : (layer == 2 ? 0.08f : -0.08f) };
        const f32 width = 0.30f * spell->radius * open * (1.0f + 0.05f * particle_wave(spell->time, 1.7f, 0.3f * (f32) i));
        if (layer == 0) {
            particle_spell_pen(spell, 0.9f);
            particle_spell_line(spell, middle_part, { tilt * length, length, 0.0f }, 1.9f * width, 0.8f, PARTICLE_FLAG_FLAME | PARTICLE_FLAG_ROUND);
        } else if (layer == 1) {
            particle_spell_pen(spell, 0.1f, 1.1f);
            particle_spell_line(spell, middle_part, { tilt * length, length, 0.0f }, 1.12f * width, 1.0f, PARTICLE_FLAG_SOLID);
        } else {
            particle_spell_pen_lit(spell, 0x04020A, 0.3f);
            particle_spell_line(spell, middle_part, { tilt * length, length, 0.0f }, 0.88f * width, 1.0f, PARTICLE_FLAG_SOLID);
        }
    }

    // Everything around it is pulled in
    ParticleSpellPart part;
    const v3_f32 center = { 0.0f, middle, 0.05f };
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.1f, i, &part); ++i) {
        const v3_f32 way = particle_random_direction(part.hash, -0.9f);
        const f32 away = 1.6f * spell->radius * (1.0f - part.t * part.t);
        v3_f32 position = particle_skill_offset(center, way, away);
        v3_f32 next = particle_skill_offset(center, way, away + 0.22f);
        position.y = oms_max(position.y, 0.03f);
        next.y = oms_max(next.y, 0.03f);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(spell, position, next, state->size_start, open * particle_spell_bell(part.t, 0.3f, 0.15f));
    }
    particle_spell_leave(spell, 0.0f);
    for (int32 i = 0; i < 2; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + (int32) (cast->age * 5.0f) * 2);
        const v3_f32 way = particle_random_direction(h, -0.8f);
        v3_f32 end = particle_skill_offset(center, way, 1.2f * spell->radius);
        end.y = oms_max(end.y, 0.03f);
        particle_spell_bolt(spell, { 0.0f, middle + (i ? 0.25f : -0.25f) * state->height, 0.05f }, end, h, 0.02f, 0.8f * open);
    }
    particle_spell_light(spell, { 0.0f, middle, 0.3f }, open);
}

inline
void particle_skill_smoke_bomb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = 1.0f - expf(-cast->age / 0.25f);
    const f32 fade = particle_skill_fade(cast, 0.4f);
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 direction = particle_random_direction(h, 0.0f);
        const f32 away = spell->radius * way * particle_spell_random(h, 1, 0.2f, 1.0f);
        particle_spell_pen(spell, particle_random(h, 2), 0.9f);
        particle_spell_put(
            spell, { direction.x * away, 0.3f + direction.y * away * state->height * 0.7f + 0.25f * cast->age, direction.z * away },
            state->size_start * particle_spell_random(h, 3, 0.7f, 1.2f) * (0.6f + 0.6f * way), 0.75f * fade
        );
    }
    particle_spell_pieces(spell, 0x302C34, { 0.0f, 0.1f, 0.0f }, cast->hash, 10, 2.5f, 0.03f, cast->age, 0.9f);
}

// Magic

inline
void particle_skill_time_stop(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.35f));

    // The hands get slower + stop
    const f32 hands = 0.35f * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.5f));
    particle_spell_pen(spell, 0.6f, 1.1f);
    particle_spell_ground(spell, {}, spell->radius * open, 0.0f, hands, alpha, PARTICLE_SPRITE_CLOCK);
    particle_spell_pen(spell, 0.3f, 0.9f);
    particle_spell_plane(
        spell, { 0.0f, state->height, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 0.45f * spell->radius * open, hands, 0.8f * alpha, PARTICLE_SPRITE_CLOCK
    );
    particle_skill_ring(spell, { 0.0f, 0.02f, 0.0f }, 1.3f * spell->radius, cast->age, 0.6f);

    // Everything hangs in the air
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.3f));
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 position = particle_spell_in_area(spell, h, state->height * 1.1f * particle_random(h, 1) * way + 0.05f);
        if (i % 4 == 0) {
            particle_spell_pen_lit(spell, 0x908878);
            particle_spell_cube(spell, position, 0.035f, h, 0.3f * way, alpha);
        } else {
            particle_spell_pen(spell, particle_random(h, 2), 1.1f);
            particle_spell_sprite(spell, position, 0.09f, 0.0f, alpha * (0.7f + 0.3f * particle_wave(spell->time, 0.5f, particle_random(h, 3))), PARTICLE_SPRITE_STAR);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, alpha);
}

inline
void particle_skill_missiles(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    const f32 flight = 0.55f / particle_skill_speed(state);
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    CONSTEXPR int32 POINTS = 11;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - 0.12f * (f32) i;
        if (age < 0.0f) {
            break;
        }

        // Every missile has its own curve
        const v3_f32 side = particle_spell_at_angle(((f32) i + 0.5f) / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f);
        const f32 t = age / flight;
        v3_f32 points[POINTS];
        int32 used = 0;
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 past = oms_clamp(t - 0.03f * (f32) k, 0.0f, 1.0f);
            const f32 curve = 4.0f * past * (1.0f - past) * (1.0f - 0.35f * past);
            points[used++] = { side.x * curve, particle_skill_chest(spell) + fabsf(side.z) * curve, state->height * past };
        }
        if (t < 1.3f) {
            particle_spell_pen(spell, 0.7f);
            particle_spell_rope(spell, points, used, 0.09f, 0.01f, 0.8f, PARTICLE_SPRITE_BEAM);
        }
        if (t < 1.0f) {
            particle_spell_pen(spell, 0.7f, 1.2f);
            particle_spell_glow(spell, points[0], 1.4f * state->size_start, 0.9f);
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_sprite(spell, points[0], 2.6f * state->size_start, 7.0f * age, 1.0f, PARTICLE_SPRITE_STAR);
            particle_spell_light(spell, points[0], 0.6f);
        }
        particle_skill_flash(spell, target, 1.0f, age - flight, 0.25f);
        particle_spell_sparks(spell, target, h, 9, 3.0f, age - flight, 0.5f);
    }
}

inline
void particle_skill_levitate(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fall = particle_spell_ramp(cast->t, 0.82f, 0.92f);
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.5f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);

    const int32 count = oms_min(particle_spell_amount(spell), 120);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.3f)) * (1.0f - fall * fall);
        const f32 size = state->size_start * particle_spell_random(h, 2, 0.4f, 1.4f);
        v3_f32 position = particle_spell_in_area(spell, h, state->height * particle_spell_random(h, 3, 0.3f, 1.0f) * rise);
        position.y += size + 0.05f * rise * particle_wave(spell->time, 0.5f, particle_random(h, 5));
        particle_spell_pen_lit(spell, i % 3 ? 0x8A8078 : 0x6C5E4C);
        particle_spell_cube(spell, position, size, h, 0.15f * cast->age * rise, oms_min(alpha * 3.0f, 1.0f));
    }

    // Light runs upwards
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 18.0f, 1.1f, i, &part); ++i) {
        const v3_f32 base = particle_spell_in_area(spell, part.hash, state->height * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(spell, base, { base.x, base.y + 0.6f, base.z }, 0.035f, (1.0f - fall) * alpha * particle_spell_bell(part.t, 0.2f, 0.4f), PARTICLE_SPRITE_STRIP);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(spell, 0x9A8468, cast->hash, 14, 1.2f * spell->radius, 0.35f, particle_spell_ramp(cast->t, 0.92f, 1.0f), 0.5f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, alpha);
}

inline
void particle_skill_polymorph(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    static const uint32 COLORS[4] = { 0xFFB8E8, 0xB8E0FF, 0xFFF0A8, 0xC8FFC0 };
    const f32 poof = 0.35f;
    const f32 age = cast->age - poof;

    // A spiral closes around the figure before the cloud
    CONSTEXPR int32 POINTS = 24;
    v3_f32 points[POINTS];
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, poof);
    for (int32 k = 0; k < POINTS; ++k) {
        const f32 t = (f32) k / (f32) (POINTS - 1) * grow;
        points[k] = particle_spell_at_angle(14.0f * t, spell->radius * (1.0f - 0.35f * t), state->height * t);
    }
    particle_spell_pen(spell, 0.5f, 1.1f);
    particle_spell_rope(spell, points, POINTS, 0.03f, 0.09f, age < 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_BEAM);
    if (age < 0.0f) {
        particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.0f }, grow);

        return;
    }

    const f32 left = state->life - poof;
    const f32 way = 1.0f - expf(-age / 0.18f);
    const f32 t = age / left;
    const int32 count = oms_min(particle_spell_amount(spell), 150);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 direction = particle_random_direction(h, -0.6f);
        const f32 away = spell->radius * way * particle_spell_random(h, 1, 0.4f, 1.2f);
        const v3_f32 position = { direction.x * away, oms_max(0.5f * state->height + direction.y * away + 0.3f * age, 0.1f), direction.z * away };
        if (i & 1) {
            particle_spell_pen_lit(spell, COLORS[h & 3], 1.7f);
            particle_spell_put(spell, position, state->size_start * particle_spell_random(h, 2, 0.7f, 1.2f) * (1.0f + 0.4f * t), 0.8f * (1.0f - t));
        } else {
            particle_spell_pen(spell, particle_random(h, 3), 1.2f);
            particle_spell_sprite(
                spell, particle_skill_offset(position, direction, 0.6f * way), 0.16f, 3.0f * age, 1.0f - t, i % 4 == 0 ? PARTICLE_SPRITE_HEART : PARTICLE_SPRITE_STAR
            );
        }
    }
    particle_skill_flash(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.8f, age, 0.25f);
    particle_spell_light(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.2f * (1.0f - t));
}

// Weapons + movement

inline
void particle_skill_blade_storm(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 turn = 2.4f * cast->age * OMS_TWO_PI_F32;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    CONSTEXPR int32 POINTS = 9;
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = turn + (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 level = state->height * (0.55f + 0.18f * sinf(0.5f * turn + 2.1f * (f32) i));

        // The swords point outwards, the air glows behind them
        particle_spell_pen(spell, 0.2f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell, particle_spell_at_angle(angle, 0.3f * spell->radius, level), particle_spell_at_angle(angle, spell->radius, level), 0.10f * spell->radius, alpha, PARTICLE_SPRITE_SWORD
        );
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            points[k] = particle_spell_at_angle(angle - 0.11f * (f32) k, 0.93f * spell->radius, level);
        }
        particle_spell_pen(spell, 0.6f);
        particle_spell_rope(spell, points, POINTS, 0.12f, 0.02f, 0.6f * alpha, PARTICLE_SPRITE_BEAM);
        for (int32 k = 0; k < POINTS; ++k) {
            points[k] = particle_spell_at_angle(angle - 0.14f * (f32) k, 0.6f * spell->radius, level);
        }
        particle_spell_rope(spell, points, POINTS, 0.08f, 0.02f, 0.3f * alpha, PARTICLE_SPRITE_BEAM);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 26.0f, 0.8f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 4.0f * part.age;
        particle_spell_pen_lit(spell, 0xA89878);
        particle_spell_put(spell, particle_spell_at_angle(angle, spell->radius * (0.6f + 0.7f * part.t), 0.12f + 0.5f * part.t), 0.14f + 0.25f * part.t, 0.35f * alpha * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_claws(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    for (int32 i = 0; i < 2; ++i) {
        const f32 age = cast->age - 0.28f * (f32) i;
        const f32 t = particle_spell_ramp(age, 0.0f, 0.5f);
        if (age < 0.0f || t >= 1.0f) {
            continue;
        }

        // The second paw comes from the other side
        const v3_f32 center = { i ? 0.12f : -0.12f, state->height, spell->radius };
        const f32 turn = i ? 1.5f : -0.1f;
        particle_spell_pen(spell, 1.0f, 1.0f);
        particle_spell_sprite(spell, center, 1.15f * spell->radius * (0.7f + 0.4f * particle_spell_ease(t)), turn, 0.6f * (1.0f - t), PARTICLE_SPRITE_CLAW);
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(spell, center, spell->radius * (0.7f + 0.4f * particle_spell_ease(t)), turn, 1.0f - t * t, PARTICLE_SPRITE_CLAW);
        particle_spell_sparks(spell, center, cast->hash + (uint32) i, oms_min(particle_spell_amount(spell), 60), 3.5f, age, 0.6f);
        particle_spell_light(spell, center, 1.0f - t);
    }
}

inline
void particle_skill_flurry(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 24);
    const f32 each = 0.35f;
    const f32 step = oms_max(state->life - each, 0.05f) / (f32) count;
    const v3_f32 center = { 0.0f, state->height, 0.35f * spell->radius };
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - step * (f32) i;
        if (age < 0.0f || age >= each) {
            continue;
        }

        // Every cut has another direction
        const f32 roll = particle_spell_random(h, 1, -1.2f, 1.2f);
        const v3_f32 normal = { sinf(roll), cosf(roll), 0.0f };
        const f32 t = age / each;
        particle_spell_pen(spell, 0.8f);
        particle_spell_plane(spell, center, normal, { 0.0f, 0.0f, 1.0f }, spell->radius, t, 1.0f - particle_spell_ramp(t, 0.5f, 1.0f), PARTICLE_SPRITE_SLASH);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_plane(spell, center, normal, { 0.0f, 0.0f, 1.0f }, 0.93f * spell->radius, t, 0.8f * (1.0f - t), PARTICLE_SPRITE_SLASH);
        const v3_f32 hit = { particle_spell_random(h, 2, -0.4f, 0.4f), state->height + particle_spell_random(h, 3, -0.4f, 0.4f), spell->radius };
        particle_skill_flash(spell, hit, 0.5f, age - 0.1f, 0.2f);
        particle_spell_sparks(spell, hit, h, 7, 3.0f, age - 0.1f, 0.3f);
        particle_spell_light(spell, hit, 0.7f * (1.0f - t));
    }
}

inline
void particle_skill_dash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.35f));
    const f32 fade = particle_skill_fade(cast, 0.35f);

    // Copies of the figure along the way
    CONSTEXPR int32 COPIES = 5;
    const int32 points = oms_min(particle_spell_amount(spell), 80);
    for (int32 i = 0; i < COPIES; ++i) {
        const f32 place = ((f32) i + 1.0f) / (f32) COPIES;
        if (way < place - 0.05f) {
            break;
        }
        const f32 own = fade * (0.25f + 0.75f * place);
        for (int32 k = 0; k < points; ++k) {
            v3_f32 body = particle_spell_body(particle_spell_hash(spell->emitter->seed, k), PARTICLE_SPELL_FIGURE_HEIGHT);
            body.z += state->height * place;
            particle_spell_pen(spell, 1.0f - place);
            particle_spell_glow(spell, body, state->size_start, 0.45f * own);
        }
    }
    for (int32 i = 0; i < 16; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 x = particle_spell_random(h, 1, -1.0f, 1.0f) * spell->radius;
        const f32 y = particle_spell_random(h, 2, 0.15f, 1.7f);
        const f32 from = state->height * oms_max(way - particle_spell_random(h, 3, 0.3f, 0.8f), 0.0f);
        particle_spell_pen(spell, particle_random(h, 4), 1.1f);
        particle_spell_segment(spell, { x, y, from }, { x, y, state->height * way }, 0.03f, 0.8f * fade, PARTICLE_SPRITE_STRIP);
    }
    for (int32 i = 0; i < 12; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 40);
        const f32 place = (f32) i / 11.0f;
        const f32 age = cast->age - 0.35f * state->life * place * place;
        if (age >= 0.0f && age < 0.8f) {
            particle_spell_pen_lit(spell, 0xB0A080);
            particle_spell_put(spell, { particle_spell_random(h, 1, -0.25f, 0.25f), 0.12f + 0.3f * age, state->height * place }, 0.15f + 0.35f * age, 0.45f * (1.0f - age / 0.8f));
        }
    }
    particle_spell_light(spell, { 0.0f, 1.0f, state->height * way }, fade);
}

inline
void particle_skill_war_cry(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const f32 t = (cast->age - 0.14f * (f32) i) / (0.6f * state->life);
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        // Sound waves out of the mouth + along the ground
        const f32 way = particle_spell_ease(t);
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_plane(
            spell, { 0.0f, state->height, 0.25f + 1.6f * way }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 0.15f + 0.8f * way, 0.0f, 0.8f * (1.0f - t), PARTICLE_SPRITE_RING
        );
        particle_spell_ground(spell, { 0.0f, 0.01f * (f32) i, 0.0f }, 0.2f + spell->radius * way, 0.0f, 0.0f, 0.9f * (1.0f - t), PARTICLE_SPRITE_RING);
    }
    ParticleSpellPart part;
    const f32 alpha = particle_spell_bell(cast->t, 0.1f, 0.4f);
    for (int32 i = 0; particle_spell_stream(spell, 1, 40.0f, 0.5f, i, &part); ++i) {
        const v3_f32 base = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32, 0.45f, 1.3f * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(spell, base, { base.x, base.y + 0.45f, base.z }, 0.08f, 0.8f * alpha * particle_spell_bell(part.t, 0.2f, 0.5f), PARTICLE_SPRITE_STRIP);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(spell, 0xA89470, cast->hash, 20, 1.1f * spell->radius, 0.35f, particle_spell_ramp(cast->t, 0.0f, 0.9f), 0.4f);
    particle_spell_light(spell, { 0.0f, state->height, 0.3f }, alpha);
}

inline
void particle_skill_knives(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.35f;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 end = spell->radius * particle_spell_random(h, 1, 0.8f, 1.0f);
        const f32 t = particle_spell_ramp(cast->age, 0.0f, flight);

        // They fall to the ground + stick there
        const f32 away = 0.3f + (end - 0.3f) * t;
        const f32 level = state->height * (1.0f - t * t);
        const f32 before = oms_max(t - 0.12f, 0.0f);
        const v3_f32 tip = particle_spell_at_angle(angle, away, level + 0.02f);
        const v3_f32 grip = t < 1.0f
            ? particle_spell_at_angle(angle, away - 0.42f, level + 0.02f + 0.3f * t)
            : particle_spell_at_angle(angle, away - 0.26f, 0.32f);
        particle_spell_pen(spell, 0.1f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, grip, tip, state->size_start, particle_skill_fade(cast, 0.75f), PARTICLE_SPRITE_SWORD);
        if (t < 1.0f) {
            particle_spell_pen(spell, 0.8f);
            particle_spell_segment(spell, particle_spell_at_angle(angle, 0.3f + (end - 0.3f) * before, state->height * (1.0f - before * before)), grip, 0.04f, 0.6f, PARTICLE_SPRITE_STRIP);
        }
        particle_spell_sparks(spell, { tip.x, 0.04f, tip.z }, h, 3, 1.8f, cast->age - flight, 0.4f);
    }
    particle_skill_ring(spell, { 0.0f, state->height, 0.0f }, 0.8f * spell->radius, cast->age, 0.3f);
    particle_spell_light(spell, { 0.0f, state->height, 0.0f }, 1.0f - particle_spell_ramp(cast->age, 0.0f, 0.5f));
}

inline
void particle_skill_boomerang(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.04f, 0.04f);
    CONSTEXPR int32 POINTS = 16;
    v3_f32 points[POINTS];
    for (int32 k = 0; k < POINTS; ++k) {
        // Ellipse: out on the right side, back on the left side
        const f32 angle = oms_max(cast->t - 0.012f * (f32) k, 0.0f) * OMS_TWO_PI_F32;
        points[k] = { spell->radius * sinf(angle), particle_skill_chest(spell), 0.5f * state->height * (1.0f - cosf(angle)) };
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_rope(spell, points, POINTS, 0.13f, 0.01f, 0.6f * fade, PARTICLE_SPRITE_BEAM);

    // Three blades around the center
    const f32 spin = 26.0f * cast->age;
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 arm = particle_spell_at_angle(spin + (f32) i / 3.0f * OMS_TWO_PI_F32, state->size_start, 0.0f);
        particle_spell_pen(spell, 0.1f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, points[0], particle_skill_offset(points[0], arm, 1.0f), 0.3f * state->size_start, fade, PARTICLE_SPRITE_SPIKE);
    }
    particle_spell_pen(spell, 0.5f);
    particle_spell_plane(spell, points[0], { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 1.05f * state->size_start, 0.0f, 0.8f * fade, PARTICLE_SPRITE_RING);
    particle_skill_flash(spell, { 0.0f, particle_skill_chest(spell), state->height }, 0.8f, cast->age - 0.5f * state->life, 0.2f);
    particle_spell_sparks(spell, { 0.0f, particle_skill_chest(spell), state->height }, cast->hash, 14, 3.5f, cast->age - 0.5f * state->life, 0.5f);
    particle_spell_light(spell, points[0], 0.6f * fade);
}

inline
void particle_skill_gust(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 40);
    CONSTEXPR int32 POINTS = 11;
    v3_f32 points[POINTS];
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.4f * particle_random(h, 1);
        const f32 t = (cast->t - start) / 0.6f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        // Wavy lines, some of them end in a curl
        const f32 x = particle_spell_random(h, 2, -1.0f, 1.0f) * spell->radius;
        const f32 y = particle_spell_random(h, 3, 0.2f, 1.8f);
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 way = oms_max(t * 1.15f - 0.035f * (f32) k, 0.0f);
            const f32 spread = 1.0f + 0.7f * way;
            points[k] = {
                x * spread + 0.12f * sinf(7.0f * way + 6.0f * particle_random(h, 4)), y + 0.14f * sinf(9.0f * way + 6.0f * particle_random(h, 5)), 0.2f + state->height * way
            };
            if (i % 4 == 0 && way > 0.7f) {
                const f32 curl = (way - 0.7f) * 16.0f;
                points[k].y = y + 0.3f * (1.0f - cosf(curl));
                points[k].z = 0.2f + state->height * 0.7f + 0.3f * sinf(curl);
            }
        }
        particle_spell_pen(spell, particle_random(h, 6), 0.9f);
        particle_spell_rope(spell, points, POINTS, state->size_start, 0.2f * state->size_start, 0.75f * particle_spell_bell(t, 0.15f, 0.35f), PARTICLE_SPRITE_BEAM);
    }
    for (int32 i = 0; i < 26; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 100);
        const f32 t = (cast->t - 0.4f * particle_random(h, 1)) / 0.6f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }
        const v3_f32 position = {
            particle_spell_random(h, 2, -1.0f, 1.0f) * spell->radius * (1.0f + 0.6f * t), 0.15f + 1.3f * particle_random(h, 3) * t + 0.1f * sinf(9.0f * t), state->height * particle_spell_ease(t)
        };
        const f32 alpha = particle_spell_bell(t, 0.1f, 0.4f);
        if (i % 3 == 0) {
            particle_spell_pen_lit(spell, 0xB8A888);
            particle_spell_put(spell, position, 0.2f + 0.4f * t, 0.3f * alpha);
        } else {
            particle_spell_pen_lit(spell, i & 1 ? 0x8CB848 : 0xC8A040);
            particle_skill_leaf(spell, position, 0.08f, 6.0f * t + (f32) i, 0.5f, 14.0f * t, alpha, 0);
        }
    }
}

inline
void particle_skill_totem(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.06f)) * (1.0f - particle_spell_ramp(cast->t, 0.95f, 1.0f));
    static const uint32 COLORS[4] = { 0x8C6034, 0xB84830, 0xD8A840, 0x5C8C48 };
    const f32 edge = 0.25f * state->height;
    const f32 down = state->height * (1.0f - rise);
    for (int32 i = 0; i < 4 && rise > 0.0f; ++i) {
        const f32 level = ((f32) i + 0.5f) * edge - down;
        particle_spell_pen_lit(spell, COLORS[i]);
        particle_skill_block(spell, { 0.0f, level, 0.0f }, edge * (i & 1 ? 1.12f : 0.95f), 1.0f);

        // Eyes at the front + the back, wings at the upper part
        particle_spell_pen(spell, 0.0f, 1.2f);
        for (int32 side = 0; side < 4 && (i & 1); ++side) {
            particle_spell_glow(spell, { (side & 1 ? 0.25f : -0.25f) * edge, level + 0.1f * edge, (side & 2 ? 0.62f : -0.62f) * edge }, 0.13f * edge, 1.0f);
        }
        if (i == 3) {
            particle_spell_pen_lit(spell, 0xB84830);
            particle_spell_segment(spell, { 0.3f * edge, level, 0.0f }, { 1.7f * edge, level + 0.55f * edge, 0.0f }, 0.3f * edge, 1.0f, PARTICLE_SPRITE_SPIKE);
            particle_spell_segment(spell, { -0.3f * edge, level, 0.0f }, { -1.7f * edge, level + 0.55f * edge, 0.0f }, 0.3f * edge, 1.0f, PARTICLE_SPRITE_SPIKE);
        }
    }

    // Waves of power, the light on top of it is bright at the start of a wave
    const f32 beat = cast->age * 0.8f;
    const f32 t = beat - floorf(beat);
    const v3_f32 top = { 0.0f, state->height * rise + 0.3f + 0.04f * particle_wave(spell->time, 0.6f, 0.0f), 0.0f };
    particle_skill_ring(spell, {}, spell->radius, t, 1.0f);
    particle_spell_pen(spell, 0.8f, 1.0f + 0.8f * (1.0f - t));
    particle_spell_glow(spell, top, 0.18f, rise);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_sprite(spell, top, 0.35f + 0.25f * (1.0f - t), cast->age, rise, PARTICLE_SPRITE_STAR);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
        const v3_f32 position = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 2.0f * part.age, 0.8f * edge, 0.1f + state->height * part.t);
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(spell, position, 0.09f, 0.0f, rise * particle_spell_bell(part.t, 0.2f, 0.4f), PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_pieces(spell, 0x6A5848, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 2.2f, 0.04f, cast->age, 0.9f);
    particle_spell_light(spell, top, rise * (0.6f + 0.6f * (1.0f - t)));
}

// Skills of Path of Exile + World of Warcraft

inline
void particle_skill_brand(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 beat = cast->age * 1.6f;
    const f32 t = beat - floorf(beat);
    const v3_f32 center = { 0.0f, state->height, 0.0f };

    // The mark floats above the target + burns brighter with every strike
    particle_spell_pen(spell, 0.5f, 1.0f + 0.8f * (1.0f - t));
    particle_spell_circle(spell, center.y, 0.45f * spell->radius, 0.2f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, {}, spell->radius, -0.4f * cast->age, 0.0f, 0.7f * alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_glow(spell, center, 0.16f + 0.1f * (1.0f - t), alpha);
    const uint32 h = particle_spell_hash(cast->hash, (int32) beat);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 8);
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = ((f32) i + 0.7f * particle_random(h, i)) / (f32) count * OMS_TWO_PI_F32;
        const v3_f32 target = particle_spell_at_angle(angle, 0.85f * spell->radius, 0.05f);
        particle_spell_bolt(spell, center, target, particle_spell_hash(h, i), state->size_start, alpha * (1.0f - particle_spell_ramp(t, 0.1f, 0.5f)));
        particle_spell_sparks(spell, target, particle_spell_hash(h, i), 5, 2.2f, t / 1.6f, 0.5f);
    }
    particle_spell_light(spell, center, alpha * (0.5f + 0.9f * (1.0f - t)));
}

inline
void particle_skill_storm_orb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f)) * (1.0f - particle_spell_ramp(cast->t, 0.92f, 1.0f));
    const v3_f32 center = { 0.0f, state->height + 0.1f * particle_wave(spell->time, 0.4f, 0.0f), 0.0f };
    for (int32 i = 0; i < 14; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 side = particle_spell_at_angle((f32) i / 14.0f * OMS_TWO_PI_F32 + 1.4f * cast->age, 0.55f, particle_spell_random(h, 1, -0.2f, 0.2f));
        particle_spell_pen_lit(spell, 0x3C4054);
        particle_spell_put(spell, { side.x, center.y + side.y, side.z }, 0.42f * open, 0.55f * open);
    }
    particle_spell_pen(spell, 0.9f);
    particle_spell_glow(spell, center, 0.5f * open, 0.9f * open);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, center, 0.24f * open, open);

    // Every strike hits another place
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const f32 beat = cast->age * 1.1f + (f32) i / (f32) count;
        const f32 t = beat - floorf(beat);
        const uint32 h = particle_spell_hash(cast->hash, i + 31 * (int32) beat);
        const v3_f32 target = particle_spell_in_area(spell, h, 0.03f);
        particle_spell_bolt(spell, center, target, h, state->size_start, open * (1.0f - particle_spell_ramp(t, 0.08f, 0.3f)));
        particle_skill_ring(spell, target, 0.6f, t, 0.4f);
        particle_spell_sparks(spell, target, h, 5, 2.4f, t, 0.5f);
    }
    particle_spell_light(spell, center, open * (0.8f + 0.4f * particle_wave(spell->time, 7.0f, 0.0f)));
}

inline
void particle_skill_ballista(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.08f));
    const f32 fade = particle_skill_fade(cast, 0.92f);
    const f32 beat = oms_max(cast->age - 0.6f, 0.0f) * 1.25f;
    const f32 t = beat - floorf(beat);
    const f32 level = 0.95f * rise;

    // Three legs, the stock + the bow
    particle_spell_pen_lit(spell, 0x7A5430);
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 foot = particle_spell_at_angle((f32) i / 3.0f * OMS_TWO_PI_F32, 0.5f, 0.0f);
        particle_spell_segment(spell, foot, { 0.0f, level, 0.0f }, state->size_start, fade, PARTICLE_SPRITE_ROPE);
    }
    particle_spell_segment(spell, { 0.0f, level, -0.6f }, { 0.0f, level + 0.06f, 0.7f }, 1.3f * state->size_start, fade, PARTICLE_SPRITE_ROPE);
    const f32 pull = particle_spell_ramp(t, 0.25f, 0.85f);
    const v3_f32 nock = { 0.0f, level + 0.1f, 0.45f - 0.75f * pull };
    for (int32 side = -1; side <= 1; side += 2) {
        const v3_f32 middle = { 0.0f, level + 0.08f, 0.65f };
        const v3_f32 bend = { (f32) side * 0.5f, level + 0.1f, 0.6f };
        const v3_f32 end = { (f32) side * (0.85f - 0.1f * pull), level + 0.1f, 0.4f - 0.15f * pull };
        particle_spell_pen_lit(spell, 0x5C3C20);
        particle_spell_segment(spell, middle, bend, 1.1f * state->size_start, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_segment(spell, bend, end, 0.8f * state->size_start, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_pen_lit(spell, 0xD8D0B8);
        particle_spell_segment(spell, end, nock, 0.015f, fade, PARTICLE_SPRITE_ROPE);
    }

    // The bolt lies on the stock until it is shot
    if (pull > 0.0f) {
        particle_spell_pen_lit(spell, 0xB8A888);
        particle_spell_segment(spell, nock, { 0.0f, nock.y + 0.02f, nock.z + 0.9f }, 0.12f, fade * pull, PARTICLE_SPRITE_ARROW);
    }
    const f32 flight = 0.32f;
    const v3_f32 target = { 0.0f, 0.5f, state->height };
    if (cast->age > 0.6f && beat >= 1.0f && t < flight) {
        const v3_f32 head = particle_skill_between({ 0.0f, level + 0.1f, 0.9f }, target, t / flight);
        particle_spell_pen_lit(spell, 0xB8A888);
        particle_spell_segment(spell, { head.x, head.y + 0.05f, head.z - 0.9f }, head, 0.12f, 1.0f, PARTICLE_SPRITE_ARROW);
        particle_spell_pen(spell, 0.6f);
        particle_spell_segment(spell, { head.x, head.y + 0.1f, head.z - 1.8f }, head, 0.06f, 0.5f, PARTICLE_SPRITE_STRIP);
    }
    if (beat >= 1.0f) {
        const uint32 h = particle_spell_hash(cast->hash, (int32) beat);
        particle_spell_sparks(spell, target, h, oms_min(particle_spell_amount(spell), 60), 3.0f, (t - flight) / 1.25f, 0.5f);
        particle_spell_pieces(spell, 0x7A5430, target, h, 6, 2.2f, 0.03f, (t - flight) / 1.25f, 0.5f);
    }
    particle_spell_dust(spell, 0xA09880, cast->hash, 12, 0.8f, 0.3f, particle_spell_ramp(cast->age, 0.0f, 0.8f), 0.5f);
}

inline
void particle_skill_flameblast(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 charge = 0.62f * state->life;
    const f32 age = cast->age - charge;
    if (age < 0.0f) {
        // The area grows with every stage
        const f32 grow = cast->age / charge;
        const f32 stage = oms_min(floorf(grow * 5.0f) + particle_spell_ease(particle_spell_ramp(grow * 5.0f - floorf(grow * 5.0f), 0.0f, 0.4f)), 5.0f) / 5.0f;
        const f32 size = spell->radius * oms_max(stage, 0.12f);
        particle_spell_pen(spell, 0.8f - 0.6f * grow, 1.0f + 0.5f * grow);
        particle_spell_ground(spell, {}, size, 0.8f * cast->age, 0.0f, 0.9f, PARTICLE_SPRITE_RUNES);
        particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, size, 0.0f, 0.0f, 0.9f, PARTICLE_SPRITE_RING);
        particle_spell_glow(spell, { 0.0f, 0.25f, 0.0f }, 0.3f + 0.6f * grow, 0.8f);
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.6f, i, &part); ++i) {
            const v3_f32 position = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 2.0f * part.t, size * (1.0f - part.t), 0.2f + 0.5f * part.t);
            particle_spell_pen(spell, 1.0f - part.t, 1.2f);
            particle_spell_glow(spell, position, 0.1f, particle_spell_bell(part.t, 0.2f, 0.2f));
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.4f + 0.8f * grow);
        return;
    }

    const f32 life = state->life - charge;
    particle_spell_blast(spell, { 0.0f, 0.3f, 0.0f }, cast->hash, 90, state->size_start, spell->radius, age, life);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 1.4f * spell->radius, age, 0.35f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.6f);
    particle_spell_sparks(spell, { 0.0f, 0.4f, 0.0f }, cast->hash, 60, 6.0f, age, 1.2f);
    particle_spell_pen(spell, 0.7f, 1.2f);
    particle_spell_ground(spell, {}, spell->radius, 0.0f, 1.0f, 1.0f - age / life, PARTICLE_SPRITE_CRACKS);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 2.4f * (1.0f - particle_spell_ramp(age, 0.0f, 0.9f)));
}

inline
void particle_skill_mines(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = particle_spell_at_angle(2.4f * (f32) i, spell->radius * sqrtf(((f32) i + 0.5f) / (f32) count), 0.0f);
        const f32 start = 0.08f * (f32) i;
        const f32 land = start + 0.35f;
        const f32 t = particle_spell_ramp(cast->age, start, land);

        // They explode one after the other
        const f32 end = 0.5f * state->life + 0.3f * state->life * (f32) i / (f32) count;
        const f32 age = cast->age - end;
        if (cast->age >= start && age < 0.0f) {
            const v3_f32 position = { place.x * t, 1.1f * (1.0f - t) + 1.2f * t * (1.0f - t) + 0.08f, place.z * t };
            particle_spell_pen_lit(spell, 0x505860);
            particle_skill_block(spell, position, 2.0f * state->size_start, 1.0f);
            particle_spell_pen_lit(spell, 0x8C7040);
            particle_skill_block(spell, { position.x, position.y + 1.1f * state->size_start, position.z }, 1.1f * state->size_start, 1.0f);
            const f32 blink = particle_wave(spell->time, 1.5f + 5.0f * particle_spell_ramp(cast->age, land, end), particle_random(h, 1));
            particle_spell_pen(spell, 0.7f, 1.3f);
            particle_spell_glow(spell, { position.x, position.y + 1.9f * state->size_start, position.z }, 0.12f, blink > 0.0f ? 1.0f : 0.15f);
        }
        particle_spell_blast(spell, { place.x, 0.1f, place.z }, h, 14, 0.3f, 0.75f, age, 0.9f);
        particle_spell_sparks(spell, { place.x, 0.1f, place.z }, h, 8, 3.6f, age, 0.7f);
        particle_skill_ring(spell, place, 1.0f, age, 0.4f);
        if (age >= 0.0f) {
            particle_spell_light(spell, { place.x, 0.5f, place.z }, 1.2f * (1.0f - particle_spell_ramp(age, 0.0f, 0.4f)));
        }
    }
}

// Skeleton made of bones: y = feet
inline
void particle_skill_skeleton(ParticleSpell* const spell, v3_f32 feet, f32 height, f32 swing, f32 alpha) NO_EXCEPT
{
    const f32 s = height / PARTICLE_SPELL_FIGURE_HEIGHT;
    particle_spell_pen_lit(spell, 0xE8E0C8);
    const v3_f32 hip = { feet.x, feet.y + 0.75f * s, feet.z };
    const v3_f32 neck = { feet.x, feet.y + 1.32f * s, feet.z };
    particle_spell_segment(spell, hip, neck, 0.13f * s, alpha, PARTICLE_SPRITE_BONE);
    for (int32 i = 0; i < 3; ++i) {
        const f32 level = feet.y + (0.95f + 0.13f * (f32) i) * s;
        particle_spell_segment(spell, { feet.x - 0.2f * s, level, feet.z }, { feet.x + 0.2f * s, level, feet.z }, 0.03f * s, alpha, PARTICLE_SPRITE_ROPE);
    }
    for (int32 side = -1; side <= 1; side += 2) {
        const f32 x = (f32) side * s;
        particle_spell_segment(spell, { feet.x + 0.1f * x, hip.y, feet.z }, { feet.x + 0.14f * x, feet.y, feet.z + 0.12f * swing * (f32) side * s }, 0.11f * s, alpha, PARTICLE_SPRITE_BONE);
        particle_spell_segment(
            spell, { feet.x + 0.24f * x, neck.y - 0.05f * s, feet.z },
            { feet.x + 0.34f * x, neck.y - (0.45f - 0.2f * swing * (f32) side) * s, feet.z + 0.35f * s }, 0.09f * s, alpha, PARTICLE_SPRITE_BONE
        );
    }
    particle_spell_sprite(spell, { feet.x, feet.y + 1.52f * s, feet.z }, 0.22f * s, 0.0f, alpha, PARTICLE_SPRITE_SKULL);
}

inline
void particle_skill_raise_dead(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, 1.2f * spell->radius, 0.2f * cast->age, 0.0f, 0.8f * particle_spell_ramp(cast->t, 0.0f, 0.08f) * fade, PARTICLE_SPRITE_RUNES);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = particle_spell_at_angle((f32) i / (f32) count * OMS_TWO_PI_F32 + 0.4f, 0.8f * spell->radius, 0.0f);
        const f32 start = 0.3f + 0.15f * (f32) i;
        const f32 age = cast->age - start;
        const f32 rise = particle_spell_ease(particle_spell_ramp(age, 0.0f, 1.4f));

        // The grave opens before the skeleton is out of it
        particle_spell_pen_lit(spell, 0x2C2018, 0.8f);
        particle_spell_ground(spell, place, 0.55f, 0.0f, 0.0f, particle_spell_ramp(cast->age, start - 0.2f, start) * fade, PARTICLE_SPRITE_SWIRL);
        if (age >= 0.0f) {
            const f32 swing = particle_wave(spell->time, 0.8f, particle_random(h, 1)) * rise;
            particle_skill_skeleton(spell, { place.x, -state->height * (1.0f - rise), place.z }, state->height, swing, fade);
            particle_spell_pen(spell, 0.2f, 1.3f);
            particle_spell_glow(spell, { place.x, state->height * (rise - 0.13f), place.z + 0.1f }, 0.13f, 0.8f * rise * fade);
            particle_spell_pieces(spell, 0x5C4430, { place.x, 0.05f, place.z }, h, 9, 2.4f, 0.05f, age, 1.0f);
        }
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 24.0f, 1.4f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + 1.3f * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_glow(spell, position, 0.08f, fade * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, fade);
}

inline
void particle_skill_golem(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // x, y, z + edge of the blocks relative to the height: legs, hip, chest, arms, fists, head
    static const f32 BLOCKS[15][4] = {
        {-0.13f, 0.08f, 0.0f, 0.17f}, {0.13f, 0.08f, 0.0f, 0.17f}, {-0.12f, 0.24f, 0.0f, 0.16f}, {0.12f, 0.24f, 0.0f, 0.16f},
        {0.0f, 0.38f, 0.0f, 0.22f}, {-0.13f, 0.60f, 0.0f, 0.28f}, {0.13f, 0.60f, 0.0f, 0.28f}, {0.0f, 0.60f, -0.06f, 0.30f},
        {-0.36f, 0.62f, 0.0f, 0.18f}, {0.36f, 0.62f, 0.0f, 0.18f}, {-0.40f, 0.44f, 0.04f, 0.15f}, {0.40f, 0.44f, 0.04f, 0.15f},
        {-0.42f, 0.27f, 0.08f, 0.20f}, {0.42f, 0.27f, 0.08f, 0.20f}, {0.0f, 0.84f, 0.05f, 0.20f},
    };
    const f32 fall = particle_spell_ramp(cast->t, 0.84f, 0.95f);
    const f32 fade = particle_skill_fade(cast, 0.94f);
    const f32 breath = 0.012f * particle_wave(spell->time, 0.5f, 0.0f);
    for (int32 i = 0; i < 15; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.09f * (f32) i;
        const f32 way = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.55f));
        const f32* const block = BLOCKS[i];
        const v3_f32 to = { block[0] * state->height, (block[1] + (block[1] > 0.3f ? breath : 0.0f)) * state->height, block[2] * state->height };
        const f32 edge = block[3] * state->height;

        // Out of the ground to its place, at the end it falls apart
        const v3_f32 from = particle_spell_at_angle(particle_random(h, 1) * OMS_TWO_PI_F32, spell->radius, 0.0f);
        v3_f32 position = particle_skill_between(from, to, way);
        position.y += 1.2f * way * (1.0f - way);
        position.y = position.y * (1.0f - fall * fall) + 0.5f * edge * fall * fall;
        position.x *= 1.0f + 0.4f * fall;
        particle_spell_pen_lit(spell, i % 3 == 0 ? 0x8C8478 : (i % 3 == 1 ? 0x7A7268 : 0x9C9488), 2.2f);
        if (cast->age >= start) {
            if (way < 1.0f) {
                particle_spell_cube(spell, position, 0.5f * edge, h, way, 1.0f);
            } else {
                // More than 1, the opacity of the settings shouldn't make stones transparent
                particle_skill_block(spell, position, edge, 1.5f * fade);
            }
        }
    }
    const f32 alive = particle_spell_ramp(cast->age, 1.9f, 2.3f) * (1.0f - fall);
    particle_spell_pen(spell, 0.5f, 1.4f);
    for (int32 side = -1; side <= 1; side += 2) {
        particle_spell_glow(spell, { 0.05f * (f32) side * state->height, 0.86f * state->height, 0.17f * state->height }, 0.05f * state->height, alive);
    }
    particle_spell_glow(spell, { 0.0f, 0.6f * state->height, 0.22f * state->height }, 0.1f * state->height, alive * (0.8f + 0.2f * particle_wave(spell->time, 0.8f, 0.0f)));
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, {}, spell->radius, 0.3f * cast->age, 0.0f, 0.8f * particle_spell_bell(cast->t, 0.05f, 0.2f), PARTICLE_SPRITE_RUNES);
    particle_spell_dust(spell, 0x9C9080, cast->hash, 16, spell->radius, 0.35f, particle_spell_ramp(cast->t, 0.84f, 1.0f), 0.6f);
    particle_spell_dust(spell, 0x9C9080, cast->hash, 12, spell->radius, 0.3f, particle_spell_ramp(cast->age, 0.0f, 1.2f), 0.5f);
    particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.4f * state->height }, 0.6f * alive);
}

inline
void particle_skill_animate_weapon(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 10);
    const f32 fade = particle_skill_fade(cast, 0.9f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.15f * (f32) i;
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.9f));
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32 + 0.5f * cast->age;
        const v3_f32 place = particle_spell_at_angle(angle, 0.75f * spell->radius, 0.0f);

        // They lie on the ground, get up + strike again + again
        const f32 beat = 0.9f * cast->age + particle_random(h, 1);
        const f32 swing = particle_spell_ramp(beat - floorf(beat), 0.6f, 0.75f) * (1.0f - particle_spell_ramp(beat - floorf(beat), 0.8f, 1.0f)) * particle_spell_ramp(cast->age, start + 0.9f, start + 1.0f);
        const f32 tilt = 1.5f * (1.0f - rise) + 1.7f * swing;
        const v3_f32 out = particle_spell_at_angle(angle, 1.0f, 0.0f);
        const f32 level = 0.06f + rise * (0.7f + 0.08f * particle_wave(spell->time, 0.7f, particle_random(h, 2)));
        const v3_f32 grip = { place.x, level, place.z };
        const v3_f32 tip = { grip.x + out.x * sinf(tilt) * 1.05f, oms_max(grip.y + cosf(tilt) * 1.05f, 0.05f), grip.z + out.z * sinf(tilt) * 1.05f };
        particle_spell_pen(spell, 0.7f);
        particle_spell_segment(spell, grip, tip, 0.34f, 0.5f * rise * fade, PARTICLE_SPRITE_STRIP);
        particle_spell_pen_lit(spell, 0xC0C8D4);
        particle_spell_segment(spell, grip, tip, state->size_start, fade, PARTICLE_SPRITE_SWORD);
        particle_spell_pen(spell, 0.4f, 1.2f);
        particle_spell_glow(spell, grip, 0.12f, 0.9f * rise * fade);
        particle_spell_ground(spell, place, 0.45f, cast->age, 0.0f, 0.7f * particle_spell_bell(particle_spell_ramp(cast->age, start, start + 1.4f), 0.2f, 0.4f), PARTICLE_SPRITE_RUNES);
    }
    particle_spell_light(spell, { 0.0f, 0.9f, 0.0f }, 0.7f * fade);
}

inline
void particle_skill_banner(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fall = particle_spell_ramp(cast->age, 0.0f, 0.25f);
    const f32 fade = particle_skill_fade(cast, 0.94f);
    const f32 bottom = 2.0f * (1.0f - fall * fall);
    const f32 top = bottom + state->height;
    particle_spell_pen_lit(spell, 0x6A4828);
    particle_spell_segment(spell, { 0.0f, bottom, 0.0f }, { 0.0f, top, 0.0f }, 0.09f, fade, PARTICLE_SPRITE_ROPE);
    particle_spell_segment(spell, { -0.12f, top - 0.18f, 0.0f }, { 1.05f, top - 0.18f, 0.0f }, 0.07f, fade, PARTICLE_SPRITE_ROPE);
    particle_spell_pen_lit(spell, 0xE0C060);
    particle_spell_segment(spell, { 0.0f, top - 0.05f, 0.0f }, { 0.0f, top + 0.35f, 0.0f }, 0.14f, fade, PARTICLE_SPRITE_SPIKE);

    // The cloth consists of rows of cubes that move like a wave, it gets shorter at one side
    CONSTEXPR int32 COLUMNS = 7;
    CONSTEXPR int32 ROWS = 10;
    const f32 edge = 0.14f;
    for (int32 y = 0; y < ROWS; ++y) {
        for (int32 x = 0; x < COLUMNS; ++x) {
            if (y >= ROWS - 1 - (x % 2) && (x & 1)) {
                continue;
            }
            const f32 wave = 0.14f * ((f32) y / (f32) ROWS) * particle_wave(spell->time, 0.8f, 0.07f * (f32) y + 0.05f * (f32) x);
            const bool is_border = x == 0 || x == COLUMNS - 1 || y == 0;
            const bool is_mark = (x == 3 && y > 1 && y < 8) || (y == 4 && x > 1 && x < 5);
            particle_spell_pen(spell, is_border || is_mark ? 0.0f : 1.0f, is_border || is_mark ? 0.8f : 0.6f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_skill_block(spell, { 0.08f + edge * ((f32) x + 0.5f), top - 0.24f - edge * ((f32) y + 0.5f), wave }, 1.08f * edge, 1.5f * fade);
        }
    }
    const f32 beat = cast->age * 0.6f;
    particle_skill_ring(spell, {}, spell->radius, (beat - floorf(beat)) / 0.6f, 1.4f);
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(spell, {}, spell->radius, 0.1f * cast->age, 0.0f, 0.6f * fade * fall, PARTICLE_SPRITE_RING);
    particle_spell_pieces(spell, 0x6A5848, { 0.0f, 0.05f, 0.0f }, cast->hash, 14, 2.6f, 0.045f, cast->age - 0.25f, 1.0f);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.3f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_glow(spell, particle_spell_in_area(spell, part.hash, 0.1f + 1.4f * part.t), 0.07f, fade * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.2f, 0.5f }, 0.7f * fade * fall);
}

inline
void particle_skill_molten_shell(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.8f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    const int32 count = oms_clamp(particle_spell_amount(spell), 6, 80);
    if (age < 0.0f) {
        const f32 heat = particle_spell_ramp(cast->t, 0.55f, 0.8f);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.5f * particle_random(h, 1), 0.5f * particle_random(h, 1) + 0.4f));

            // Plates are evenly spread on a sphere
            const f32 y = 1.0f - 2.0f * ((f32) i + 0.5f) / (f32) count;
            const v3_f32 way = particle_spell_at_angle(2.399963f * (f32) i + 0.25f * cast->age, sqrtf(1.0f - y * y), y);
            const f32 distance = spell->radius * (1.0f + 0.8f * (1.0f - grow) + 0.05f * heat * particle_wave(spell->time, 6.0f, particle_random(h, 2)));
            const v3_f32 position = { way.x * distance, oms_max(center.y + way.y * 1.15f * distance, 0.05f), way.z * distance };
            particle_spell_pen_lit(spell, i % 2 ? 0x3C302C : 0x54443C);
            particle_spell_cube(spell, position, state->size_start * grow, h, 0.0f, grow);
            particle_spell_pen(spell, 0.6f, 0.8f + heat);
            particle_spell_glow(spell, particle_skill_between(center, position, 0.88f), 1.2f * state->size_start, grow * (0.45f + 0.5f * heat));
        }
        particle_spell_light(spell, center, 0.5f + 0.9f * heat);
        return;
    }
    particle_spell_blast(spell, center, cast->hash, 50, 0.45f, 1.7f * spell->radius, age, state->life - end);
    particle_skill_flash(spell, center, 2.4f * spell->radius, age, 0.3f);
    particle_skill_ring(spell, {}, 2.4f * spell->radius, age, 0.5f);
    particle_spell_pieces(spell, 0x4C3C34, center, cast->hash, count, 4.5f, 0.6f * state->size_start, age, state->life - end);
    particle_spell_sparks(spell, center, cast->hash, 40, 5.0f, age, 0.9f);
    particle_spell_light(spell, center, 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f)));
}

inline
void particle_skill_sigil(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 charge = 0.4f * state->life;
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, charge);
    const f32 age = cast->age - charge;
    const f32 fade = particle_skill_fade(cast, 0.75f);
    particle_spell_pen(spell, 1.0f - 0.8f * grow, 0.8f + 0.7f * grow);
    particle_spell_ground(spell, {}, spell->radius, 0.6f * cast->age, 0.0f, particle_spell_ramp(cast->age, 0.0f, 0.2f) * fade, PARTICLE_SPRITE_RUNES);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.55f * spell->radius, -1.0f * cast->age, 0.0f, grow * fade, PARTICLE_SPRITE_RUNES);
    particle_spell_ground(spell, { 0.0f, 0.02f, 0.0f }, oms_max(spell->radius * (1.0f - grow), 0.05f), 0.0f, 0.0f, age < 0.0f ? 0.9f : 0.0f, PARTICLE_SPRITE_RING);
    if (age >= 0.0f) {
        const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
        const f32 open = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.2f));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 foot = i & 1
                ? particle_spell_at_angle((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f)
                : particle_spell_in_area(spell, h);
            const f32 length = state->height * particle_spell_random(h, 1, 0.5f, 1.0f) * open;
            particle_spell_pen(spell, particle_random(h, 2), 1.2f);
            particle_spell_segment(spell, foot, { foot.x, length, foot.z }, state->size_start * particle_spell_random(h, 5, 0.6f, 1.6f), fade, PARTICLE_SPRITE_PILLAR);
        }
        particle_skill_flash(spell, { 0.0f, 0.5f, 0.0f }, spell->radius, age, 0.3f);
        particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 40, 5.0f, age, 0.9f);
    }
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, fade * (age < 0.0f ? 0.6f * grow : 1.7f));
}

inline
void particle_skill_frost_bomb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.65f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, 1.0f, 0.0f };
    if (age < 0.0f) {
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.4f));
        const f32 beat = cast->age * (1.0f + cast->t);
        const f32 pulse = 1.0f - (beat - floorf(beat));
        const int32 count = oms_clamp(particle_spell_amount(spell), 4, 40);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 way = particle_random_direction(h, -1.0f);
            const f32 length = state->size_start * particle_spell_random(h, 1, 1.6f, 3.0f) * grow * (1.0f + 0.12f * pulse);
            particle_spell_pen(spell, particle_random(h, 2), 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, center, particle_skill_offset(center, way, length), state->size_start * grow, 1.0f, PARTICLE_SPRITE_SPIKE);
        }
        particle_spell_pen(spell, 0.6f, 1.1f);
        particle_spell_glow(spell, center, (0.5f + 0.3f * pulse) * grow, 0.6f * grow);
        particle_skill_ring(spell, {}, spell->radius, 1.0f - pulse, 1.0f);
        particle_spell_light(spell, center, 0.5f + 0.6f * pulse);
    } else {
        particle_skill_flash(spell, center, 1.2f * spell->radius, age, 0.35f);
        particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.7f);
        particle_spell_pieces(spell, 0xA8D8FF, center, cast->hash, 40, 5.0f, 0.07f, age, state->life - end);
        particle_spell_sparks(spell, center, cast->hash, 50, 5.0f, age, 1.0f);
        particle_spell_dust(spell, 0xE0F0FF, cast->hash, 22, 1.2f * spell->radius, 0.5f, age / (state->life - end), 0.6f);
        particle_spell_light(spell, center, 1.8f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f)));
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 30.0f, 1.0f, i, &part); ++i) {
        const v3_f32 side = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32, 0.5f + 0.4f * part.t, 0.9f - 0.8f * part.t);
        particle_spell_pen(spell, 0.3f);
        particle_spell_sprite(spell, side, 0.07f, part.age, particle_spell_bell(part.t, 0.2f, 0.4f) * particle_skill_fade(cast, 0.6f), PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_skill_explosive_arrow(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.35f / particle_skill_speed(state);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 8);
    const f32 end = 0.62f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 target = { 0.0f, 0.1f, state->height };
    for (int32 i = 0; i < count && age < 0.0f; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.22f * (f32) i;
        const f32 t = particle_spell_ramp(cast->age, start, start + flight);
        if (cast->age < start) {
            break;
        }

        // The arrows stick in the ground, their fuses burn faster + faster
        const v3_f32 hit = { particle_spell_random(h, 1, -0.4f, 0.4f), target.y, target.z + particle_spell_random(h, 2, -0.4f, 0.4f) };
        v3_f32 head = particle_skill_between({ 0.0f, 1.08f * particle_skill_chest(spell), 0.3f }, hit, t);
        head.y += 1.4f * t * (1.0f - t);
        const v3_f32 tail = { head.x * 0.9f, head.y + 0.75f * (t < 1.0f ? 0.25f : 0.85f), head.z - 0.75f * (t < 1.0f ? 0.95f : 0.5f) };
        particle_spell_pen_lit(spell, 0xB09870);
        particle_spell_segment(spell, tail, head, 0.12f, 1.0f, PARTICLE_SPRITE_ARROW);
        particle_spell_pen(spell, 0.5f, 1.3f);
        const f32 blink = 0.6f + 0.4f * particle_wave(spell->time, 2.0f + 8.0f * cast->t, particle_random(h, 3));
        particle_spell_glow(spell, particle_skill_between(head, tail, 0.25f), state->size_start * (0.7f + 0.5f * blink), blink);
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(spell, particle_skill_between(head, tail, 0.25f), 0.22f * blink, 5.0f * cast->age, 1.0f, PARTICLE_SPRITE_STAR);
    }
    particle_spell_blast(spell, target, cast->hash, 70, 0.55f, spell->radius, age, state->life - end);
    particle_skill_flash(spell, { 0.0f, 0.5f, target.z }, 1.3f * spell->radius, age, 0.3f);
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);
    particle_spell_sparks(spell, target, cast->hash, 50, 5.0f, age, 1.0f);
    particle_spell_pieces(spell, 0x6A5848, target, cast->hash, 16, 4.0f, 0.06f, age, state->life - end);
    particle_spell_light(spell, { 0.0f, 0.6f, target.z }, age < 0.0f ? 0.6f * particle_spell_ramp(cast->age, 0.0f, 1.0f) : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f)));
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
        const v3_f32 ball = { 0.0f, 0.4f + 4.0f * top * t * (1.0f - t) + (index ? 0.0f : 0.7f * (1.0f - t)), step * ((f32) index + t) };
        for (int32 i = 0; i < 16; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 way = particle_random_direction(h, -1.0f);
            particle_spell_pen_lit(spell, 0x40302C);
            particle_spell_cube(spell, particle_skill_offset(ball, way, 0.75f * state->size_start), 0.42f * state->size_start, h, 1.2f * cast->age, 1.0f);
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
                spell, { particle_spell_random(part.hash, 1, -0.12f, 0.12f), 0.4f + 4.0f * (1.5f - 0.25f * (f32) own) * u * (1.0f - u) + (own ? 0.0f : 0.7f * (1.0f - u)), step * ((f32) own + u) },
                0.3f * (1.0f - 0.6f * part.t), 0.8f * (1.0f - part.t)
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
            particle_spell_ground(spell, { 0.0f, 0.0f, place.z }, 0.8f, (f32) i, 1.0f, 0.9f * (1.0f - particle_spell_ramp(age, 0.3f, 1.4f)) * particle_skill_fade(cast, 0.9f), PARTICLE_SPRITE_CRACKS);
            particle_spell_light(spell, { 0.0f, 0.5f, place.z }, 1.2f * (1.0f - particle_spell_ramp(age, 0.0f, 0.4f)));
        }
    }
}

inline
void particle_skill_portal(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f)) * (1.0f - particle_spell_ramp(cast->t, 0.92f, 1.0f));
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    const v3_f32 front = { 0.0f, 0.0f, 1.0f };
    const v3_f32 up = { sinf(1.3f * cast->age), cosf(1.3f * cast->age), 0.0f };
    const f32 size = spell->radius * oms_max(open, 0.01f);
    particle_spell_pen(spell, 1.0f, 0.5f);
    particle_spell_plane(spell, center, front, up, 0.95f * size, 0.0f, open, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.4f, 1.0f);
    particle_spell_plane(spell, { 0.0f, center.y, 0.02f }, front, { -up.x, up.y, 0.0f }, 0.8f * size, 0.0f, 0.7f * open, PARTICLE_SPRITE_SWIRL);
    particle_spell_plane(spell, { 0.0f, center.y, 0.03f }, front, { 0.0f, 1.0f, 0.0f }, 1.08f * size, 0.0f, open, PARTICLE_SPRITE_RING);

    // Flames of light run around the edge
    const int32 count = oms_clamp(particle_spell_amount(spell), 8, 120);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 phase = 1.3f * cast->age + particle_random(h, 1);
        const f32 t = phase - floorf(phase);
        const f32 angle = particle_random(h, 2) * OMS_TWO_PI_F32 + 1.2f * t;
        const f32 r = size * (1.0f + 0.22f * t);
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_glow(spell, { sinf(angle) * r, center.y + cosf(angle) * r, particle_spell_random(h, 3, -0.06f, 0.06f) }, state->size_start * (1.2f - t), 0.8f * open * (1.0f - t));
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, {}, 0.9f * spell->radius, 0.3f * cast->age, 0.0f, 0.7f * open, PARTICLE_SPRITE_RUNES);
    particle_spell_light(spell, { 0.0f, center.y, 0.5f }, open);
    particle_spell_light(spell, { 0.0f, center.y, -0.5f }, open);
}

inline
void particle_skill_mirror_image(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.05f, 0.12f);
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.5f));
    CONSTEXPR int32 IMAGES = 4;
    const int32 points = oms_clamp(particle_spell_amount(spell), 20, 160);
    for (int32 i = 0; i < IMAGES; ++i) {
        const v3_f32 place = particle_spell_at_angle(((f32) i + 0.5f) / (f32) IMAGES * OMS_TWO_PI_F32, spell->radius * way, 0.0f);
        const f32 flicker = 0.75f + 0.25f * particle_wave(spell->time, 1.7f, 0.25f * (f32) i);
        for (int32 k = 0; k < points; ++k) {
            const uint32 h = particle_spell_hash(spell->emitter->seed, k);
            const v3_f32 body = particle_spell_body(h, state->height);
            particle_spell_pen(spell, body.y / state->height);
            particle_spell_glow(spell, { place.x + body.x, body.y, place.z + body.z }, state->size_start, 0.55f * fade * flicker);
        }
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_ground(spell, place, 0.5f, 0.6f * cast->age, 0.0f, 0.8f * fade, PARTICLE_SPRITE_RUNES);
        particle_spell_light(spell, { place.x, 1.0f, place.z }, 0.4f * fade);
    }
    particle_skill_flash(spell, { 0.0f, particle_skill_chest(spell), 0.0f }, 1.6f, cast->age, 0.35f);
    particle_skill_ring(spell, {}, 1.2f * spell->radius, cast->age, 0.6f);
}

inline
void particle_skill_toxic_pods(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = particle_spell_at_angle(2.4f * (f32) i, spell->radius * sqrtf(((f32) i + 0.4f) / (f32) count), 0.0f);
        const f32 start = 0.4f * particle_random(h, 1);
        const f32 end = state->life * (0.5f + 0.28f * particle_random(h, 2));
        const f32 age = cast->age - end;
        if (age < 0.0f) {
            // A pod swells until it bursts, its roots lie around it
            const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, end));
            const f32 size = state->size_start * grow * (1.0f + 0.07f * particle_wave(spell->time, 1.0f + 3.0f * grow, particle_random(h, 3)));
            particle_spell_pen(spell, 1.0f, 0.7f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_spell_put(spell, { place.x, 0.8f * size, place.z }, size, 1.0f, PARTICLE_FLAG_SOLID);
            particle_spell_pen(spell, 0.2f, 0.9f);
            particle_spell_glow(spell, { place.x, 1.0f * size, place.z }, 0.75f * size, 0.75f * grow);
            particle_spell_pen_lit(spell, 0x3C4820);
            for (int32 k = 0; k < 4; ++k) {
                const v3_f32 root = particle_spell_at_angle(((f32) k + particle_random(h, 4)) * 0.25f * OMS_TWO_PI_F32, 2.2f * size, 0.0f);
                particle_spell_segment(spell, { place.x, 0.6f * size, place.z }, { place.x + root.x, 0.02f, place.z + root.z }, 0.3f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
            }
        } else {
            for (int32 k = 0; k < 5; ++k) {
                const uint32 cloud = particle_spell_hash(h, k);
                const f32 t = particle_spell_ramp(age, 0.0f, 1.3f);
                const v3_f32 side = particle_spell_at_angle(particle_random(cloud, 1) * OMS_TWO_PI_F32, 0.7f * particle_spell_ease(t), 0.3f + 0.4f * t);
                particle_spell_pen(spell, 0.7f, 0.6f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                particle_spell_put(spell, { place.x + side.x, side.y, place.z + side.z }, 0.3f + 0.35f * t, 0.6f * (1.0f - t) * particle_skill_fade(cast, 0.9f));
            }
            particle_spell_sparks(spell, { place.x, 0.2f, place.z }, h, 9, 3.2f, age, 0.7f);
            particle_skill_ring(spell, place, 0.8f, age, 0.4f);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.8f * particle_spell_bell(cast->t, 0.3f, 0.15f));
}

inline
void particle_skill_moonfire(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.2f);
    const f32 beam = particle_spell_ramp(cast->t, 0.18f, 0.24f) * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.95f));
    const v3_f32 moon = { 0.0f, state->height, 0.0f };

    // Crescent: a dark disc in front of the bright one, the discs are always turned to the camera
    particle_spell_pen(spell, 0.7f);
    particle_spell_glow(spell, moon, 1.25f, 0.45f * alpha);
    CONSTEXPR int32 PARTS = 17;
    for (int32 i = 0; i < PARTS; ++i) {
        const f32 t = 2.0f * (f32) i / (f32) (PARTS - 1) - 1.0f;
        const f32 angle = 2.1f * t;
        particle_spell_pen(spell, 0.0f, 1.2f);
        spell->pen_flags = 0;
        particle_spell_put(spell, { -0.62f * cosf(angle), moon.y + 0.62f * sinf(angle), 0.0f }, 0.04f + 0.2f * (1.0f - t * t), alpha, PARTICLE_FLAG_SOLID);
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_segment(spell, { 0.0f, 0.0f, 0.0f }, { 0.0f, moon.y - 0.3f, 0.0f }, spell->radius, 0.6f * beam, PARTICLE_SPRITE_STRIP);
    particle_spell_pen(spell, 0.1f, 1.2f);
    particle_spell_segment(spell, { 0.0f, 0.0f, 0.0f }, { 0.0f, moon.y - 0.3f, 0.0f }, 0.4f * spell->radius, 0.8f * beam, PARTICLE_SPRITE_STRIP);
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(spell, {}, 1.2f * spell->radius, 0.4f * cast->age, 0.0f, beam, PARTICLE_SPRITE_RUNES);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.0f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.6f * state->height * (1.0f - part.t));
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(spell, position, 0.1f, 0.0f, beam * particle_spell_bell(part.t, 0.2f, 0.3f), PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.3f * beam);
    particle_spell_light(spell, moon, 0.6f * alpha);
}

inline
void particle_skill_death_grip(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // A large hand flies to the target, closes + comes back
    const f32 out = particle_spell_ease(particle_spell_ramp(cast->t, 0.05f, 0.35f));
    const f32 back = particle_spell_ramp(cast->t, 0.48f, 0.8f);
    const f32 way = state->height * out * (1.0f - 0.85f * back * back);
    const f32 fade = particle_spell_bell(cast->t, 0.05f, 0.12f);
    const v3_f32 from = { 0.0f, particle_skill_chest(spell), 0.2f };
    const v3_f32 wrist = { 0.0f, particle_skill_chest(spell) + 0.15f * particle_wave(spell->time, 0.9f, 0.0f), 0.3f + way };
    const f32 grip = particle_spell_ramp(cast->t, 0.36f, 0.45f);
    CONSTEXPR int32 POINTS = 14;
    v3_f32 points[POINTS];
    for (int32 strand = 0; strand < 3; ++strand) {
        for (int32 i = 0; i < POINTS; ++i) {
            const f32 t = (f32) i / (f32) (POINTS - 1);
            const f32 angle = 9.0f * t - 7.0f * cast->age + (f32) strand / 3.0f * OMS_TWO_PI_F32;
            points[i] = particle_skill_between(from, wrist, t);
            points[i].x += 0.16f * sinf(angle) * (1.0f - 0.5f * t);
            points[i].y += 0.16f * cosf(angle) * (1.0f - 0.5f * t);
        }
        particle_spell_pen(spell, 0.5f + 0.25f * (f32) strand);
        particle_spell_rope(spell, points, POINTS, 0.05f, 0.12f, 0.8f * fade, PARTICLE_SPRITE_BEAM);
    }
    const f32 size = state->size_start * (1.0f - 0.25f * grip);
    const v3_f32 tip = { wrist.x, wrist.y + 0.35f * size, wrist.z + size * (1.3f - 0.4f * grip) };
    particle_spell_pen(spell, 1.0f);
    particle_spell_glow(spell, particle_skill_between(wrist, tip, 0.5f), 0.9f * size, 0.55f * fade);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_segment(spell, wrist, tip, 0.8f * size, fade, PARTICLE_SPRITE_HAND);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.7f, i, &part); ++i) {
        const f32 place = particle_random(part.hash, 1);
        const v3_f32 position = particle_skill_between(from, wrist, place);
        particle_spell_pen(spell, part.t);
        particle_spell_glow(spell, { position.x + particle_spell_random(part.hash, 2, -0.3f, 0.3f), position.y + particle_spell_random(part.hash, 3, -0.5f, 0.1f) * part.t, position.z }, 0.1f, 0.7f * fade * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, wrist, 1.2f * fade);
}

inline
void particle_skill_eye_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 power = particle_spell_ramp(cast->t, 0.12f, 0.18f) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));

    // Both beams sweep over the ground from one side to the other
    const f32 turn = 0.6f * sinf((cast->t - 0.5f) * 5.0f);
    const v3_f32 target = { sinf(turn) * state->height, 0.05f, cosf(turn) * state->height };
    for (int32 side = -1; side <= 1; side += 2) {
        const v3_f32 eye = { 0.08f * (f32) side, 1.6f / spell->size, 0.2f / spell->size };
        const v3_f32 end = { target.x + 0.12f * (f32) side, target.y, target.z };
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(spell, eye, end, 3.4f * state->size_start, 0.5f * power);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_segment(spell, eye, end, state->size_start, power);
        particle_spell_glow(spell, eye, 0.12f, particle_spell_ramp(cast->t, 0.0f, 0.12f) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f)));
    }
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_glow(spell, target, 0.55f + 0.1f * particle_wave(spell->time, 9.0f, 0.0f), 0.9f * power);

    // Burning trail on the ground
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const f32 t = (cast->age - part.age) / state->life;
        if (t < 0.15f || t > 0.9f) {
            continue;
        }
        const f32 before = 0.6f * sinf((t - 0.5f) * 5.0f);
        const v3_f32 place = {
            sinf(before) * state->height + particle_spell_random(part.hash, 1, -0.2f, 0.2f), 0.15f + 0.6f * part.t,
            cosf(before) * state->height + particle_spell_random(part.hash, 2, -0.2f, 0.2f)
        };
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, place, 0.24f * (1.1f - 0.7f * part.t), 0.9f * particle_spell_bell(part.t, 0.1f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { target.x, 0.5f, target.z }, 1.3f * power);
    particle_spell_light(spell, { 0.0f, 1.6f / spell->size, 0.5f }, 0.6f * power);
}

inline
void particle_skill_metamorphosis(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 change = 0.18f * state->life;
    const f32 age = cast->age - change;
    const f32 fade = particle_skill_fade(cast, 0.9f);
    if (age < 0.0f) {
        // Flames run up around the body before the change
        const f32 grow = cast->age / change;
        for (int32 i = 0; i < 40; ++i) {
            const f32 t = (f32) i / 40.0f;
            if (t > grow) {
                break;
            }
            particle_spell_pen(spell, t);
            particle_spell_flame(spell, particle_spell_at_angle(12.0f * t + 5.0f * cast->age, 0.75f * (1.0f - 0.4f * t), 1.3f * state->height * t + 0.1f), 0.26f, 0.9f);
        }
        particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.5f + grow);
        return;
    }

    // Leathery wings: bones + a membrane between them
    const f32 open = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.45f));
    const f32 flap = 0.12f * particle_wave(spell->time, 0.45f, 0.0f);
    const v3_f32 back = { 0.0f, 0.74f * state->height, -0.18f };
    for (int32 side = -1; side <= 1; side += 2) {
        const f32 s = (f32) side * spell->radius * open;
        const v3_f32 joint = { 0.45f * s, back.y + (0.55f + flap) * spell->radius, back.z - 0.15f };
        particle_spell_pen_lit(spell, 0x281C30);
        particle_spell_segment(spell, back, joint, 0.13f, fade, PARTICLE_SPRITE_ROPE);
        v3_f32 last = {};
        for (int32 i = 0; i < 4; ++i) {
            const f32 t = (f32) i / 3.0f;
            const v3_f32 end = { (1.0f - 0.72f * t) * s, back.y + (0.45f - 0.85f * t + flap) * spell->radius, back.z - 0.25f };
            particle_spell_pen_lit(spell, 0x281C30);
            particle_spell_segment(spell, joint, end, 0.08f, fade, PARTICLE_SPRITE_SPIKE);
            for (int32 k = 1; i > 0 && k <= 5; ++k) {
                const v3_f32 middle = particle_skill_between(last, end, (f32) k / 6.0f);
                particle_spell_pen_lit(spell, 0x4C2C5C);
                particle_spell_segment(spell, joint, particle_skill_between(joint, middle, 0.92f), 0.2f * spell->radius, 0.85f * fade, PARTICLE_SPRITE_SPIKE);
            }
            last = end;
        }

        // Horns + burning eyes
        particle_spell_pen_lit(spell, 0x181420);
        particle_spell_segment(spell, { 0.12f * (f32) side, state->height, 0.05f }, { 0.36f * (f32) side, state->height + 0.42f, 0.12f }, 0.13f, fade, PARTICLE_SPRITE_SPIKE);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_glow(spell, { 0.08f * (f32) side, 0.91f * state->height, 0.24f }, 0.08f, fade);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.7f, i, &part); ++i) {
        const v3_f32 body = particle_spell_body(part.hash, state->height);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, { 1.25f * body.x, body.y + 0.5f * part.t, 1.4f * body.z }, 0.17f * (1.1f - 0.6f * part.t), 0.6f * fade * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_flash(spell, { 0.0f, 1.0f, 0.0f }, 2.0f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.6f * spell->radius, age, 0.6f);
    particle_spell_sparks(spell, { 0.0f, 0.8f, 0.0f }, cast->hash, 40, 5.0f, age, 0.9f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.4f }, 0.9f * fade);
}

inline
void particle_skill_deep_breath(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 t = particle_spell_ramp(cast->t, 0.0f, 0.62f);
    const f32 fade = particle_spell_bell(oms_min(cast->t / 0.68f, 1.0f), 0.08f, 0.1f);
    const f32 z = state->height * t;
    const v3_f32 body = { 0.0f, 2.3f + 0.12f * particle_wave(spell->time, 1.1f, 0.25f), z };

    // Dragon: neck, body + tail are one rope, the wings beat
    if (fade > 0.0f && cast->t < 0.68f) {
        CONSTEXPR int32 POINTS = 12;
        v3_f32 points[POINTS];
        for (int32 i = 0; i < POINTS; ++i) {
            const f32 u = (f32) i / (f32) (POINTS - 1);
            points[i] = { 0.12f * u * u * particle_wave(spell->time, 1.0f, -u), body.y + 0.25f * (1.0f - u) * (1.0f - u), body.z + 1.0f - 2.6f * u };
        }
        particle_spell_pen_lit(spell, 0x7C2C20);
        particle_spell_rope(spell, points, POINTS, 0.42f, 0.06f, fade);
        particle_spell_segment(spell, { 0.0f, points[0].y + 0.05f, points[0].z - 0.1f }, { 0.0f, points[0].y - 0.1f, points[0].z + 0.55f }, 0.4f, fade, PARTICLE_SPRITE_SPIKE);
        const f32 flap = particle_wave(spell->time, 1.1f, 0.0f);
        for (int32 side = -1; side <= 1; side += 2) {
            const f32 s = (f32) side;
            particle_spell_pen_lit(spell, 0xD8C8A0);
            particle_spell_segment(spell, { 0.09f * s, points[0].y + 0.1f, points[0].z }, { 0.2f * s, points[0].y + 0.35f, points[0].z - 0.4f }, 0.09f, fade, PARTICLE_SPRITE_SPIKE);
            const v3_f32 joint = { 0.95f * s, body.y + 0.35f + 0.45f * flap, body.z + 0.35f };
            particle_spell_pen_lit(spell, 0x7C2C20);
            particle_spell_segment(spell, { 0.12f * s, body.y + 0.1f, body.z + 0.2f }, joint, 0.16f, fade, PARTICLE_SPRITE_ROPE);
            for (int32 i = 0; i < 9; ++i) {
                const f32 u = (f32) i / 8.0f;
                particle_spell_pen_lit(spell, i % 4 == 0 ? 0x7C2C20 : 0xB85038);
                particle_spell_segment(spell, joint, { (2.1f - 1.7f * u) * s, body.y + (0.3f + 0.75f * flap) * (1.0f - u), body.z + 0.1f - 1.0f * u }, i % 4 == 0 ? 0.1f : 0.34f, fade, PARTICLE_SPRITE_SPIKE);
            }
        }
        for (int32 i = 0; i < 26; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 phase = 2.6f * cast->age + particle_random(h, 1);
            const f32 u = phase - floorf(phase);
            const v3_f32 mouth = { 0.0f, points[0].y - 0.05f, points[0].z + 0.45f };
            const v3_f32 hit = { particle_spell_random(h, 2, -0.6f, 0.6f), 0.1f, mouth.z + 0.7f };
            particle_spell_pen(spell, u, 1.1f);
            particle_spell_glow(spell, particle_skill_between(mouth, hit, u), 0.1f + 0.35f * u, fade * (1.0f - 0.7f * u));
        }
        particle_spell_light(spell, { 0.0f, 1.0f, z + 1.3f }, 1.3f * fade);
    }

    // The burning ground stays behind it
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 200);
        const f32 place = particle_random(h, 1);
        const f32 age = cast->t - 0.62f * place - 0.05f;
        if (age < 0.0f) {
            continue;
        }
        const f32 phase = 1.4f * cast->age + particle_random(h, 2);
        const f32 u = phase - floorf(phase);
        particle_spell_pen(spell, u);
        particle_spell_flame(
            spell, { particle_spell_random(h, 3, -1.0f, 1.0f) * spell->radius, 0.15f + 0.6f * u, 1.3f + (state->height - 0.3f) * place },
            state->size_start * (1.1f - 0.7f * u), particle_spell_bell(u, 0.15f, 0.5f) * particle_skill_fade(cast, 0.8f)
        );
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.35f * state->height }, 0.9f * particle_spell_ramp(cast->t, 0.25f, 0.35f) * particle_skill_fade(cast, 0.8f));
}

inline
void particle_skill_ice_block(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.82f * state->life;
    const f32 age = cast->age - end;
    if (age < 0.0f) {
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.3f));
        const f32 edge = 0.62f * state->height;
        particle_spell_pen(spell, 0.7f, 0.7f);
        spell->pen_flags = PARTICLE_FLAG_LIT;
        particle_skill_block(spell, { 0.0f, 0.5f * edge * grow, 0.0f }, edge * grow, 0.55f);
        particle_skill_block(spell, { 0.0f, 1.45f * edge * grow, 0.0f }, 0.9f * edge * grow, 0.55f);

        // Spikes at the corners + the bottom
        const int32 count = oms_clamp(particle_spell_amount(spell), 4, 40);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
            const f32 level = i & 1 ? 0.0f : 1.9f * edge * particle_random(h, 1);
            const v3_f32 foot = particle_spell_at_angle(angle, 0.45f * edge, level * grow);
            const v3_f32 tip = particle_spell_at_angle(angle, spell->radius * particle_spell_random(h, 2, 0.6f, 1.0f), (level + particle_spell_random(h, 3, 0.2f, 0.6f)) * grow);
            particle_spell_pen(spell, particle_random(h, 4), 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, foot, tip, state->size_start * grow, 0.9f, PARTICLE_SPRITE_SPIKE);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, 16.0f, 1.2f, i, &part); ++i) {
            const v3_f32 position = particle_spell_at_angle(particle_random(part.hash, 1) * OMS_TWO_PI_F32, 0.7f, 2.0f * edge * particle_random(part.hash, 2) - 0.2f * part.t);
            particle_spell_pen(spell, 0.0f, 1.2f);
            particle_spell_sprite(spell, position, 0.1f, 0.0f, particle_spell_bell(part.t, 0.3f, 0.4f), PARTICLE_SPRITE_STAR);
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, 0.3f, 0.9f);
        particle_spell_ground(spell, {}, 1.3f * spell->radius * grow, 0.0f, 1.0f, 0.8f, PARTICLE_SPRITE_CRACKS);
        particle_spell_light(spell, { 0.0f, 0.9f, 0.0f }, 0.6f);
        return;
    }
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    particle_spell_pieces(spell, 0xB8E0FF, center, cast->hash, 46, 3.6f, 0.11f, age, state->life - end);
    particle_skill_flash(spell, center, 1.5f, age, 0.25f);
    particle_spell_dust(spell, 0xE8F4FF, cast->hash, 16, 1.4f * spell->radius, 0.4f, age / (state->life - end), 0.6f);
    particle_spell_light(spell, center, 1.0f - particle_spell_ramp(age, 0.0f, 0.5f));
}

inline
void particle_skill_keg_smash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.75f / particle_skill_speed(state);
    const f32 t = cast->age / flight;
    const v3_f32 target = { 0.0f, 0.1f, state->height };
    if (t < 1.0f) {
        // The barrel turns around itself: staves, two hoops
        v3_f32 center = particle_skill_between({ 0.0f, 1.25f * particle_skill_chest(spell), 0.3f }, { 0.0f, 0.35f, target.z }, t);
        center.y += 4.0f * 1.3f * t * (1.0f - t);
        const f32 angle = 9.0f * cast->age;
        const v3_f32 axis = { 0.0f, cosf(angle), sinf(angle) };
        const f32 size = state->size_start;
        for (int32 i = 0; i < 9; ++i) {
            const f32 place = (f32) i / 9.0f * OMS_TWO_PI_F32;
            const f32 wide = 0.62f * size;
            const v3_f32 side = { sinf(place) * wide, -sinf(angle) * cosf(place) * wide, cosf(angle) * cosf(place) * wide };
            const v3_f32 middle = { center.x + side.x, center.y + side.y, center.z + side.z };
            particle_spell_pen_lit(spell, i & 1 ? 0x8C5C30 : 0x74481F);
            particle_spell_segment(spell, particle_skill_offset(middle, axis, -0.8f * size), particle_skill_offset(middle, axis, 0.8f * size), 0.5f * size, 1.0f, PARTICLE_SPRITE_ROPE);
        }
        particle_spell_pen(spell, 0.4f, 0.8f);
        spell->pen_flags = 0;
        for (int32 i = 0; i < 6; ++i) {
            const f32 before = oms_max(t - 0.04f * (f32) (i + 1), 0.0f);
            v3_f32 drop = particle_skill_between({ 0.0f, 1.25f * particle_skill_chest(spell), 0.3f }, { 0.0f, 0.35f, target.z }, before);
            drop.y += 4.0f * 1.3f * before * (1.0f - before);
            particle_spell_put(spell, drop, 0.07f, 0.8f, PARTICLE_FLAG_SOLID);
        }
        return;
    }
    const f32 age = cast->age - flight;
    const f32 fade = particle_skill_fade(cast, 0.8f);
    particle_spell_pieces(spell, 0x8C5C30, target, cast->hash, 22, 4.0f, 0.09f, age, 1.4f);
    const int32 count = oms_min(particle_spell_amount(spell), 160);
    for (int32 i = 0; i < count; ++i) {
        // Brew that splashes + lies on the ground
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 way = particle_random_direction(h, 0.3f);
        const f32 v = particle_spell_random(h, 1, 1.5f, 4.2f);
        f32 path;
        const v3_f32 drop = particle_spell_throw(target, { way.x * v, way.y * v, way.z * v }, state->gravity, age, &path);
        particle_spell_pen(spell, particle_random(h, 2), 0.8f);
        spell->pen_flags = 0;
        particle_spell_put(spell, { drop.x, drop.y + 0.03f, drop.z }, 0.06f * particle_spell_random(h, 3, 0.6f, 1.3f), fade * (1.0f - particle_spell_ramp(age, 0.7f, 1.1f)), PARTICLE_FLAG_SOLID);
    }
    particle_spell_pen(spell, 0.8f, 0.7f);
    particle_spell_ground(spell, { 0.0f, 0.0f, target.z }, spell->radius * particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.4f)) + 0.01f, 0.3f, 0.0f, 0.9f * fade, PARTICLE_SPRITE_SWIRL);
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);

    // The brew burns for a while
    for (int32 i = 0; i < 40; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 400);
        const f32 phase = 1.5f * age + particle_random(h, 1);
        const f32 u = phase - floorf(phase);
        const v3_f32 place = particle_spell_in_area(spell, h, 0.12f + 0.5f * u);
        particle_spell_pen(spell, u);
        particle_spell_flame(spell, { place.x, place.y, place.z + target.z }, 0.24f * (1.1f - 0.7f * u), particle_spell_ramp(age, 0.2f, 0.6f) * fade * particle_spell_bell(u, 0.15f, 0.5f));
    }
    particle_spell_light(spell, { 0.0f, 0.5f, target.z }, fade);
}

inline
void particle_skill_holy_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.55f));
    const f32 fade = particle_skill_fade(cast, 0.4f);
    const int32 count = oms_clamp(particle_spell_amount(spell), 8, 80);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 r = spell->radius * way;
        particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 1), 1.2f);
        particle_spell_segment(spell, particle_spell_at_angle(angle, r, 0.0f), particle_spell_at_angle(angle, 1.06f * r, state->height * particle_spell_random(h, 2, 0.5f, 1.0f)), 0.28f, 0.7f * fade, PARTICLE_SPRITE_PILLAR);
        if (i % 3 == 0) {
            particle_spell_pen(spell, 0.1f, 1.2f);
            particle_spell_sprite(spell, particle_spell_at_angle(angle + 0.3f, r * particle_spell_random(h, 3, 0.4f, 0.9f), 0.4f + 1.2f * cast->t + 0.5f * particle_random(h, 4)), 0.16f, 0.0f, fade, PARTICLE_SPRITE_PLUS);
        }
    }
    particle_spell_pen(spell, 0.5f, 1.2f);
    particle_spell_ground(spell, {}, oms_max(spell->radius * way, 0.05f), 0.0f, 0.0f, fade, PARTICLE_SPRITE_RING);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, oms_max(0.8f * spell->radius * way, 0.05f), 0.5f * cast->age, 0.0f, 0.8f * fade, PARTICLE_SPRITE_RUNES);
    particle_skill_flash(spell, { 0.0f, particle_skill_chest(spell), 0.0f }, 2.4f, cast->age, 0.4f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 1.8f * fade);
}

inline
void particle_skill_chaos_bolt(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.55f * state->life;
    const f32 way = oms_min(cast->age / flight, 1.0f);

    // A snake of fel fire winds itself to the target
    if (cast->age < flight + 0.35f) {
        CONSTEXPR int32 PARTS = 22;
        for (int32 i = PARTS - 1; i >= 0; --i) {
            const f32 place = cast->age / flight - 0.022f * (f32) i;
            if (place < 0.0f || place > 1.0f) {
                continue;
            }
            const f32 t = 1.0f - (f32) i / (f32) PARTS;
            const f32 z = 0.4f + (state->height - 0.4f) * place;
            const f32 wind = oms_min(4.0f * place * (1.0f - place), 1.0f);
            const v3_f32 position = { 0.38f * wind * sinf(2.6f * z), particle_skill_chest(spell) + 0.25f * wind * cosf(3.4f * z), z };
            particle_spell_pen(spell, 1.0f - 0.7f * t);
            particle_spell_glow(spell, position, state->size_start * (0.4f + 1.1f * t), 0.8f * t);
            particle_spell_pen(spell, 0.0f, 1.3f);
            particle_spell_glow(spell, position, 0.55f * state->size_start * t, t);
        }
    }
    if (way < 1.0f) {
        const f32 z = 0.4f + (state->height - 0.4f) * way;
        particle_spell_pen(spell, 0.2f, 1.3f);
        particle_spell_sprite(spell, { 0.38f * oms_min(4.0f * way * (1.0f - way), 1.0f) * sinf(2.6f * z), particle_skill_chest(spell) + 0.1f, z }, 0.34f, 0.0f, 1.0f, PARTICLE_SPRITE_SKULL);
        particle_spell_light(spell, { 0.0f, particle_skill_chest(spell), z }, 1.2f);
    }
    const f32 age = cast->age - flight;
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    particle_spell_blast(spell, target, cast->hash, 40, 0.4f, spell->radius, age, state->life - flight);
    particle_skill_flash(spell, target, 1.6f, age, 0.3f);
    particle_spell_sparks(spell, target, cast->hash, oms_min(particle_spell_amount(spell), 100), 4.5f, age, 0.9f);
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);
    if (age >= 0.0f) {
        particle_spell_light(spell, target, 1.8f * (1.0f - particle_spell_ramp(age, 0.0f, 0.6f)));
    }
}

inline
void particle_skill_seed(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.6f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, particle_skill_chest(spell), 0.0f };
    if (age < 0.0f) {
        // A dark seed grows in the chest, veins creep over the body
        const f32 grow = cast->age / end;
        particle_spell_pen(spell, 0.9f);
        particle_spell_glow(spell, center, (0.35f + 0.55f * grow) * (1.0f + 0.08f * particle_wave(spell->time, 1.5f + 3.0f * grow, 0.0f)), 0.8f);
        particle_spell_pen_lit(spell, 0x140818, 0.6f);
        particle_spell_put(spell, { 0.0f, center.y, 0.24f }, 0.1f + 0.24f * grow, 1.0f, PARTICLE_FLAG_SOLID);
        particle_spell_put(spell, { 0.0f, center.y, -0.24f }, 0.1f + 0.24f * grow, 1.0f, PARTICLE_FLAG_SOLID);
        for (int32 i = 0; i < 8; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 to = particle_spell_body(h, state->height);
            particle_spell_bolt(spell, center, { 1.3f * to.x, to.y, 1.6f * to.z }, h, 0.012f, 0.7f * grow);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, 40.0f, 0.8f, i, &part); ++i) {
            const v3_f32 way = particle_random_direction(part.hash, -1.0f);
            particle_spell_pen(spell, 1.0f - part.t, 1.1f);
            particle_spell_glow(spell, particle_skill_offset(center, way, 1.0f * (1.0f - part.t)), 0.07f, particle_spell_bell(part.t, 0.2f, 0.1f));
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_light(spell, center, 0.4f + 0.7f * grow);
        return;
    }

    // Smaller seeds fly to the neighbors
    const f32 fade = 1.0f - particle_spell_ramp(age, 0.45f, state->life - end);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    const f32 t = particle_spell_ramp(age, 0.0f, 0.5f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 to = particle_spell_at_angle((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.2f);
        for (int32 k = 0; k < 7; ++k) {
            const f32 u = t - 0.05f * (f32) k;
            if (u < 0.0f || t >= 1.0f) {
                break;
            }
            v3_f32 position = particle_skill_between(center, to, u);
            position.y += 2.2f * u * (1.0f - u);
            particle_spell_pen(spell, (f32) k / 6.0f, 1.2f);
            particle_spell_glow(spell, position, state->size_start * (1.0f - 0.12f * (f32) k), 1.0f - 0.13f * (f32) k);
        }
        particle_skill_ring(spell, { to.x, 0.0f, to.z }, 0.7f, age - 0.5f, 0.4f);
        particle_spell_sparks(spell, to, h, 7, 2.6f, age - 0.5f, 0.6f);
    }
    particle_spell_blast(spell, center, cast->hash, 30, 0.35f, 0.9f, age, state->life - end);
    particle_skill_flash(spell, center, 1.8f, age, 0.3f);
    particle_spell_light(spell, center, 1.5f * fade);
}

inline
void particle_skill_ring_of_frost(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.86f);
    const int32 count = oms_clamp(particle_spell_amount(spell), 6, 90);
    for (int32 i = 0; i < count; ++i) {
        // The spikes grow one after the other along the ring
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = (f32) i / (f32) count;
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.8f * place, 0.8f * place + 0.25f));
        const f32 angle = place * OMS_TWO_PI_F32;
        const f32 r = spell->radius * particle_spell_random(h, 1, 0.92f, 1.04f);
        const f32 length = state->height * particle_spell_random(h, 2, 0.45f, 1.0f) * grow;
        particle_spell_pen(spell, particle_random(h, 3), 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, particle_spell_at_angle(angle, r, 0.0f), particle_spell_at_angle(angle + particle_spell_random(h, 4, -0.08f, 0.08f), r * particle_spell_random(h, 5, 0.9f, 1.15f), length), state->size_start * particle_spell_random(h, 6, 0.7f, 1.2f), grow > 0.0f ? fade : 0.0f, PARTICLE_SPRITE_SPIKE);
    }
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(spell, {}, 1.12f * spell->radius, 0.0f, 0.0f, fade * particle_spell_ramp(cast->age, 0.0f, 0.2f), PARTICLE_SPRITE_RING);
    particle_spell_pen(spell, 0.2f, 0.9f);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.85f * spell->radius, 0.2f * cast->age, 0.0f, 0.55f * fade * particle_spell_ramp(cast->age, 0.6f, 1.0f), PARTICLE_SPRITE_RUNES);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 36.0f, 1.5f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 0.4f * part.t;
        particle_spell_pen(spell, 0.4f, 0.8f);
        particle_spell_glow(spell, particle_spell_at_angle(angle, spell->radius, 0.2f + 0.6f * part.t), 0.16f + 0.2f * part.t, 0.4f * fade * particle_spell_bell(part.t, 0.2f, 0.6f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.9f * fade);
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
        const v3_f32 grip = particle_spell_at_angle(angle, 0.12f * spell->radius, level);
        const v3_f32 tip = particle_spell_at_angle(angle, spell->radius, level);
        particle_spell_pen_lit(spell, 0xC8D0DC);
        particle_spell_segment(spell, grip, tip, state->size_start, fade, PARTICLE_SPRITE_SWORD);
        for (int32 k = 1; k < 7; ++k) {
            const f32 a = angle - 0.09f * (f32) k;
            particle_spell_pen(spell, (f32) k / 6.0f);
            particle_spell_segment(spell, particle_spell_at_angle(a, 0.92f * spell->radius, level), particle_spell_at_angle(a + 0.1f, 0.92f * spell->radius, level), 0.1f, fade * (0.8f - 0.12f * (f32) k), PARTICLE_SPRITE_BEAM);
        }
    }
    particle_spell_pen(spell, 0.7f, 0.8f);
    particle_spell_circle(spell, level, spell->radius, 1.4f * cast->age, 0.0f, 0.6f * fade, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_glow(spell, center, 0.25f, fade);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 50.0f, 0.5f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32;
        const v3_f32 from = particle_spell_at_angle(angle, spell->radius, 0.0f);
        const v3_f32 way = particle_spell_at_angle(angle + 1.1f, 1.0f, 0.0f);
        const f32 r = 2.6f * part.age;
        const f32 y = oms_max(level + 0.8f * part.age - 5.0f * part.age * part.age, 0.02f);
        particle_spell_pen(spell, part.t, 1.4f);
        particle_spell_segment(spell, { from.x + way.x * r, y, from.z + way.z * r }, { from.x + way.x * (r + 0.16f), y, from.z + way.z * (r + 0.16f) }, 0.03f, fade * (1.0f - part.t));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(spell, 0xA09880, cast->hash, 14, 1.2f * spell->radius, 0.3f, cast->age - floorf(cast->age), 0.4f * fade);
    particle_spell_light(spell, center, 0.7f * fade);
}

inline
void particle_skill_solar_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.15f)) * (1.0f - particle_spell_ramp(cast->t, 0.85f, 1.0f));
    const v3_f32 sun = { 0.0f, state->height, 0.0f };

    // Rays of the sun, the shafts turn slowly around the middle
    for (int32 i = 0; i < 12; ++i) {
        const f32 angle = (f32) i / 12.0f * OMS_TWO_PI_F32 + 0.25f * cast->age;
        const f32 length = i & 1 ? 0.85f : 1.2f;
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_segment(spell, { 0.35f * sinf(angle), sun.y + 0.35f * cosf(angle), 0.0f }, { length * sinf(angle), sun.y + length * cosf(angle), 0.0f }, 0.16f, open, PARTICLE_SPRITE_SPIKE);
    }
    particle_spell_pen(spell, 0.6f);
    particle_spell_glow(spell, sun, 0.95f * open, 0.8f * open);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, sun, 0.55f * open, open);
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 40);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32 + 0.35f * cast->age;
        const v3_f32 foot = particle_spell_at_angle(angle, spell->radius * (i % 3 == 0 ? 0.35f : 0.9f), 0.0f);
        particle_spell_pen(spell, 0.3f + 0.6f * particle_random(h, 1));
        particle_spell_segment(spell, foot, { 0.12f * foot.x, sun.y, 0.12f * foot.z }, state->size_start, open * (0.3f + 0.15f * particle_wave(spell->time, 0.6f, particle_random(h, 2))), PARTICLE_SPRITE_STRIP);
    }
    particle_spell_pen(spell, 0.5f, 1.1f);
    particle_spell_ground(spell, {}, spell->radius * oms_max(open, 0.01f), 0.0f, 0.0f, open, PARTICLE_SPRITE_RING);
    particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, 0.9f * spell->radius * oms_max(open, 0.01f), 0.3f * cast->age, 0.0f, 0.7f * open, PARTICLE_SPRITE_RUNES);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 34.0f, 1.3f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(spell, particle_spell_in_area(spell, part.hash, 0.1f + 1.8f * part.t), 0.1f, 0.0f, open * particle_spell_bell(part.t, 0.2f, 0.4f), PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, 1.6f * open);
    particle_spell_light(spell, { 0.0f, sun.y - 0.5f, 0.0f }, 0.8f * open);
}

/**
 * Creates the particles + lights of a skill
 *
 * @param ParticleSpell* spell Spell (PARTICLE_SKILL)
 *
 * @return void
 */
inline
void particle_spell_skill(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart part;
    if (!particle_spell_cast(spell, &part)) {
        return;
    }

    const ParticleSpellPart* const cast = &part;
    switch (spell->state->variant) {
        case PARTICLE_SKILL_ENTANGLE: particle_skill_entangle(spell, cast); break;
        case PARTICLE_SKILL_ENSNARE: particle_skill_ensnare(spell, cast); break;
        case PARTICLE_SKILL_WEB: particle_skill_web(spell, cast); break;
        case PARTICLE_SKILL_TENTACLES: particle_skill_tentacles(spell, cast); break;
        case PARTICLE_SKILL_THORN_LASH: particle_skill_lash(spell, cast); break;
        case PARTICLE_SKILL_CHAINS: particle_skill_chains(spell, cast); break;
        case PARTICLE_SKILL_GRAPPLE: particle_skill_grapple(spell, cast); break;
        case PARTICLE_SKILL_HANDS: particle_skill_hands(spell, cast); break;
        case PARTICLE_SKILL_TRAP: particle_skill_trap(spell, cast); break;
        case PARTICLE_SKILL_BONE_PRISON: particle_skill_bone_prison(spell, cast); break;
        case PARTICLE_SKILL_EARTHQUAKE: particle_skill_earthquake(spell, cast); break;
        case PARTICLE_SKILL_FISSURE: particle_skill_fissure(spell, cast); break;
        case PARTICLE_SKILL_GROUND_SLAM: particle_skill_ground_slam(spell, cast); break;
        case PARTICLE_SKILL_BOULDER: particle_skill_boulder(spell, cast); break;
        case PARTICLE_SKILL_STONE_WALL: particle_skill_stone_wall(spell, cast); break;
        case PARTICLE_SKILL_VOLCANO: particle_skill_volcano(spell, cast); break;
        case PARTICLE_SKILL_QUAGMIRE: particle_skill_quagmire(spell, cast); break;
        case PARTICLE_SKILL_FROST_NOVA: particle_skill_frost_nova(spell, cast); break;
        case PARTICLE_SKILL_ICE_WALL: particle_skill_ice_wall(spell, cast); break;
        case PARTICLE_SKILL_BLIZZARD: particle_skill_blizzard(spell, cast); break;
        case PARTICLE_SKILL_FROZEN_ORB: particle_skill_frozen_orb(spell, cast); break;
        case PARTICLE_SKILL_FROST_BREATH: particle_skill_breath(spell, cast, false); break;
        case PARTICLE_SKILL_TIDAL_WAVE: particle_skill_tidal_wave(spell, cast); break;
        case PARTICLE_SKILL_GEYSER: particle_skill_geyser(spell, cast); break;
        case PARTICLE_SKILL_WHIRLPOOL: particle_skill_whirlpool(spell, cast); break;
        case PARTICLE_SKILL_WATER_PRISON: particle_skill_water_prison(spell, cast); break;
        case PARTICLE_SKILL_FLAME_BREATH: particle_skill_breath(spell, cast, true); break;
        case PARTICLE_SKILL_FIRE_WALL: particle_skill_fire_wall(spell, cast); break;
        case PARTICLE_SKILL_FIRE_NOVA: particle_skill_fire_nova(spell, cast); break;
        case PARTICLE_SKILL_FLAME_PILLAR: particle_skill_flame_pillar(spell, cast); break;
        case PARTICLE_SKILL_PHOENIX: particle_skill_phoenix(spell, cast); break;
        case PARTICLE_SKILL_FIRE_TRAP: particle_skill_fire_trap(spell, cast); break;
        case PARTICLE_SKILL_CHAIN_LIGHTNING: particle_skill_chain_lightning(spell, cast); break;
        case PARTICLE_SKILL_THUNDERSTORM: particle_skill_thunderstorm(spell, cast); break;
        case PARTICLE_SKILL_STATIC_FIELD: particle_skill_static_field(spell, cast); break;
        case PARTICLE_SKILL_BALL_LIGHTNING: particle_skill_ball_lightning(spell, cast); break;
        case PARTICLE_SKILL_LIGHTNING_STRIKE: particle_skill_lightning_strike(spell, cast); break;
        case PARTICLE_SKILL_CONSECRATION: particle_skill_consecration(spell, cast); break;
        case PARTICLE_SKILL_HEALING_CIRCLE: particle_skill_healing_circle(spell, cast); break;
        case PARTICLE_SKILL_HAMMER: particle_skill_hammer(spell, cast); break;
        case PARTICLE_SKILL_SWORDS: particle_skill_swords(spell, cast); break;
        case PARTICLE_SKILL_ANGEL_WINGS: particle_skill_angel_wings(spell, cast); break;
        case PARTICLE_SKILL_RESURRECTION: particle_skill_resurrection(spell, cast); break;
        case PARTICLE_SKILL_SANCTUARY: particle_skill_sanctuary(spell, cast); break;
        case PARTICLE_SKILL_SOUL_REAP: particle_skill_soul_reap(spell, cast); break;
        case PARTICLE_SKILL_CORPSE_EXPLOSION: particle_skill_corpse_explosion(spell, cast); break;
        case PARTICLE_SKILL_PLAGUE: particle_skill_plague(spell, cast); break;
        case PARTICLE_SKILL_EVIL_EYE: particle_skill_evil_eye(spell, cast); break;
        case PARTICLE_SKILL_DEATH_MARK: particle_skill_death_mark(spell, cast); break;
        case PARTICLE_SKILL_VOID_RIFT: particle_skill_void_rift(spell, cast); break;
        case PARTICLE_SKILL_SMOKE_BOMB: particle_skill_smoke_bomb(spell, cast); break;
        case PARTICLE_SKILL_TIME_STOP: particle_skill_time_stop(spell, cast); break;
        case PARTICLE_SKILL_MISSILES: particle_skill_missiles(spell, cast); break;
        case PARTICLE_SKILL_LEVITATE: particle_skill_levitate(spell, cast); break;
        case PARTICLE_SKILL_POLYMORPH: particle_skill_polymorph(spell, cast); break;
        case PARTICLE_SKILL_BLADE_STORM: particle_skill_blade_storm(spell, cast); break;
        case PARTICLE_SKILL_CLAWS: particle_skill_claws(spell, cast); break;
        case PARTICLE_SKILL_FLURRY: particle_skill_flurry(spell, cast); break;
        case PARTICLE_SKILL_DASH: particle_skill_dash(spell, cast); break;
        case PARTICLE_SKILL_WAR_CRY: particle_skill_war_cry(spell, cast); break;
        case PARTICLE_SKILL_KNIVES: particle_skill_knives(spell, cast); break;
        case PARTICLE_SKILL_BOOMERANG: particle_skill_boomerang(spell, cast); break;
        case PARTICLE_SKILL_GUST: particle_skill_gust(spell, cast); break;
        case PARTICLE_SKILL_TOTEM: particle_skill_totem(spell, cast); break;
        case PARTICLE_SKILL_INSECTS: particle_skill_insects(spell, cast); break;
        case PARTICLE_SKILL_BLOOM: particle_skill_bloom(spell, cast); break;
        case PARTICLE_SKILL_BRAND: particle_skill_brand(spell, cast); break;
        case PARTICLE_SKILL_STORM_ORB: particle_skill_storm_orb(spell, cast); break;
        case PARTICLE_SKILL_BALLISTA: particle_skill_ballista(spell, cast); break;
        case PARTICLE_SKILL_FLAMEBLAST: particle_skill_flameblast(spell, cast); break;
        case PARTICLE_SKILL_MINES: particle_skill_mines(spell, cast); break;
        case PARTICLE_SKILL_RAISE_DEAD: particle_skill_raise_dead(spell, cast); break;
        case PARTICLE_SKILL_GOLEM: particle_skill_golem(spell, cast); break;
        case PARTICLE_SKILL_ANIMATE_WEAPON: particle_skill_animate_weapon(spell, cast); break;
        case PARTICLE_SKILL_BANNER: particle_skill_banner(spell, cast); break;
        case PARTICLE_SKILL_MOLTEN_SHELL: particle_skill_molten_shell(spell, cast); break;
        case PARTICLE_SKILL_SIGIL: particle_skill_sigil(spell, cast); break;
        case PARTICLE_SKILL_FROST_BOMB: particle_skill_frost_bomb(spell, cast); break;
        case PARTICLE_SKILL_EXPLOSIVE_ARROW: particle_skill_explosive_arrow(spell, cast); break;
        case PARTICLE_SKILL_ROLLING_MAGMA: particle_skill_rolling_magma(spell, cast); break;
        case PARTICLE_SKILL_PORTAL: particle_skill_portal(spell, cast); break;
        case PARTICLE_SKILL_MIRROR_IMAGE: particle_skill_mirror_image(spell, cast); break;
        case PARTICLE_SKILL_TOXIC_PODS: particle_skill_toxic_pods(spell, cast); break;
        case PARTICLE_SKILL_MOONFIRE: particle_skill_moonfire(spell, cast); break;
        case PARTICLE_SKILL_DEATH_GRIP: particle_skill_death_grip(spell, cast); break;
        case PARTICLE_SKILL_EYE_BEAM: particle_skill_eye_beam(spell, cast); break;
        case PARTICLE_SKILL_METAMORPHOSIS: particle_skill_metamorphosis(spell, cast); break;
        case PARTICLE_SKILL_DEEP_BREATH: particle_skill_deep_breath(spell, cast); break;
        case PARTICLE_SKILL_ICE_BLOCK: particle_skill_ice_block(spell, cast); break;
        case PARTICLE_SKILL_KEG_SMASH: particle_skill_keg_smash(spell, cast); break;
        case PARTICLE_SKILL_HOLY_NOVA: particle_skill_holy_nova(spell, cast); break;
        case PARTICLE_SKILL_CHAOS_BOLT: particle_skill_chaos_bolt(spell, cast); break;
        case PARTICLE_SKILL_SEED: particle_skill_seed(spell, cast); break;
        case PARTICLE_SKILL_RING_OF_FROST: particle_skill_ring_of_frost(spell, cast); break;
        case PARTICLE_SKILL_RAVAGER: particle_skill_ravager(spell, cast); break;
        case PARTICLE_SKILL_SOLAR_BEAM: particle_skill_solar_beam(spell, cast); break;
        default: break;
    }
}

#endif
