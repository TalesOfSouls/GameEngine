/**
 * Parts that are used by several skills
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_DRAW_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_DRAW_H

#include "../../stdlib/Stdlib.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"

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
    return spell->size == 1.0f
        ? PARTICLE_SKILL_CHEST
        : oms_max(PARTICLE_SKILL_CHEST / spell->size, PARTICLE_SKILL_ORB_RADIUS);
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
    particle_spell_put(
        spell,
        position,
        edge / 1.12f,
        alpha,
        particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE)
    );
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
    Particle* const leaf = particle_spell_put(
        spell,
        position,
        size,
        alpha,
        PARTICLE_FLAG_LEAF | (uint32) PARTICLE_FLAG_LEAF_SHAPE * shape
    );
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
    particle_spell_sprite(
        spell,
        position,
        size * (0.6f + 0.4f * particle_spell_ease(t)),
        0.4f * t,
        1.0f - t,
        PARTICLE_SPRITE_STAR
    );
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
    particle_spell_ground(
        spell,
        position,
        0.1f + size * particle_spell_ease(t),
        0.0f,
        0.0f,
        1.0f - t,
        PARTICLE_SPRITE_RING
    );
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
        particle_spell_put(
            spell,
            position,
            size * particle_spell_random(h, 1, 0.7f, 1.2f),
            alpha * particle_spell_random(h, 2, 0.6f, 1.0f)
        );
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
void particle_skill_wings(
    ParticleSpell* const spell,
    v3_f32 center,
    f32 length,
    f32 open,
    f32 lift,
    f32 alpha
) NO_EXCEPT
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
            position = {
                particle_spell_random(part.hash, 3, -0.5f, 0.5f) * width,
                0.0f,
                particle_spell_random(part.hash, 4, -0.15f, 0.15f)
            };
        }
        position.y = 0.4f * size + height * part.t * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(
            spell,
            position,
            size * (1.1f - 0.7f * part.t),
            alpha * particle_spell_bell(part.t, 0.15f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
}

#endif
