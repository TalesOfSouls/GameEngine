/**
 * Transform of an object (position, quaternion, scale) + its bounds in the model + world space
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_TRANSFORM_H
#define COMS_OBJECT_TRANSFORM_H

#include "../stdlib/Stdlib.h"
#include <math.h>

// Model space bounds of an object
struct ObjectBounds {
    f32 min[3];
    f32 max[3];
};

/**
 * Model matrix of an object: model space -> world (column major 4x3: rotation * scale, translation)
 *
 * @param const f32*    position    World position (= model origin = bottom center)
 * @param const f32*    rotation    Quaternion (x, y, z, w)
 * @param const f32*    scale       Scale
 * @param f32*          m           Output (12 values)
 *
 * @return void
 */
inline
void object_matrix(
    const f32* const __restrict position,
    const f32* const __restrict rotation,
    const f32* const __restrict scale,
    f32* const __restrict m
) NO_EXCEPT
{
    const f32 qx = rotation[0];
    const f32 qy = rotation[1];
    const f32 qz = rotation[2];
    const f32 qw = rotation[3];

    // Rotation matrix (column major)
    const f32 r[9] = {
        1.0f - 2.0f * (qy * qy + qz * qz), 2.0f * (qx * qy + qz * qw), 2.0f * (qx * qz - qy * qw),
        2.0f * (qx * qy - qz * qw), 1.0f - 2.0f * (qx * qx + qz * qz), 2.0f * (qy * qz + qx * qw),
        2.0f * (qx * qz + qy * qw), 2.0f * (qy * qz - qx * qw), 1.0f - 2.0f * (qx * qx + qy * qy),
    };

    for (int32 c = 0; c < 3; ++c) {
        m[c * 3 + 0] = r[c * 3 + 0] * scale[c];
        m[c * 3 + 1] = r[c * 3 + 1] * scale[c];
        m[c * 3 + 2] = r[c * 3 + 2] * scale[c];
    }

    m[9] = position[0];
    m[10] = position[1];
    m[11] = position[2];
}

/**
 * Rotation of an object from its angles, order: z (roll), x (pitch), y (yaw), every axis is rotated by the later ones
 *
 * @param const f32*    angles      Angles around x, y, z [degrees]
 * @param f32*          rotation    Quaternion (x, y, z, w) (output)
 *
 * @return void
 */
inline
void object_rotation_from_angles(const f32* const __restrict angles, f32* const __restrict rotation) NO_EXCEPT
{
    f32 s[3];
    f32 c[3];
    for (int32 i = 0; i < 3; ++i) {
        SINCOSF(angles[i] * (OMS_PI_F32 / 360.0f), s[i], c[i]);
    }

    rotation[0] = c[1] * s[0] * c[2] + s[1] * c[0] * s[2];
    rotation[1] = s[1] * c[0] * c[2] - c[1] * s[0] * s[2];
    rotation[2] = c[1] * c[0] * s[2] - s[1] * s[0] * c[2];
    rotation[3] = c[1] * c[0] * c[2] + s[1] * s[0] * s[2];
}

/**
 * Angles of a rotation (inverse of object_rotation_from_angles)
 *
 * @param const f32*    rotation    Quaternion (x, y, z, w)
 * @param f32*          angles      Angles around x (-90 - 90), y, z (-180 - 180) [degrees] (output)
 *
 * @return void
 */
inline
void object_angles_from_rotation(const f32* const __restrict rotation, f32* const __restrict angles) NO_EXCEPT
{
    const f32 zero[3] = { 0.0f, 0.0f, 0.0f };
    const f32 one[3] = { 1.0f, 1.0f, 1.0f };
    f32 m[12];
    object_matrix(zero, rotation, one, m);

    f32 yaw;
    f32 roll;
    if (m[7] > -0.99999f && m[7] < 0.99999f) {
        yaw = atan2f(m[6], m[8]);
        roll = atan2f(m[1], m[4]);
    } else {
        // Straight up/down: yaw + roll rotate around the same axis
        yaw = atan2f(-m[2], m[0]);
        roll = 0.0f;
    }

    angles[0] = asinf(oms_clamp(-m[7], -1.0f, 1.0f)) * (180.0f / OMS_PI_F32);
    angles[1] = yaw * (180.0f / OMS_PI_F32);
    angles[2] = roll * (180.0f / OMS_PI_F32);
}

/**
 * World space box of an object for picking + placement (axis aligned box around the rotated model bounds)
 *
 * @param const ObjectBounds*   bounds      Model bounds
 * @param const f32*            position    World position
 * @param const f32*            rotation    Quaternion (x, y, z, w)
 * @param const f32*            scale       Scale
 * @param f32*                  lo          Box min. (output)
 * @param f32*                  hi          Box max. (output)
 *
 * @return void
 */
inline
void object_box(
    const ObjectBounds* const __restrict bounds,
    const f32* const __restrict position,
    const f32* const __restrict rotation,
    const f32* const __restrict scale,
    f32* const __restrict lo,
    f32* const __restrict hi
) NO_EXCEPT
{
    f32 m[12];
    object_matrix(position, rotation, scale, m);

    // Every model axis adds its smaller/larger end to the box
    for (int32 i = 0; i < 3; ++i) {
        lo[i] = position[i];
        hi[i] = position[i];
        for (int32 c = 0; c < 3; ++c) {
            const f32 a = m[c * 3 + i] * bounds->min[c];
            const f32 b = m[c * 3 + i] * bounds->max[c];
            lo[i] += oms_min(a, b);
            hi[i] += oms_max(a, b);
        }
    }
}

/**
 * Yaw (rotation around y) of a quaternion
 *
 * @param const f32* q Quaternion (x, y, z, w)
 *
 * @return f32
 */
FORCE_INLINE
f32 object_yaw_from_rotation(const f32* const q) NO_EXCEPT
{
    // Forward (+z) rotated by q, projected onto the ground
    const f32 fx = 2.0f * (q[0] * q[2] + q[1] * q[3]);
    const f32 fz = 1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1]);

    return atan2f(fx, fz);
}

#endif
