/**
 * Chooses the figures for the jumps of a skill (PARTICLE_SHAPE_CHAIN + PARTICLE_SHAPE_MULTIPLIER)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TARGET_PARTICLE_TARGETS_CHOOSE_H
#define COMS_PARTICLE_TARGET_PARTICLE_TARGETS_CHOOSE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterState.h"
#include "../shape/ParticleShapeUtils.h"
#include "ParticleTarget.h"
#include "ParticleTargets.h"

/**
 * Adds a figure, if there are too many only the nearest ones remain
 *
 * @param ParticleTargets*      targets Targets, sorted by the distance to the center
 * @param const ParticleTarget* target  New figure
 * @param const f32*            center  Position the distances are measured from [world units]
 * @param f32                   range   Figures that are farther away are ignored [world units]
 *
 * @return void
 */
inline
void particle_targets_add(
    ParticleTargets* const __restrict targets,
    const ParticleTarget* const __restrict target,
    const f32 center[3],
    f32 range
) NO_EXCEPT
{
    const f32 distance2 = vec3_distance2(target->position, center);
    if (distance2 > range * range) {
        return;
    }

    int32 index = targets->count;
    while (index && vec3_distance2(targets->targets[index - 1].position, center) > distance2) {
        --index;
    }
    if (index >= PARTICLE_TARGETS_MAX) {
        return;
    }

    targets->count = oms_min(targets->count + 1, PARTICLE_TARGETS_MAX);
    memmove(
        &targets->targets[index + 1],
        &targets->targets[index],
        sizeof(targets->targets[0]) * (size_t) (targets->count - index - 1)
    );
    targets->targets[index] = *target;
}

/**
 * Chooses the figure of every hit, the nearest one that was hit the fewest times
 *
 * A chain hits everybody only once. The multiplied projectiles can come back to a figure but they never hit the same one twice in a row
 * + the ones that come out of the same hit have different targets.
 *
 * @param ParticleTargets*              targets     Targets (particle_targets_add)
 * @param int32                         direction   Direction of the cast, nobody in the range of its first hit = the first hit is PARTICLE_TARGET_NONE
 * @param const ParticleEmitterState*   state   Settings (PARTICLE_SHAPE_JUMPING_BITS)
 * @param const f32*                    aim     Position in front of the figure where the first target is expected [world units]
 * @param f32                           jump    Max. distance between two hits [world units]
 *
 * @return void
 */
inline
void particle_targets_choose(
    ParticleTargets* const __restrict targets,
    int32 direction,
    const ParticleEmitterState* const __restrict state,
    const f32 aim[3],
    f32 jump
) NO_EXCEPT
{
    byte* const hits = targets->hits[direction];
    const int32 count = particle_shape_hits(state);
    const int32 multiplier = particle_shape_multiplier(state);
    int32 used[PARTICLE_TARGETS_MAX] = {};
    memset(hits, PARTICLE_TARGET_NONE, sizeof(targets->hits[0]));
    for (int32 i = 0; i < count; ++i) {
        const int32 parent = i ? hits[(i - 1) / multiplier] : (int32) PARTICLE_TARGET_NONE;
        if (i && parent == PARTICLE_TARGET_NONE) {
            continue;
        }

        const f32* const from = i ? targets->targets[parent].position : aim;
        int32 best = PARTICLE_TARGET_NONE;
        f32 best_distance2 = 0.0f;

        // Targets of the projectiles that come out of the same hit
        uint32 taken = 0;
        for (int32 k = i ? (i - 1) / multiplier * multiplier + 1 : i; k < i; ++k) {
            taken |= hits[k] == PARTICLE_TARGET_NONE ? 0U : 1U << hits[k];
        }

        for (int32 k = 0; k < targets->count; ++k) {
            const f32 distance2 = vec3_distance2(targets->targets[k].position, from);
            if (k == parent || distance2 > jump * jump || (multiplier == 1 && used[k]) || ((taken >> k) & 1U)) {
                continue;
            }

            if (best == PARTICLE_TARGET_NONE
                || used[k] < used[best]
                || (used[k] == used[best] && distance2 < best_distance2)
            ) {
                best = k;
                best_distance2 = distance2;
            }
        }

        if (best != PARTICLE_TARGET_NONE) {
            hits[i] = (byte) best;
            ++used[best];
        }
    }
}

#endif
