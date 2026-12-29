/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OBJECT_PHYSICS_TYPE_H
#define COMS_GPUAPI_OBJECT_PHYSICS_TYPE_H

#include "../stdlib/Stdlib.h"

enum ObjectPhysicsType : byte {
    // The hanging parts of the objects don't move
    OBJECT_PHYSICS_OFF,

    // They only swing if their object is moved
    OBJECT_PHYSICS_ON,

    // The wind also moves them
    OBJECT_PHYSICS_WIND,
    OBJECT_PHYSICS_SIZE,
};

#endif
