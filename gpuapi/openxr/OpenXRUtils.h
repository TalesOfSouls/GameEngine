/**
 * General purpose helpers for OpenXR: extensions + functions of the runtime, poses and fovs
 *
 * They only need the handles/values they work with, everything that needs the state of the headset
 * (session, swapchains, frame loop) is part of OpenXRContext.h.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENXR_UTILS_H
#define COMS_GPUAPI_OPENXR_UTILS_H

#include <math.h>

// EngineDependencies/openxr
#include <openxr/openxr.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../memory/BufferMemory.cpp"
#include "../../utils/StringUtils.h"
#include "../../math/matrix/Matrix.h"

/**
 * Is an instance extension supported by the runtime?
 *
 * @param const char*     name        Extension name
 * @param BufferMemory*   scratch     Temporary memory (the head doesn't move)
 *
 * @return bool false also if there is no runtime or the extension list doesn't fit into scratch
 */
static inline
bool openxr_extension_is_supported(const char* const __restrict name, BufferMemory* const __restrict scratch) NO_EXCEPT
{
    uint32 count = 0;
    XrResult result = xrEnumerateInstanceExtensionProperties(NULL, 0, &count, NULL);
    if (XR_FAILED(result) || !count) {
        LOG_1("[WARNING] OpenXR: no runtime (%d)", (int32) result);

        return false;
    }

    const size_t size = sizeof(XrExtensionProperties) * count;
    if (!buffer_has_space(scratch, size, alignof(XrExtensionProperties))) {
        LOG_1("[ERROR] OpenXR: %d extensions don't fit into the scratch memory", (int32) count);

        return false;
    }

    XrExtensionProperties* const properties = (XrExtensionProperties *) memory_get_temp(
        scratch, size, alignof(XrExtensionProperties)
    );

    for (uint32 i = 0; i < count; ++i) {
        properties[i] = {};
        properties[i].type = XR_TYPE_EXTENSION_PROPERTIES;
    }

    result = xrEnumerateInstanceExtensionProperties(NULL, count, &count, properties);

    bool found = false;
    for (uint32 i = 0; XR_SUCCEEDED(result) && i < count; ++i) {
        if (str_compare(properties[i].extensionName, name) == 0) {
            found = true;
            break;
        }
    }

    return found;
}

/**
 * Loads a function of the instance
 *
 * @return bool
 */
static inline
bool openxr_function_get(XrInstance instance, const char* const name, PFN_xrVoidFunction* const function) NO_EXCEPT
{
    const XrResult result = xrGetInstanceProcAddr(instance, name, function);
    if (XR_FAILED(result) || !*function) {
        LOG_1("[ERROR] OpenXR: function %s is missing (%d)", name, (int32) result);
        *function = NULL;

        return false;
    }

    return true;
}

/**
 * Rotates a vector by a quaternion
 *
 * @param const XrQuaternionf*  q   Unit quaternion
 * @param XrVector3f            v   Vector
 *
 * @return XrVector3f
 */
static inline
XrVector3f openxr_quat_rotate(const XrQuaternionf* const q, XrVector3f v) NO_EXCEPT
{
    // v' = v + 2w (q x v) + 2 q x (q x v)
    const XrVector3f t = {
        2.0f * (q->y * v.z - q->z * v.y),
        2.0f * (q->z * v.x - q->x * v.z),
        2.0f * (q->x * v.y - q->y * v.x),
    };

    return {
        v.x + q->w * t.x + (q->y * t.z - q->z * t.y),
        v.y + q->w * t.y + (q->z * t.x - q->x * t.z),
        v.z + q->w * t.z + (q->x * t.y - q->y * t.x),
    };
}

/**
 * View matrix of a pose (inverse of the pose, column major, OpenGL conventions)
 *
 * @param const XrPosef*    pose    Pose of the eye in the reference space
 * @param f32*              view    Output: reference space -> eye space
 *
 * @return void
 */
static inline
void openxr_pose_view_matrix(const XrPosef* const __restrict pose, f32* const __restrict view) NO_EXCEPT
{
    // Rotation of the pose: columns = rotated axes, the inverse is the transposed matrix
    const XrVector3f x = openxr_quat_rotate(&pose->orientation, { 1.0f, 0.0f, 0.0f });
    const XrVector3f y = openxr_quat_rotate(&pose->orientation, { 0.0f, 1.0f, 0.0f });
    const XrVector3f z = openxr_quat_rotate(&pose->orientation, { 0.0f, 0.0f, 1.0f });
    const XrVector3f p = pose->position;

    view[0] = x.x;
    view[1] = y.x;
    view[2] = z.x;
    view[3] = 0.0f;

    view[4] = x.y;
    view[5] = y.y;
    view[6] = z.y;
    view[7] = 0.0f;

    view[8] = x.z;
    view[9] = y.z;
    view[10] = z.z;
    view[11] = 0.0f;

    view[12] = -(x.x * p.x + x.y * p.y + x.z * p.z);
    view[13] = -(y.x * p.x + y.y * p.y + y.z * p.z);
    view[14] = -(z.x * p.x + z.y * p.y + z.z * p.z);
    view[15] = 1.0f;
}

/**
 * Projection matrix of an (asymmetric) fov (column major, OpenGL conventions = same as mat4_perspective_sparse_rh())
 *
 * @param const XrFovf* fov         Fov of the eye (angles in radians, left/down are negative)
 * @param f32           znear       Near plane
 * @param f32           zfar        Far plane
 * @param f32*          projection  Output
 *
 * @return void
 */
static inline
void openxr_fov_projection_matrix(const XrFovf* const __restrict fov, f32 znear, f32 zfar, f32* const __restrict projection) NO_EXCEPT
{
    memset(projection, 0, sizeof(f32) * 16);

    mat4_frustum_sparse_rh(
        projection,
        znear * tanf(fov->angleLeft), znear * tanf(fov->angleRight),
        znear * tanf(fov->angleDown), znear * tanf(fov->angleUp),
        znear, zfar
    );
}

#endif
