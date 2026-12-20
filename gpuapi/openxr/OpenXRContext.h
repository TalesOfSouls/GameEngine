/**
 * OpenXR context of a vulkan render backend: instance, system (head mounted display), vulkan instance + device
 * (created through the runtime, XR_KHR_vulkan_enable2), session, reference space, swapchains + the frame loop
 *
 * Conventions:
 *      - Stereo view configuration, one swapchain per eye + one swapchain for a flat quad layer (e.g. the ui)
 *      - All swapchains have the same color format -> one render pass for all of them (VulkanContext::render_pass,
 *        the pipelines of the backend work with every swapchain)
 *      - Every swapchain image has a framebuffer (color + the depth image of its swapchain)
 *      - Space: LOCAL (origin = head position at the session start, y up, -z forward, meters)
 *      - The images are released after the command buffer was submitted to the queue of the session
 *
 * Unlike VulkanUtils.h nothing asserts: every function reports the failure (log + return value),
 * the caller decides what happens (e.g. no headset = render into the window).
 *
 * The swapchain image arrays are memory of the caller, see openxr_ctx_memory_size().
 *
 * Order of the calls:
 *      openxr_ctx_instance_create() -> openxr_ctx_vulkan_create() -> openxr_ctx_session_create()
 *      -> openxr_ctx_swapchains_create()
 *      per frame: openxr_ctx_events_poll() -> openxr_ctx_frame_begin() -> openxr_ctx_swapchain_acquire() ...
 *      -> (submit) -> openxr_ctx_swapchain_release() ... -> openxr_ctx_frame_end()
 *      openxr_ctx_session_destroy() -> vulkan_ctx_destroy() -> openxr_ctx_instance_destroy()
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENXR_CONTEXT_H
#define COMS_GPUAPI_OPENXR_CONTEXT_H

#include <math.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../memory/BufferMemory.cpp"
#include "../../utils/StringUtils.h"
#include "../../math/matrix/Matrix.h"
#include "../vulkan/VulkanContext.h"

#ifndef XR_USE_GRAPHICS_API_VULKAN
    #define XR_USE_GRAPHICS_API_VULKAN 1
#endif

// EngineDependencies/openxr
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#if _WIN32
    // Loader of the OpenXR SDK, the runtime (SteamVR, Meta Quest Link, ...) is found by the loader
    #pragma comment(lib, "openxr_loader.lib")
#endif

// Stereo view configuration
#define OPENXR_VIEW_COUNT 2

// Max. formats / extensions that are checked
#define OPENXR_CTX_MAX_FORMATS 64

enum OpenXRSwapchainType : byte {
    OPENXR_SWAPCHAIN_EYE_LEFT,
    OPENXR_SWAPCHAIN_EYE_RIGHT,

    // Flat layer in front of the user (e.g. the ui with the size of the window)
    OPENXR_SWAPCHAIN_QUAD,

    OPENXR_SWAPCHAIN_SIZE,
};

struct OpenXRSwapchain {
    XrSwapchain handle;
    VkExtent2D extent;

    uint32 image_count;

    // Acquired image (openxr_ctx_swapchain_acquire())
    uint32 image_index;
    bool acquired;

    // image_capacity elements each
    VkImage* images;
    VkImageView* image_views;
    VkFramebuffer* framebuffers;

    VulkanImage depth;
};

struct OpenXRContext {
    XrInstance instance;
    XrSystemId system;
    XrSession session;

    // LOCAL reference space
    XrSpace space;

    XrSessionState state;

    // Between xrBeginSession() and xrEndSession()
    bool running;

    // The runtime ends the session (headset menu, runtime closed, headset lost)
    bool exit_requested;

    // XR_KHR_vulkan_enable2
    PFN_xrGetVulkanGraphicsRequirements2KHR get_vulkan_graphics_requirements;
    PFN_xrCreateVulkanInstanceKHR create_vulkan_instance;
    PFN_xrGetVulkanGraphicsDevice2KHR get_vulkan_graphics_device;
    PFN_xrCreateVulkanDeviceKHR create_vulkan_device;

    // Color format of all swapchains
    VkFormat color_format;

    // Swapchain images (image_capacity elements per swapchain)
    uint32 image_capacity;
    OpenXRSwapchain swapchains[OPENXR_SWAPCHAIN_SIZE];

    // Frame of openxr_ctx_frame_begin()
    XrFrameState frame_state;
    bool frame_begun;

    // Eye poses + fovs of the frame (LOCAL space), the last valid ones if the tracking is lost
    XrView views[OPENXR_VIEW_COUNT];
    bool views_valid;

    // Quad layer: center in the LOCAL space + width in meters (the height follows from the swapchain)
    XrPosef quad_pose;
    f32 quad_width;
};

/**
 * Memory of the swapchain image arrays
 *
 * @param uint32 image_capacity Max. images per swapchain
 *
 * @return size_t
 */
CONSTEXPR FORCE_INLINE
size_t openxr_ctx_memory_size(uint32 image_capacity) NO_EXCEPT
{
    return (sizeof(VkImage) + sizeof(VkImageView) + sizeof(VkFramebuffer)) * image_capacity * OPENXR_SWAPCHAIN_SIZE;
}

/**
 * Distributes the memory of the swapchain image arrays (openxr_ctx_memory_size() bytes, 8 byte aligned)
 *
 * @param OpenXRContext*    ctx             Context
 * @param byte*             memory          Memory (zeroed)
 * @param uint32            image_capacity  Max. images per swapchain
 *
 * @return void
 */
static inline
void openxr_ctx_memory_set(OpenXRContext* const __restrict ctx, byte* __restrict memory, uint32 image_capacity) NO_EXCEPT
{
    ctx->image_capacity = image_capacity;

    for (int32 i = 0; i < OPENXR_SWAPCHAIN_SIZE; ++i) {
        OpenXRSwapchain* const swapchain = &ctx->swapchains[i];

        swapchain->images = (VkImage *) memory;
        memory += sizeof(VkImage) * image_capacity;

        swapchain->image_views = (VkImageView *) memory;
        memory += sizeof(VkImageView) * image_capacity;

        swapchain->framebuffers = (VkFramebuffer *) memory;
        memory += sizeof(VkFramebuffer) * image_capacity;
    }
}

/**
 * Is an instance extension supported by the runtime?
 *
 * @param const char*     name        Extension name
 * @param BufferMemory*   scratch     Temporary memory (the head doesn't move)
 *
 * @return bool false also if there is no runtime or the extension list doesn't fit into scratch
 */
static inline
bool openxr_ctx_extension_is_supported(const char* const __restrict name, BufferMemory* const __restrict scratch) NO_EXCEPT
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
bool openxr_ctx_function_get(XrInstance instance, const char* const name, PFN_xrVoidFunction* const function) NO_EXCEPT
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
 * Creates the instance + finds the head mounted display
 *
 * @param OpenXRContext*    ctx         Context
 * @param const char*       app_name    Application name
 * @param BufferMemory*     scratch     Temporary memory (the head doesn't move)
 *
 * @return bool false = no runtime, no vulkan support of the runtime or no headset
 */
static inline
bool openxr_ctx_instance_create(
    OpenXRContext* const __restrict ctx,
    const char* const __restrict app_name,
    BufferMemory* const __restrict scratch
) NO_EXCEPT
{
    if (!openxr_ctx_extension_is_supported(XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME, scratch)) {
        LOG_1("[WARNING] OpenXR: the runtime doesn't support %s", XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME);

        return false;
    }

    const char* const extensions[] = { XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME };

    XrInstanceCreateInfo create_info = {};
    create_info.type = XR_TYPE_INSTANCE_CREATE_INFO;
    str_copy(
        create_info.applicationInfo.applicationName, app_name,
        oms_min((int32) str_length(app_name), (int32) sizeof(create_info.applicationInfo.applicationName) - 1)
    );
    create_info.applicationInfo.applicationVersion = 1;
    str_copy(create_info.applicationInfo.engineName, "cOMS", (int32) sizeof("cOMS") - 1);
    create_info.applicationInfo.engineVersion = 1;
    // 1.0: supported by every runtime (1.1 runtimes accept 1.0 applications)
    create_info.applicationInfo.apiVersion = XR_API_VERSION_1_0;
    create_info.enabledExtensionCount = ARRAY_COUNT(extensions);
    create_info.enabledExtensionNames = extensions;

    XrResult result = xrCreateInstance(&create_info, &ctx->instance);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrCreateInstance: %d", (int32) result);
        ctx->instance = XR_NULL_HANDLE;

        return false;
    }

    XrInstanceProperties instance_properties = {};
    instance_properties.type = XR_TYPE_INSTANCE_PROPERTIES;
    if (XR_SUCCEEDED(xrGetInstanceProperties(ctx->instance, &instance_properties))) {
        LOG_1(
            "[INFO] OpenXR runtime: %s %d.%d.%d",
            instance_properties.runtimeName,
            (int32) XR_VERSION_MAJOR(instance_properties.runtimeVersion),
            (int32) XR_VERSION_MINOR(instance_properties.runtimeVersion),
            (int32) XR_VERSION_PATCH(instance_properties.runtimeVersion)
        );
    }

    if (!openxr_ctx_function_get(ctx->instance, "xrGetVulkanGraphicsRequirements2KHR", (PFN_xrVoidFunction *) &ctx->get_vulkan_graphics_requirements)
        || !openxr_ctx_function_get(ctx->instance, "xrCreateVulkanInstanceKHR", (PFN_xrVoidFunction *) &ctx->create_vulkan_instance)
        || !openxr_ctx_function_get(ctx->instance, "xrGetVulkanGraphicsDevice2KHR", (PFN_xrVoidFunction *) &ctx->get_vulkan_graphics_device)
        || !openxr_ctx_function_get(ctx->instance, "xrCreateVulkanDeviceKHR", (PFN_xrVoidFunction *) &ctx->create_vulkan_device)
    ) {
        return false;
    }

    XrSystemGetInfo system_info = {};
    system_info.type = XR_TYPE_SYSTEM_GET_INFO;
    system_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;

    result = xrGetSystem(ctx->instance, &system_info, &ctx->system);
    if (XR_FAILED(result)) {
        // XR_ERROR_FORM_FACTOR_UNAVAILABLE = the headset isn't connected (yet)
        LOG_1("[WARNING] OpenXR: no headset (%d)", (int32) result);
        ctx->system = XR_NULL_SYSTEM_ID;

        return false;
    }

    XrSystemProperties system_properties = {};
    system_properties.type = XR_TYPE_SYSTEM_PROPERTIES;
    if (XR_SUCCEEDED(xrGetSystemProperties(ctx->instance, ctx->system, &system_properties))) {
        LOG_1("[INFO] OpenXR headset: %s", system_properties.systemName);
    }

    return true;
}

/**
 * Creates the vulkan instance + device through the runtime (the runtime adds the extensions it needs)
 *
 * Replaces vulkan_ctx_instance_create() + vulkan_ctx_device_create() of the VulkanContext.
 * There is no surface: the images are presented by the runtime.
 *
 * @param OpenXRContext*    ctx         Context
 * @param VulkanContext*    vk          Vulkan context
 * @param const char*       app_name    Application name
 *
 * @return bool
 */
static inline
bool openxr_ctx_vulkan_create(
    OpenXRContext* const __restrict ctx,
    VulkanContext* const __restrict vk,
    const char* const __restrict app_name
) NO_EXCEPT
{
    // Must be called before the session is created
    XrGraphicsRequirementsVulkan2KHR requirements = {};
    requirements.type = XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN2_KHR;

    XrResult result = ctx->get_vulkan_graphics_requirements(ctx->instance, ctx->system, &requirements);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR vulkan requirements: %d", (int32) result);

        return false;
    }

    VkApplicationInfo app_info = {};
    app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app_info.pApplicationName = app_name;
    app_info.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.pEngineName = "cOMS";
    app_info.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.apiVersion = oms_max(
        (uint32) VK_API_VERSION_1_0,
        (uint32) VK_MAKE_VERSION(
            XR_VERSION_MAJOR(requirements.minApiVersionSupported),
            XR_VERSION_MINOR(requirements.minApiVersionSupported),
            0
        )
    );

    VkInstanceCreateInfo instance_info = {};
    instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instance_info.pApplicationInfo = &app_info;

    XrVulkanInstanceCreateInfoKHR xr_instance_info = {};
    xr_instance_info.type = XR_TYPE_VULKAN_INSTANCE_CREATE_INFO_KHR;
    xr_instance_info.systemId = ctx->system;
    xr_instance_info.pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
    xr_instance_info.vulkanCreateInfo = &instance_info;

    VkResult vk_result = VK_SUCCESS;
    result = ctx->create_vulkan_instance(ctx->instance, &xr_instance_info, &vk->instance, &vk_result);
    if (XR_FAILED(result) || vk_result != VK_SUCCESS) {
        LOG_1("[ERROR] OpenXR vulkan instance: %d (vulkan %d)", (int32) result, (int32) vk_result);
        vk->instance = VK_NULL_HANDLE;

        return false;
    }

    // The gpu the headset is connected to
    XrVulkanGraphicsDeviceGetInfoKHR device_get_info = {};
    device_get_info.type = XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR;
    device_get_info.systemId = ctx->system;
    device_get_info.vulkanInstance = vk->instance;

    result = ctx->get_vulkan_graphics_device(ctx->instance, &device_get_info, &vk->physical_device);
    if (XR_FAILED(result) || !vk->physical_device) {
        LOG_1("[ERROR] OpenXR vulkan physical device: %d", (int32) result);

        return false;
    }

    const int32 family = vulkan_ctx_graphics_queue_family(vk->physical_device);
    if (family < 0) {
        LOG_1("[ERROR] OpenXR: the gpu of the headset has no graphics queue");

        return false;
    }

    vk->queue_family = (uint32) family;

    const f32 priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {};
    queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info.queueFamilyIndex = vk->queue_family;
    queue_info.queueCount = 1;
    queue_info.pQueuePriorities = &priority;

    VkPhysicalDeviceFeatures features;
    vulkan_ctx_device_features(vk, &features);

    VkDeviceCreateInfo device_info = {};
    device_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    device_info.queueCreateInfoCount = 1;
    device_info.pQueueCreateInfos = &queue_info;
    device_info.pEnabledFeatures = &features;

    XrVulkanDeviceCreateInfoKHR xr_device_info = {};
    xr_device_info.type = XR_TYPE_VULKAN_DEVICE_CREATE_INFO_KHR;
    xr_device_info.systemId = ctx->system;
    xr_device_info.pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
    xr_device_info.vulkanPhysicalDevice = vk->physical_device;
    xr_device_info.vulkanCreateInfo = &device_info;

    result = ctx->create_vulkan_device(ctx->instance, &xr_device_info, &vk->device, &vk_result);
    if (XR_FAILED(result) || vk_result != VK_SUCCESS) {
        LOG_1("[ERROR] OpenXR vulkan device: %d (vulkan %d)", (int32) result, (int32) vk_result);
        vk->device = VK_NULL_HANDLE;

        return false;
    }

    return vulkan_ctx_device_queue_init(vk);
}

/**
 * Creates the session (vulkan binding) + the LOCAL reference space
 *
 * The session is started by openxr_ctx_events_poll() once the runtime is ready.
 *
 * @param OpenXRContext*        ctx Context
 * @param const VulkanContext*  vk  Vulkan context (openxr_ctx_vulkan_create())
 *
 * @return bool
 */
static inline
bool openxr_ctx_session_create(OpenXRContext* const __restrict ctx, const VulkanContext* const __restrict vk) NO_EXCEPT
{
    XrGraphicsBindingVulkan2KHR binding = {};
    binding.type = XR_TYPE_GRAPHICS_BINDING_VULKAN2_KHR;
    binding.instance = vk->instance;
    binding.physicalDevice = vk->physical_device;
    binding.device = vk->device;
    binding.queueFamilyIndex = vk->queue_family;
    binding.queueIndex = 0;

    XrSessionCreateInfo session_info = {};
    session_info.type = XR_TYPE_SESSION_CREATE_INFO;
    session_info.next = &binding;
    session_info.systemId = ctx->system;

    XrResult result = xrCreateSession(ctx->instance, &session_info, &ctx->session);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrCreateSession: %d", (int32) result);
        ctx->session = XR_NULL_HANDLE;

        return false;
    }

    XrReferenceSpaceCreateInfo space_info = {};
    space_info.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO;
    space_info.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
    space_info.poseInReferenceSpace.orientation.w = 1.0f;

    result = xrCreateReferenceSpace(ctx->session, &space_info, &ctx->space);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrCreateReferenceSpace: %d", (int32) result);
        ctx->space = XR_NULL_HANDLE;

        return false;
    }

    // Quad layer: 1.6 m wide, 1.2 m in front of the start position of the head, slightly below the eyes
    ctx->quad_pose.orientation.w = 1.0f;
    ctx->quad_pose.position.y = -0.15f;
    ctx->quad_pose.position.z = -1.2f;
    ctx->quad_width = 1.6f;

    return true;
}

/**
 * Destroys a swapchain + its framebuffers/views/depth image
 *
 * The gpu must not use the images anymore.
 *
 * @return void
 */
static inline
void openxr_ctx_swapchain_destroy(
    OpenXRContext* const __restrict ctx,
    const VulkanContext* const __restrict vk,
    OpenXRSwapchainType type
) NO_EXCEPT
{
    OpenXRSwapchain* const swapchain = &ctx->swapchains[type];

    if (vk->device) {
        for (uint32 i = 0; i < swapchain->image_count; ++i) {
            if (swapchain->framebuffers[i]) {
                vkDestroyFramebuffer(vk->device, swapchain->framebuffers[i], NULL);
                swapchain->framebuffers[i] = VK_NULL_HANDLE;
            }

            if (swapchain->image_views[i]) {
                vkDestroyImageView(vk->device, swapchain->image_views[i], NULL);
                swapchain->image_views[i] = VK_NULL_HANDLE;
            }

            swapchain->images[i] = VK_NULL_HANDLE;
        }

        vulkan_ctx_image_destroy(vk, &swapchain->depth);
    }

    if (swapchain->handle) {
        xrDestroySwapchain(swapchain->handle);
        swapchain->handle = XR_NULL_HANDLE;
    }

    swapchain->image_count = 0;
    swapchain->extent = {};
    swapchain->acquired = false;
}

/**
 * Creates a swapchain (ctx->color_format) + a framebuffer per image (VulkanContext::render_pass)
 *
 * @param OpenXRContext*        ctx     Context
 * @param const VulkanContext*  vk      Vulkan context (render pass + depth format exist)
 * @param OpenXRSwapchainType   type    Swapchain
 * @param uint32                width   Width in pixels
 * @param uint32                height  Height in pixels
 * @param BufferMemory*         scratch Temporary memory (the head doesn't move)
 *
 * @return bool
 */
static inline
bool openxr_ctx_swapchain_create(
    OpenXRContext* const __restrict ctx,
    const VulkanContext* const __restrict vk,
    OpenXRSwapchainType type,
    uint32 width, uint32 height,
    BufferMemory* const __restrict scratch
) NO_EXCEPT
{
    openxr_ctx_swapchain_destroy(ctx, vk, type);

    OpenXRSwapchain* const swapchain = &ctx->swapchains[type];

    XrSwapchainCreateInfo create_info = {};
    create_info.type = XR_TYPE_SWAPCHAIN_CREATE_INFO;
    create_info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
    create_info.format = (int64) ctx->color_format;
    create_info.sampleCount = 1;
    create_info.width = width;
    create_info.height = height;
    create_info.faceCount = 1;
    create_info.arraySize = 1;
    create_info.mipCount = 1;

    XrResult result = xrCreateSwapchain(ctx->session, &create_info, &swapchain->handle);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrCreateSwapchain %d: %d", (int32) type, (int32) result);
        swapchain->handle = XR_NULL_HANDLE;

        return false;
    }

    swapchain->extent.width = width;
    swapchain->extent.height = height;

    uint32 image_count = 0;
    result = xrEnumerateSwapchainImages(swapchain->handle, 0, &image_count, NULL);
    if (XR_FAILED(result) || !image_count || image_count > ctx->image_capacity) {
        LOG_1(
            "[ERROR] OpenXR swapchain %d: %d images (max. %d), result %d",
            (int32) type, (int32) image_count, (int32) ctx->image_capacity, (int32) result
        );
        openxr_ctx_swapchain_destroy(ctx, vk, type);

        return false;
    }

    // image_count <= image_capacity -> the size is bounded by the context
    XrSwapchainImageVulkan2KHR* const xr_images = (XrSwapchainImageVulkan2KHR *) memory_get_temp(
        scratch, sizeof(XrSwapchainImageVulkan2KHR) * image_count, alignof(XrSwapchainImageVulkan2KHR)
    );

    for (uint32 i = 0; i < image_count; ++i) {
        xr_images[i] = {};
        xr_images[i].type = XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR;
    }

    result = xrEnumerateSwapchainImages(
        swapchain->handle, image_count, &image_count, (XrSwapchainImageBaseHeader *) xr_images
    );

    if (XR_SUCCEEDED(result)) {
        for (uint32 i = 0; i < image_count; ++i) {
            swapchain->images[i] = xr_images[i].image;
        }
    }

    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR swapchain images %d: %d", (int32) type, (int32) result);
        openxr_ctx_swapchain_destroy(ctx, vk, type);

        return false;
    }

    swapchain->image_count = image_count;

    if (!vulkan_ctx_image_create(
            vk, &swapchain->depth, width, height,
            vk->depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT
        )
    ) {
        LOG_1("[ERROR] OpenXR swapchain %d: depth buffer", (int32) type);
        openxr_ctx_swapchain_destroy(ctx, vk, type);

        return false;
    }

    for (uint32 i = 0; i < image_count; ++i) {
        VkImageViewCreateInfo view_info = {};
        view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view_info.image = swapchain->images[i];
        view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view_info.format = ctx->color_format;
        view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        view_info.subresourceRange.levelCount = 1;
        view_info.subresourceRange.layerCount = 1;

        if (vkCreateImageView(vk->device, &view_info, NULL, &swapchain->image_views[i]) != VK_SUCCESS) {
            LOG_1("[ERROR] OpenXR swapchain %d: image view", (int32) type);
            swapchain->image_views[i] = VK_NULL_HANDLE;
            openxr_ctx_swapchain_destroy(ctx, vk, type);

            return false;
        }

        const VkImageView attachments[2] = { swapchain->image_views[i], swapchain->depth.view };

        VkFramebufferCreateInfo framebuffer_info = {};
        framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebuffer_info.renderPass = vk->render_pass;
        framebuffer_info.attachmentCount = ARRAY_COUNT(attachments);
        framebuffer_info.pAttachments = attachments;
        framebuffer_info.width = width;
        framebuffer_info.height = height;
        framebuffer_info.layers = 1;

        if (vkCreateFramebuffer(vk->device, &framebuffer_info, NULL, &swapchain->framebuffers[i]) != VK_SUCCESS) {
            LOG_1("[ERROR] OpenXR swapchain %d: framebuffer", (int32) type);
            swapchain->framebuffers[i] = VK_NULL_HANDLE;
            openxr_ctx_swapchain_destroy(ctx, vk, type);

            return false;
        }
    }

    return true;
}

/**
 * Picks the color format, creates the render pass + the swapchains of the eyes (recommended size) and of the quad
 *
 * Sets VulkanContext::render_pass (destroyed by vulkan_ctx_destroy()), ::surface_format.format + ::srgb
 * like the window swapchain would -> the backend creates its pipelines for this render pass.
 *
 * @param OpenXRContext*    ctx             Context
 * @param VulkanContext*    vk              Vulkan context
 * @param uint32            quad_width      Width of the quad swapchain in pixels (e.g. the window)
 * @param uint32            quad_height     Height of the quad swapchain in pixels
 * @param BufferMemory*     scratch         Temporary memory (the head doesn't move)
 *
 * @return bool
 */
static inline
bool openxr_ctx_swapchains_create(
    OpenXRContext* const __restrict ctx,
    VulkanContext* const __restrict vk,
    uint32 quad_width, uint32 quad_height,
    BufferMemory* const __restrict scratch
) NO_EXCEPT
{
    // Color format: sRGB if possible (the shaders write linear colors), the list is ordered by the runtime preference
    int64 formats[OPENXR_CTX_MAX_FORMATS];
    uint32 format_count = 0;
    XrResult result = xrEnumerateSwapchainFormats(ctx->session, ARRAY_COUNT(formats), &format_count, formats);
    if (XR_FAILED(result) || !format_count) {
        LOG_1("[ERROR] OpenXR swapchain formats: %d", (int32) result);

        return false;
    }

    ctx->color_format = VK_FORMAT_UNDEFINED;
    for (uint32 i = 0; i < format_count; ++i) {
        if (formats[i] == VK_FORMAT_R8G8B8A8_SRGB || formats[i] == VK_FORMAT_B8G8R8A8_SRGB) {
            ctx->color_format = (VkFormat) formats[i];
            break;
        }
    }

    for (uint32 i = 0; !ctx->color_format && i < format_count; ++i) {
        if (formats[i] == VK_FORMAT_R8G8B8A8_UNORM || formats[i] == VK_FORMAT_B8G8R8A8_UNORM) {
            ctx->color_format = (VkFormat) formats[i];
        }
    }

    if (!ctx->color_format) {
        LOG_1("[ERROR] OpenXR: no 8 bit rgba swapchain format");

        return false;
    }

    vk->surface_format.format = ctx->color_format;
    vk->srgb = ctx->color_format == VK_FORMAT_R8G8B8A8_SRGB || ctx->color_format == VK_FORMAT_B8G8R8A8_SRGB;

    if (!vulkan_ctx_depth_format_select(vk)) {
        return false;
    }

    // The runtime takes the images in the color attachment layout
    if (!vk->render_pass) {
        vk->render_pass = vulkan_ctx_color_render_pass_create(vk, ctx->color_format, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (!vk->render_pass) {
            return false;
        }
    }

    XrViewConfigurationView view_configs[OPENXR_VIEW_COUNT] = {};
    for (int32 i = 0; i < OPENXR_VIEW_COUNT; ++i) {
        view_configs[i].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
    }

    uint32 view_count = 0;
    result = xrEnumerateViewConfigurationViews(
        ctx->instance, ctx->system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
        OPENXR_VIEW_COUNT, &view_count, view_configs
    );

    if (XR_FAILED(result) || view_count != OPENXR_VIEW_COUNT) {
        LOG_1("[ERROR] OpenXR stereo views: %d (%d views)", (int32) result, (int32) view_count);

        return false;
    }

    for (int32 i = 0; i < OPENXR_VIEW_COUNT; ++i) {
        if (!openxr_ctx_swapchain_create(
                ctx, vk, (OpenXRSwapchainType) (OPENXR_SWAPCHAIN_EYE_LEFT + i),
                view_configs[i].recommendedImageRectWidth, view_configs[i].recommendedImageRectHeight, scratch
            )
        ) {
            return false;
        }
    }

    if (!openxr_ctx_swapchain_create(ctx, vk, OPENXR_SWAPCHAIN_QUAD, quad_width, quad_height, scratch)) {
        return false;
    }

    LOG_1(
        "[INFO] OpenXR swapchains: eyes %dx%d, quad %dx%d, format %d",
        (int32) view_configs[0].recommendedImageRectWidth, (int32) view_configs[0].recommendedImageRectHeight,
        (int32) quad_width, (int32) quad_height, (int32) ctx->color_format
    );

    return true;
}

/**
 * Re-creates the quad swapchain if its size changed (e.g. the window was resized)
 *
 * Waits for the gpu if the swapchain is re-created.
 *
 * @param OpenXRContext*        ctx     Context
 * @param const VulkanContext*  vk      Vulkan context
 * @param uint32                width   Width in pixels
 * @param uint32                height  Height in pixels
 * @param BufferMemory*         scratch Temporary memory (the head doesn't move)
 *
 * @return bool
 */
static inline
bool openxr_ctx_quad_resize(
    OpenXRContext* const __restrict ctx,
    const VulkanContext* const __restrict vk,
    uint32 width, uint32 height,
    BufferMemory* const __restrict scratch
) NO_EXCEPT
{
    const OpenXRSwapchain* const swapchain = &ctx->swapchains[OPENXR_SWAPCHAIN_QUAD];
    if (!width || !height
        || (swapchain->handle && swapchain->extent.width == width && swapchain->extent.height == height)
    ) {
        return swapchain->handle != XR_NULL_HANDLE;
    }

    vkDeviceWaitIdle(vk->device);

    return openxr_ctx_swapchain_create(ctx, vk, OPENXR_SWAPCHAIN_QUAD, width, height, scratch);
}

/**
 * Handles the events of the runtime: starts/stops the session
 *
 * @param OpenXRContext* ctx Context
 *
 * @return void
 */
static inline
void openxr_ctx_events_poll(OpenXRContext* const ctx) NO_EXCEPT
{
    XrEventDataBuffer event = {};
    event.type = XR_TYPE_EVENT_DATA_BUFFER;

    while (xrPollEvent(ctx->instance, &event) == XR_SUCCESS) {
        switch (event.type) {
            case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
                const XrEventDataSessionStateChanged* const changed = (const XrEventDataSessionStateChanged *) &event;
                ctx->state = changed->state;

                LOG_1("[INFO] OpenXR session state %d", (int32) ctx->state);

                switch (ctx->state) {
                    case XR_SESSION_STATE_READY: {
                        XrSessionBeginInfo begin_info = {};
                        begin_info.type = XR_TYPE_SESSION_BEGIN_INFO;
                        begin_info.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

                        const XrResult result = xrBeginSession(ctx->session, &begin_info);
                        if (XR_FAILED(result)) {
                            LOG_1("[ERROR] OpenXR xrBeginSession: %d", (int32) result);
                        } else {
                            ctx->running = true;
                        }
                    } break;
                    case XR_SESSION_STATE_STOPPING: {
                        xrEndSession(ctx->session);
                        ctx->running = false;
                    } break;
                    case XR_SESSION_STATE_EXITING:
                    case XR_SESSION_STATE_LOSS_PENDING: {
                        ctx->exit_requested = true;
                    } break;
                    default: {}
                }
            } break;
            case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING: {
                ctx->exit_requested = true;
            } break;
            default: {}
        }

        event = {};
        event.type = XR_TYPE_EVENT_DATA_BUFFER;
    }
}

/**
 * Waits for the next frame of the headset + starts it, locates the eyes
 *
 * openxr_ctx_frame_end() must follow if the frame was started (ctx->frame_begun), also if nothing is rendered.
 *
 * @param OpenXRContext* ctx Context
 *
 * @return bool true = the frame should be rendered (the views are valid)
 */
static inline
bool openxr_ctx_frame_begin(OpenXRContext* const ctx) NO_EXCEPT
{
    ctx->frame_begun = false;

    if (!ctx->running) {
        return false;
    }

    XrFrameWaitInfo wait_info = {};
    wait_info.type = XR_TYPE_FRAME_WAIT_INFO;

    ctx->frame_state = {};
    ctx->frame_state.type = XR_TYPE_FRAME_STATE;

    XrResult result = xrWaitFrame(ctx->session, &wait_info, &ctx->frame_state);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrWaitFrame: %d", (int32) result);

        return false;
    }

    XrFrameBeginInfo begin_info = {};
    begin_info.type = XR_TYPE_FRAME_BEGIN_INFO;

    result = xrBeginFrame(ctx->session, &begin_info);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrBeginFrame: %d", (int32) result);

        return false;
    }

    ctx->frame_begun = true;

    if (!ctx->frame_state.shouldRender) {
        return false;
    }

    XrViewLocateInfo locate_info = {};
    locate_info.type = XR_TYPE_VIEW_LOCATE_INFO;
    locate_info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    locate_info.displayTime = ctx->frame_state.predictedDisplayTime;
    locate_info.space = ctx->space;

    XrViewState view_state = {};
    view_state.type = XR_TYPE_VIEW_STATE;

    XrView views[OPENXR_VIEW_COUNT] = {};
    for (int32 i = 0; i < OPENXR_VIEW_COUNT; ++i) {
        views[i].type = XR_TYPE_VIEW;
    }

    uint32 view_count = 0;
    result = xrLocateViews(ctx->session, &locate_info, &view_state, OPENXR_VIEW_COUNT, &view_count, views);

    const XrViewStateFlags required = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
    if (XR_SUCCEEDED(result) && view_count == OPENXR_VIEW_COUNT
        && (view_state.viewStateFlags & required) == required
    ) {
        if (!ctx->views_valid) {
            // Once per session: start pose + fov of the left eye (diagnosis of runtime/headset differences)
            LOG_1(
                "[INFO] OpenXR first view: orientation %f %f %f %f",
                views[0].pose.orientation.x, views[0].pose.orientation.y,
                views[0].pose.orientation.z, views[0].pose.orientation.w
            );
            LOG_1(
                "[INFO] OpenXR first view: position %f %f %f",
                views[0].pose.position.x, views[0].pose.position.y, views[0].pose.position.z
            );
            LOG_1(
                "[INFO] OpenXR first view: fov left %f right %f up %f down %f",
                views[0].fov.angleLeft, views[0].fov.angleRight, views[0].fov.angleUp, views[0].fov.angleDown
            );
        }

        memcpy(ctx->views, views, sizeof(views));
        ctx->views_valid = true;
    }

    // Tracking lost: the last valid views are used
    return ctx->views_valid;
}

/**
 * Acquires the next image of a swapchain + waits until it can be written
 *
 * @return bool
 */
static inline
bool openxr_ctx_swapchain_acquire(OpenXRContext* const ctx, OpenXRSwapchainType type) NO_EXCEPT
{
    OpenXRSwapchain* const swapchain = &ctx->swapchains[type];

    XrSwapchainImageAcquireInfo acquire_info = {};
    acquire_info.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO;

    XrResult result = xrAcquireSwapchainImage(swapchain->handle, &acquire_info, &swapchain->image_index);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrAcquireSwapchainImage %d: %d", (int32) type, (int32) result);

        return false;
    }

    swapchain->acquired = true;

    XrSwapchainImageWaitInfo wait_info = {};
    wait_info.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO;
    wait_info.timeout = XR_INFINITE_DURATION;

    result = xrWaitSwapchainImage(swapchain->handle, &wait_info);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrWaitSwapchainImage %d: %d", (int32) type, (int32) result);

        return false;
    }

    return true;
}

/**
 * Releases the acquired image of a swapchain (after the commands that write it were submitted)
 *
 * @return void
 */
static inline
void openxr_ctx_swapchain_release(OpenXRContext* const ctx, OpenXRSwapchainType type) NO_EXCEPT
{
    OpenXRSwapchain* const swapchain = &ctx->swapchains[type];
    if (!swapchain->acquired) {
        return;
    }

    XrSwapchainImageReleaseInfo release_info = {};
    release_info.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO;

    xrReleaseSwapchainImage(swapchain->handle, &release_info);
    swapchain->acquired = false;
}

/**
 * Ends the frame of openxr_ctx_frame_begin(): projection layer of the eyes + the quad layer
 *
 * @param OpenXRContext*    ctx         Context
 * @param bool              rendered    The eye swapchains were rendered (false = no layers, e.g. tracking lost)
 * @param bool              quad        The quad swapchain was rendered
 *
 * @return void
 */
static inline
void openxr_ctx_frame_end(OpenXRContext* const ctx, bool rendered, bool quad) NO_EXCEPT
{
    if (!ctx->frame_begun) {
        return;
    }

    ctx->frame_begun = false;

    XrCompositionLayerProjectionView projection_views[OPENXR_VIEW_COUNT] = {};
    for (int32 i = 0; i < OPENXR_VIEW_COUNT; ++i) {
        const OpenXRSwapchain* const swapchain = &ctx->swapchains[OPENXR_SWAPCHAIN_EYE_LEFT + i];

        projection_views[i].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
        projection_views[i].pose = ctx->views[i].pose;
        projection_views[i].fov = ctx->views[i].fov;
        projection_views[i].subImage.swapchain = swapchain->handle;
        projection_views[i].subImage.imageRect.extent.width = (int32) swapchain->extent.width;
        projection_views[i].subImage.imageRect.extent.height = (int32) swapchain->extent.height;
    }

    XrCompositionLayerProjection projection = {};
    projection.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION;
    projection.space = ctx->space;
    projection.viewCount = OPENXR_VIEW_COUNT;
    projection.views = projection_views;

    // The ui is drawn over a transparent clear color with premultiplied alpha (default of OpenXR)
    const OpenXRSwapchain* const quad_swapchain = &ctx->swapchains[OPENXR_SWAPCHAIN_QUAD];

    XrCompositionLayerQuad quad_layer = {};
    quad_layer.type = XR_TYPE_COMPOSITION_LAYER_QUAD;
    quad_layer.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    quad_layer.space = ctx->space;
    quad_layer.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    quad_layer.subImage.swapchain = quad_swapchain->handle;
    quad_layer.subImage.imageRect.extent.width = (int32) quad_swapchain->extent.width;
    quad_layer.subImage.imageRect.extent.height = (int32) quad_swapchain->extent.height;
    quad_layer.pose = ctx->quad_pose;
    quad_layer.size.width = ctx->quad_width;
    quad_layer.size.height = quad_swapchain->extent.width
        ? ctx->quad_width * (f32) quad_swapchain->extent.height / (f32) quad_swapchain->extent.width
        : 0.0f;

    const XrCompositionLayerBaseHeader* layers[2];
    uint32 layer_count = 0;

    if (rendered && ctx->frame_state.shouldRender) {
        layers[layer_count++] = (const XrCompositionLayerBaseHeader *) &projection;
    }

    if (quad && ctx->frame_state.shouldRender) {
        layers[layer_count++] = (const XrCompositionLayerBaseHeader *) &quad_layer;
    }

    XrFrameEndInfo end_info = {};
    end_info.type = XR_TYPE_FRAME_END_INFO;
    end_info.displayTime = ctx->frame_state.predictedDisplayTime;
    end_info.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end_info.layerCount = layer_count;
    end_info.layers = layer_count ? layers : NULL;

    const XrResult result = xrEndFrame(ctx->session, &end_info);
    if (XR_FAILED(result)) {
        LOG_1("[ERROR] OpenXR xrEndFrame: %d", (int32) result);
    }
}

/**
 * Destroys the swapchains, the space + the session (before the vulkan device is destroyed)
 *
 * @param OpenXRContext*        ctx Context
 * @param const VulkanContext*  vk  Vulkan context
 *
 * @return void
 */
static inline
void openxr_ctx_session_destroy(OpenXRContext* const __restrict ctx, const VulkanContext* const __restrict vk) NO_EXCEPT
{
    if (vk->device) {
        vkDeviceWaitIdle(vk->device);
    }

    for (int32 i = 0; i < OPENXR_SWAPCHAIN_SIZE; ++i) {
        if (ctx->swapchains[i].images) {
            openxr_ctx_swapchain_destroy(ctx, vk, (OpenXRSwapchainType) i);
        }
    }

    if (ctx->space) {
        xrDestroySpace(ctx->space);
        ctx->space = XR_NULL_HANDLE;
    }

    if (ctx->session) {
        if (ctx->running) {
            xrEndSession(ctx->session);
            ctx->running = false;
        }

        xrDestroySession(ctx->session);
        ctx->session = XR_NULL_HANDLE;
    }
}

/**
 * Destroys the instance (after the vulkan instance was destroyed)
 *
 * @param OpenXRContext* ctx Context
 *
 * @return void
 */
static inline
void openxr_ctx_instance_destroy(OpenXRContext* const ctx) NO_EXCEPT
{
    if (ctx->instance) {
        xrDestroyInstance(ctx->instance);
        ctx->instance = XR_NULL_HANDLE;
    }

    ctx->system = XR_NULL_SYSTEM_ID;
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
