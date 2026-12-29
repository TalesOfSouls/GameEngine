/**
 * Projectiles of the shapes + the eruption at the place they hit
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_PROJECTILE_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_PROJECTILE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../../utils/RandomUtils.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellAttack.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellProjectile.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"
#include "ParticleShapePart.h"
#include "ParticleShapeUtils.h"
#include "ParticleShapeWay.h"
#include "ParticleShapeWayUtils.h"

// Projectile of an element, -1 = the element has its own one
inline
int32 particle_shape_projectile(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_FIRE: return PARTICLE_PROJECTILE_FIREBALL;
        case PARTICLE_ELEMENT_ICE: return PARTICLE_PROJECTILE_ICE;
        case PARTICLE_ELEMENT_LIGHTNING: return PARTICLE_PROJECTILE_LIGHTNING;
        case PARTICLE_ELEMENT_HOLY: return PARTICLE_PROJECTILE_HOLY;
        case PARTICLE_ELEMENT_SHADOW: return PARTICLE_PROJECTILE_SHADOW;
        case PARTICLE_ELEMENT_POISON: return PARTICLE_PROJECTILE_POISON;
        case PARTICLE_ELEMENT_WATER: return PARTICLE_PROJECTILE_WATER;
        case PARTICLE_ELEMENT_BLOOD: return PARTICLE_PROJECTILE_BLOOD;
        case PARTICLE_ELEMENT_ARCANE: return PARTICLE_PROJECTILE_ARCANE;
        case PARTICLE_ELEMENT_WIND: return PARTICLE_PROJECTILE_WIND;
        case PARTICLE_ELEMENT_EARTH: return PARTICLE_PROJECTILE_ROCK;
        case PARTICLE_ELEMENT_BONE: return PARTICLE_PROJECTILE_BONE;
        case PARTICLE_ELEMENT_ARROWS: return PARTICLE_PROJECTILE_ARROW;
        default: return -1;
    }
}

// Spikes of an element that come out of the ground, -1 = it has none
inline
int32 particle_shape_spikes(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_ICE: return PARTICLE_SPIKES_ICE;
        case PARTICLE_ELEMENT_NATURE: return PARTICLE_SPIKES_THORNS;
        case PARTICLE_ELEMENT_ARCANE: return PARTICLE_SPIKES_CRYSTAL;
        case PARTICLE_ELEMENT_EARTH: return PARTICLE_SPIKES_ROCK;
        case PARTICLE_ELEMENT_BONE: return PARTICLE_SPIKES_BONES;
        default: return -1;
    }
}

/**
 * Time a projectile needs between two points
 *
 * @param const ParticleSpell*  spell   Spell of the shape
 * @param v3_f32                from    [world units]
 * @param v3_f32                to      [world units]
 *
 * @return f32 [s]
 */
inline
f32 particle_shape_flight_time(const ParticleSpell* const spell, v3_f32 from, v3_f32 to) NO_EXCEPT
{
    const v3_f32 way = to - from;

    return particle_shape_way_time(
        vec3_length(way), PARTICLE_SHAPE_SPEED, particle_skill_speed(spell->state)
    );
}

// Alpha of the round core of a large orb, 0 = the projectile has its own one or consists of loose pieces
inline
f32 particle_shape_orb_core(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_FIRE:
        case PARTICLE_ELEMENT_HOLY: return 1.0f;
        case PARTICLE_ELEMENT_WATER:
        case PARTICLE_ELEMENT_POISON:
        case PARTICLE_ELEMENT_BLOOD: return 0.85f;
        case PARTICLE_ELEMENT_ICE: return 0.7f;
        case PARTICLE_ELEMENT_ARCANE:
        case PARTICLE_ELEMENT_LIGHTNING: return 0.5f;
        default: return 0.0f;
    }
}

/**
 * Surface of a large orb: pieces of the element boil out of it, the glowing ones also have rays (e.g. a sun)
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            center  Relative to the figure [world units]
 * @param f32               radius  [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               amount  Factor of the number of pieces
 *
 * @return void
 */
inline
void particle_shape_orb(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 center,
    f32 radius,
    uint32 hash,
    f32 age,
    f32 amount
) NO_EXCEPT
{
    const bool is_solid = particle_element_is_matter(element);
    const int32 count = (int32) ((f32) PARTICLE_SHAPE_ORB_PIECES * oms_min(amount * spell->detail, 1.0f));
    f32 sin_a;
    f32 cos_a;
    SINCOSF(0.7f * age, sin_a, cos_a);

    // Round core, the pieces in front of it are the pattern of its surface
    const f32 core = particle_shape_orb_core(element);
    if (core > 0.0f) {
        particle_spell_pen(
            spell,
            element == PARTICLE_ELEMENT_FIRE || element == PARTICLE_ELEMENT_HOLY ? 0.2f : 0.7f,
            1.1f
        );
        particle_spell_put(spell, center, 0.95f * radius, core, PARTICLE_FLAG_SOLID);
    }

    // Corona with soft rays
    if (!is_solid && (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW)) {
        particle_spell_pen(spell, 1.0f, 0.8f);
        particle_spell_glow(spell, center, 1.9f * radius, 0.45f);
        const bool has_rays = element == PARTICLE_ELEMENT_FIRE
            || element == PARTICLE_ELEMENT_HOLY
            || element == PARTICLE_ELEMENT_ARCANE;
        const int32 rays = has_rays
            ? (int32) ((f32) PARTICLE_SHAPE_ORB_RAYS * oms_min(amount * spell->detail, 1.0f))
            : 0;
        for (int32 i = 0; i < rays; ++i) {
            const uint32 h = particle_spell_hash(hash, i + 1100);
            const v3_f32 side = particle_random_direction(h, -1.0f);
            const v3_f32 way = { side.x * cos_a + side.z * sin_a, side.y, side.z * cos_a - side.x * sin_a };
            const f32 length = 1.35f + 0.35f * particle_wave(spell->time, 0.5f, particle_random(h, 5));
            particle_spell_pen(spell, 0.6f, 1.1f);
            particle_spell_segment(
                spell, vec3_fma(center, way, 0.7f * radius), vec3_fma(center, way, 1.2f * length * radius),
                0.16f * radius, 0.35f, PARTICLE_SPRITE_STRIP
            );
        }
    }

    for (int32 i = 0; i < count; ++i) {
        // Evenly distributed, the whole surface turns
        const uint32 h = particle_spell_hash(hash, i + 1000);
        const f32 y = 1.0f - 2.0f * ((f32) i + 0.5f) / (f32) count;
        const v3_f32 side = vec3_cylindrical((f32) i * 2.39996f, sqrtf(1.0f - y * y), y);
        const v3_f32 way = { side.x * cos_a + side.z * sin_a, side.y, side.z * cos_a - side.x * sin_a };
        if (is_solid) {
            particle_shape_piece(
                spell,
                element,
                vec3_fma(center, way, 0.72f * radius),
                way,
                0.42f * radius * particle_spell_random(h, 1, 0.8f, 1.2f),
                h,
                0.1f * age,
                1.0f
            );
            continue;
        }

        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 2, 0.5f, 0.9f) + (f64) particle_random(h, 3);
        const f32 t = (f32) (rounds - floor(rounds));
        if (i % 3 == 0) {
            // Darker spot on the surface
            particle_spell_pen(spell, 1.0f, 0.7f);
            particle_spell_glow(
                spell,
                vec3_fma(center, way, 0.96f * radius),
                0.42f * radius,
                0.55f * particle_spell_bell(t, 0.3f, 0.4f)
            );
            continue;
        }
        particle_shape_piece(
            spell,
            element,
            vec3_fma(center, way, (0.8f + 0.4f * t) * radius),
            way,
            0.32f * radius * (1.0f - 0.6f * t) * particle_spell_random(h, 1, 0.7f, 1.2f),
            h,
            0.3f * age,
            particle_spell_bell(t, 0.2f, 0.5f)
        );
    }
}

/**
 * Projectile of an element on its way
 *
 * @param ParticleSpell*            spell   Spell
 * @param int32                     element ParticleElement
 * @param const ParticleShapeWay*   way     Way, relative to the figure
 * @param f32                       size    Radius with the factor of the settings [world units]
 * @param uint32                    hash    Seed
 * @param f32                       age     Time since the launch [s]
 * @param f32                       amount  Factor of the loose particles behind it
 *
 * @return void
 */
inline
void particle_shape_projectile_fly(
    ParticleSpell* const spell,
    int32 element,
    const ParticleShapeWay* const way,
    f32 size,
    uint32 hash,
    f32 age,
    f32 amount
) NO_EXCEPT
{
    const f32 flight = particle_way_time(way);
    if (age < 0.0f || age >= flight) {
        return;
    }

    if (spell->size >= PARTICLE_SHAPE_ORB_SIZE) {
        size *= 0.25f + 0.75f * anim_ease_out_quad(particle_spell_ramp(
            age,
            0.0f,
            oms_min(PARTICLE_SHAPE_ORB_GROW, 0.5f * flight)
        ));
        if (element != PARTICLE_ELEMENT_ARROWS && element != PARTICLE_ELEMENT_BLADES) {
            particle_shape_orb(spell, element, particle_way_at(way, age), size, hash, age, amount);
        }
    }

    // A curved way consists of several short pieces
    f32 length = 0.0f;
    for (int32 i = 0; i < way->legs; ++i) {
        length += vec3_distance(way->points[i], way->points[i + 1]);
    }
    length = oms_max(length, 0.1f);
    const int32 variant = particle_shape_projectile(element);
    if (variant < 0) {
        const v3_f32 head = particle_way_at(way, age);
        const v3_f32 direction = vec3_direction(particle_way_at(way, age - 0.02f), particle_way_at(way, age + 0.02f));
        const f32 tail = oms_min(1.8f / length * flight, age);
        const int32 pieces = way->is_curved ? 5 : 1;
        particle_spell_pen(spell, 0.6f);
        v3_f32 previous = head;
        for (int32 i = 1; i <= pieces; ++i) {
            const v3_f32 point = particle_way_at(way, age - tail * (f32) i / (f32) pieces);
            particle_spell_segment(
                spell,
                previous,
                point,
                1.6f * size * (1.0f - 0.15f * (f32) (i - 1)),
                0.6f * (1.0f - 0.18f * (f32) (i - 1)),
                way->is_curved ? PARTICLE_SPRITE_STRIP : PARTICLE_SPRITE_PILLAR
            );
            previous = point;
        }
        particle_shape_piece(spell, element, head, direction, 1.2f * size, hash, 2.0f * age, 1.0f);
        particle_spell_light(spell, head, 0.6f);

        return;
    }

    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_PROJECTILE, variant, hash);

    // The whole projectile is scaled, a slow one or one with a long way leaves as many particles behind it as a fast one
    const f32 scale = spell->size;
    state->rate *= amount * spell->detail * oms_clamp(
        way->is_curved ? flight : particle_skill_delay(spell->state),
        1.0f,
        5.0f
    );
    state->size_start = size / scale;
    state->size_end = 0.3f * state->size_start;
    state->life = flight;
    state->height = length / scale;
    state->gravity /= oms_max(scale, 1.0f);

    ParticleSpellPart cast;
    cast.age = age;
    cast.t = age / state->life;
    cast.hash = hash;
    if (way->is_curved) {
        particle_shape_part_start(spell, &part, {}, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age);
        part.spell.way = way;
    } else {
        // Its way is above the emitter + the arrow drops a bit
        const v3_f32 from = way->points[0];
        const v3_f32 line = way->points[1] - from;
        quaternion rotation = quat_from_direction(line);
        const f32 drop = variant == PARTICLE_PROJECTILE_ARROW ? 0.5f * scale : 0.0f;
        const v3_f32 up = quat_rotate_vec3(rotation, { 0.0f, 1.0f, 0.0f });
        rotation = quat_from_direction({ line.x + drop * up.x, line.y + drop * up.y, line.z + drop * up.z });
        particle_shape_part_start(
            spell,
            &part,
            vec3_fma(from, up, -PARTICLE_SKILL_CHEST * scale),
            rotation,
            scale,
            age
        );
    }
    part.spell.size = scale;
    particle_spell_projectile_flight(&part.spell, &cast, flight);
    particle_shape_element_end(spell, &part.spell);
}

/**
 * Impact of a projectile of an element
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            to          Relative to the figure [world units]
 * @param v3_f32            direction   Direction of the projectile, length = 1
 * @param f32               size        Radius with the factor of the settings [world units]
 * @param uint32            hash        Seed
 * @param f32               age         Time since the impact [s]
 * @param f32               left        Duration [s]
 * @param f32               ground      Height of the ground at the target, relative to the figure [world units]
 *
 * @return void
 */
inline
void particle_shape_projectile_hit(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 to,
    v3_f32 direction,
    f32 size,
    uint32 hash,
    f32 age,
    f32 left,
    f32 ground
) NO_EXCEPT
{
    if (age < 0.0f || age >= left) {
        return;
    }

    const int32 variant = particle_shape_projectile(element);
    if (variant < 0) {
        // It sticks in the target
        particle_shape_piece(
            spell,
            element,
            vec3_fma(to, direction, -1.6f * size),
            direction,
            1.2f * size,
            hash,
            0.0f,
            1.0f - particle_spell_ramp(age / left, 0.6f, 1.0f)
        );
        particle_spell_sparks(spell, to, hash, 14, 3.0f, age, 0.5f);
        particle_skill_flash(spell, to, 3.0f * size, age, 0.18f);
        particle_spell_light(spell, to, 1.0f - particle_spell_ramp(age, 0.0f, 0.3f));

        return;
    }

    // The pieces fall to the ground
    const f32 scale = spell->size;
    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_PROJECTILE, variant, hash);
    state->size_start = size / scale;
    state->size_end = 0.3f * state->size_start;
    state->gravity /= oms_max(scale, 1.0f);
    particle_shape_part_start(spell, &part, { to.x, ground, to.z }, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age);
    part.spell.size = scale;
    particle_spell_projectile_impact(
        &part.spell,
        { 0.0f, (to.y - ground) / scale, 0.0f },
        { 0.35f * direction.x, 0.35f * direction.y, 0.35f * direction.z },
        hash,
        age,
        left
    );
    particle_shape_element_end(spell, &part.spell);
}

/**
 * Projectile of an element between two points + its impact
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            from    Relative to the figure [world units]
 * @param v3_f32            to      Relative to the figure [world units]
 * @param f32               size    Radius with the factor of the settings [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               left    Duration of the impact [s]
 * @param f32               amount  Factor of the loose particles behind it
 *
 * @return void
 */
inline
void particle_shape_projectile_add(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 from,
    v3_f32 to,
    f32 size,
    uint32 hash,
    f32 age,
    f32 left,
    f32 amount
) NO_EXCEPT
{
    ParticleShapeWay way;
    particle_way_init(&way, from, 0.0f, 0.0f);
    particle_way_add(&way, to, 0.0f, particle_shape_flight_time(spell, from, to), PARTICLE_WAY_HIT);
    particle_shape_projectile_fly(spell, element, &way, size, hash, age, amount);
    particle_shape_projectile_hit(
        spell,
        element,
        to,
        vec3_direction(from, to),
        size,
        hash,
        age - particle_way_time(&way),
        left,
        0.0f
    );
}

/**
 * Column of an element that shoots out of the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param f32               height      [world units]
 * @param int32             count       Number of pieces
 * @param uint32            hash        Seed
 * @param f32               age         Time since its start [s]
 * @param f32               life        [s]
 *
 * @return void
 */
inline
void particle_shape_eruption(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 position,
    f32 radius,
    f32 height,
    int32 count,
    uint32 hash,
    f32 age,
    f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 t = age / life;
    count = oms_max((int32) ((f32) count * spell->detail + 0.5f), oms_min(count, 2));
    const int32 spikes = particle_shape_spikes(element);
    if (spikes >= 0 && count <= PARTICLE_SHAPE_ERUPTION_SMALL) {
        // Many small ones are next to each other, they don't need the details
        const f32 up = anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.15f))
            * (1.0f - particle_spell_ramp(t, 0.75f, 1.0f));
        const int32 parts = oms_max(count - 2, 1);
        for (int32 i = 0; i < parts; ++i) {
            const uint32 h = particle_spell_hash(hash, i);
            const v3_f32 base = vec3_cylindrical(
                OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 1)) / (f32) parts,
                0.5f * radius,
                0.0f
            );
            const f32 length = height * particle_spell_random(h, 2, 0.6f, 1.0f) * up;
            const v3_f32 foot = { position.x + base.x, position.y - 0.05f, position.z + base.z };
            const v3_f32 tip = {
                foot.x + 0.8f * length * base.x,
                position.y + length,
                foot.z + 0.8f * length * base.z
            };
            particle_spell_pen(
                spell,
                0.3f + 0.4f * particle_random(h, 3),
                element == PARTICLE_ELEMENT_NATURE ? 0.7f : 0.55f
            );
            spell->pen_flags = element == PARTICLE_ELEMENT_ICE || element == PARTICLE_ELEMENT_ARCANE
                ? 0U
                : (uint32) PARTICLE_FLAG_LIT;
            particle_spell_segment(
                spell, foot, tip, oms_clamp(0.16f * height, 0.07f, 0.24f), oms_min(4.0f * up, 1.0f),
                element == PARTICLE_ELEMENT_BONE ? PARTICLE_SPRITE_BONE : PARTICLE_SPRITE_SPIKE
            );
        }
        if (age < 0.6f) {
            for (int32 i = 0; i < 2; ++i) {
                const uint32 h = particle_spell_hash(hash, i + 20);
                const v3_f32 side = vec3_cylindrical(
                    OMS_TWO_PI_F32 * particle_random(h, 1),
                    radius * (0.4f + 1.6f * age),
                    0.0f
                );
                particle_shape_piece(
                    spell,
                    element,
                    { position.x + side.x, position.y + 0.08f + 3.2f * age * (0.6f - age), position.z + side.z },
                    { 0.0f, 1.0f, 0.0f },
                    0.07f,
                    h,
                    2.0f * age,
                    1.0f - age / 0.6f
                );
            }
        }

        return;
    }

    if (spikes >= 0) {
        ParticleShapePart part;
        ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SPIKES, spikes, hash);
        state->rate = (f32) count;
        state->spread = radius;
        state->height = height;
        state->life = life;
        state->burst = life;
        state->size_start = oms_clamp(0.12f * height, 0.08f, 0.24f);
        particle_shape_part_start(
            spell,
            &part,
            position,
            quat_axis_angle({ 0.0f, 1.0f, 0.0f }, 6.0f * particle_random(hash, 1)),
            1.0f,
            age
        );
        particle_spell_spikes(&part.spell);
        particle_shape_element_end(spell, &part.spell);

        return;
    }

    if (element == PARTICLE_ELEMENT_BLADES || element == PARTICLE_ELEMENT_ARROWS) {
        // They are pushed through the ground from below + sink again
        const f32 up = anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.15f))
            * (1.0f - particle_spell_ramp(t, 0.75f, 1.0f));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(hash, i);
            const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
            const v3_f32 base = vec3_cylindrical(
                (f32) i * 2.39996f + 6.0f * particle_random(hash, 2),
                radius * place,
                0.0f
            );
            const f32 length = 0.8f * height * particle_spell_random(h, 1, 0.6f, 1.0f);
            const v3_f32 foot = { position.x + base.x, position.y + (up - 1.0f) * length, position.z + base.z };
            const v3_f32 top = {
                foot.x + 0.35f * length * base.x / radius,
                foot.y + length,
                foot.z + 0.35f * length * base.z / radius
            };
            if (element == PARTICLE_ELEMENT_BLADES) {
                particle_spell_pen(spell, 0.3f, 0.55f);
                spell->pen_flags = 0;
            } else {
                particle_spell_pen_lit(spell, 0xB89868);
            }
            particle_spell_segment(
                spell, foot, top, element == PARTICLE_ELEMENT_BLADES ? 0.17f : 0.09f, oms_min(4.0f * up, 1.0f),
                element == PARTICLE_ELEMENT_BLADES ? PARTICLE_SPRITE_SWORD : PARTICLE_SPRITE_SPIKE
            );
        }
        particle_skill_ring(spell, position, 1.2f * radius, age, 0.45f);
        particle_spell_sparks(spell, { position.x, position.y + 0.1f, position.z }, hash, count, 3.0f, age, 0.5f);

        return;
    }

    // Light that shoots up
    const f32 grow = anim_ease_out_quad(particle_spell_ramp(t, 0.0f, 0.2f));
    const f32 end = 1.0f - particle_spell_ramp(t, 0.35f, 0.9f);
    const v3_f32 top = { position.x, position.y + height * grow, position.z };
    if (element == PARTICLE_ELEMENT_LIGHTNING && count <= PARTICLE_SHAPE_ERUPTION_SMALL) {
        // Short arc, it changes like a real lightning bolt
        const uint32 frame = rand_hash(hash + (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE));
        v3_f32 points[4] = { position };
        for (int32 i = 1; i < 4; ++i) {
            const uint32 h = particle_spell_hash(frame, i);
            points[i] = {
                position.x + particle_spell_random(h, 1, -0.7f, 0.7f) * radius, position.y + 0.45f * height * (f32) i,
                position.z + particle_spell_random(h, 2, -0.7f, 0.7f) * radius
            };
        }
        particle_spell_pen(spell, 0.4f, 1.4f);
        particle_spell_rope(spell, points, 4, 0.07f, 0.03f, end, PARTICLE_SPRITE_BEAM);
    } else if (element == PARTICLE_ELEMENT_LIGHTNING) {
        particle_spell_bolt(spell, position, { top.x, position.y + 1.6f * height, top.z }, hash, 0.06f, end);
        particle_spell_bolt(
            spell,
            position,
            { top.x + 0.5f * radius, position.y + height, top.z },
            hash + 1U,
            0.03f,
            end
        );
    } else if (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) {
        particle_spell_pen(spell, 1.0f, 0.9f);
        particle_spell_segment(spell, position, top, 0.9f * radius, 0.55f * end, PARTICLE_SPRITE_PILLAR);
        particle_spell_pen(spell, 0.1f, 1.1f);
        particle_spell_segment(spell, position, top, 0.35f * radius, 0.7f * end, PARTICLE_SPRITE_PILLAR);
    }
    particle_skill_ring(spell, position, 1.3f * radius, age, 0.5f);

    // Pieces that are thrown up + fall back
    const f32 gravity = oms_max(spell->state->gravity, 1.0f);
    const f32 speed = sqrtf(2.0f * gravity * height);
    const f32 size = oms_clamp(0.12f * height, 0.07f, 0.2f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 40);
        const f32 own = age - 0.3f * life * particle_random(h, 1);
        if (own < 0.0f) {
            continue;
        }

        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * particle_random(h, 2),
            radius * particle_spell_random(h, 3, 0.2f, 1.0f),
            0.0f
        );
        f32 in_air;
        const v3_f32 way = particle_spell_throw(
            { 0.4f * side.x, 0.05f, 0.4f * side.z },
            { side.x, speed * particle_spell_random(h, 4, 0.45f, 1.0f), side.z },
            gravity,
            own,
            &in_air
        );
        particle_shape_piece(
            spell,
            element,
            { position.x + way.x, position.y + way.y + 0.5f * size, position.z + way.z },
            { 0.0f, 1.0f, 0.0f },
            size * particle_spell_random(h, 5, 0.6f, 1.2f),
            h,
            in_air,
            1.0f - particle_spell_ramp(own / life, 0.3f, 0.7f)
        );
    }
    particle_spell_light(spell, { position.x, position.y + 0.5f * height, position.z }, end);
}

#endif
