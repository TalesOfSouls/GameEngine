/**
 * View cone of a camera: the cone around the view frustum (apex = camera, half angle = half screen diagonal)
 *
 * Cheaper than a frustum test (one sphere test instead of 6 planes) but less exact: the cone is a bit larger
 * than the frustum (screen edges/corners) and has no near/far plane -> conservative culling of octree nodes,
 * chunks, objects, ...
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_CAMERA_VIEW_CONE_H
#define COMS_CAMERA_VIEW_CONE_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "Camera.h"

struct ViewCone {
    // Apex (camera location)
    v3_f32 position;

    // Normalized view direction
    v3_f32 direction;

    // Half opening angle
    f32 sin_angle;
    f32 cos_angle;
};

/**
 * Creates the view cone of a camera
 *
 * The half angle is the half angle of the screen diagonal (+ margin).
 * This must match the projection matrix: mat4_perspective_sparse_rh() uses camera->fov as vertical fov
 *
 * @param ViewCone*     cone    View cone
 * @param const Camera* camera  Camera
 * @param f32           margin  Safety margin for the edges of the screen [rad]
 *
 * @return void
 */
inline
void view_cone_create(ViewCone* const __restrict cone, const Camera* const __restrict camera, f32 margin = 0.05f) NO_EXCEPT
{
    cone->position = camera->location;
    cone->direction = camera->front;

    const f32 aspect = camera->aspect > 0.0f
        ? camera->aspect
        : (camera->viewport.height > 0.0f
            ? camera->viewport.width / camera->viewport.height
            : 1.0f
        );
    const f32 tan_vertical = tanf(camera->fov * 0.5f);
    const f32 tan_horizontal = tan_vertical * aspect;
    const f32 tan_half = sqrtf(tan_horizontal * tan_horizontal + tan_vertical * tan_vertical);

    // Below 90° (a wider cone would also need the space behind the camera)
    f32 angle = atanf(tan_half) + margin;
    angle = oms_min(angle, 1.5f);

    cone->sin_angle = sinf(angle);
    cone->cos_angle = cosf(angle);
}

/**
 * Checks if a sphere intersects the view cone (also if the camera is inside of the sphere)
 *
 * @param const ViewCone* cone    View cone
 * @param v3_f32          center  Sphere center
 * @param f32             radius  Sphere radius
 *
 * @return bool
 */
inline
bool view_cone_sphere_visible(const ViewCone* const cone, v3_f32 center, f32 radius) NO_EXCEPT
{
    const v3_f32 v = {
        center.x - cone->position.x,
        center.y - cone->position.y,
        center.z - cone->position.z
    };

    const f32 len2 = v.x * v.x + v.y * v.y + v.z * v.z;
    if (len2 <= radius * radius) {
        return true;
    }

    const f32 d = v.x * cone->direction.x + v.y * cone->direction.y + v.z * cone->direction.z;
    const f32 perp = sqrtf(oms_max(len2 - d * d, 0.0f));

    // Distance of the sphere center to the cone surface
    return perp * cone->cos_angle - d * cone->sin_angle <= radius;
}

/**
 * Checks if a sphere is completely inside of the view cone
 *
 * Everything inside of such a sphere passes view_cone_sphere_visible() (e.g. all children of an octree node)
 *
 * @param const ViewCone* cone    View cone
 * @param v3_f32          center  Sphere center
 * @param f32             radius  Sphere radius
 *
 * @return bool
 */
inline
bool view_cone_sphere_inside(const ViewCone* const cone, v3_f32 center, f32 radius) NO_EXCEPT
{
    const v3_f32 v = {
        center.x - cone->position.x,
        center.y - cone->position.y,
        center.z - cone->position.z
    };

    const f32 len2 = v.x * v.x + v.y * v.y + v.z * v.z;
    const f32 d = v.x * cone->direction.x + v.y * cone->direction.y + v.z * cone->direction.z;
    const f32 perp = sqrtf(oms_max(len2 - d * d, 0.0f));

    // Signed distance of the sphere center to the cone surface (negative = inside)
    return perp * cone->cos_angle - d * cone->sin_angle <= -radius;
}

#endif
