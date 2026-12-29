/**
 * Camera of a planar reflection (mirrors, calm water)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_CAMERA_CAMERA_MIRROR_H
#define COMS_CAMERA_CAMERA_MIRROR_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "../math/matrix/Matrix.h"
#include "Camera.h"

/**
 * Mirrors a camera at a plane
 *
 * A mirrored camera would turn the front sides of the triangles into back sides. The mirrored image is flipped once more
 * instead (right axis), the matrix of the camera maps the points of the mirror to the flipped position on its own.
 *
 * @param const Camera* camera  Camera
 * @param const f32*    plane   Plane
 * @param Camera*       out     Output
 *
 * @return void
 */
inline
void camera_mirror(const Camera* const __restrict camera, const f32 plane[4], Camera* const __restrict out) NO_EXCEPT
{
    memcpy(out, camera, sizeof(*out));

    const v3_f32 n = { plane[0], plane[1], plane[2] };
    const f32 height = 2.0f * (vec3_dot(n, camera->location) + plane[3]);
    const f32 front = 2.0f * vec3_dot(n, camera->front);
    const f32 up = 2.0f * vec3_dot(n, camera->up);

    out->location = {
        camera->location.x - height * n.x,
        camera->location.y - height * n.y,
        camera->location.z - height * n.z
    };
    out->front = { camera->front.x - front * n.x, camera->front.y - front * n.y, camera->front.z - front * n.z };
    out->up = { camera->up.x - up * n.x, camera->up.y - up * n.y, camera->up.z - up * n.z };
    out->right = vec3_cross(out->front, out->up);
}

/**
 * Moves the near plane of a projection onto a plane, everything on the other side is cut off
 *
 * Eric Lengyel, Oblique View Frustum Depth Projection and Clipping
 *
 * WARNING: Only for the projection of OpenGL (camera_projection_matrix_rh_opengl), its depth is -1 to 1
 *
 * @param const Camera* camera      Camera of the projection
 * @param const f32*    plane       Plane, the visible side is the positive one
 * @param f32           distance    Everything up to this distance to the plane is also cut off [world units]
 * @param f32*          projection  Projection matrix
 *
 * @return void
 */
inline
void camera_projection_clip_rh_opengl(
    const Camera* const __restrict camera, const f32 plane[4], f32 distance, f32 projection[16]
) NO_EXCEPT
{
    const v3_f32 n = { plane[0], plane[1], plane[2] };
    const f32 clip[4] = {
        vec3_dot(n, camera->right),
        vec3_dot(n, camera->up),
        -vec3_dot(n, camera->front),
        vec3_dot(n, camera->location) + plane[3] - distance
    };

    // Corner of the view that is opposite of the plane
    const f32 corner[4] = {
        ((clip[0] > 0.0f ? 1.0f : (clip[0] < 0.0f ? -1.0f : 0.0f)) + projection[8]) / projection[0],
        ((clip[1] > 0.0f ? 1.0f : (clip[1] < 0.0f ? -1.0f : 0.0f)) + projection[9]) / projection[5],
        -1.0f,
        (1.0f + projection[10]) / projection[14]
    };
    const f32 length = clip[0] * corner[0] + clip[1] * corner[1] + clip[2] * corner[2] + clip[3] * corner[3];
    if (fabsf(length) < 0.000001f) {
        return;
    }

    const f32 scale = 2.0f / length;
    projection[2] = clip[0] * scale;
    projection[6] = clip[1] * scale;
    projection[10] = clip[2] * scale + 1.0f;
    projection[14] = clip[3] * scale;
}

#endif
