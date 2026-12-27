/**
 * Projectiles that jump from one figure to the next one: chain + multiplier
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_JUMP_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_JUMP_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillFlag.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "../target/ParticleTarget.h"
#include "../target/ParticleTargets.h"
#include "ParticleShapeLane.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"
#include "ParticleShapeWay.h"
#include "ParticleShapeWayUtils.h"

/**
 * Place of a hit of a skill that jumps if there are no figures: a chain changes its side with every jump, multiplied projectiles spread out
 *
 * @param const ParticleSpell*  spell       Spell
 * @param v3_f32                from        Place of the previous hit, relative to the figure [world units]
 * @param int32                 child       Number of the projectile that comes out of the previous hit
 * @param int32                 multiplier  Number of projectiles that come out of it
 * @param f32*                  yaw         Direction of the previous jump [rad], output: direction of this one
 * @param uint32                hash        Seed
 *
 * @return v3_f32 Ground, relative to the figure [world units]
 */
inline
v3_f32 particle_shape_jump_place(
    const ParticleSpell* const __restrict spell,
    v3_f32 from,
    int32 child,
    int32 multiplier,
    f32* const __restrict yaw,
    uint32 hash
) NO_EXCEPT
{
    if (multiplier == 1) {
        *yaw = (*yaw > 0.0f ? -1.0f : 1.0f) * particle_spell_random(hash, 1, 0.6f, 1.2f);
    } else {
        const f32 fan = oms_min(0.75f * (f32) multiplier, 5.0f);
        *yaw += (((f32) child + 0.5f) / (f32) multiplier - 0.5f) * fan + particle_spell_random(hash, 1, -0.2f, 0.2f);
    }

    const v3_f32 way = vec3_cylindrical(
        *yaw,
        particle_shape_jump(spell->state) * particle_spell_random(hash, 2, 0.6f, 0.8f),
        0.0f
    );

    return { from.x + way.x, from.y, from.z + way.z };
}

/**
 * Trace of a jump, it connects two targets for a short time
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param const ParticleShapeWay* path Way of the projectile with one leg
 * @param f32               size    Radius of the projectile [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since the start of the jump [s]
 * @param f32               flight  Time of the jump [s]
 *
 * @return void
 */
inline
void particle_shape_jump_trace(
    ParticleSpell* const spell,
    int32 element,
    const ParticleShapeWay* const path,
    f32 size,
    uint32 hash,
    f32 age,
    f32 flight
) NO_EXCEPT
{
    const v3_f32 from = path->points[0];
    const v3_f32 to = path->points[1];
    const f32 alpha = 1.0f - particle_spell_ramp(age, flight, flight + PARTICLE_SHAPE_JUMP_TRACE);
    const f32 way = oms_min(age / flight, 1.0f);
    if (age <= 0.0f || alpha <= 0.0f) {
        return;
    }

    const v3_f32 head = vec3_lerp(from, to, way);
    if (element == PARTICLE_ELEMENT_LIGHTNING && !path->is_curved) {
        particle_spell_bolt(spell, from, head, hash, 0.45f * size, alpha);

        return;
    }

    // Both ends are fixed, the middle swings to the side
    const f32 side = 0.12f * particle_spell_random(hash, 5, -1.0f, 1.0f);
    v3_f32 points[PARTICLE_SHAPE_JUMP_POINTS];
    for (int32 i = 0; i < PARTICLE_SHAPE_JUMP_POINTS; ++i) {
        const f32 t = (f32) i / (f32) (PARTICLE_SHAPE_JUMP_POINTS - 1);
        const f32 bend = 4.0f * t * (1.0f - t) * way * (side + 0.06f * particle_wave(
            spell->time,
            1.5f,
            2.0f * t + particle_random(hash, 6)
        ));
        points[i] = path->is_curved ? particle_way_at(path, t * way * flight) : vec3_lerp(from, head, t);
        points[i].x += path->is_curved ? 0.0f : bend * (to.z - from.z);
        points[i].z -= path->is_curved ? 0.0f : bend * (to.x - from.x);
    }

    // Matter only leaves a thin line in the air, plants stay connected
    if (element == PARTICLE_ELEMENT_NATURE) {
        particle_spell_pen(spell, 0.7f, 0.7f);
        particle_spell_rope(spell, points, PARTICLE_SHAPE_JUMP_POINTS, 0.45f * size, 0.45f * size, alpha);
    } else if (particle_element_is_matter(element)) {
        particle_spell_pen(spell, 0.3f, 0.8f);
        particle_spell_rope(
            spell,
            points,
            PARTICLE_SHAPE_JUMP_POINTS,
            0.2f * size,
            0.6f * size,
            0.5f * alpha,
            PARTICLE_SPRITE_BEAM
        );
    } else {
        particle_spell_pen(spell, 0.8f, 1.1f);
        particle_spell_rope(
            spell,
            points,
            PARTICLE_SHAPE_JUMP_POINTS,
            0.9f * size,
            1.8f * size,
            0.5f * alpha,
            PARTICLE_SPRITE_BEAM
        );
        particle_spell_pen(spell, 0.1f, 1.3f);
        particle_spell_rope(
            spell,
            points,
            PARTICLE_SHAPE_JUMP_POINTS,
            0.3f * size,
            0.7f * size,
            0.9f * alpha,
            PARTICLE_SPRITE_BEAM
        );
    }
}

/**
 * Simple projectile + hit for the generations with many projectiles, their number is more important than the details
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param const ParticleShapeWay* way Way of the projectile with one leg
 * @param f32               size    Radius of the projectile [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since the start of the jump [s]
 * @param f32               flight  Time of the jump [s]
 *
 * @return void
 */
inline
void particle_shape_jump_small(
    ParticleSpell* const spell,
    int32 element,
    const ParticleShapeWay* const way,
    f32 size,
    uint32 hash,
    f32 age,
    f32 flight
) NO_EXCEPT
{
    const v3_f32 to = way->points[1];
    if (age < flight) {
        const f32 length = oms_max(vec3_distance(way->points[0], to), 0.1f);
        const v3_f32 head = particle_way_at(way, age);
        const v3_f32 tail = particle_way_at(way, oms_max(age - 1.2f / length * flight, 0.0f));
        particle_spell_pen(spell, 0.7f);
        particle_spell_segment(
            spell, head, tail, 1.4f * size, 0.6f, PARTICLE_SPRITE_PILLAR
        );
        particle_shape_piece(spell, element, head, vec3_direction(tail, head), 1.1f * size, hash, 2.0f * age, 1.0f);
        particle_spell_light(spell, head, 0.4f);

        return;
    }

    const f32 rest = age - flight;
    if (rest < 0.5f) {
        particle_skill_flash(spell, to, 3.0f * size, rest, 0.18f);
        particle_spell_sparks(spell, to, hash, 5, 3.0f, rest, 0.5f);
        particle_spell_light(spell, to, 0.6f * (1.0f - particle_spell_ramp(rest, 0.0f, 0.3f)));
    }
}

/**
 * Skill that jumps from target to target, either as a chain or with several new projectiles after every hit
 *
 * @param ParticleSpell*            spell       Spell (PARTICLE_SHAPE_JUMPING_BITS)
 * @param const ParticleSpellPart*  cast        Current cast
 * @param f32                       distance    Way to the first target [world units]
 *
 * @return void
 */
inline
void particle_shape_jumps(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleTargets* const all = spell->emitter->targets;
    const int32 direction = spell->shape_cast ? spell->shape_cast->direction : 0;
    const ParticleTargets* const targets = all && all->count && all->hits[direction][0] != PARTICLE_TARGET_NONE
        ? all
        : NULL;
    const byte* const figures = targets ? targets->hits[direction] : NULL;
    const int32 multiplier = particle_shape_multiplier(state);
    const int32 count = particle_shape_hits(state);
    const f32 growth = particle_shape_growth(spell);
    const v3_f32 hands = { 0.0f, oms_max(PARTICLE_SKILL_CHEST, state->size_start + 0.15f), 0.4f + growth };

    // Point that is hit, ground below it, direction of the jump + time of the hit (negative = there is no hit)
    v3_f32 points[PARTICLE_SHAPE_HITS_MAX];
    f32 grounds[PARTICLE_SHAPE_HITS_MAX];
    f32 yaws[PARTICLE_SHAPE_HITS_MAX];
    f32 hits[PARTICLE_SHAPE_HITS_MAX];

    // First hit + number of hits of the current generation
    int32 first = 0;
    int32 projectiles = 1;
    int32 generation = 0;
    f32 size = state->size_start;
    particle_shape_charge(spell, cast->age, PARTICLE_SHAPE_CAST_TIME);
    for (int32 i = 0; i < count; ++i) {
        if (i >= first + projectiles) {
            first += projectiles;
            projectiles *= multiplier;
            ++generation;
            size = multiplier > 1 ? oms_max(0.85f * size, PARTICLE_SHAPE_JUMP_SIZE_MIN * state->size_start) : size;
        }

        const int32 parent = i ? (i - 1) / multiplier : 0;
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const int32 target = targets ? (int32) figures[i] : 0;
        hits[i] = -1.0f;
        if ((i && hits[parent] < 0.0f) || (targets && target >= targets->count)) {
            continue;
        }

        // Nothing after a jump that hasn't started is visible, but it needs its time for the ones that come out of it
        const f32 start = i ? hits[parent] + PARTICLE_SHAPE_JUMP_PAUSE : PARTICLE_SHAPE_CAST_TIME;
        if (cast->age < start) {
            continue;
        }

        if (targets) {
            const ParticleTarget* const figure = &targets->targets[target];
            points[i] = particle_shape_local(spell, figure->position, false);
            grounds[i] = points[i].y;
            points[i].y += figure->center / spell->emitter->scale;
        } else {
            yaws[i] = i ? yaws[parent] : 0.0f;
            points[i] = i
                ? particle_shape_jump_place(spell, points[parent], (i - 1) % multiplier, multiplier, &yaws[i], h)
                : v3_f32{ 0.0f, 0.0f, distance };
            grounds[i] = 0.0f;
            points[i].y = oms_max(0.9f, 0.8f * state->size_start);
        }

        const v3_f32 from = i ? points[parent] : hands;
        const v3_f32 to = points[i];
        const f32 flight = particle_shape_flight_time(spell, from, to);
        const f32 age = cast->age - start;
        hits[i] = start + flight;

        ParticleShapeWay way;
        particle_way_init(&way, from, i ? grounds[parent] : 0.0f, size);
        particle_way_add(&way, to, grounds[i], flight, PARTICLE_WAY_HIT);
        if (state->skill.path && state->skill.swing > 0.0f) {
            // The projectiles that come out of the same hit circle around each other
            way.path = state->skill.path;
            way.swing = oms_min(state->skill.swing, PARTICLE_SKILL_SWING_MAX);
            way.phase = i ? OMS_TWO_PI_F32 * (f32) ((i - 1) % multiplier) / (f32) multiplier : 0.0f;
            way.is_curved = true;
        }

        // The jumps to the next targets alternate between both elements
        ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, generation));
        const int32 own_element = particle_skill_element(own->state);
        const f32 left = oms_clamp(state->life - hits[i], 0.3f, PARTICLE_SHAPE_JUMP_HIT_LIFE);
        const f32 amount = oms_min((f32) PARTICLE_SHAPE_JUMP_PARTS / (f32) projectiles, 1.0f);
        const bool is_small = projectiles > PARTICLE_SHAPE_JUMP_DETAILS;
        if (is_small) {
            particle_shape_jump_small(own, own_element, &way, size, h, age, flight);
        } else {
            particle_shape_jump_trace(own, own_element, &way, size, h, age, flight);
            particle_shape_projectile_fly(own, own_element, &way, size, h, age, oms_max(amount, 0.1f));
        }
        particle_shape_element_end(spell, own);

        const f32 rest = age - flight;
        if (rest < 0.0f) {
            continue;
        }
        particle_shape_hit_add(spell, i, to, grounds[i], vec3_direction(from, to), hits[i], h);
        if (!is_small) {
            ParticleSpell* const other = particle_shape_element_begin(
                spell,
                particle_shape_is_second_hit(spell, generation)
            );
            const int32 element = particle_skill_element(other->state);
            particle_shape_projectile_hit(
                other,
                element,
                to,
                vec3_direction(from, to),
                size,
                h,
                rest,
                left,
                grounds[i]
            );
            if (projectiles <= PARTICLE_SHAPE_JUMP_PARTS) {
                particle_shape_spawn(other, { to.x, grounds[i], to.z }, state->spread, h, rest, left, 0.5f);
            } else {
                particle_shape_eruption(
                    other,
                    element,
                    { to.x, grounds[i], to.z },
                    0.5f * state->spread,
                    0.9f,
                    PARTICLE_SHAPE_ERUPTION_SMALL,
                    h,
                    rest,
                    oms_min(left, 0.9f)
                );
            }
            particle_shape_element_end(spell, other);
        }
        if (!(state->skill.flags & PARTICLE_SKILL_FLAG_RETURNING)) {
            continue;
        }

        // The last ones fly back, that are the ones without another target
        bool is_last = true;
        for (int32 k = i * multiplier + 1; k <= i * multiplier + multiplier && k < count; ++k) {
            is_last &= targets && figures[k] == PARTICLE_TARGET_NONE;
        }
        if (is_last && rest >= PARTICLE_SHAPE_JUMP_PAUSE) {
            const f32 home = particle_shape_flight_time(spell, to, hands);
            ParticleShapeWay back;
            particle_way_init(&back, to, grounds[i], size);
            particle_way_add(&back, hands, 0.0f, home, PARTICLE_WAY_CAUGHT);
            back.controls[0].x += 0.2f * (to.z - hands.z);
            back.controls[0].z -= 0.2f * (to.x - hands.x);
            back.is_curved = true;
            ParticleSpell* const last = particle_shape_element_begin(
                spell,
                particle_shape_is_alternate(spell, generation + 1)
            );
            if (is_small) {
                particle_shape_jump_small(
                    last,
                    particle_skill_element(last->state),
                    &back,
                    size,
                    h,
                    rest - PARTICLE_SHAPE_JUMP_PAUSE,
                    home
                );
            } else {
                particle_shape_projectile_fly(
                    last,
                    particle_skill_element(last->state),
                    &back,
                    size,
                    h,
                    rest - PARTICLE_SHAPE_JUMP_PAUSE,
                    oms_max(amount, 0.1f)
                );
            }
            particle_shape_element_end(spell, last);
        }
    }
}

#endif
