/**
 * Indexed draw command, the layout is the same for all gpu apis:
 *      OpenGL: DrawElementsIndirectCommand
 *      Vulkan: VkDrawIndexedIndirectCommand
 *      DirectX: D3D12_DRAW_INDEXED_ARGUMENTS
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_GPU_DRAW_INDEXED_COMMAND_H
#define COMS_GPUAPI_GPU_DRAW_INDEXED_COMMAND_H

#include "../stdlib/Stdlib.h"

struct GpuDrawIndexedCommand {
    uint32 index_count;
    uint32 instance_count;
    uint32 first_index;
    int32 vertex_offset;
    uint32 first_instance;
};

#endif
