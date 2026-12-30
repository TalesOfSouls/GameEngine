/**
 * Creates the way of a projectile + calculates the position on it
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_WAY_UTILS_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_WAY_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "../skill/ParticleSkillPath.h"
#include "ParticleShapeWay.h"

/**
 * Starts a way, the legs are added afterwards
 *
 * @param ParticleShapeWay* way     Way
 * @param v3_f32            from    Start [world units]
 * @param f32               ground  Height of the ground [world units]
 * @param f32               radius  Radius of the projectile [world units]
 *
 * @return void
 */
inline
void particle_way_init(ParticleShapeWay* const way, v3_f32 from, f32 ground, f32 radius) NO_EXCEPT
{
    way->legs = 0;
    way->points[0] = from;
    way->grounds[0] = ground;
    way->times[0] = 0.0f;
    way->kinds[0] = PARTICLE_WAY_START;
    way->path = PARTICLE_PATH_STRAIGHT;
    way->swing = 0.0f;
    way->phase = 0.0f;
    way->radius = radius;
    way->is_curved = false;
}

/**
 * Adds a straight leg
 *
 * @param ParticleShapeWay* way     Way
 * @param v3_f32            to      Next point [world units]
 * @param f32               ground  Height of the ground below it [world units]
 * @param f32               time    Time of the leg [s]
 * @param int32             kind    ParticleWayPoint
 *
 * @return int32 Index of the leg, -1 = too many legs
 */
inline
int32 particle_way_add(ParticleShapeWay* const way, v3_f32 to, f32 ground, f32 time, int32 kind) NO_EXCEPT
{
    if (way->legs >= PARTICLE_WAY_LEGS_MAX) {
        return -1;
    }

    const int32 leg = way->legs++;
    const v3_f32 from = way->points[leg];
    way->points[leg + 1] = to;
    way->grounds[leg + 1] = ground;
    way->times[leg + 1] = way->times[leg] + time;
    way->kinds[leg + 1] = (byte) kind;
    way->controls[leg] = { 0.5f * (from.x + to.x), 0.5f * (from.y + to.y), 0.5f * (from.z + to.z) };
    way->hops[leg] = 0;
    way->is_curved |= leg > 0;

    return leg;
}

// Time of the whole way [s]
FORCE_INLINE
f32 particle_way_time(const ParticleShapeWay* const way) NO_EXCEPT
{
    return way->times[way->legs];
}

/**
 * Reverses a way: it starts at the last hit + ends in the hands of the figure
 *
 * @param ParticleShapeWay* way Way with at least one leg
 *
 * @return void
 */
inline
void particle_way_reverse(ParticleShapeWay* const way) NO_EXCEPT
{
    const ParticleShapeWay old = *way;
    const int32 legs = old.legs;
    for (int32 i = 0; i <= legs; ++i) {
        way->points[i] = old.points[legs - i];
        way->grounds[i] = old.grounds[legs - i];
        way->times[i] = old.times[legs] - old.times[legs - i];
        way->kinds[i] = old.kinds[legs - i];
    }
    for (int32 i = 0; i < legs; ++i) {
        way->controls[i] = old.controls[legs - 1 - i];
        way->hops[i] = old.hops[legs - 1 - i];
    }
    way->kinds[legs] = PARTICLE_WAY_CAUGHT;
}

/**
 * Position on a way
 *
 * @param const ParticleShapeWay*   way     Way
 * @param f32                       age     Time since the launch [s]
 *
 * @return v3_f32 [world units]
 */
inline
v3_f32 particle_way_at(const ParticleShapeWay* const way, f32 age) NO_EXCEPT
{
    int32 leg = 0;
    while (leg < way->legs - 1 && age >= way->times[leg + 1]) {
        ++leg;
    }

    const v3_f32 from = way->points[leg];
    const v3_f32 to = way->points[leg + 1];
    const v3_f32 control = way->controls[leg];
    const f32 t = oms_clamp(
        (age - way->times[leg]) / oms_max(way->times[leg + 1] - way->times[leg], 0.001f),
        0.0f,
        1.0f
    );

    // Quadratic curve, it is a straight line if the control point is in the middle
    const f32 a = (1.0f - t) * (1.0f - t);
    const f32 b = 2.0f * t * (1.0f - t);
    const f32 c = t * t;
    v3_f32 position = {
        a * from.x + b * control.x + c * to.x,
        a * from.y + b * control.y + c * to.y,
        a * from.z + b * control.z + c * to.z
    };
    if (!way->is_curved) {
        return position;
    }

    const f32 floor_y = way->grounds[leg] + (way->grounds[leg + 1] - way->grounds[leg]) * t + way->radius;
    if (way->hops[leg]) {
        // Falls to the ground, hops + rises to the target after the last contact
        const int32 hops = way->hops[leg];
        const f32 place = t * (f32) (hops + 1);
        const int32 hop = oms_min((int32) place, hops);
        const f32 s = place - (f32) hop;
        if (!hop) {
            position.y = from.y + (floor_y - from.y) * s * s;
        } else if (hop == hops) {
            position.y = floor_y + (to.y - floor_y) * s * (2.0f - s);
        } else {
            f32 height = PARTICLE_WAY_HOP_HEIGHT;
            for (int32 i = 1; i < hop; ++i) {
                height *= PARTICLE_WAY_HOP_LOSS;
            }
            position.y = floor_y + 4.0f * height * s * (1.0f - s);
        }
    }

    if (way->path && way->swing > 0.0f) {
        const f32 x = to.x - from.x;
        const f32 z = to.z - from.z;
        const f32 length = oms_max(sqrtf(x * x + z * z), 0.001f);
        const f32 rounds = oms_max(floorf(length / PARTICLE_WAY_ROUND + 0.5f), 1.0f);

        // All of them meet at the points of the way
        const f32 edge = oms_clamp(4.0f * oms_min(t, 1.0f - t), 0.0f, 1.0f);
        const f32 size = way->swing * edge * (2.0f - edge);
        f32 sin_a;
        f32 cos_a;
        SINCOSF(way->phase + OMS_TWO_PI_F32 * rounds * t, sin_a, cos_a);
        position.x += size * cos_a * z / length;
        position.z -= size * cos_a * x / length;
        position.y += way->path == PARTICLE_PATH_SPIRAL ? size * sin_a : 0.0f;
    }
    position.y = oms_max(position.y, oms_min(floor_y, oms_min(from.y, to.y)));

    return position;
}

#endif
