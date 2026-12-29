/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_CAMERA_C
#define COMS_CAMERA_C

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "../math/matrix/Matrix.h"
#include "../math/matrix/Quaternion.h"
#include "CameraMovement.h"
#include "../gpuapi/GpuApiType.h"
#include "../sort/Sort.h"

#include "Camera.h"

void camera_frustum_update(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    const v3_f32 pos = camera->location;
    const v3_f32 front = camera->front;
    const v3_f32 up = camera->up;
    const v3_f32 right = camera->right;

    // Precompute near/far plane half extents
    const f32 tan_fov = tanf(camera->fov * 0.5f);
    const f32 fh = camera->zfar * tan_fov;
    const f32 fw = fh * camera->aspect;

    // Precompute scaled basis vectors to avoid multiple v3_scale calls
    const v3_f32 up_fh = { up.x * fh, up.y * fh, up.z * fh };
    const v3_f32 right_fw = { right.x * fw, right.y * fw, right.z * fw };

    // front * zfar this is (far_center - pos), so everything built from
    // it below is already pos-relative and never needs pos added in and
    // then subtracted back out
    const v3_f32 front_zfar = { front.x * camera->zfar, front.y * camera->zfar, front.z * camera->zfar };

    const v3_f32 fc_up = vec3_add(front_zfar, up_fh);
    const v3_f32 fc_down = vec3_sub(front_zfar, up_fh);

    // Far plane corners, relative to pos
    const v3_f32 ftl_r = vec3_sub(fc_up, right_fw);
    const v3_f32 ftr_r = vec3_add(fc_up, right_fw);
    const v3_f32 fbl_r = vec3_sub(fc_down, right_fw);
    const v3_f32 fbr_r = vec3_add(fc_down, right_fw);

    // Left plane: cross( ftl - pos, fbl - pos )
    v3_f32 cross = vec3_cross(ftl_r, fbl_r);
    matrices->frustum.eq[0] = {
        cross.x, cross.y, cross.z,
        -(cross.x * pos.x + cross.y * pos.y + cross.z * pos.z)
    };

    // Right plane: cross( fbr - pos, ftr - pos )
    cross = vec3_cross(fbr_r, ftr_r);
    matrices->frustum.eq[1] = {
        cross.x, cross.y, cross.z,
        -(cross.x * pos.x + cross.y * pos.y + cross.z * pos.z)
    };

    // Bottom plane: cross( fbl - pos, fbr - pos )
    cross = vec3_cross(fbl_r, fbr_r);
    matrices->frustum.eq[2] = {
        cross.x, cross.y, cross.z,
        -(cross.x * pos.x + cross.y * pos.y + cross.z * pos.z)
    };

    // Top plane: cross( ftr - pos, ftl - pos )
    cross = vec3_cross(ftr_r, ftl_r);
    matrices->frustum.eq[3] = {
        cross.x, cross.y, cross.z,
        -(cross.x * pos.x + cross.y * pos.y + cross.z * pos.z)
    };

    // front is unit length, so front·(pos + front*d) == front·pos + d
    // Compute the shared dot product once instead of building
    // near_center/far_center vectors and dotting each separately
    const f32 front_dot_pos = vec3_dot(front, pos);

    // Near plane: normal = front
    matrices->frustum.eq[4] = {
        front.x, front.y, front.z,
        -(front_dot_pos + camera->znear)
    };

    // Far plane: normal = -front
    matrices->frustum.eq[5] = {
        -front.x, -front.y, -front.z,
        front_dot_pos + camera->zfar
    };
}

// In some cases we only need to update the frustum based on position updates
// This allows us to simply make shifts to the original frustum positions
inline
void camera_frustum_pos_update(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera,
    const v3_f32& old_pos
) NO_EXCEPT
{
    const v3_f32 delta = {
        camera->location.x - old_pos.x,
        camera->location.y - old_pos.y,
        camera->location.z - old_pos.z
    };

    // Update plane distances: d_new = d_old - n · delta
    for (size_t i = 0; i < 6; ++i) {
        matrices->frustum.eq[i].w -= matrices->frustum.eq[i].x * delta.x
            + matrices->frustum.eq[i].y * delta.y
            + matrices->frustum.eq[i].z * delta.z;
    }
}

static FORCE_INLINE
void camera_init_rh_opengl(Camera* const camera) NO_EXCEPT
{
    camera->orientation = { 0.0f, 0.0f, 0.0f, 1.0f };
    camera->front = {0.0f, 0.0f, -1.0f};
    camera->right = {1.0f, 0.0f, 0.0f};
    camera->up = {0.0f, 1.0f, 0.0f};
    camera->world_up = {0.0f, 1.0f, 0.0f};
}

static FORCE_INLINE
void camera_init_rh_vulkan(Camera* const camera) NO_EXCEPT
{
    camera->orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    camera->front = {0.0f, 0.0f, -1.0f};
    camera->right = {1.0f, 0.0f, 0.0f};
    camera->up = {0.0f, -1.0f, 0.0f};
    camera->world_up = {0.0f, -1.0f, 0.0f};
}

static FORCE_INLINE
void camera_init_lh(Camera* const camera) NO_EXCEPT
{
    camera->orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    camera->front = {0.0f, 0.0f, 1.0f};
    camera->right = {1.0f, 0.0f, 0.0f};
    camera->up = {0.0f, 1.0f, 0.0f};
    camera->world_up = {0.0f, 1.0f, 0.0f};
}

static inline HOT_CODE
void camera_vectors_update(Camera* const camera) NO_EXCEPT
{
    const quaternion q = camera->orientation;

    camera->front = quat_rotate_vec3(q, { 0.0f, 0.0f, -1.0f });
    camera->right = quat_rotate_vec3(q, { 1.0f, 0.0f,  0.0f });
    camera->up = quat_rotate_vec3(q, { 0.0f, 1.0f,  0.0f });
}

/**
 * Rotates the camera by angles (e.g. time based controller stick rotation)
 *
 * @param f32   yaw     Rotation around the world up axis [rad], > 0 = left
 * @param f32   pitch   Rotation around the camera right axis [rad], > 0 = up
 */
inline HOT_CODE
void camera_rotate_radians(Camera* const camera, f32 yaw, f32 pitch) NO_EXCEPT
{
    camera->state_changes |= CAMERA_STATE_CHANGE_ORIENTATION;

    // yaw in world space
    const quaternion qyaw = quat_axis_angle(camera->world_up, yaw);

    // current right vector (derived from orientation)
    const v3_f32 right = camera->right;
    const quaternion qpitch = quat_axis_angle(right, pitch);

    // orientation = yaw * pitch * current
    camera->orientation = quat_mul(qyaw, quat_mul(qpitch, camera->orientation));
    camera->orientation = quat_normalize(camera->orientation);

    camera_vectors_update(camera);
}

// Rotates the camera by mouse counts (e.g. raw mouse movement)
inline HOT_CODE
void camera_rotate(Camera* const camera, int32 dx, int32 dy) NO_EXCEPT
{
    camera_rotate_radians(
        camera,
        -dx * camera->sensitivity * CAMERA_RADIANS_PER_COUNT,
        -dy * camera->sensitivity * CAMERA_RADIANS_PER_COUNT
    );
}

inline
void camera_movement(
    Camera* const __restrict camera,
    CameraMovement movement,
    f32 dt,
    bool relative_to_world = true
) NO_EXCEPT
{
    camera->state_changes |= CAMERA_STATE_CHANGE_POSITION;
    const f32 velocity = camera->speed * dt;

    if (relative_to_world) {
        switch(movement) {
            case CAMERA_MOVEMENT_FORWARD: {
                    camera->location.z += velocity;
                } break;
            case CAMERA_MOVEMENT_BACK: {
                    camera->location.z -= velocity;
                } break;
            case CAMERA_MOVEMENT_LEFT: {
                    camera->location.x -= velocity;
                } break;
            case CAMERA_MOVEMENT_RIGHT: {
                    camera->location.x += velocity;
                } break;
            case CAMERA_MOVEMENT_UP: {
                    camera->location.y += velocity;
                } break;
            case CAMERA_MOVEMENT_DOWN: {
                    camera->location.y -= velocity;
                } break;
            case CAMERA_MOVEMENT_PITCH_UP: {
                    camera->orientation.x += velocity;
                } break;
            case CAMERA_MOVEMENT_PITCH_DOWN: {
                    camera->orientation.x -= velocity;
                } break;
            case CAMERA_MOVEMENT_ROLL_LEFT: {
                    camera->orientation.z += velocity;
                } break;
            case CAMERA_MOVEMENT_ROLL_RIGHT: {
                    camera->orientation.z -= velocity;
                } break;
            case CAMERA_MOVEMENT_YAW_LEFT: {
                    camera->orientation.y += velocity;
                } break;
            case CAMERA_MOVEMENT_YAW_RIGHT: {
                    camera->orientation.y -= velocity;
                } break;
            case CAMERA_MOVEMENT_ZOOM_IN: {
                    camera->fov -= velocity;
                    camera->fov = oms_clamp(camera->fov, CAMERA_MIN_FOV, CAMERA_MAX_FOV);
                } break;
            case CAMERA_MOVEMENT_ZOOM_OUT: {
                    camera->fov += velocity;
                    camera->fov = oms_clamp(camera->fov, CAMERA_MIN_FOV, CAMERA_MAX_FOV);
                } break;
            default: {
                UNREACHABLE();
            }
        }
    } else {
        camera->state_changes |= CAMERA_STATE_CHANGE_ORIENTATION;

        const v3_f32 forward = camera->front;
        const v3_f32 right = vec3_cross_normalized(forward, camera->world_up);
        const v3_f32 up = vec3_cross_normalized(right, forward);

        switch(movement) {
            case CAMERA_MOVEMENT_NONE: {
                return;
            };
            case CAMERA_MOVEMENT_FORWARD: {
                    camera->location.x += forward.x * velocity;
                    camera->location.y += forward.y * velocity;
                    camera->location.z += forward.z * velocity;
                } break;
            case CAMERA_MOVEMENT_BACK: {
                    camera->location.x -= forward.x * velocity;
                    camera->location.y -= forward.y * velocity;
                    camera->location.z -= forward.z * velocity;
                } break;
            case CAMERA_MOVEMENT_LEFT: {
                    camera->location.x -= right.x * velocity;
                    camera->location.y -= right.y * velocity;
                    camera->location.z -= right.z * velocity;
                } break;
            case CAMERA_MOVEMENT_RIGHT: {
                    camera->location.x += right.x * velocity;
                    camera->location.y += right.y * velocity;
                    camera->location.z += right.z * velocity;
                } break;
            case CAMERA_MOVEMENT_UP: {
                    camera->location.x += up.x * velocity;
                    camera->location.y += up.y * velocity;
                    camera->location.z += up.z * velocity;
                } break;
            case CAMERA_MOVEMENT_DOWN: {
                    camera->location.x -= up.x * velocity;
                    camera->location.y -= up.y * velocity;
                    camera->location.z -= up.z * velocity;
                } break;
            case CAMERA_MOVEMENT_PITCH_UP: {
                    camera->orientation.x += velocity;
                } break;
            case CAMERA_MOVEMENT_PITCH_DOWN: {
                    camera->orientation.x -= velocity;
                } break;
            case CAMERA_MOVEMENT_ROLL_LEFT: {
                    camera->orientation.z += velocity;
                } break;
            case CAMERA_MOVEMENT_ROLL_RIGHT: {
                    camera->orientation.z -= velocity;
                } break;
            case CAMERA_MOVEMENT_YAW_LEFT: {
                    camera->orientation.z += velocity;
                } break;
            case CAMERA_MOVEMENT_YAW_RIGHT: {
                    camera->orientation.z -= velocity;
                } break;
            case CAMERA_MOVEMENT_ZOOM_IN: {
                    camera->fov -= velocity;
                    camera->fov = oms_clamp(camera->fov, CAMERA_MIN_FOV, CAMERA_MAX_FOV);
                } break;
            case CAMERA_MOVEMENT_ZOOM_OUT: {
                    camera->fov += velocity;
                    camera->fov = oms_clamp(camera->fov, CAMERA_MIN_FOV, CAMERA_MAX_FOV);
                } break;
            default: {
                UNREACHABLE();
            }
        }
    }
}

// You can have up to CAMERA_MAX_INPUTS camera movement inputs at the same time
inline
void camera_movement(
    Camera* const __restrict camera,
    const CameraMovement* const __restrict movement,
    f32 dt,
    bool relative_to_world = true
) NO_EXCEPT
{
    camera->state_changes |= CAMERA_STATE_CHANGE_POSITION;
    const f32 velocity = camera->speed * dt;

    if (relative_to_world) {
        for (int32 i = 0; i < CAMERA_MAX_INPUTS; ++i) {
            switch(movement[i]) {
                case CAMERA_MOVEMENT_FORWARD: {
                        camera->location.z += velocity;
                    } break;
                case CAMERA_MOVEMENT_BACK: {
                        camera->location.z -= velocity;
                    } break;
                case CAMERA_MOVEMENT_LEFT: {
                        camera->location.x -= velocity;
                    } break;
                case CAMERA_MOVEMENT_RIGHT: {
                        camera->location.x += velocity;
                    } break;
                case CAMERA_MOVEMENT_UP: {
                        camera->location.y += velocity;
                    } break;
                case CAMERA_MOVEMENT_DOWN: {
                        camera->location.y -= velocity;
                    } break;
                case CAMERA_MOVEMENT_PITCH_UP: {
                        camera->orientation.x += velocity;
                    } break;
                case CAMERA_MOVEMENT_PITCH_DOWN: {
                        camera->orientation.x -= velocity;
                    } break;
                case CAMERA_MOVEMENT_ROLL_LEFT: {
                        camera->orientation.z += velocity;
                    } break;
                case CAMERA_MOVEMENT_ROLL_RIGHT: {
                        camera->orientation.z -= velocity;
                    } break;
                case CAMERA_MOVEMENT_YAW_LEFT: {
                        camera->orientation.y += velocity;
                    } break;
                case CAMERA_MOVEMENT_YAW_RIGHT: {
                        camera->orientation.y -= velocity;
                    } break;
                case CAMERA_MOVEMENT_ZOOM_IN: {
                        camera->zoom += velocity;
                    } break;
                case CAMERA_MOVEMENT_ZOOM_OUT: {
                        camera->zoom -= velocity;
                    } break;
                default: {
                    UNREACHABLE();
                }
            }
        }
    } else {
        const v3_f32 forward = camera->front;
        const v3_f32 right = vec3_cross_normalized(forward, camera->world_up);
        const v3_f32 up = vec3_cross_normalized(right, forward);

        for (int32 i = 0; i < CAMERA_MAX_INPUTS; ++i) {
            switch(movement[i]) {
                case CAMERA_MOVEMENT_NONE: {
                    return;
                };
                case CAMERA_MOVEMENT_FORWARD: {
                        camera->location.x += forward.x * velocity;
                        camera->location.y += forward.y * velocity;
                        camera->location.z += forward.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_BACK: {
                        camera->location.x -= forward.x * velocity;
                        camera->location.y -= forward.y * velocity;
                        camera->location.z -= forward.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_LEFT: {
                        camera->location.x -= right.x * velocity;
                        camera->location.y -= right.y * velocity;
                        camera->location.z -= right.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_RIGHT: {
                        camera->location.x += right.x * velocity;
                        camera->location.y += right.y * velocity;
                        camera->location.z += right.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_UP: {
                        camera->location.x += up.x * velocity;
                        camera->location.y += up.y * velocity;
                        camera->location.z += up.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_DOWN: {
                        camera->location.x -= up.x * velocity;
                        camera->location.y -= up.y * velocity;
                        camera->location.z -= up.z * velocity;
                    } break;
                case CAMERA_MOVEMENT_PITCH_UP: {
                        camera->orientation.x += velocity;
                    } break;
                case CAMERA_MOVEMENT_PITCH_DOWN: {
                        camera->orientation.x -= velocity;
                    } break;
                case CAMERA_MOVEMENT_ROLL_LEFT: {
                        camera->orientation.z += velocity;
                    } break;
                case CAMERA_MOVEMENT_ROLL_RIGHT: {
                        camera->orientation.z -= velocity;
                    } break;
                case CAMERA_MOVEMENT_YAW_LEFT: {
                        camera->orientation.z += velocity;
                    } break;
                case CAMERA_MOVEMENT_YAW_RIGHT: {
                        camera->orientation.z -= velocity;
                    } break;
                case CAMERA_MOVEMENT_ZOOM_IN: {
                        camera->zoom += velocity;
                    } break;
                case CAMERA_MOVEMENT_ZOOM_OUT: {
                        camera->zoom -= velocity;
                    } break;
                default: {
                    UNREACHABLE();
                }
            }
        }
    }
}

/**
 * Size of the orthographic (ui) space = viewport in ui units (see Camera::ui_scale)
 */
FORCE_INLINE
v2_f32 camera_ui_dim(const Camera* const camera) NO_EXCEPT
{
    const f32 scale = camera->ui_scale > 0.0f ? camera->ui_scale : 1.0f;

    return { camera->viewport.width / scale, camera->viewport.height / scale };
}

FORCE_INLINE HOT_CODE
void camera_orth_matrix_lh(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    mat4_ortho_sparse_lh(
        matrices->orth,
        0.0f, camera_ui_dim(camera).width,
        0.0f, camera_ui_dim(camera).height,
        camera->znear,
        camera->zfar
    );
}

FORCE_INLINE HOT_CODE
void camera_ui_matrix_lh(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    mat4_ortho_sparse_lh(
        matrices->orth,
        0.0f, camera_ui_dim(camera).width,
        0.0f, camera_ui_dim(camera).height,
        camera->znear,
        camera->zfar
    );
}

FORCE_INLINE HOT_CODE
void camera_orth_matrix_rh_opengl(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    mat4_ortho_sparse_rh_opengl(
        matrices->orth,
        0.0f, camera_ui_dim(camera).width,
        0.0f, camera_ui_dim(camera).height,
        camera->znear,
        camera->zfar
    );
}

FORCE_INLINE HOT_CODE
void camera_orth_matrix_rh_vulkan(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    mat4_ortho_sparse_rh_vulkan(
        matrices->orth,
        0.0f, camera_ui_dim(camera).width,
        0.0f, camera_ui_dim(camera).height,
        camera->znear,
        camera->zfar
    );
}

FORCE_INLINE HOT_CODE
void camera_ui_matrix_rh_vulkan(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    mat4_ortho_sparse_rh_vulkan(
        matrices->orth,
        0.0f, camera_ui_dim(camera).width,
        0.0f, camera_ui_dim(camera).height,
        camera->znear,
        camera->zfar
    );
}

inline HOT_CODE
void camera_projection_matrix_lh(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    // Perspective: w = -z (rh) / z (lh), the sparse functions don't write the 0 entries
    // WARNING: projection[15] must be 0, with 1 the gpu divides by (depth + 1)
    //          = the eye is 1 unit behind the camera location (wider view than the culling expects)
    matrices->projection[15] = 0.0f;
    mat4_perspective_sparse_lh(
        matrices->projection,
        camera->fov,
        camera->aspect,
        camera->znear,
        camera->zfar
    );
}

inline HOT_CODE
void camera_projection_matrix_rh_opengl(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    // Perspective: w = -z (rh) / z (lh), the sparse functions don't write the 0 entries
    // WARNING: projection[15] must be 0, with 1 the gpu divides by (depth + 1)
    //          = the eye is 1 unit behind the camera location (wider view than the culling expects)
    matrices->projection[15] = 0.0f;
    mat4_perspective_sparse_rh(
        matrices->projection,
        camera->fov,
        camera->aspect,
        camera->znear,
        camera->zfar
    );
}

inline HOT_CODE
void camera_projection_matrix_rh_vulkan(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    // Perspective: w = -z (rh) / z (lh), the sparse functions don't write the 0 entries
    // WARNING: projection[15] must be 0, with 1 the gpu divides by (depth + 1)
    //          = the eye is 1 unit behind the camera location (wider view than the culling expects)
    matrices->projection[15] = 0.0f;
    // @bug Fix
    mat4_perspective_sparse_rh(
        matrices->projection,
        camera->fov,
        camera->aspect,
        camera->znear,
        camera->zfar
    );
}

// This is usually not used, since it is included in the view matrix
// expects the identity matrix
CONSTEXPR FORCE_INLINE
void camera_translation_matrix_sparse_rh(
    const Camera* const __restrict camera,
    f32* __restrict translation
) NO_EXCEPT
{
    translation[12] = camera->location.x;
    translation[13] = camera->location.y;
    translation[14] = camera->location.z;
}

CONSTEXPR FORCE_INLINE
void camera_translation_matrix_sparse_lh(
    const Camera* const __restrict camera,
    f32* __restrict translation
) NO_EXCEPT
{
    translation[12] = camera->location.x;
    translation[13] = camera->location.y;
    translation[14] = camera->location.z;
}

void
camera_view_matrix_lh(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    const v3_f32 zaxis = camera->front;
    const v3_f32 xaxis = camera->right;
    const v3_f32 yaxis = camera->up;

    // We tested if it would make sense to create a vec3_dot_sse version for the 3 dot products
    // The result was that it is not faster, only if we would do 4 dot products would we see an improvement
    matrices->view[0] = xaxis.x;
    matrices->view[1] = yaxis.x;
    matrices->view[2] = zaxis.x;
    //matrices->view[3] = 0.0f;
    matrices->view[4] = xaxis.y;
    matrices->view[5] = yaxis.y;
    matrices->view[6] = zaxis.y;
    //matrices->view[7] = 0.0f;
    matrices->view[8] = xaxis.z;
    matrices->view[9] = yaxis.z;
    matrices->view[10] = zaxis.z;
    //matrices->view[11] = 0.0f;
    matrices->view[12] = -vec3_dot(xaxis, camera->location);
    matrices->view[13] = -vec3_dot(yaxis, camera->location);
    matrices->view[14] = -vec3_dot(zaxis, camera->location);
    matrices->view[15] = 1.0f;
}

void
camera_view_matrix_rh_opengl(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    const v3_f32 zaxis = { -camera->front.x, -camera->front.y, -camera->front.z };
    const v3_f32 xaxis = camera->right;
    const v3_f32 yaxis = camera->up;

   // We tested if it would make sense to create a vec3_dot_sse version for the 3 dot products
    // The result was that it is not faster, only if we would do 4 dot products would we see an improvement
    matrices->view[0] = xaxis.x;
    matrices->view[1] = yaxis.x;
    matrices->view[2] = zaxis.x;
    //matrices->view[3] = 0.0f;
    matrices->view[4] = xaxis.y;
    matrices->view[5] = yaxis.y;
    matrices->view[6] = zaxis.y;
    //matrices->view[7] = 0.0f;
    matrices->view[8] = xaxis.z;
    matrices->view[9] = yaxis.z;
    matrices->view[10] = zaxis.z;
    //matrices->view[11] = 0.0f;
    matrices->view[12] = -vec3_dot(xaxis, camera->location);
    matrices->view[13] = -vec3_dot(yaxis, camera->location);
    matrices->view[14] = -vec3_dot(zaxis, camera->location);
    matrices->view[15] = 1.0f;
}

void
camera_view_matrix_rh_vulkan(
    CameraMatrices* const __restrict matrices,
    const Camera* const __restrict camera
) NO_EXCEPT
{
    const v3_f32 zaxis = { -camera->front.x, -camera->front.y, -camera->front.z };
    const v3_f32 xaxis = camera->right;
    const v3_f32 yaxis = camera->up;

    // We tested if it would make sense to create a vec3_dot_sse version for the 3 dot products
    // The result was that it is not faster, only if we would do 4 dot products would we see an improvement
    matrices->view[0] = xaxis.x;
    matrices->view[1] = yaxis.x;
    matrices->view[2] = zaxis.x;
    //matrices->view[3] = 0.0f;
    matrices->view[4] = xaxis.y;
    matrices->view[5] = yaxis.y;
    matrices->view[6] = zaxis.y;
    //matrices->view[7] = 0.0f;
    matrices->view[8] = xaxis.z;
    matrices->view[9] = yaxis.z;
    matrices->view[10] = zaxis.z;
    //matrices->view[11] = 0.0f;
    matrices->view[12] = -vec3_dot(xaxis, camera->location);
    matrices->view[13] = -vec3_dot(yaxis, camera->location);
    matrices->view[14] = -vec3_dot(zaxis, camera->location);
    matrices->view[15] = 1.0f;
}

/**
 * Same as nextafterf(value, target) for finite values (bit manipulation instead of a library call)
 * Called multiple times per UI element and frame
 */
FORCE_INLINE
f32 camera_float_step(f32 value, f32 target) NO_EXCEPT
{
    if (value == target) {
        return value;
    }

    if (value == 0.0f) {
        // Smallest denormal in the direction of the target
        return BITCAST(
            target > 0.0f
                ? 0x00000001U
                : 0x80000001U,
            f32
        );
    }

    uint32 bits = BITCAST(value, uint32);

    // Moving away from 0 = increasing the magnitude
    if ((value < target) == (value > 0.0f)) {
        ++bits;
    } else {
        --bits;
    }

    return BITCAST(bits, f32);
}

inline
f32 camera_step_closer(GpuApiType type, f32 value) NO_EXCEPT
{
    // WARNING: The value depends on the near and far plane.
    // The reason for this is they will get smaller and smaller with increasing zfar values
    // until the difference effectively becomes 0 -> vertices occupy the same zindex -> zfighting
    // For safety reasons we calculate a rather generous offset.
    // @performance Maybe it makes sense in the future to just pick a small CONST epsilon value
    switch (type) {
        case GPU_API_TYPE_SOFTWARE:
        case GPU_API_TYPE_OPENGL:
        case GPU_API_TYPE_VULKAN:
        case GPU_API_TYPE_DIRECTX_11:
        case GPU_API_TYPE_DIRECTX_12:
            return value + (camera_float_step(value, -999.9f) - value) * 1000.0f;
        default:
            UNREACHABLE();
    }
}

inline
f32 camera_step_away(GpuApiType type, f32 value) NO_EXCEPT
{
    switch (type) {
        case GPU_API_TYPE_SOFTWARE:
        case GPU_API_TYPE_OPENGL:
        case GPU_API_TYPE_VULKAN:
        case GPU_API_TYPE_DIRECTX_11:
        case GPU_API_TYPE_DIRECTX_12:
            return value + (camera_float_step(value, 999.9f) - value) * 1000.0f;
        default:
            UNREACHABLE();
    }
}

inline
void camera_init(Camera* const camera, GpuApiType gpu_api_type) NO_EXCEPT
{
    camera->znear = 0.1f;
    camera->zfar = 10000.0f;

    switch (gpu_api_type) {
        case GPU_API_TYPE_SOFTWARE: {
            camera_init_rh_opengl(camera);
        } break;
        case GPU_API_TYPE_OPENGL: {
            camera_init_rh_opengl(camera);
        } break;
        case GPU_API_TYPE_VULKAN:
        case GPU_API_TYPE_DIRECTX_11:
        case GPU_API_TYPE_DIRECTX_12: {
            // The camera survives a runtime switch of the gpu api -> same conventions as OpenGL,
            // the vulkan/directx shaders convert the clip space with vk_clip/dx_clip
            // (the world up of camera_init_rh_vulkan() would invert the yaw of the mouse rotation)
            camera_init_rh_opengl(camera);
        } break;
        default:
            UNREACHABLE();
    }
}

CONSTEXPR inline
bool aabb_intersects_frustum(
    const AABB_f32* const __restrict box,
    const Frustum* const __restrict frustum
) NO_EXCEPT
{
    for(int32 i = 0; i < 6; ++i) {
        const v4_f32 eq = frustum->eq[i];
        const v3_f32 positive = {
            eq.x >= 0.0f ? box->max.x : box->min.x,
            eq.y >= 0.0f ? box->max.y : box->min.y,
            eq.z >= 0.0f ? box->max.z : box->min.z
        };

        if(eq.x * positive.x + eq.y * positive.y + eq.z * positive.z + eq.w < 0) {
            return false;
        }
    }

    return true;
}

CONSTEXPR inline
bool aabb_intersects_frustum(
    const AABB_int32* const __restrict box,
    const Frustum* const __restrict frustum
) NO_EXCEPT
{
    for(int32 i = 0; i < 6; ++i) {
        const v4_f32 eq = frustum->eq[i];
        const v3_f32 positive = {
            (f32) (eq.x >= 0.0f ? box->max.x : box->min.x),
            (f32) (eq.y >= 0.0f ? box->max.y : box->min.y),
            (f32) (eq.z >= 0.0f ? box->max.z : box->min.z)
        };

        if(eq.x * positive.x + eq.y * positive.y + eq.z * positive.z + eq.w < 0) {
            return false;
        }
    }

    return true;
}

#if defined(OPENGL) && OPENGL
    #define camera_projection_matrix(matrices, camera) (matrices), camera_projection_matrix_rh_opengl((matrices), (camera))
    #define camera_orth_matrix(matrices, camera) camera_orth_matrix_rh_opengl((matrices), (camera))
    #define camera_ui_matrix(matrices, camera) camera_ui_matrix_rh_opengl((matrices), (camera))
    #define camera_view_matrix(matrices, camera) camera_view_matrix_rh_opengl((matrices), (camera))
    #define camera_translation_matrix_sparse(camera, translation) camera_translation_matrix_sparse_rh((camera), (translation))
#elif defined(VULKAN) && VULKAN
    #define camera_projection_matrix(matrices, camera) camera_projection_matrix_rh_vulkan((matrices), (camera))
    #define camera_orth_matrix(matrices, camera) camera_orth_matrix_rh_vulkan((matrices), (camera))
    #define camera_ui_matrix(matrices, camera) camera_ui_matrix_rh_vulkan((matrices), (camera))
    #define camera_view_matrix(matrices, camera) camera_view_matrix_rh_vulkan((matrices), (camera))
    #define camera_translation_matrix_sparse(camera, translation) camera_translation_matrix_sparse_rh((camera), (translation))
#elif defined(DIRECTX) && DIRECTX
    #define camera_projection_matrix(matrices, camera) camera_projection_matrix_lh((matrices), (camera))
    #define camera_orth_matrix(matrices, camera) camera_orth_matrix_lh((matrices), (camera))
    #define camera_ui_matrix(matrices, camera) camera_ui_matrix_lh((matrices), (camera))
    #define camera_view_matrix(matrices, camera) camera_view_matrix_lh((matrices), (camera))
    #define camera_translation_matrix_sparse(camera, translation) camera_translation_matrix_sparse_lh((camera), (translation))
#elif defined(SOFTWARE) && SOFTWARE
    // The software rasterizer uses the clip space conventions of OpenGL
    #define camera_projection_matrix(matrices, camera) camera_projection_matrix_rh_opengl((matrices), (camera))
    #define camera_orth_matrix(matrices, camera) camera_orth_matrix_rh_opengl((matrices), (camera))
    #define camera_ui_matrix(matrices, camera) camera_ui_matrix_rh_opengl((matrices), (camera))
    #define camera_view_matrix(matrices, camera) camera_view_matrix_rh_opengl((matrices), (camera))
    #define camera_translation_matrix_sparse(camera, translation) camera_translation_matrix_sparse_rh((camera), (translation))
#endif

#ifdef camera_projection_matrix
    /**
     * World space -> clip space of a camera
     *
     * @param const Camera*     camera      Camera
     * @param CameraMatrices*   matrices    Output: projection + view matrix
     * @param f32*              out         Output: projection * view
     * @param int32             steps       SIMD step size
     *
     * @return void
     */
    inline
    void camera_view_projection_matrix(
        const Camera* const __restrict camera, CameraMatrices* const __restrict matrices, f32 out[16], int32 steps
    ) NO_EXCEPT
    {
        camera_projection_matrix(matrices, camera);
        camera_view_matrix(matrices, camera);

        // f64: the view matrix contains the world position, f32 isn't precise enough
        f64 projection[16];
        f64 view[16];
        for (int32 i = 0; i < 16; ++i) {
            projection[i] = matrices->projection[i];
            view[i] = matrices->view[i];
        }

        f64 view_projection[16];
        mat4mat4_mult_f64(projection, view, view_projection, steps);
        for (int32 i = 0; i < 16; ++i) {
            out[i] = (f32) view_projection[i];
        }
    }
#endif

#endif