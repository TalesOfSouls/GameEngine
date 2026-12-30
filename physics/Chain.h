/**
 * Hanging parts of objects: a chain/string with a weight at its end or a rigid pendulum (lantern, shop sign, counterweight, ...)
 *
 * The nodes are simulated with the axes of the world, but relative to the pivot (verlet integration): far away from the origin
 * of the world an f32 is too coarse for the way of a single step. Node 0 = pivot, then the links of the chain, the last node is the
 * center of the weight. With a second attached end (Chain::has_end) the last node is fixed as well. The rest direction doesn't have to point down, gravity always does.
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
#define CHAIN_LINKS_MAX 12

// Pivot + links + weight
#define CHAIN_NODES_MAX (CHAIN_LINKS_MAX + 2)

// Steps per second + max. number per frame, a longer frame slows the simulation down
#define CHAIN_STEP_RATE 120
#define CHAIN_STEPS_MAX 12
#define CHAIN_ITERATIONS 3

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

    // The last node is attached here (rope between two points), requires links, axis + angle aren't used
    // The end is relative to the pivot
    bool has_end;
    v3_f32 end;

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

    // Pivot of the last update, the nodes are relative to it
    v3_f32 pivot;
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
 * Position of a node relative to the pivot at the time of the frame, between the last two steps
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
 * Positions of the nodes relative to the pivot without wind
 *
 * One attached end: straight in the rest direction. Two attached ends: catenary, the length between two nodes is measured
 * along the curve.
 *
 * @param const Chain*  chain   Chain
 * @param v3_f32*       nodes   Output: links + 2 positions
 *
 * @return void
 */
inline
void chain_rest(const Chain* const __restrict chain, v3_f32* const __restrict nodes) NO_EXCEPT
{
    nodes[0] = {};
    const int32 last = chain->links + 1;
    if (!chain->has_end) {
        for (int32 i = 0; i < last; ++i) {
            const f32 length = chain_segment_length(chain, i);
            const v3_f32 straight = {
                nodes[i].x + chain->down.x * length, nodes[i].y + chain->down.y * length, nodes[i].z + chain->down.z * length
            };
            nodes[i + 1] = chain_segment_limit(chain, nodes[i], straight, length);
        }

        return;
    }

    const v3_f32 way = chain->end;
    const f64 length = (f64) chain->links * (f64) chain->link_length + (f64) chain->body_length;
    const f64 distance = sqrt((f64) way.x * (f64) way.x + (f64) way.z * (f64) way.z);
    const f64 height = (f64) way.y;

    // Almost straight or vertical: no curve
    const f64 slack = length * length - height * height;
    if (distance < 0.01 * length || slack <= distance * distance * 1.0001) {
        f32 done = 0.0f;
        for (int32 i = 1; i <= last; ++i) {
            done += chain_segment_length(chain, i - 1) / (f32) length;
            nodes[i] = { way.x * done, way.y * done, way.z * done };
        }

        return;
    }

    // y = a * cosh((x - lowest) / a), a from sinh(u) / u = sqrt(length^2 - height^2) / distance with u = distance / 2a
    const f64 ratio = sqrt(slack) / distance;
    f64 low = 1.0e-3;
    f64 high = 20.0;
    for (int32 i = 0; i < 48; ++i) {
        const f64 middle = 0.5 * (low + high);
        if (sinh(middle) / middle < ratio) {
            low = middle;
        } else {
            high = middle;
        }
    }
    const f64 a = distance / (low + high);
    const f64 lowest = 0.5 * distance - a * atanh(height / length);
    const f64 start = sinh(-lowest / a);
    const f64 top = cosh(lowest / a);

    f64 done = 0.0;
    for (int32 i = 1; i < last; ++i) {
        done += (f64) chain_segment_length(chain, i - 1);
        const f64 u = asinh(start + done / a);
        const f64 x = (lowest + a * u) / distance;
        nodes[i] = {
            (f32) (x * (f64) way.x), (f32) (a * (cosh(u) - top)), (f32) (x * (f64) way.z)
        };
    }
    nodes[last] = chain->end;
}

/**
 * Moves the nodes back to the length of their segments, all segments at once
 *
 * The corrections of neighboring segments depend on each other (tridiagonal system). Solving one segment after another needs a lot
 * of iterations for a long chain, a heavy weight would start to wobble.
 *
 * @param v3_f32*       position    Nodes (updated)
 * @param const Chain*  chain       Chain
 *
 * @return void
 */
inline
void chain_solve(v3_f32* const __restrict position, const Chain* const __restrict chain) NO_EXCEPT
{
    const int32 last = chain->links + 1;

    // Inverse masses: the pivot + an attached end don't move, the heavy end pulls the light links straight
    f32 mobility[CHAIN_NODES_MAX];
    for (int32 i = 0; i <= last; ++i) {
        mobility[i] = 1.0f;
    }
    mobility[0] = 0.0f;
    mobility[last] = chain->has_end ? 0.0f : CHAIN_WEIGHT_MOBILITY;

    for (int32 iteration = 0; iteration < CHAIN_ITERATIONS; ++iteration) {
        v3_f32 direction[CHAIN_NODES_MAX];
        f32 upper[CHAIN_NODES_MAX];
        f32 force[CHAIN_NODES_MAX];
        for (int32 i = 0; i < last; ++i) {
            const v3_f32 d = {
                position[i + 1].x - position[i].x, position[i + 1].y - position[i].y, position[i + 1].z - position[i].z
            };
            const f32 length = oms_max(sqrtf(vec3_dot(d, d)), 1.0e-6f);
            direction[i] = { d.x / length, d.y / length, d.z / length };

            // A bit soft: a tight rope between two fixed ends has no exact solution
            const f32 lower = i ? -mobility[i] * vec3_dot(direction[i], direction[i - 1]) : 0.0f;
            const f32 diagonal = (mobility[i] + mobility[i + 1]) * 1.0001f + 1.0e-6f - (i ? lower * upper[i - 1] : 0.0f);

            // The next direction isn't known yet
            upper[i] = 0.0f;
            if (i + 1 < last) {
                const v3_f32 n = {
                    position[i + 2].x - position[i + 1].x,
                    position[i + 2].y - position[i + 1].y,
                    position[i + 2].z - position[i + 1].z
                };
                upper[i] = -mobility[i + 1] * vec3_dot(direction[i], n)
                    / (oms_max(sqrtf(vec3_dot(n, n)), 1.0e-6f) * diagonal);
            }
            force[i] = (length - chain_segment_length(chain, i) - (i ? lower * force[i - 1] : 0.0f)) / diagonal;
        }

        for (int32 i = last - 2; i >= 0; --i) {
            force[i] -= upper[i] * force[i + 1];
        }

        for (int32 i = 0; i < last; ++i) {
            const f32 a = mobility[i] * force[i];
            const f32 b = mobility[i + 1] * force[i];
            const v3_f32 d = direction[i];
            position[i] = { position[i].x + d.x * a, position[i].y + d.y * a, position[i].z + d.z * a };
            position[i + 1] = { position[i + 1].x - d.x * b, position[i + 1].y - d.y * b, position[i + 1].z - d.z * b };
        }
    }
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
    for (int32 i = 1; i <= last - (chain->has_end ? 1 : 0); ++i) {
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

    if (chain->links) {
        chain_solve(position, chain);
    }

    // Exact lengths from the top to the bottom, nothing may be stretched
    for (int32 i = 0; i < last && !chain->has_end; ++i) {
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
        chain->pivot.x - simulation->pivot.x, chain->pivot.y - simulation->pivot.y, chain->pivot.z - simulation->pivot.z
    };
    if (simulation->id != chain->id || simulation->nodes != nodes
        || vec3_dot(way, way) > CHAIN_TELEPORT_DISTANCE * CHAIN_TELEPORT_DISTANCE
    ) {
        simulation->id = chain->id;
        simulation->nodes = nodes;
        chain_rest(chain, simulation->position);
        memcpy(simulation->previous, simulation->position, sizeof(simulation->previous));
        steps = CHAIN_WARMUP_STEPS;
    } else {
        // The nodes stay where they are in the world if the pivot moves
        for (int32 i = 1; i < nodes; ++i) {
            v3_f32* const a = &simulation->position[i];
            v3_f32* const b = &simulation->previous[i];
            *a = { a->x - way.x, a->y - way.y, a->z - way.z };
            *b = { b->x - way.x, b->y - way.y, b->z - way.z };
        }
    }

    simulation->time = now;
    simulation->step = step;
    simulation->blend = (f32) (now * (f64) CHAIN_STEP_RATE - (f64) step);
    simulation->pivot = chain->pivot;
    if (chain->has_end) {
        simulation->position[nodes - 1] = chain->end;
        simulation->previous[nodes - 1] = chain->end;
    }

    for (int32 i = 0; i < steps; ++i) {
        const f64 time = (f64) (step - steps + i + 1) / (f64) CHAIN_STEP_RATE;
        chain_step(simulation, chain, chain_air(chain, weather, time));
    }

    // Also without a step: the pivot + the limits can have changed
    for (int32 i = 0; i < nodes - 1 && !steps && !chain->has_end; ++i) {
        simulation->position[i + 1] = chain_segment_limit(
            chain, simulation->position[i], simulation->position[i + 1], chain_segment_length(chain, i)
        );
    }
}

#endif
