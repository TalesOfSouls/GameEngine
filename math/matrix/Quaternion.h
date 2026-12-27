/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MATH_MATRIX_QUATERNION_H
#define COMS_MATH_MATRIX_QUATERNION_H

#include "../../stdlib/Stdlib.h"
#include "Matrix.h"

CONSTEXPR inline
quaternion quat_mul(const quaternion& a, const quaternion& b)
{
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
}

inline
quaternion quat_normalize(const quaternion& q)
{
    const f32 len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    const f32 inv = 1.0f / len;

    return { q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

inline
quaternion quat_axis_angle(const v3_f32& axis, f32 angle_rad)
{
    f32 s;
    f32 c;
    SINCOSF(angle_rad * 0.5f, s, c);

    return { axis.x * s, axis.y * s, axis.z * s, c };
}

// Rotation from +z to a direction without roll, the length of the direction doesn't matter
inline
quaternion quat_from_direction(const v3_f32& direction)
{
    const quaternion yaw = quat_axis_angle({ 0.0f, 1.0f, 0.0f }, atan2f(direction.x, direction.z));
    const quaternion pitch = quat_axis_angle(
        { 1.0f, 0.0f, 0.0f }, -atan2f(direction.y, sqrtf(direction.x * direction.x + direction.z * direction.z))
    );

    return quat_mul(yaw, pitch);
}

CONSTEXPR inline
v3_f32 quat_rotate_vec3(const quaternion& q, const v3_f32& v)
{
    const v3_f32 qv = { q.x, q.y, q.z };

    v3_f32 t = vec3_cross(qv, v);
    t.x *= 2.0f;
    t.y *= 2.0f;
    t.z *= 2.0f;

    return {
        v.x + q.w * t.x + (qv.y * t.z - qv.z * t.y),
        v.y + q.w * t.y + (qv.z * t.x - qv.x * t.z),
        v.z + q.w * t.z + (qv.x * t.y - qv.y * t.x)
    };
}

#endif