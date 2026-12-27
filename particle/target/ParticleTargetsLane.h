/**
 * Chooses the figures + walls in the way of the projectiles of a skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TARGET_PARTICLE_TARGETS_LANE_H
#define COMS_PARTICLE_TARGET_PARTICLE_TARGETS_LANE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterState.h"
#include "../shape/ParticleShapeUtils.h"
#include "../shape/ParticleSkillShape.h"
#include "../skill/ParticleSkillUtils.h"
#include "ParticleTargets.h"

/**
 * Straight way of a projectile without any figures
 *
 * @param const ParticleEmitterState*   state       Settings (PARTICLE_SHAPE_WAY_BITS)
 * @param int32                         index       Projectile of one direction
 * @param int32                         direction   Direction of the cast (ParticleSkillMirror)
 * @param v3_f32*                       from        Output: relative to the emitter without its rotation + scale [world units]
 * @param v3_f32*                       to          Output
 *
 * @return void
 */
inline
void particle_lane_line(
    const ParticleEmitterState* const __restrict state,
    int32 index,
    int32 direction,
    v3_f32* const __restrict from,
    v3_f32* const __restrict to
) NO_EXCEPT
{
    const int32 count = particle_shape_parts(state);
    const f32 distance = particle_shape_distance(state);
    f32 yaw = particle_skill_direction(state, direction);
    f32 side = 0.0f;
    if (particle_skill_is_shape(
        state,
        PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_FAN) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_FAN)
    )) {
        yaw += count > 1 ? PARTICLE_SHAPE_FAN_ANGLE * ((f32) index / (f32) (count - 1) - 0.5f) : 0.0f;
    } else if (particle_skill_is_shape(state, PARTICLE_SHAPE_ROUND_BITS)) {
        yaw += OMS_TWO_PI_F32 * (f32) index / (f32) count;
    } else {
        side = (f32) index - 0.5f * (f32) (count - 1);
    }

    f32 sin_a;
    f32 cos_a;
    SINCOSF(yaw, sin_a, cos_a);
    *from = { 0.35f * side * cos_a, PARTICLE_SKILL_CHEST, -0.35f * side * sin_a };
    *to = { sin_a * distance + 0.55f * side * cos_a, PARTICLE_SKILL_CHEST, cos_a * distance - 0.55f * side * sin_a };
}

/**
 * Removes all ways, has to be called before the walls are added
 *
 * @param ParticleTargets* targets Targets
 *
 * @return void
 */
inline
void particle_targets_lanes_clear(ParticleTargets* const targets) NO_EXCEPT
{
    memset(targets->lanes, PARTICLE_TARGET_NONE, sizeof(targets->lanes));
    memset(targets->wall_counts, 0, sizeof(targets->wall_counts));
}

/**
 * Adds a wall a projectile bounces off
 *
 * @param ParticleTargets*  targets     Targets
 * @param int32             lane        Index of the way
 * @param const f32*        point       Center of the projectile when it touches the wall, relative to the position of the emitter [world units]
 *
 * @return void
 */
inline
void particle_targets_lane_wall_add(ParticleTargets* const __restrict targets, int32 lane, const f32 point[3]) NO_EXCEPT
{
    if (targets->wall_counts[lane] < PARTICLE_LANE_WALLS_MAX) {
        memcpy(targets->points[lane][targets->wall_counts[lane]++], point, sizeof(targets->points[0][0]));
    }
}

/**
 * Next figure a homing projectile flies to
 *
 * @param const ParticleTargets*    targets Targets
 * @param const f32*                from    Position [world units]
 * @param f32                       range   [world units]
 * @param const int32*              used    Number of projectiles that already fly to a figure
 * @param uint32                    taken   Figures the projectile has already hit (1 << index)
 *
 * @return int32 Index in targets, -1 = nobody
 */
inline
int32 particle_targets_nearest(
    const ParticleTargets* const __restrict targets,
    const f32 from[3],
    f32 range,
    const int32 used[PARTICLE_TARGETS_MAX],
    uint32 taken
) NO_EXCEPT
{
    int32 best = -1;
    f32 best_distance2 = range * range;
    for (int32 k = 0; k < targets->count; ++k) {
        const f32 distance2 = vec3_distance2(targets->targets[k].position, from);
        if (((taken >> k) & 1U) || distance2 > range * range) {
            continue;
        }

        if (best < 0 || used[k] < used[best] || (used[k] == used[best] && distance2 < best_distance2)) {
            best = k;
            best_distance2 = distance2;
        }
    }

    return best;
}

/**
 * Chooses the way of a projectile: the figures it flies through or turns to + the walls it bounces off
 *
 * @param ParticleTargets*              targets     Targets with the walls of this way
 * @param const ParticleEmitterState*   state       Settings (PARTICLE_SHAPE_WAY_BITS)
 * @param int32                         lane        Index of the way
 * @param const f32*                    position    Position of the emitter [world units]
 * @param const f32*                    from        Start of the way, relative to the position of the emitter [world units]
 * @param const f32*                    to          End after all walls, relative to the position of the emitter [world units]
 * @param f32                           scale       Scale of the emitter
 * @param int32*                        used        Number of projectiles that fly to a figure (updated)
 *
 * @return void
 */
inline
void particle_targets_lane_choose(
    ParticleTargets* const __restrict targets, const ParticleEmitterState* const __restrict state, int32 lane,
    const f32 position[3], const f32 from[3], const f32 to[3], f32 scale, int32 used[PARTICLE_TARGETS_MAX]
) NO_EXCEPT
{
    byte* const steps = targets->lanes[lane];
    const int32 stops = oms_min((int32) state->skill.pierce, PARTICLE_SKILL_PIERCE_MAX) + 1;
    uint32 taken = 0;
    int32 count = 0;
    if (state->skill.homing > 0.0f) {
        // The first one has to be close to the original way, otherwise all projectiles would fly to the figure next to the caster
        f32 at[3];
        for (int32 i = 0; i < 3; ++i) {
            at[i] = position[i] + from[i] + 0.7f * (to[i] - from[i]);
        }
        at[1] = position[1];

        f32 range = (PARTICLE_SKILL_HOMING_REACH - 0.7f) * particle_shape_distance(state) * scale
            + PARTICLE_SKILL_HOMING_REACH_MIN * scale;
        while (count < stops) {
            const int32 next = particle_targets_nearest(targets, at, range, used, taken);
            if (next < 0) {
                break;
            }

            steps[count++] = (byte) next;
            taken |= 1U << next;
            ++used[next];
            memcpy(at, targets->targets[next].position, sizeof(at));
            range = PARTICLE_SKILL_HOMING_JUMP * scale;
        }
        if (count) {
            return;
        }
    }

    const int32 walls = targets->wall_counts[lane];
    memcpy(targets->points[lane][walls], to, sizeof(targets->points[0][0]));
    for (int32 leg = 0; leg <= walls; ++leg) {
        const f32* const a = leg ? targets->points[lane][leg - 1] : from;
        const f32* const b = targets->points[lane][leg];
        const f32 x = b[0] - a[0];
        const f32 z = b[2] - a[2];
        const f32 length2 = oms_max(x * x + z * z, 0.0001f);

        // One figure after the other along this part of the way
        f32 last = 0.0f;
        while (true) {
            int32 next = -1;
            f32 next_way = 1.0f;
            for (int32 k = 0; k < targets->count; ++k) {
                const f32 fx = targets->targets[k].position[0] - position[0] - a[0];
                const f32 fz = targets->targets[k].position[2] - position[2] - a[2];
                const f32 way = (fx * x + fz * z) / length2;
                const f32 side = fx * z - fz * x;
                if (((taken >> k) & 1U) || way < last || way > next_way
                    || side * side > PARTICLE_LANE_WIDTH * PARTICLE_LANE_WIDTH * scale * scale * length2
                    || fabsf(targets->targets[k].position[1] - position[1]) > 2.0f * scale
                ) {
                    continue;
                }
                next = k;
                next_way = way;
            }
            if (next < 0) {
                break;
            }

            taken |= 1U << next;
            last = next_way;
            steps[count++] = (byte) next;
            if (count - leg >= stops) {
                return;
            }
        }
        steps[count++] = (byte) (PARTICLE_LANE_POINT + leg);
    }
}

#endif
