/**
 * Rays against lines, planes + points (e.g. the pointer of the mouse in a 3d scene)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MATH_MATRIX_RAY_H
#define COMS_MATH_MATRIX_RAY_H

#include <math.h>
#include "../../stdlib/Stdlib.h"
#include "Matrix.h"

/**
 * Closest point to a ray on a line
 *
 * @param const f32*    origin      Ray origin
 * @param const f32*    dir         Ray direction (normalized)
 * @param const f32*    start       Start of the line
 * @param const f32*    line        Direction of the line (normalized)
 * @param f32*          position    Distance from the start (output)
 *
 * @return bool false = the ray is parallel to the line or the point is behind the origin
 */
inline
bool ray_line_position(
    const f32* const __restrict origin,
    const f32* const __restrict dir,
    const f32* const __restrict start,
    const f32* const __restrict line,
    f32* const __restrict position
) NO_EXCEPT
{
    const f32 w[3] = { origin[0] - start[0], origin[1] - start[1], origin[2] - start[2] };
    const f32 w_dir = w[0] * dir[0] + w[1] * dir[1] + w[2] * dir[2];
    const f32 w_line = w[0] * line[0] + w[1] * line[1] + w[2] * line[2];
    const f32 dot = dir[0] * line[0] + dir[1] * line[1] + dir[2] * line[2];
    const f32 denominator = 1.0f - dot * dot;
    if (denominator < 0.001f) {
        return false;
    }

    *position = (w_line - dot * w_dir) / denominator;

    return *position * dot - w_dir > 0.0f;
}

/**
 * Angle of the point where a ray hits a plane (e.g. the pointer on a ring)
 *
 * @param const f32*        origin      Ray origin
 * @param const f32*        dir         Ray direction (normalized)
 * @param const f32*        center      Center of the ring
 * @param const f32 (*)[3]  plane       Directions of 0 + 90 degrees (normalized)
 * @param f32*              angle       Angle (output) [rad]
 *
 * @return bool false = the ray doesn't hit the plane
 */
inline
bool ray_plane_angle(
    const f32* const __restrict origin,
    const f32* const __restrict dir,
    const f32* const __restrict center,
    const f32 (* const __restrict plane)[3],
    f32* const __restrict angle
) NO_EXCEPT
{
    f32 normal[3];
    vec3_cross((v3_f32 *) normal, (const v3_f32 *) plane[0], (const v3_f32 *) plane[1]);

    const f32 w[3] = { center[0] - origin[0], center[1] - origin[1], center[2] - origin[2] };
    const f32 slope = dir[0] * normal[0] + dir[1] * normal[1] + dir[2] * normal[2];
    if (fabsf(slope) < 0.01f) {
        return false;
    }

    const f32 distance = (w[0] * normal[0] + w[1] * normal[1] + w[2] * normal[2]) / slope;
    if (distance <= 0.0f) {
        return false;
    }

    f32 x = 0.0f;
    f32 y = 0.0f;
    for (int32 i = 0; i < 3; ++i) {
        const f32 offset = dir[i] * distance - w[i];
        x += offset * plane[0][i];
        y += offset * plane[1][i];
    }

    *angle = atan2f(y, x);

    return true;
}

/**
 * Angle between a ray and a point
 *
 * @param const f32* view   Point relative to the ray origin
 * @param const f32* dir    Ray direction (normalized)
 *
 * @return f32 Angle [rad] (small angles), a large value if the point is behind the origin
 */
FORCE_INLINE
f32 ray_point_angle(const f32* const view, const f32* const dir) NO_EXCEPT
{
    const f32 depth = view[0] * dir[0] + view[1] * dir[1] + view[2] * dir[2];
    if (depth <= 0.0f) {
        return OMS_PI_F32;
    }

    const f32 x = view[0] - dir[0] * depth;
    const f32 y = view[1] - dir[1] * depth;
    const f32 z = view[2] - dir[2] * depth;

    return sqrtf(x * x + y * y + z * z) / depth;
}

#endif
