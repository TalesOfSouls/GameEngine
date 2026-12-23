/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_DIRECT3D_FRAMES_IN_FLIGHT_CONTAINER_H
#define COMS_GPUAPI_DIRECT3D_FRAMES_IN_FLIGHT_CONTAINER_H

#include "../../stdlib/Stdlib.h"
#include <d3d12.h>

struct DirectXFrame {
    ID3D12CommandAllocator* allocator;

    // Fence value of the last submit of this slot (0 = never submitted)
    uint64 fence_value;
};

#endif
