/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_CAMERA_H
#define COMS_CAMERA_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "../gpuapi/GpuApiType.h"

#define CAMERA_MAX_INPUTS 4
// Zoom limits of the vertical fov (radians)
#define CAMERA_MIN_FOV (25.0f * OMS_PI_F32 / 180.0f)
#define CAMERA_MAX_FOV (100.0f * OMS_PI_F32 / 180.0f)

// Rotation per mouse count (before sensitivity), ~0.14 degrees
#define CAMERA_RADIANS_PER_COUNT 0.0025f

/**
 * Gpu API coordinate information
 *
 *          Coord-Sys.  NDC-X   NDC-Y   NDC-Z   Clip-Space-Z    Y-Axis
 * DirectX  left        [-1, 1] [-1, 1] [0, 1]  [0, 1]          Up = positive
 * Opengl   right       [-1, 1] [-1, 1] [-1, 1] [-1, 1]         Up = positive
 * Vulkan   right       [-1, 1] [-1, 1] [0, 1]  [0, 1]          Down = positive
 * Metal    right       [-1, 1] [-1, 1] [0, 1]  [0, 1]          Up = positive
 *
 * The first value in Z always represents the near value and the second value the far value
 */

enum CameraStateChanges : byte {
    CAMERA_STATE_CHANGE_NONE = 0,
    CAMERA_STATE_CHANGE_WINDOW = 1 << 0,
    CAMERA_STATE_CHANGE_POSITION = 1 << 1,
    CAMERA_STATE_CHANGE_ORIENTATION = 1 << 2,
    CAMERA_STATE_CHANGE_OTHER = 1 << 3, // e.g. fov, aspect, ...
    CAMERA_STATE_CHANGE_DIMENSIONLESS = 1 << 4
};

struct Frustum {
    // A frustum consists of 6 planes where every plane has the form ax + by + cz + d = 0
    // This means every plane requires 4 parameters
    union {
        f32 plane[6 * 4];
        v4_f32 eq[6];
    };
};

struct Camera {
    // @type CameraStateChanges
    byte state_changes;

    v3_f32 location;
    v4_f32 orientation;

    v3_f32 front;
    v3_f32 right;
    v3_f32 up;
    v3_f32 world_up;

    f32 speed;
    f32 sensitivity;
    f32 zoom;

    v2_f32 viewport;

    // Physical pixels per ui unit (0 = 1): the orthographic (ui) space is viewport / ui_scale
    // e.g. 2.0 on a phone = everything of the ui is twice as large, the ui layout has half the size of the window
    f32 ui_scale;

    // Vertical fov in radians (projection: ymax = znear * tan(fov / 2), see mat4_perspective_sparse_rh())
    // The horizontal fov follows from the aspect ratio
    f32 fov;
    f32 znear;
    f32 zfar;
    f32 aspect;
};

struct alignas(64) CameraMatrices {
    // Careful, you cannot change the order of this
    // The reason is we copy all of the data to the gpu in one go in some cases
    // If we would change the order we would also change the order of the data on the gpu
    // This of course could brick the shaders
    // However, if we use v16_f32 someone might assume that the internal data can use simd
    // BUT that is never the case, the camera data is not using simd since we are rarely performing operations at the moment
    // If this changes in the future and we use this for cpu calculations it could make sense to change to v16_f32 and store only when uploading to gpu
    f32 projection[16];
    f32 orth[16];
    f32 view[16];
    Frustum frustum;
};

#endif