/**
 * Shapes that run over the ground
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_GROUND_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_GROUND_H

#include "../../stdlib/Stdlib.h"
#include "../../light/EmitterLight.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeArea.h"
#include "ParticleShapeLane.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"

inline
void particle_shape_ground_projectiles(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    const f32 growth = particle_shape_growth(spell);
    for (int32 i = 0; i < count; ++i) {
        ParticleShapeLane lane = {};
        lane.index = i;
        lane.count = count;
        lane.hash = particle_spell_hash(cast->hash, i + 60);
        lane.start = PARTICLE_SHAPE_CAST_TIME + PARTICLE_SHAPE_VOLLEY_PAUSE * (f32) ((i * 3 + 1) % count);
        lane.copy = count > 1 ? 0.35f : 0.8f;

        // It breaks out of the ground at the target
        lane.eruption = count > 1 ? 8 : 20;
        lane.is_ground = true;
        const f32 side = count > 1 ? (f32) i - 0.5f * (f32) (count - 1) : 0.0f;
        lane.from = { (0.3f + growth) * side, 0.0f, 0.5f };
        lane.to = {
            (0.9f + 2.0f * growth) * side,
            0.0f,
            distance + (count > 1 ? particle_spell_random(lane.hash, 1, -0.7f, 0.7f) : 0.0f)
        };
        particle_shape_lane_add(spell, cast, &lane);
    }
}

inline
void particle_shape_ground_beam(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 start = 0.3f;
    const f32 age = cast->age - start;
    const f32 duration = oms_max(state->life - start - 0.7f, 0.2f);
    if (age < 0.0f) {
        particle_skill_ring(spell, { 0.0f, 0.04f, 0.4f }, 0.6f, cast->age, start);

        return;
    }

    // The ground glows or is torn open along the whole way
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    const f32 reach = oms_max(distance * particle_spell_ramp(age, 0.0f, 0.3f), 0.5f);

    // A reversed one grows out of the target
    const bool is_reversed = particle_skill_is_reversed(state);
    const f32 near_end = is_reversed ? oms_max(distance - reach, 0.3f) : 0.3f;
    const f32 far_end = is_reversed ? distance + 0.1f : reach;
    const f32 fade = 1.0f - particle_spell_ramp(age, duration, duration + 0.6f);
    particle_spell_pen(spell, 1.0f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.0f : 0.25f);
    particle_spell_segment(
        spell,
        { 0.0f, PARTICLE_SPELL_GROUND, near_end },
        { 0.0f, PARTICLE_SPELL_GROUND, far_end },
        0.4f * wide,
        0.8f * fade,
        PARTICLE_SPRITE_STRIP
    );
    if (state->flags & PARTICLE_EMITTER_FLAG_GLOW) {
        particle_spell_pen(spell, 0.2f, 1.2f);
        particle_spell_segment(
            spell,
            { 0.0f, 0.1f, near_end + 0.1f },
            { 0.0f, 0.1f, far_end },
            0.14f * wide * (1.0f + 0.15f * particle_wave(spell->time, 6.0f, 0.0f)),
            fade
        );
    }

    // Every place of the line breaks out again + again as long as the beam is active
    const f32 period = 0.6f;
    const int32 count = oms_clamp((int32) (distance / 0.6f), 3, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const f32 place = ((f32) i + 0.7f) / (f32) count;
        // The eruptions of a reversed one are waves that run to the figure
        const f32 random = particle_random(cast->hash, (uint32) i + 20U);
        const f32 wave = is_reversed ? PARTICLE_SHAPE_GROUND_DRAIN_TIME * (1.0f - place) + 0.1f * period * random : 0.0f;
        const f32 own = age - (is_reversed ? wave : 0.3f * place + period * random * 0.5f);
        const int32 round = (int32) floorf(own / period);
        if (own < 0.0f || (f32) round * period + wave > duration) {
            continue;
        }

        const uint32 h = particle_spell_hash(cast->hash, i + 60 + 100 * round);
        particle_shape_eruption(
            spell,
            element,
            { wide * particle_spell_random(h, 1, -0.2f, 0.2f), 0.0f, distance * place },
            0.32f * wide,
            state->height * tall * particle_spell_random(h, 2, 0.6f, 1.0f),
            element == PARTICLE_ELEMENT_BLADES ? 2 : 5,
            h,
            own - (f32) round * period,
            period
        );
    }
    const f32 hit = is_reversed ? 0.0f : 0.3f;
    if (age >= hit) {
        particle_shape_hit_add(
            spell,
            0,
            { 0.0f, 0.3f, distance },
            0.0f,
            { 0.0f, 0.0f, is_reversed ? -1.0f : 1.0f },
            start + hit,
            cast->hash
        );
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(
            spell,
            { 0.0f, 0.0f, distance },
            state->spread,
            cast->hash,
            age - hit,
            state->life - start - hit,
            0.5f
        );
    }
}

inline
void particle_shape_ground_cone(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 rows = oms_min(particle_shape_parts(state), 8);
    const f32 fade = particle_skill_fade(cast, 0.7f);
    particle_spell_pen(spell, 0.7f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.9f : 0.5f);
    particle_spell_ground(
        spell,
        { 0.0f, PARTICLE_SPELL_GROUND, 0.0f },
        distance,
        0.0f,
        0.0f,
        0.6f * fade * particle_spell_ramp(cast->age, 0.0f, 0.2f),
        PARTICLE_SPRITE_WARNING_CONE
    );

    // One row after the other from the figure to the end or back, half of the angle is the one of the flying cone
    const f32 half = 0.42f;
    const bool is_reversed = particle_skill_is_reversed(state);
    for (int32 row = 0; row < rows; ++row) {
        const f32 place = ((f32) row + 0.8f) / (f32) rows;
        const f32 radius = distance * place;
        const int32 count = oms_max((int32) (2.0f * half * radius / 0.8f + 0.5f), 1);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, row * 32 + i + 60);
            const f32 angle = half * (((f32) i + 0.5f) / (f32) count * 2.0f - 1.0f)
                + particle_spell_random(h, 1, -0.05f, 0.05f);
            particle_shape_eruption(
                spell,
                element,
                vec3_cylindrical(angle, radius * particle_spell_random(h, 2, 0.94f, 1.04f), 0.0f),
                0.42f,
                state->height * (0.5f + 0.6f * place),
                element == PARTICLE_ELEMENT_BLADES ? 3 : 5,
                h,
                cast->age - PARTICLE_SHAPE_CAST_TIME
                    - distance / (PARTICLE_SHAPE_RUN_SPEED * particle_skill_speed(state)) * (is_reversed ? 1.0f - place : place)
                    - 0.06f * particle_random(h, 3),
                1.6f
            );
        }
    }
    for (int32 i = 0; i < 3 && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 start = 0.6f + 0.15f * (f32) i;
        particle_shape_spawn(
            spell, vec3_cylindrical(0.3f * (f32) (i - 1), distance * (i == 1 ? 0.95f : 0.7f), 0.0f), state->spread,
            particle_spell_hash(cast->hash, i + 400), cast->age - start, state->life - start, 0.4f
        );
    }
}

/**
 * Element that runs over the ground into one direction + its hit
 *
 * @param ParticleSpell*            spell       Spell
 * @param const ParticleSpellPart*  cast        Cast of the shape
 * @param int32                     index       Number of the direction
 * @param f32                       yaw         Direction [rad]
 * @param f32                       distance    [world units]
 * @param f32                       start       Time since the cast [s]
 *
 * @return void
 */
inline
void particle_shape_ground_ray(
    ParticleSpell* const __restrict spell,
    const ParticleSpellPart* const __restrict cast,
    int32 index,
    f32 yaw,
    f32 distance,
    f32 start
) NO_EXCEPT
{
    ParticleShapeLane lane = {};
    lane.index = index;
    lane.count = particle_shape_parts(spell->state);
    lane.hash = particle_spell_hash(cast->hash, index + 60);
    lane.start = start;
    lane.copy = 0.25f;
    lane.is_ground = true;
    lane.from = vec3_cylindrical(yaw, 0.6f, 0.0f);
    lane.to = vec3_cylindrical(yaw, distance, 0.0f);

    // Every second one is the own effect of the skill if it can run away from the figure
    if ((index & 1)
        && PARTICLE_SKILL_LOOKS[spell->state->variant].place == PARTICLE_SKILL_PLACE_FORWARD
        && !particle_skill_has_way(spell->state)
    ) {
        ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, index));
        particle_shape_forward(
            own,
            yaw,
            distance,
            0.3f,
            lane.hash,
            cast->age - start,
            spell->state->life - start,
            0.4f
        );
        particle_shape_element_end(spell, own);
    }
    particle_shape_lane_add(spell, cast, &lane);
}

inline
void particle_shape_ground_fan(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance) NO_EXCEPT
{
    const int32 count = particle_shape_parts(spell->state);
    for (int32 i = 0; i < count; ++i) {
        const f32 yaw = count > 1 ? PARTICLE_SHAPE_FAN_ANGLE * ((f32) i / (f32) (count - 1) - 0.5f) : 0.0f;
        particle_shape_ground_ray(spell, cast, i, yaw, distance, PARTICLE_SHAPE_CAST_TIME);
    }
}

inline
void particle_shape_ground_ring(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const int32 count = particle_shape_parts(spell->state);
    particle_shape_circle(
        spell,
        {},
        0.9f,
        cast->age,
        0.7f * (1.0f - particle_spell_ramp(cast->t, 0.4f, 0.6f)),
        PARTICLE_SPRITE_RUNES
    );

    // All directions are hit at the same time
    const f32 start = 0.35f;

    // The lights of the ring replace the ones of its parts
    EmitterLight* const lights = spell->lights;
    if (lights && !particle_skill_has_way(spell->state)) {
        particle_shape_ring_lights(
            spell,
            element,
            0.6f,
            distance,
            0.4f,
            cast->age - start,
            particle_shape_run_time(spell, distance - 0.6f)
        );
        spell->lights = NULL;
    }
    for (int32 i = 0; i < count; ++i) {
        particle_shape_ground_ray(spell, cast, i, OMS_TWO_PI_F32 * (f32) i / (f32) count, distance, start);
    }
    spell->lights = lights;
}

#endif
