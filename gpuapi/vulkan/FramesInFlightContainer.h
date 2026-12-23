/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_VULKAN_FRAMES_IN_FLIGHT_CONTAINER_H
#define COMS_GPUAPI_VULKAN_FRAMES_IN_FLIGHT_CONTAINER_H

#include "../../stdlib/Stdlib.h"
#include <vulkan/vulkan.h>

struct VulkanFrame {
    VkCommandBuffer cmd;

    // Signaled when the gpu finished the frame (created signaled)
    VkFence fence;
    VkSemaphore image_available;
};

#endif
