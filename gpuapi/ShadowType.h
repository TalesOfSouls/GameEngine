/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SHADOW_TYPE_H
#define COMS_GPUAPI_SHADOW_TYPE_H

enum ShadowType : byte {
    SHADOW_TYPE_NONE,

    // The edges follow the texels of the shadow map
    SHADOW_TYPE_HARD,

    // The edges have the same softness everywhere
    SHADOW_TYPE_SOFT,

    // The edges get softer with the distance to the object that throws the shadow
    SHADOW_TYPE_SOFT_DISTANCE,
};

#endif
