/**
 * Values of a skill that only depend on its settings: size, speed, delays, repeats, directions
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_UTILS_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterState.h"
#include "../ParticleKind.h"
#include "../shape/ParticleShapeLook.h"
#include "../shape/ParticleShapeUtils.h"
#include "../shape/ParticleSkillShape.h"
#include "ParticleSkill.h"
#include "ParticleSkillFlag.h"
#include "ParticleSkillLook.h"
#include "ParticleSkillMirror.h"
#include "ParticleSkillPlace.h"
#include "ParticleSkillSettings.h"

/**
 * Factor of the diameter of the projectiles + of the thickness of the beams of a skill
 *
 * The effects around the body of a figure, the trail + the aura can't be changed
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32
 */
inline
f32 particle_skill_scale(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->variant >= PARTICLE_SKILL_COUNT) {
        return 1.0f;
    }

    const f32 power = 1.0f
        + PARTICLE_SKILL_CHARGE_POWER * oms_clamp(state->skill.charge, 0.0f, PARTICLE_SKILL_CHARGE_MAX);
    const f32 size = oms_clamp(
        (state->skill.size > 0.0f ? state->skill.size : 1.0f) * power,
        PARTICLE_SKILL_SIZE_MIN,
        PARTICLE_SKILL_SIZE_MAX
    );
    if (!state->skill.shape || state->skill.shape >= PARTICLE_SHAPE_COUNT) {
        return PARTICLE_SKILL_LOOKS[state->variant].has_figure ? 1.0f : size;
    }
    if (state->skill.shape == PARTICLE_SHAPE_TRAIL || state->skill.shape == PARTICLE_SHAPE_AURA) {
        return 1.0f;
    }

    return ((PARTICLE_SHAPE_FLYING_BITS | PARTICLE_SHAPE_SKY_BITS | PARTICLE_SHAPE_RUNNING_BITS | PARTICLE_SHAPE_BEAM_BITS) >> state->skill.shape) & 1U
        ? size : oms_min(size, PARTICLE_SKILL_PIECE_SIZE_MAX);
}

// Factor of the speed of everything that flies or runs to the target of a skill
FORCE_INLINE
f32 particle_skill_speed(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.speed > 0.0f
        ? oms_clamp(state->skill.speed, PARTICLE_SKILL_SPEED_MIN, PARTICLE_SKILL_SPEED_MAX)
        : 1.0f;
}

/**
 * Additional time a skill needs because its parts are slower than usual, the hit at the target has the same duration as before
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32 [s]
 */
inline
f32 particle_skill_delay(const ParticleEmitterState* const state) NO_EXCEPT
{
    const f32 factor = particle_skill_speed(state);
    if (factor >= 1.0f || state->variant >= PARTICLE_SKILL_COUNT || state->skill.shape >= PARTICLE_SHAPE_COUNT) {
        return 0.0f;
    }

    // The way of the own effect is a part of its duration
    const f32 slower = 1.0f / factor - 1.0f;
    if (!state->skill.shape) {
        return PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD ? state->life * slower : 0.0f;
    }

    // Several ones don't hit exactly the same place, the ones from the sky fly diagonally
    const uint32 shape = 1U << state->skill.shape;
    const f32 distance = particle_shape_distance(state);
    f32 length = distance + 0.7f;
    f32 speed = PARTICLE_SHAPE_SPEED;
    if (shape & PARTICLE_SHAPE_SKY_BITS) {
        length = 1.1f * state->height;
    } else if ((shape & PARTICLE_SHAPE_RUNNING_BITS) || state->skill.shape == PARTICLE_SHAPE_GROUND_CONE) {
        speed = PARTICLE_SHAPE_RUN_SPEED;
    } else if (state->skill.shape == PARTICLE_SHAPE_LINE) {
        return PARTICLE_SHAPE_LINE_TIME * slower;
    } else if (state->skill.shape == PARTICLE_SHAPE_NOVA) {
        return distance / PARTICLE_SHAPE_NOVA_SPEED * slower;
    } else if (!(shape & PARTICLE_SHAPE_FLYING_BITS)) {
        return 0.0f;
    }

    return particle_shape_way_time(length, speed, factor) - particle_shape_way_time(length, speed, 1.0f);
}

FORCE_INLINE
bool particle_skill_is_shape(const ParticleEmitterState* const state, uint32 bits) NO_EXCEPT
{
    return state->kind == PARTICLE_SKILL
        && state->skill.shape < PARTICLE_SHAPE_COUNT
        && ((bits >> state->skill.shape) & 1U);
}

// Does the skill flow from the target to the figure?
FORCE_INLINE
bool particle_skill_is_reversed(const ParticleEmitterState* const state) NO_EXCEPT
{
    return (state->skill.flags & PARTICLE_SKILL_FLAG_REVERSED) && particle_skill_is_shape(state, PARTICLE_SHAPE_REVERSE_BITS);
}

// Do the projectiles fly back to the figure after the last hit? The reversed ones already end there
FORCE_INLINE
bool particle_skill_is_returning(const ParticleEmitterState* const state) NO_EXCEPT
{
    return (state->skill.flags & PARTICLE_SKILL_FLAG_RETURNING) && !particle_skill_is_reversed(state);
}

// Time the projectiles circle around the figure before they fly away, the reversed ones start at the target [s]
FORCE_INLINE
f32 particle_skill_orbit(const ParticleEmitterState* const state) NO_EXCEPT
{
    return particle_skill_is_reversed(state) ? 0.0f : oms_clamp(state->skill.orbit, 0.0f, PARTICLE_SKILL_ORBIT_MAX);
}

// Do the projectiles leave the straight way to the target?
inline
bool particle_skill_has_way(const ParticleEmitterState* const state) NO_EXCEPT
{
    const ParticleSkillSettings* const skill = &state->skill;
    if (!particle_skill_is_shape(state, PARTICLE_SHAPE_WAY_BITS)) {
        return false;
    }

    return skill->pierce || particle_skill_is_returning(state) || skill->homing > 0.0f
        || (particle_skill_is_shape(state, PARTICLE_SHAPE_LANE_BITS)
            && (skill->bounces || particle_skill_orbit(state) > 0.0f || (skill->path && skill->swing > 0.0f))
        );
}

// Does the way depend on the figures or walls around the skill? The owner has to set ParticleEmitter::targets
inline
bool particle_skill_has_targets(const ParticleEmitterState* const state) NO_EXCEPT
{
    return particle_shape_is_jumping(state) || (particle_skill_has_way(state)
        && (state->skill.pierce
            || state->skill.homing > 0.0f
            || (state->skill.bounces && particle_skill_is_shape(state, PARTICLE_SHAPE_LANE_BITS))
        ));
}

/**
 * Number of directions a skill is cast into
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return int32 1 - PARTICLE_SKILL_DIRECTIONS_MAX
 */
inline
int32 particle_skill_directions(const ParticleEmitterState* const state) NO_EXCEPT
{
    // The own effect only has a direction if it starts at the figure
    if (particle_skill_is_shape(state, PARTICLE_SHAPE_ROUND_BITS)
        || (!state->skill.shape && PARTICLE_SKILL_LOOKS[state->variant].place != PARTICLE_SKILL_PLACE_FORWARD)
    ) {
        return 1;
    }

    switch (state->skill.mirror) {
        case PARTICLE_MIRROR_BACK: return 2;
        case PARTICLE_MIRROR_SIDES: return 3;
        case PARTICLE_MIRROR_ALL: return 4;
        default: return 1;
    }
}

// Angle of a direction, the first one is always the one of the figure [rad]
FORCE_INLINE
f32 particle_skill_direction(const ParticleEmitterState* const state, int32 index) NO_EXCEPT
{
    if (state->skill.mirror == PARTICLE_MIRROR_SIDES) {
        return index ? (index == 1 ? 0.5f : -0.5f) * OMS_PI_F32 : 0.0f;
    }

    return (state->skill.mirror == PARTICLE_MIRROR_BACK ? 1.0f : 0.5f) * OMS_PI_F32 * (f32) index;
}

/**
 * Time between two starts of a channeled skill
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32 0 = it isn't started again, it only lasts longer [s]
 */
inline
f32 particle_skill_interval(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->skill.channel <= 0.0f || particle_skill_is_shape(state, PARTICLE_SHAPE_LASTING_BITS)) {
        return 0.0f;
    }
    if (particle_skill_is_shape(
        state,
        PARTICLE_SHAPE_WAY_BITS | PARTICLE_SHAPE_JUMPING_BITS | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SKY_PROJECTILE)
    )) {
        return PARTICLE_SKILL_CHANNEL_INTERVAL;
    }

    const f32 life = PARTICLE_SHAPE_LOOKS[state->skill.shape].life;

    return 0.5f * (life > 0.0f ? life : PARTICLE_SKILL_LOOKS[state->variant].life);
}

// Number of starts of a channeled skill
FORCE_INLINE
int32 particle_skill_waves(const ParticleEmitterState* const state) NO_EXCEPT
{
    const f32 interval = particle_skill_interval(state);

    return interval > 0.0f ? 1 + (int32) (oms_min(state->skill.channel, PARTICLE_SKILL_CHANNEL_MAX) / interval) : 1;
}

FORCE_INLINE
f32 particle_skill_repeat_delay(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.repeat_delay > 0.0f
        ? oms_min(state->skill.repeat_delay, PARTICLE_SKILL_REPEAT_DELAY_MAX)
        : PARTICLE_SKILL_REPEAT_DELAY;
}

// The projectile sticks to the target before it explodes [s]
FORCE_INLINE
f32 particle_skill_fuse(const ParticleEmitterState* const state) NO_EXCEPT
{
    return oms_clamp(state->skill.fuse, 0.0f, PARTICLE_SKILL_FUSE_MAX);
}

// Something with a fuse always explodes, at least in the area of the hit [world units]
FORCE_INLINE
f32 particle_skill_explosion(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.explosion > 0.0f
        ? oms_min(
            state->skill.explosion,
            PARTICLE_SKILL_EXPLOSION_MAX
        ) : (state->skill.fuse > 0.0f ? 1.2f * state->spread : 0.0f);
}

// ParticleSkill that starts at every hit, -1 = none
FORCE_INLINE
int32 particle_skill_second(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.second_skill <= PARTICLE_SKILL_COUNT ? (int32) state->skill.second_skill - 1 : -1;
}

/**
 * Time from the last hits until everything that happens there is over
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32 [s]
 */
inline
f32 particle_skill_hit_time(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (!particle_skill_is_shape(state, PARTICLE_SHAPE_HIT_BITS)) {
        return 0.0f;
    }

    const int32 second = particle_skill_second(state);
    f32 time = particle_skill_explosion(state) > 0.0f ? PARTICLE_SKILL_EXPLOSION_TIME : 0.0f;
    time = state->skill.push != 0.0f ? oms_max(time, PARTICLE_SKILL_PUSH_TIME) : time;
    time = oms_max(time, oms_min(state->skill.ground_time, PARTICLE_SKILL_GROUND_MAX));
    time = second >= 0 ? oms_max(time, PARTICLE_SKILL_LOOKS[second].life) : time;

    return time + particle_skill_fuse(state);
}

/**
 * Time between the start of a cast + the start of its last repetition
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32 [s]
 */
inline
f32 particle_skill_cast_time(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (particle_skill_is_shape(state, PARTICLE_SHAPE_ENDLESS_BITS)) {
        return 0.0f;
    }

    return oms_clamp(state->skill.charge, 0.0f, PARTICLE_SKILL_CHARGE_MAX)
        + (f32) (particle_skill_waves(state) - 1) * particle_skill_interval(state)
        + (f32) oms_min((int32) state->skill.repeats, PARTICLE_SKILL_REPEATS_MAX) * particle_skill_repeat_delay(state);
}

/**
 * Additional time the projectiles need for a longer way than the one to the target, the longest one because the targets aren't known here
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL with ParticleSkillShape)
 *
 * @return f32 [s]
 */
inline
f32 particle_skill_way_delay(const ParticleEmitterState* const state) NO_EXCEPT
{
    const ParticleSkillSettings* const skill = &state->skill;
    const f32 factor = particle_skill_speed(state);
    const f32 distance = particle_shape_distance(state);
    const int32 parts = particle_shape_parts(state);
    const f32 more = (f32) oms_max(parts - PARTICLE_SHAPE_LOOKS[skill->shape].parts, 0);
    if (particle_shape_is_jumping(state)) {
        // Every jump needs its own time
        const f32 jumps = (f32) particle_shape_generations(state);
        const f32 way = particle_shape_jump(state);
        const f32 back = (skill->flags & PARTICLE_SKILL_FLAG_RETURNING)
            ? particle_shape_way_time(distance + jumps * way, PARTICLE_SHAPE_SPEED, factor)
            + PARTICLE_SHAPE_JUMP_PAUSE : 0.0f;

        return jumps * (particle_shape_way_time(way, PARTICLE_SHAPE_SPEED, factor) + PARTICLE_SHAPE_JUMP_PAUSE) + back;
    }
    if (skill->shape == PARTICLE_SHAPE_SKY_PROJECTILE) {
        return more * PARTICLE_SHAPE_SKY_PAUSE;
    }

    const bool is_volley = particle_skill_is_shape(
        state, PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_PROJECTILE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_VOLLEY)
            | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_PROJECTILE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_VOLLEY)
    );
    f32 delay = is_volley ? more * PARTICLE_SHAPE_VOLLEY_PAUSE : 0.0f;
    if (!particle_skill_has_way(state)) {
        return delay;
    }

    const bool is_flying = particle_skill_is_shape(state, PARTICLE_SHAPE_LANE_BITS);
    const f32 speed = is_flying ? PARTICLE_SHAPE_SPEED : PARTICLE_SHAPE_RUN_SPEED;
    const int32 pierce = oms_min((int32) skill->pierce, PARTICLE_SKILL_PIERCE_MAX);
    const f32 legs = (f32) (pierce + 1 + (is_flying ? oms_min((int32) skill->bounces, PARTICLE_LANE_WALLS_MAX) : 0));
    const f32 length = skill->homing > 0.0f
        ? PARTICLE_SKILL_HOMING_REACH * distance + PARTICLE_SKILL_HOMING_REACH_MIN
        + (f32) pierce * PARTICLE_SKILL_HOMING_JUMP : distance + 0.7f;
    const f32 usual = particle_shape_way_time(distance + 0.7f, speed, factor);
    const f32 way = oms_max(
        oms_min(length / (speed * factor), legs * PARTICLE_SHAPE_FLIGHT_MAX / oms_min(factor, 1.0f)) + 0.05f * legs,
        usual
    );
    delay += way * (particle_skill_is_returning(state) ? 2.0f : 1.0f) - usual;
    const f32 orbit = particle_skill_orbit(state);
    if (is_flying && orbit > 0.0f) {
        delay += orbit + PARTICLE_SHAPE_ORBIT_PAUSE * (f32) parts;
    }

    return delay;
}

// Duration of one cast without its charge, repetitions + everything that happens after the last hits [s]
FORCE_INLINE
f32 particle_skill_life(const ParticleEmitterState* const prepared) NO_EXCEPT
{
    return prepared->life - particle_skill_cast_time(prepared) - particle_skill_hit_time(prepared);
}

#endif
