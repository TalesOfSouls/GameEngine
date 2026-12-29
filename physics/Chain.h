/**
 * Hanging parts of objects: a chain/string with a weight at its end or a rigid pendulum (lantern, shop sign, counterweight, ...)
 *
 * The nodes are simulated in the world (verlet integration): node 0 = pivot, then the links of the chain, the last node is the
 * center of the weight. The rest direction doesn't have to point down, gravity always does.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_CHAIN_H
#define COMS_PHYSICS_CHAIN_H

#include "../stdlib/Stdlib.h"
#include "../math/matrix/Quaternion.h"
#include "../utils/RandomUtils.h"

// Links of the chain, without the segment to the weight
#define CHAIN_LINKS_MAX 6

// Pivot + links + weight
#define CHAIN_NODES_MAX (CHAIN_LINKS_MAX + 2)

// Steps per second + max. number per frame, a longer frame slows the simulation down
#define CHAIN_STEP_RATE 120
#define CHAIN_STEPS_MAX 12
#define CHAIN_ITERATIONS 12

// Simulated time before a chain is visible for the first time, otherwise all of them would start to swing at the same time
#define CHAIN_WARMUP_STEPS 240

#define CHAIN_GRAVITY 9.81f

// Part of the speed that is lost per second (friction of the links)
#define CHAIN_DAMPING 0.5f

// Force of the air: acceleration = CHAIN_DRAG * drag / weight * speed^2 [1/units]
#define CHAIN_DRAG 0.06f

// Inverse mass of the weight relative to the one of a link
#define CHAIN_WEIGHT_MOBILITY 0.1f

// The object was moved to another place if its pivot is farther away than this [world units]
#define CHAIN_TELEPORT_DISTANCE 4.0f

struct Chain {
    // Identifies the simulation, not 0
    uint64 id;

    v3_f32 pivot;

    // Rest direction, normalized
    v3_f32 down;

    // It can only swing around this axis (hinge, e.g. shop sign), normalized, 0 = all directions
    v3_f32 axis;

    // 0 = rigid pendulum
    int32 links;
    f32 link_length;

    // End of the chain -> center of the weight
    f32 body_length;

    // Coefficients, 1.0 = lantern: a heavy part with a small area is hardly affected by the wind
    f32 weight;
    f32 drag;

    // Factor of the wind speed, 0 = protected
    f32 wind;

    // Max. angle to the rest direction [radians]
    f32 angle;
};

struct ChainSimulation {
    uint64 id;
    f64 time;
    int64 step;
    int32 nodes;

    // Part of the next step that has already passed
    f32 blend;
    v3_f32 position[CHAIN_NODES_MAX];
    v3_f32 previous[CHAIN_NODES_MAX];
};

/**
 * Finds the simulation of a chain
 *
 * @param ChainSimulation*  simulations Simulations
 * @param int32             count       Number of simulations
 * @param uint64            id          Chain::id
 * @param f64               now         Time [s]
 *
 * @return ChainSimulation* The one of the chain, otherwise the oldest one that isn't used in this frame or NULL
 */
inline
ChainSimulation* chain_simulation_find(
    ChainSimulation* const simulations, int32 count, uint64 id, f64 now
) NO_EXCEPT
{
    ChainSimulation* oldest = NULL;
    for (int32 i = 0; i < count; ++i) {
        ChainSimulation* const simulation = &simulations[i];
        if (simulation->id == id) {
            return simulation;
        }

        if ((!simulation->id || simulation->time != now) && (!oldest || simulation->time < oldest->time)) {
            oldest = simulation;
        }
    }

    return oldest;
}

/**
 * Position of a node at the time of the frame, between the last two steps
 */
FORCE_INLINE
v3_f32 chain_node(const ChainSimulation* const simulation, int32 node) NO_EXCEPT
{
    const v3_f32 a = simulation->previous[node];
    const v3_f32 b = simulation->position[node];

    return {
        a.x + (b.x - a.x) * simulation->blend, a.y + (b.y - a.y) * simulation->blend, a.z + (b.z - a.z) * simulation->blend
    };
}

FORCE_INLINE
f32 chain_segment_length(const Chain* const chain, int32 segment) NO_EXCEPT
{
    return segment < chain->links ? chain->link_length : chain->body_length;
}

/**
 * Moves a node back to the length of its segment, the plane of the hinge + the max. angle
 *
 * @param const Chain*  chain   Chain
 * @param v3_f32        from    Upper node
 * @param v3_f32        to      Lower node
 * @param f32           length  Length of the segment
 *
 * @return v3_f32 Position of the lower node
 */
inline
v3_f32 chain_segment_limit(const Chain* const __restrict chain, v3_f32 from, v3_f32 to, f32 length) NO_EXCEPT
{
    v3_f32 d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const f32 across = vec3_dot(d, chain->axis);
    d = { d.x - chain->axis.x * across, d.y - chain->axis.y * across, d.z - chain->axis.z * across };

    const f32 size = sqrtf(vec3_dot(d, d));
    if (size < 1.0e-6f) {
        d = chain->down;
    } else {
        d = { d.x / size, d.y / size, d.z / size };
    }

    const f32 along = vec3_dot(d, chain->down);
    const f32 limit = cosf(chain->angle);
    if (along < limit) {
        v3_f32 side = {
            d.x - chain->down.x * along, d.y - chain->down.y * along, d.z - chain->down.z * along
        };
        const f32 side_length = sqrtf(vec3_dot(side, side));
        const f32 factor = side_length > 1.0e-6f ? sinf(chain->angle) / side_length : 0.0f;
        d = {
            chain->down.x * limit + side.x * factor,
            chain->down.y * limit + side.y * factor,
            chain->down.z * limit + side.z * factor
        };
    }

    return { from.x + d.x * length, from.y + d.y * length, from.z + d.z * length };
}

/**
 * Simulates one step of 1 / CHAIN_STEP_RATE seconds
 *
 * @param ChainSimulation*  simulation  Simulation
 * @param const Chain*      chain       Chain
 * @param v3_f32            air         Movement of the air [world units/s]
 *
 * @return void
 */
inline
void chain_step(ChainSimulation* const __restrict simulation, const Chain* const __restrict chain, v3_f32 air) NO_EXCEPT
{
    CONSTEXPR f32 dt = 1.0f / (f32) CHAIN_STEP_RATE;
    CONSTEXPR f32 damping = 1.0f - CHAIN_DAMPING * dt;
    const f32 drag = CHAIN_DRAG * chain->drag * dt / chain->weight;

    v3_f32* const position = simulation->position;
    const int32 last = chain->links + 1;
    for (int32 i = 1; i <= last; ++i) {
        v3_f32 v = {
            (position[i].x - simulation->previous[i].x) * (damping / dt),
            (position[i].y - simulation->previous[i].y) * (damping / dt),
            (position[i].z - simulation->previous[i].z) * (damping / dt)
        };

        // x / (1 + x) = implicit integration, the part can never be faster than the air
        const v3_f32 relative = { air.x - v.x, air.y - v.y, air.z - v.z };
        const f32 push = drag * sqrtf(vec3_dot(relative, relative));
        const f32 factor = push / (1.0f + push);
        v.x += relative.x * factor;
        v.y += relative.y * factor - CHAIN_GRAVITY * dt;
        v.z += relative.z * factor;

        simulation->previous[i] = position[i];
        position[i] = { position[i].x + v.x * dt, position[i].y + v.y * dt, position[i].z + v.z * dt };
    }

    // The heavy end pulls the light links straight
    for (int32 iteration = 0; iteration < CHAIN_ITERATIONS && chain->links; ++iteration) {
        for (int32 i = 0; i < last; ++i) {
            const v3_f32 d = {
                position[i + 1].x - position[i].x,
                position[i + 1].y - position[i].y,
                position[i + 1].z - position[i].z
            };
            const f32 length = sqrtf(vec3_dot(d, d));
            if (length < 1.0e-6f) {
                continue;
            }

            const f32 upper = i ? 1.0f : 0.0f;
            const f32 lower = i + 1 == last ? CHAIN_WEIGHT_MOBILITY : 1.0f;
            const f32 factor = (length - chain_segment_length(chain, i)) / (length * (upper + lower));
            position[i].x += d.x * factor * upper;
            position[i].y += d.y * factor * upper;
            position[i].z += d.z * factor * upper;
            position[i + 1].x -= d.x * factor * lower;
            position[i + 1].y -= d.y * factor * lower;
            position[i + 1].z -= d.z * factor * lower;
        }
    }

    // Exact lengths from the top to the bottom, nothing may be stretched
    for (int32 i = 0; i < last; ++i) {
        position[i + 1] = chain_segment_limit(chain, position[i], position[i + 1], chain_segment_length(chain, i));
    }
}

/**
 * Movement of the air at a time: gusts in the direction of the wind + turbulence to the side, both grow with the wind
 *
 * @param const Chain*  chain   Chain
 * @param const f32*    weather Current wind of the weather (x, z) [world units/s]
 * @param f64           time    Time [s]
 *
 * @return v3_f32 [world units/s]
 */
inline
v3_f32 chain_air(const Chain* const __restrict chain, const f32 weather[2], f64 time) NO_EXCEPT
{
    // The parts don't swing in sync
    const f64 phase = (f64) (rand_hash((uint32) chain->id) & 0xFFFF) * (OMS_TWO_PI_F64 / 65536.0);
    const f32 gust = 1.0f + 0.4f * (f32) sin(time * 1.3 + phase) + 0.25f * (f32) sin(time * 3.1 + phase * 2.0);
    const f32 side = 0.3f * (f32) sin(time * 2.1 + phase * 3.0);

    return {
        chain->wind * (weather[0] * gust - weather[1] * side),
        0.0f,
        chain->wind * (weather[1] * gust + weather[0] * side)
    };
}

/**
 * Simulates the chain up to the time of the frame
 *
 * @param ChainSimulation*  simulation  Simulation of this or another chain (starts again)
 * @param const Chain*      chain       Chain
 * @param const f32*        weather     Current wind of the weather (x, z) [world units/s]
 * @param f64               now         Time [s]
 *
 * @return void
 */
inline
void chain_update(
    ChainSimulation* const __restrict simulation, const Chain* const __restrict chain, const f32 weather[2], f64 now
) NO_EXCEPT
{
    const int32 nodes = chain->links + 2;
    const int64 step = (int64) (now * (f64) CHAIN_STEP_RATE);
    int32 steps = (int32) oms_clamp(step - simulation->step, (int64) 0, (int64) CHAIN_STEPS_MAX);

    const v3_f32 way = {
        chain->pivot.x - simulation->position[0].x,
        chain->pivot.y - simulation->position[0].y,
        chain->pivot.z - simulation->position[0].z
    };
    if (simulation->id != chain->id || simulation->nodes != nodes
        || vec3_dot(way, way) > CHAIN_TELEPORT_DISTANCE * CHAIN_TELEPORT_DISTANCE
    ) {
        simulation->id = chain->id;
        simulation->nodes = nodes;
        simulation->position[0] = chain->pivot;
        for (int32 i = 1; i < nodes; ++i) {
            const f32 length = chain_segment_length(chain, i - 1);
            const v3_f32 upper = simulation->position[i - 1];
            simulation->position[i] = {
                upper.x + chain->down.x * length, upper.y + chain->down.y * length, upper.z + chain->down.z * length
            };
        }
        memcpy(simulation->previous, simulation->position, sizeof(simulation->previous));
        steps = CHAIN_WARMUP_STEPS;
    }

    simulation->time = now;
    simulation->step = step;
    simulation->blend = (f32) (now * (f64) CHAIN_STEP_RATE - (f64) step);
    simulation->position[0] = chain->pivot;
    simulation->previous[0] = chain->pivot;

    for (int32 i = 0; i < steps; ++i) {
        const f64 time = (f64) (step - steps + i + 1) / (f64) CHAIN_STEP_RATE;
        chain_step(simulation, chain, chain_air(chain, weather, time));
    }

    // Also without a step: the pivot + the limits can have changed
    for (int32 i = 0; i < nodes - 1 && !steps; ++i) {
        simulation->position[i + 1] = chain_segment_limit(
            chain, simulation->position[i], simulation->position[i + 1], chain_segment_length(chain, i)
        );
    }
}

#endif
