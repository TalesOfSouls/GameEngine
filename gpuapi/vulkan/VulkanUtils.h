/**
 * General purpose helpers around single vulkan objects and commands
 *
 * They only need the handles they work with, everything that needs the state of the render backend
 * (device, swapchain, frames in flight, uploads) is part of VulkanContext.h.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_VULKAN_UTILS_H
#define COMS_GPUAPI_VULKAN_UTILS_H

#include <vulkan/vulkan.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"

/**
 * Records a global memory barrier
 *
 * @param VkCommandBuffer       cmd         Command buffer
 * @param VkPipelineStageFlags  src_stage   Stages that have to finish first
 * @param VkAccessFlags         src_access  Writes that have to become visible
 * @param VkPipelineStageFlags  dst_stage   Stages that wait
 * @param VkAccessFlags         dst_access  Accesses that see the writes
 *
 * @return void
 */
FORCE_INLINE
void vulkan_memory_barrier(
    VkCommandBuffer cmd,
    VkPipelineStageFlags src_stage, VkAccessFlags src_access,
    VkPipelineStageFlags dst_stage, VkAccessFlags dst_access
) NO_EXCEPT
{
    VkMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = src_access;
    barrier.dstAccessMask = dst_access;

    vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0, 1, &barrier, 0, NULL, 0, NULL);
}

/**
 * Creates a descriptor set layout
 *
 * @param VkDevice                              device      Device
 * @param const VkDescriptorSetLayoutBinding*   bindings    Bindings
 * @param uint32                                count       Number of bindings
 *
 * @return VkDescriptorSetLayout VK_NULL_HANDLE on failure
 */
static inline
VkDescriptorSetLayout vulkan_descriptor_set_layout_create(
    VkDevice device,
    const VkDescriptorSetLayoutBinding* const __restrict bindings, uint32 count
) NO_EXCEPT
{
    VkDescriptorSetLayoutCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    info.bindingCount = count;
    info.pBindings = bindings;

    VkDescriptorSetLayout layout;
    const VkResult result = vkCreateDescriptorSetLayout(device, &info, NULL, &layout);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateDescriptorSetLayout: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return layout;
}

/**
 * Creates a pipeline layout with one push constant range
 *
 * @param VkDevice                      device          Device
 * @param const VkDescriptorSetLayout*  sets            Descriptor set layouts
 * @param uint32                        set_count       Number of descriptor set layouts
 * @param const VkPushConstantRange*    push_constants  Push constants
 *
 * @return VkPipelineLayout VK_NULL_HANDLE on failure
 */
static inline
VkPipelineLayout vulkan_pipeline_layout_create(
    VkDevice device,
    const VkDescriptorSetLayout* const __restrict sets, uint32 set_count,
    const VkPushConstantRange* const __restrict push_constants
) NO_EXCEPT
{
    VkPipelineLayoutCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = set_count;
    info.pSetLayouts = sets;
    info.pushConstantRangeCount = 1;
    info.pPushConstantRanges = push_constants;

    VkPipelineLayout layout;
    const VkResult result = vkCreatePipelineLayout(device, &info, NULL, &layout);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreatePipelineLayout: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return layout;
}

/**
 * Allocates descriptor sets
 *
 * @param VkDevice                      device  Device
 * @param VkDescriptorPool              pool    Descriptor pool
 * @param const VkDescriptorSetLayout*  layouts Layout of every set
 * @param uint32                        count   Number of sets
 * @param VkDescriptorSet*              sets    Output
 *
 * @return bool
 */
static inline
bool vulkan_descriptor_sets_allocate(
    VkDevice device, VkDescriptorPool pool,
    const VkDescriptorSetLayout* const __restrict layouts, uint32 count,
    VkDescriptorSet* const __restrict sets
) NO_EXCEPT
{
    VkDescriptorSetAllocateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    info.descriptorPool = pool;
    info.descriptorSetCount = count;
    info.pSetLayouts = layouts;

    const VkResult result = vkAllocateDescriptorSets(device, &info, sets);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkAllocateDescriptorSets: %d", (int32) result);

        return false;
    }

    return true;
}

/**
 * Describes the write of a buffer into a descriptor set
 *
 * Only fills the struct, the caller collects all writes for one vkUpdateDescriptorSets() call.
 *
 * @param VkDescriptorSet               set     Descriptor set
 * @param uint32                        binding Binding
 * @param VkDescriptorType              type    Uniform or storage buffer
 * @param const VkDescriptorBufferInfo* info    Buffer, must stay valid until vkUpdateDescriptorSets()
 *
 * @return VkWriteDescriptorSet
 */
FORCE_INLINE
VkWriteDescriptorSet vulkan_buffer_descriptor(
    VkDescriptorSet set, uint32 binding, VkDescriptorType type, const VkDescriptorBufferInfo* const info
) NO_EXCEPT
{
    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.dstBinding = binding;
    write.descriptorCount = 1;
    write.descriptorType = type;
    write.pBufferInfo = info;

    return write;
}

/**
 * Describes the write of a texture with its sampler into a descriptor set, see vulkan_buffer_descriptor()
 *
 * @param VkDescriptorSet               set     Descriptor set
 * @param uint32                        binding Binding
 * @param const VkDescriptorImageInfo*  info    Texture, must stay valid until vkUpdateDescriptorSets()
 *
 * @return VkWriteDescriptorSet
 */
FORCE_INLINE
VkWriteDescriptorSet vulkan_texture_descriptor(
    VkDescriptorSet set, uint32 binding, const VkDescriptorImageInfo* const info
) NO_EXCEPT
{
    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.dstBinding = binding;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = info;

    return write;
}

#endif
