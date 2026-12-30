/**
 * Parts of the shapes at the ground: spawned skills, circles + things that run over the ground
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_SPAWN_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_SPAWN_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillCreate.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeUtils.h"
#include "ParticleSkillShape.h"

/**
 * Small copy of the own effect of the skill or, if it can't be used there, the element comes out of the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param uint32            hash        Seed
 * @param f32               age         Time since its start [s]
 * @param f32               life        Longest duration [s]
 * @param f32               amount      Factor of the parts of the skill
 *
 * @return void
 */
inline
void particle_shape_spawn(
    ParticleSpell* const spell,
    v3_f32 position,
    f32 radius,
    uint32 hash,
    f32 age,
    f32 life,
    f32 amount
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const int32 skill = spell->state->variant;
    if (!particle_skill_is_spawnable(skill)) {
        particle_shape_eruption(
            spell,
            particle_skill_element(spell->state),
            position,
            0.8f * radius,
            oms_clamp(1.6f * radius, 0.8f, 2.8f),
            (int32) (22.0f * oms_min(radius, 1.5f)) + 6,
            hash,
            age,
            oms_min(life, 1.8f)
        );

        return;
    }

    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SKILL, skill, hash);
    state->life = oms_min(state->life, life);
    state->burst = life;

    // More or fewer parts than usual also change the copies
    state->rate = oms_max(
        state->rate * amount * spell->detail * spell->state->rate / PARTICLE_SKILL_LOOKS[skill].rate,
        1.0f
    );
    const f32 scale = oms_clamp(radius / state->spread, 0.25f, 2.0f);
    particle_shape_part_start(spell, &part, position, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age);
    particle_spell_skill(&part.spell);
    particle_shape_element_end(spell, &part.spell);
}

/**
 * Copy of a skill that starts at the figure (PARTICLE_SKILL_PLACE_FORWARD) in another direction
 *
 * @param ParticleSpell*    spell   Spell
 * @param f32               yaw     Direction [rad]
 * @param f32               length  Way of the skill [world units]
 * @param f32               start   Distance to the figure [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               life    Longest duration [s]
 * @param f32               amount  Factor of the parts of the skill
 *
 * @return void
 */
inline
void particle_shape_forward(
    ParticleSpell* const spell,
    f32 yaw,
    f32 length,
    f32 start,
    uint32 hash,
    f32 age,
    f32 life,
    f32 amount
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    ParticleShapePart part;
    const int32 skill = spell->state->variant;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SKILL, skill, hash);
    state->skill.size = spell->state->skill.size;
    state->skill.speed = spell->state->skill.speed;
    state->life = oms_min(state->life + particle_skill_delay(state), life);
    state->burst = life;
    state->rate = oms_max(
        state->rate * amount * spell->detail * spell->state->rate / PARTICLE_SKILL_LOOKS[skill].rate,
        1.0f
    );
    state->height = length;
    // A reversed one starts at the target + looks at the figure
    const bool is_reversed = particle_skill_is_reversed(spell->state);
    particle_shape_part_start(
        spell, &part, vec3_cylindrical(yaw, is_reversed ? start + length : start, 0.0f),
        quat_axis_angle({ 0.0f, 1.0f, 0.0f }, is_reversed ? yaw + OMS_PI_F32 : yaw), 1.0f, age
    );
    particle_spell_skill_own(&part.spell, false);
    particle_shape_element_end(spell, &part.spell);
}

/**
 * Circle on the ground that shows the area
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param f32               age         Time since the cast [s]
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       PARTICLE_SPRITE_WARNING_CIRCLE or PARTICLE_SPRITE_RUNES
 *
 * @return void
 */
inline
void particle_shape_circle(
    ParticleSpell* const spell,
    v3_f32 position,
    f32 radius,
    f32 age,
    f32 alpha,
    ParticleSprite shape
) NO_EXCEPT
{
    particle_spell_pen(spell, 0.7f, (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.0f : 0.5f);
    position.y += PARTICLE_SPELL_GROUND;
    particle_spell_ground(
        spell, position, radius * (0.6f + 0.4f * anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.3f))),
        shape == PARTICLE_SPRITE_RUNES ? 0.5f * age : 0.0f, 0.0f, alpha, shape
    );
}

// Light in the hands of the figure before something leaves them
inline
void particle_shape_charge(ParticleSpell* const spell, f32 age, f32 end) NO_EXCEPT
{
    if (age >= end + 0.2f) {
        return;
    }

    const f32 power = age < end ? 0.4f + 0.6f * age / end : 1.0f - (age - end) / 0.2f;
    particle_spell_pen(spell, 0.4f, 1.2f);
    particle_spell_glow(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.3f }, 0.32f * power, 0.8f * power);
    if (!particle_element_is_matter(particle_skill_element(spell->state))) {
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.4f }, 0.5f * power);
    }
}

// Time an element needs to run over the ground [s]
FORCE_INLINE
f32 particle_shape_run_time(const ParticleSpell* const spell, f32 length) NO_EXCEPT
{
    return particle_shape_way_time(length, PARTICLE_SHAPE_RUN_SPEED, particle_skill_speed(spell->state));
}

/**
 * Element that runs over the ground, it comes out of the ground along its way
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            from    Ground, relative to the figure [world units]
 * @param v3_f32            to      Ground, relative to the figure [world units]
 * @param f32               height  Height at the end of the way [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 *
 * @return void
 */
inline
void particle_shape_runner(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 from,
    v3_f32 to,
    f32 height,
    uint32 hash,
    f32 age
) NO_EXCEPT
{
    const v3_f32 way = { to.x - from.x, 0.0f, to.z - from.z };
    const f32 length = oms_max(sqrtf(way.x * way.x + way.z * way.z), 0.1f);
    const f32 run = particle_shape_run_time(spell, length);
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    if (age < 0.0f || age >= run + PARTICLE_SHAPE_RUN_TRACE) {
        return;
    }

    const v3_f32 direction = { way.x / length, 0.0f, way.z / length };
    const v3_f32 head = vec3_fma(from, direction, length * particle_spell_ramp(age, 0.0f, run));
    const v3_f32 tail = vec3_fma(
        from,
        direction,
        length * particle_spell_ramp(age, 0.4f * run, run + PARTICLE_SHAPE_RUN_TRACE)
    );
    particle_spell_pen(spell, 0.6f, (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.1f : 0.4f);
    particle_spell_segment(
        spell,
        { tail.x, PARTICLE_SPELL_GROUND, tail.z },
        { head.x, PARTICLE_SPELL_GROUND, head.z },
        0.16f * wide,
        0.8f,
        PARTICLE_SPRITE_STRIP
    );

    // The ones in all directions are visible at the same time, therefore they have fewer pieces
    const int32 pieces = element == PARTICLE_ELEMENT_BLADES
        ? 2
        : (spell->state->skill.shape == PARTICLE_SHAPE_GROUND_RING ? 3 : PARTICLE_SHAPE_ERUPTION_SMALL);
    const int32 count = oms_clamp((int32) ceilf(length / 0.8f), 1, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 300);
        const f32 place = ((f32) i + 1.0f) / (f32) (count + 1);
        const v3_f32 side = vec3_cylindrical(OMS_TWO_PI_F32 * particle_random(h, 1), 0.14f * wide, 0.0f);
        const v3_f32 position = vec3_fma(from, direction, length * place);
        particle_shape_eruption(
            spell,
            element,
            { position.x + side.x, 0.0f, position.z + side.z },
            0.34f * wide,
            height * tall * (0.55f + 0.35f * place),
            pieces,
            h,
            age - run * place,
            PARTICLE_SHAPE_RUN_TRACE
        );
    }
    if (age >= run) {
        return;
    }

    // Wave in front, it throws pieces to both sides
    particle_spell_pen(spell, 0.3f, (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.2f : 0.6f);
    particle_spell_glow(spell, { head.x, 0.2f * wide, head.z }, 0.45f * wide, 0.8f);
    for (int32 i = 0; i < 6; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 400);
        const f64 rounds = (f64) age * 5.0 + (f64) particle_random(h, 1);
        const f32 t = (f32) (rounds - floor(rounds));
        const f32 side = (i & 1 ? -1.0f : 1.0f) * (0.1f + 0.45f * t) * wide;
        const v3_f32 position = {
            head.x + side * direction.z - 0.4f * t * direction.x,
            0.1f + 1.6f * tall * t * (1.0f - t),
            head.z - side * direction.x - 0.4f * t * direction.z
        };
        particle_shape_piece(
            spell,
            element,
            position,
            { 0.0f, 1.0f, 0.0f },
            0.8f * spell->state->size_start,
            h,
            t,
            1.0f - t * t
        );
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { head.x, 0.4f, head.z }, 0.7f);
    }
}

#endif
