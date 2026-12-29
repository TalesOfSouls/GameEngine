/**
 * Effects at the places a skill hits: explosion, push, ground effect, second skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_HIT_EFFECTS_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_HIT_EFFECTS_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleFlag.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleAffinity.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillCreate.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillFlag.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"
#include "ParticleSkillShape.h"

/**
 * Projectile that sticks to its target until it explodes, it pulses faster + faster
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleShapeHit*   hit     Hit
 * @param int32                     element ParticleElement
 * @param f32                       radius  Radius of the explosion [world units]
 * @param f32                       age     Time since the hit [s]
 * @param f32                       fuse    Time until the explosion [s]
 *
 * @return void
 */
inline
void particle_shape_fuse(
    ParticleSpell* const __restrict spell,
    const ParticleShapeHit* const __restrict hit,
    int32 element,
    f32 radius,
    f32 age,
    f32 fuse
) NO_EXCEPT
{
    const f32 t = age / fuse;
    const f32 size = oms_clamp(spell->state->size_start, 0.12f, 0.8f);

    // Number of pulses until now, their frequency grows with the time
    const f32 pulses = fuse * (2.0f * t + 3.0f * t * t);
    const f32 pulse = 1.0f - (pulses - floorf(pulses));
    particle_spell_pen(spell, 0.5f, 1.2f);
    particle_spell_glow(spell, hit->position, size * (1.4f + 1.2f * pulse + 1.2f * t), 0.35f + 0.5f * pulse);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_sprite(
        spell,
        hit->position,
        size * (1.6f + 1.5f * pulse * t),
        3.0f * age,
        0.5f + 0.5f * pulse,
        PARTICLE_SPRITE_STAR
    );
    for (int32 i = 0; i < 4; ++i) {
        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * (0.25f * (f32) i + pulses * 0.2f),
            1.9f * size,
            0.25f * size * (f32) (i - 1)
        );
        particle_shape_piece(
            spell, element, hit->position + side, { 0.0f, 1.0f, 0.0f },
            0.55f * size, particle_spell_hash(hit->hash, i + 800), age, oms_min(6.0f * age, 1.0f)
        );
    }

    // The area on the ground fills until the explosion
    particle_shape_circle(
        spell,
        { hit->position.x, hit->ground, hit->position.z },
        radius,
        age,
        0.35f + 0.4f * t,
        PARTICLE_SPRITE_WARNING_CIRCLE
    );
    particle_spell_light(spell, hit->position, 0.3f + 0.6f * pulse);
}

/**
 * Explosion in an area around a hit
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleShapeHit*   hit     Hit
 * @param int32                     element ParticleElement
 * @param f32                       radius  [world units]
 * @param f32                       age     Time since the explosion [s]
 * @param f32                       amount  Factor of the number of pieces
 *
 * @return void
 */
inline
void particle_shape_explosion(
    ParticleSpell* const __restrict spell,
    const ParticleShapeHit* const __restrict hit,
    int32 element,
    f32 radius,
    f32 age,
    f32 amount
) NO_EXCEPT
{
    const f32 t = age / PARTICLE_SKILL_EXPLOSION_TIME;
    if (t < 0.0f || t >= 1.0f) {
        return;
    }

    const v3_f32 center = { hit->position.x, oms_max(hit->position.y, hit->ground + 0.3f), hit->position.z };
    const v3_f32 ground = { center.x, hit->ground, center.z };
    const bool is_matter = particle_element_is_matter(element);
    const uint32 hash = particle_spell_hash(hit->hash, 810);
    particle_skill_flash(spell, center, 1.5f * radius, age, 0.28f);
    particle_skill_ring(spell, { ground.x, ground.y + 0.05f, ground.z }, 1.15f * radius, age, 0.5f);
    particle_skill_ring(spell, { ground.x, ground.y + 0.07f, ground.z }, 0.75f * radius, age - 0.1f, 0.5f);

    // Torn ground
    particle_spell_pen(spell, 0.8f, (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.9f : 0.35f);
    particle_spell_ground(
        spell,
        { ground.x, ground.y + PARTICLE_SPELL_GROUND, ground.z },
        0.9f * radius * anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.2f)),
        6.0f * particle_random(hash, 1),
        1.0f,
        0.8f * (1.0f - particle_spell_ramp(t, 0.5f, 1.0f)),
        PARTICLE_SPRITE_CRACKS
    );

    // Cloud that becomes darker + larger
    const int32 clouds = oms_max((int32) (12.0f * amount), 1);
    for (int32 i = 0; i < clouds; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 20);
        const v3_f32 way = particle_random_direction(h, 0.0f);
        const f32 distance = radius * 0.6f * anim_ease_out_quad(t) * particle_spell_random(h, 1, 0.5f, 1.0f);
        const v3_f32 position = vec3_fma(center, way, distance);
        const f32 cloud = radius * (0.16f + 0.24f * t) * particle_spell_random(h, 2, 0.7f, 1.2f);
        if (is_matter) {
            particle_spell_pen_lit(spell, spell->state->color_end, 0.8f);
            particle_spell_put(spell, position, cloud, 0.45f * (1.0f - t));
        } else {
            particle_spell_pen(spell, t, 1.2f * (1.0f - 0.6f * t));
            particle_spell_glow(spell, position, cloud, 0.6f * (1.0f - t) * (1.0f - t));
        }
    }

    // Pieces of the element fly in all directions
    const int32 count = oms_max((int32) (34.0f * amount), 2);
    const f32 size = oms_clamp(0.09f * radius, 0.07f, 0.3f);
    const f32 gravity = oms_max(spell->state->gravity, 1.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 60);
        const v3_f32 way = particle_random_direction(h, 0.05f);
        const f32 speed = radius * particle_spell_random(h, 1, 1.4f, 2.6f);
        f32 in_air;
        const v3_f32 position = particle_spell_throw(
            { 0.0f, center.y - ground.y, 0.0f },
            { way.x * speed, way.y * speed + 1.5f, way.z * speed },
            gravity,
            age,
            &in_air
        );
        particle_shape_piece(
            spell,
            element,
            { center.x + position.x, ground.y + position.y + 0.4f * size, center.z + position.z },
            way,
            size * particle_spell_random(h, 2, 0.6f, 1.3f) * (1.0f - 0.5f * t),
            h,
            in_air,
            1.0f - particle_spell_ramp(t, 0.45f, 1.0f)
        );
    }

    // The element also comes out of the ground in a circle
    const int32 places = oms_clamp((int32) (2.5f * radius * amount), 0, 10);
    for (int32 i = 0; i < places; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 120);
        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * ((f32) i + 0.4f * particle_random(h, 1)) / (f32) places,
            0.62f * radius,
            0.0f
        );
        particle_shape_eruption(
            spell, element, { ground.x + side.x, ground.y, ground.z + side.z }, 0.3f, 0.5f + 0.25f * radius,
            element == PARTICLE_ELEMENT_BLADES ? 2 : 4, h, age - 0.06f, 0.95f * PARTICLE_SKILL_EXPLOSION_TIME - 0.06f
        );
    }
    particle_spell_light(spell, center, 2.0f * (1.0f - particle_spell_ramp(t, 0.0f, 0.6f)));
}

/**
 * Swirl around a hit that pushes everybody away or pulls them to its center
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleShapeHit*   hit     Hit
 * @param int32                     element ParticleElement
 * @param f32                       push    Radius, negative = it pulls [world units]
 * @param f32                       age     Time since the start [s]
 * @param f32                       amount  Factor of the number of pieces
 *
 * @return void
 */
inline
void particle_shape_push(
    ParticleSpell* const __restrict spell,
    const ParticleShapeHit* const __restrict hit,
    int32 element,
    f32 push,
    f32 age,
    f32 amount
) NO_EXCEPT
{
    const f32 t = age / PARTICLE_SKILL_PUSH_TIME;
    if (t < 0.0f || t >= 1.0f) {
        return;
    }

    const bool is_pull = push < 0.0f;
    const f32 radius = oms_min(fabsf(push), PARTICLE_SKILL_PUSH_MAX);
    const v3_f32 ground = { hit->position.x, hit->ground, hit->position.z };
    const uint32 hash = particle_spell_hash(hit->hash, 820);
    for (int32 i = 0; i < 3; ++i) {
        const f32 own = particle_spell_ramp(t, 0.18f * (f32) i, 0.6f + 0.18f * (f32) i);
        if (own <= 0.0f || own >= 1.0f) {
            continue;
        }
        particle_spell_pen(spell, 0.3f + 0.2f * (f32) i, 1.1f);
        particle_spell_ground(
            spell, { ground.x, ground.y + 0.04f + 0.02f * (f32) i, ground.z },
            oms_max(radius * (is_pull ? 1.0f - own * own : anim_ease_out_quad(own)), 0.1f), 0.0f, 0.0f,
            particle_spell_bell(own, 0.2f, 0.4f), PARTICLE_SPRITE_RING
        );
    }

    // Streaks along a spiral
    const int32 count = oms_max((int32) (30.0f * amount), 3);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 10);
        const f32 own = particle_spell_ramp(t, 0.35f * particle_random(h, 1), 0.65f + 0.35f * particle_random(h, 1));
        if (own <= 0.0f || own >= 1.0f) {
            continue;
        }

        v3_f32 ends[2];
        for (int32 k = 0; k < 2; ++k) {
            const f32 at = oms_max(own - 0.09f * (f32) k, 0.0f);
            const f32 way = is_pull ? 1.0f - at * at : anim_ease_out_quad(at);
            const v3_f32 side = vec3_cylindrical(
                OMS_TWO_PI_F32 * particle_random(h, 2) + (is_pull ? 2.6f : 1.1f) * at,
                radius * (0.08f + 0.92f * way),
                0.1f + 1.3f * particle_random(h, 3) * (is_pull ? way : 1.0f)
            );
            ends[k] = ground + side;
        }
        const f32 alpha = particle_spell_bell(own, 0.2f, 0.35f);
        particle_spell_pen(spell, 0.2f + 0.6f * particle_random(h, 4), 1.1f);
        particle_spell_segment(spell, ends[1], ends[0], 0.05f + 0.012f * radius, 0.8f * alpha, PARTICLE_SPRITE_STRIP);
        if (i % 3 == 0) {
            particle_shape_piece(
                spell,
                element,
                ends[0],
                vec3_direction(ends[1], ends[0]),
                0.08f,
                h,
                2.0f * age,
                alpha
            );
        }
    }

    // Center of the pull
    if (is_pull) {
        const f32 core = particle_spell_bell(t, 0.2f, 0.25f);
        particle_spell_pen(spell, 0.8f, 1.2f);
        particle_spell_glow(
            spell,
            { ground.x, ground.y + 0.7f, ground.z },
            (0.35f + 0.05f * radius) * core,
            0.8f * core
        );
        particle_spell_pen_lit(spell, 0x0C0414, 0.5f);
        particle_spell_put(
            spell,
            { ground.x, ground.y + 0.7f, ground.z },
            (0.17f + 0.03f * radius) * core,
            core,
            PARTICLE_FLAG_SOLID
        );
    }
    particle_spell_light(spell, { ground.x, ground.y + 0.7f, ground.z }, 0.6f * particle_spell_bell(t, 0.1f, 0.5f));
}

/**
 * Ground around a hit that burns, is frozen, poisoned, ... for a while
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleShapeHit*   hit     Hit
 * @param int32                     element ParticleElement
 * @param f32                       radius  [world units]
 * @param f32                       age     Time since the start [s]
 * @param f32                       life    [s]
 * @param f32                       amount  Factor of the number of parts
 *
 * @return void
 */
inline
void particle_shape_ground_effect(
    ParticleSpell* const __restrict spell,
    const ParticleShapeHit* const __restrict hit,
    int32 element,
    f32 radius,
    f32 age,
    f32 life,
    f32 amount
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const v3_f32 ground = { hit->position.x, hit->ground, hit->position.z };
    const uint32 hash = particle_spell_hash(hit->hash, 830);
    const f32 open = anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.4f));
    const f32 fade = open * (1.0f - particle_spell_ramp(age, life - oms_min(0.8f, 0.4f * life), life));
    const bool is_matter = particle_element_is_matter(element);
    particle_spell_pen(spell, 0.8f, (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.9f : 0.35f);
    particle_spell_ground(
        spell,
        { ground.x, ground.y + 0.5f * PARTICLE_SPELL_GROUND, ground.z },
        1.1f * radius * open,
        6.0f * particle_random(hash, 1),
        1.0f,
        0.85f * fade,
        PARTICLE_SPRITE_CRACKS
    );

    // Spikes, stones + blades stay in the ground, everything else breaks out again + again
    const bool is_lasting = is_matter || particle_shape_spikes(element) >= 0;
    const int32 count = oms_clamp((int32) (4.0f * radius * sqrtf(radius) * amount), 1, 16);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 10);
        const f32 own = is_lasting
            ? age - 0.3f * particle_random(h, 1)
            : age - PARTICLE_SHAPE_GROUND_PERIOD * particle_random(h, 1);
        const f32 period = is_lasting ? life - 0.3f * particle_random(h, 1) : PARTICLE_SHAPE_GROUND_PERIOD;
        const int32 round = is_lasting ? 0 : (int32) floorf(own / period);
        if (own < 0.0f
            || (!is_lasting
                && (f32) (round + 1) * period + PARTICLE_SHAPE_GROUND_PERIOD * particle_random(h, 1) > life + 0.4f
            )
        ) {
            continue;
        }

        const uint32 hr = particle_spell_hash(h, 7 * round + 3);
        const v3_f32 side = vec3_cylindrical(
            2.39996f * (f32) i + 0.5f * particle_random(hr, 2), radius * sqrtf(((f32) i + 0.5f) / (f32) count), 0.0f
        );
        particle_shape_eruption(
            spell, element, { ground.x + side.x, ground.y, ground.z + side.z }, 0.35f, is_lasting ? 0.55f : 0.8f,
            element == PARTICLE_ELEMENT_BLADES ? 2 : 4, hr, own - (f32) round * period, period
        );
    }

    // It smoulders until the end
    const int32 pieces = is_matter ? 0 : oms_clamp((int32) (9.0f * radius * amount), 1, 30);
    for (int32 i = 0; i < pieces; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 60);
        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 0.6f, 1.1f) + (f64) particle_random(h, 2);
        const f32 rise = (f32) (rounds - floor(rounds));
        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * particle_random(h, 3),
            radius * sqrtf(particle_random(h, 4)),
            0.0f
        );
        particle_shape_piece(
            spell,
            element,
            { ground.x + side.x, ground.y + 0.06f + 0.9f * rise, ground.z + side.z },
            { 0.0f, 1.0f, 0.0f },
            0.11f * (1.2f - 0.6f * rise),
            h,
            0.4f * age,
            particle_spell_bell(rise, 0.15f, 0.5f) * fade
        );
    }
    if (!is_matter) {
        particle_spell_light(
            spell,
            { ground.x, ground.y + 0.4f, ground.z },
            0.55f * fade * (0.9f + 0.1f * particle_wave(spell->time, 3.0f, particle_random(hash, 2)))
        );
    }
}

/**
 * Another skill that starts at a hit, it has its own colors + flies on in the direction of the projectile
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleShapeHit*   hit     Hit
 * @param int32                     skill   ParticleSkill
 * @param f32                       age     Time since its start [s]
 * @param f32                       amount  Factor of the number of parts
 *
 * @return void
 */
inline
void particle_shape_second_skill(
    ParticleSpell* const __restrict spell,
    const ParticleShapeHit* const __restrict hit,
    int32 skill,
    f32 age,
    f32 amount
) NO_EXCEPT
{
    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(
        spell,
        &part,
        PARTICLE_SKILL,
        skill,
        particle_spell_hash(hit->hash, 840)
    );
    if (age < 0.0f || age >= state->life) {
        return;
    }

    particle_emitter_state_affinity_set(state, PARTICLE_AFFINITY_OWN);
    state->burst = state->life;
    state->rate = oms_max(state->rate * amount, 1.0f);
    particle_shape_part_start(
        spell, &part, { hit->position.x, hit->ground, hit->position.z },
        quat_axis_angle({ 0.0f, 1.0f, 0.0f }, atan2f(hit->direction.x, hit->direction.z)), 1.0f, age
    );
    particle_spell_colors_set(&part.spell);
    particle_spell_skill_own(&part.spell, false);
    particle_shape_element_end(spell, &part.spell);
}

/**
 * Largest number of hits of one cast into one direction
 *
 * @param const ParticleEmitterState* state Settings with a shape
 *
 * @return int32
 */
inline
int32 particle_shape_hits_max(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (particle_shape_is_jumping(state)) {
        return particle_shape_hits(state);
    }
    if (particle_skill_is_shape(
        state,
        PARTICLE_SHAPE_BEAM_BITS | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_TARGET) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_AREA)
    )) {
        return 1;
    }

    const int32 parts = particle_shape_parts(state);
    if (!particle_skill_is_shape(state, PARTICLE_SHAPE_WAY_BITS)) {
        return parts;
    }
    const int32 pierce = oms_min((int32) state->skill.pierce, PARTICLE_SKILL_PIERCE_MAX);

    return parts * ((pierce + 1) + ((state->skill.flags & PARTICLE_SKILL_FLAG_RETURNING) ? pierce : 0));
}

// Only every n-th projectile starts the second skill if there are many of them
inline
int32 particle_shape_second_stride(const ParticleSpell* const spell) NO_EXCEPT
{
    const int32 second_max = oms_max((int32) ((f32) PARTICLE_SHAPE_SECOND_MAX * spell->detail), 1);

    return (particle_shape_hits_max(spell->state) + second_max - 1) / second_max;
}

// Radius of the burning, frozen, ... ground around a hit [world units]
FORCE_INLINE
f32 particle_shape_ground_radius(const ParticleEmitterState* const state) NO_EXCEPT
{
    const f32 explosion = particle_skill_explosion(state);

    return explosion > 0.0f ? 0.85f * explosion : oms_max(0.8f * state->spread, PARTICLE_SHAPE_GROUND_RADIUS);
}

/**
 * Everything the settings add to the hits of a shape
 *
 * @param ParticleSpell*    spell   Spell of the shape with its hits (ParticleShapeCast)
 * @param f32               age     Time since the cast [s]
 *
 * @return void
 */
inline
void particle_shape_hits_effects(ParticleSpell* const spell, f32 age) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleShapeCast* const shape_cast = spell->shape_cast;
    const f32 fuse = particle_skill_fuse(state);
    const f32 explosion = particle_skill_explosion(state);
    const f32 ground = oms_clamp(state->skill.ground_time, 0.0f, PARTICLE_SKILL_GROUND_MAX);
    const int32 second = particle_skill_second(state);

    // The largest number of hits decides, otherwise the details would change while the skill is active
    const int32 hits = particle_shape_hits_max(state);
    const f32 amount = spell->detail * oms_clamp((f32) PARTICLE_SHAPE_HIT_DETAILS / (f32) hits, 0.1f, 1.0f);
    const int32 stride = particle_shape_second_stride(spell);
    const bool is_way = particle_skill_is_shape(state, PARTICLE_SHAPE_WAY_BITS);
    for (int32 i = 0; i < shape_cast->hit_count; ++i) {
        const ParticleShapeHit* const hit = &shape_cast->hits[i];
        const f32 own = age - hit->time;

        // Number of the projectile that hits
        const int32 part = is_way ? hit->index / PARTICLE_WAY_LEGS_MAX : hit->index;
        const bool is_second = particle_shape_is_second_hit(spell, part);
        ParticleSpell* const used = particle_shape_element_begin(spell, is_second);
        const int32 element = particle_skill_element(used->state);
        if (own < fuse) {
            particle_shape_fuse(used, hit, element, explosion, own, fuse);
            particle_shape_element_end(spell, used);
            continue;
        }

        const f32 after = own - fuse;
        if (explosion > 0.0f) {
            particle_shape_explosion(used, hit, element, explosion, after, amount);
        }
        if (state->skill.push != 0.0f) {
            particle_shape_push(used, hit, element, state->skill.push, after, amount);
        }
        if (ground > 0.0f) {
            particle_shape_ground_effect(
                used, hit, element, particle_shape_ground_radius(state), after, ground, amount
            );
        }

        // Shapes without projectiles only show the second element at the hit
        if (is_second && !is_way && !particle_shape_is_jumping(state)
            && !particle_skill_is_shape(state, PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SKY_PROJECTILE))
        ) {
            particle_shape_eruption(
                used,
                element,
                { hit->position.x, hit->ground, hit->position.z },
                0.5f * oms_min(state->spread, 2.0f),
                1.2f,
                (int32) (16.0f * amount) + 4,
                particle_spell_hash(hit->hash, 850),
                own,
                1.2f
            );
        }
        particle_shape_element_end(spell, used);
        if (second >= 0 && part % stride == 0) {
            particle_shape_second_skill(spell, hit, second, after, oms_max(amount, 0.35f * spell->detail));
        }
    }
}

#endif
