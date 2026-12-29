/**
 * Vulkan context of a render backend: instance, surface, device, swapchain (+ depth buffer, render pass,
 * framebuffers), frames in flight, buffers, textures, shader modules and pipelines
 *
 * Nothing asserts: every function reports the failure (log + return value),
 * the caller decides what happens (e.g. fall back to another gpu api if vulkan isn't available).
 *
 * The arrays (swapchain images, frames in flight) are memory of the caller, see vulkan_ctx_memory_size().
 *
 * Conventions:
 *      - One render pass: color (cleared) + depth (cleared), the color image is presented afterwards
 *      - Viewport + scissor are dynamic states (the pipelines survive a resize)
 *      - The surface keeps the orientation of the window (preTransform = identity if supported),
 *        the compositor rotates the image if the display is rotated (android), VK_SUBOPTIMAL_KHR is ignored
 *      - The caller re-creates the swapchain on size changes (swapchain_dirty), out of date swapchains are detected
 *      - Per frame data is written with vulkan_ctx_buffer_write() (mapped memory or the command buffer)
 *        + vulkan_ctx_buffer_write_barrier() before the render pass
 *      - Frames into images of someone else (e.g. OpenXR swapchains, gpuapi/openxr/OpenXRContext.h):
 *        vulkan_ctx_frame_begin_offscreen() -> vulkan_ctx_framebuffer_pass_begin() ... -> vulkan_ctx_frame_submit(),
 *        the instance/device may be created outside, vulkan_ctx_device_queue_init() must be called afterwards
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_VULKAN_CONTEXT_H
#define COMS_GPUAPI_VULKAN_CONTEXT_H

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../system/FrameCapture.h"
#include "../../memory/BufferMemory.cpp"
#include "../../utils/StringUtils.h"
#include "../../hash/GeneralHash.h"

#if __ANDROID__
    #ifndef VK_USE_PLATFORM_ANDROID_KHR
        #define VK_USE_PLATFORM_ANDROID_KHR 1
    #endif
#elif _WIN32
    #ifndef VK_USE_PLATFORM_WIN32_KHR
        #define VK_USE_PLATFORM_WIN32_KHR 1
    #endif

    #include <windows.h>
#endif

#include <vulkan/vulkan.h>

#if __ANDROID__
    #include <vulkan/vulkan_android.h>
#elif _WIN32
    #include <vulkan/vulkan_win32.h>
#elif __linux__
    #include "linux/VulkanSurface.h"
#endif

#include "VulkanUtils.h"
#include "FramesInFlightContainer.h"

// Max. physical devices / queue families that are checked
#define VULKAN_CTX_MAX_DEVICES 8
#define VULKAN_CTX_MAX_QUEUE_FAMILIES 16
#define VULKAN_CTX_MAX_SURFACE_FORMATS 64
#define VULKAN_CTX_MAX_PRESENT_MODES 8

struct VulkanImage {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
};

struct VulkanBuffer {
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkDeviceSize size;

    // Persistently mapped (host visible buffers), NULL otherwise
    void* mapped;
};

struct VulkanTexture {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkFormat format;
    int32 width;
    int32 height;
};

// Offscreen render target, created by vulkan_ctx_render_target_create()
struct VulkanRenderTarget {
    VulkanTexture texture;
    VkFramebuffer framebuffer;
};

struct VulkanContext {
    VkInstance instance;
    VkPhysicalDevice physical_device;
    VkPhysicalDeviceMemoryProperties memory_properties;
    VkDevice device;
    VkQueue queue;
    uint32 queue_family;
    VkCommandPool command_pool;

    VkSurfaceKHR surface;
    VkSwapchainKHR swapchain;
    VkSurfaceFormatKHR surface_format;
    VkFormat depth_format;
    VkExtent2D extent;
    VkRenderPass render_pass;
    VulkanImage depth;

    // The swapchain format is sRGB -> the hardware encodes the linear shader output
    // false = the shaders have to encode the output themselves
    bool srgb;

    bool vsync;

    #if __linux__ && !__ANDROID__
        // Window of the surface (Wayland only, otherwise NULL)
        const WindowPlatform* wl_window;

        // Vsync is on, we wait for the compositor instead of the driver (WaylandFrame.h)
        bool wl_vsync;
    #endif

    // The swapchain images can be copied (see vulkan_ctx_frame_capture_begin())
    bool swapchain_readable;

    // Out of date / size changed / vsync changed -> vulkan_ctx_swapchain_create() before the next frame
    bool swapchain_dirty;

    // The gpu doesn't see the writes of the cpu into mapped memory, tested by vulkan_ctx_mapped_memory_check()
    // -> vulkan_ctx_buffer_write() records the data into the command buffer instead
    // Android emulator (gfxstream): randomly for a whole run (= black screen, no ui), the self test
    // doesn't always catch it (the writes may get lost later) -> always on for this driver
    bool mapped_memory_unreliable;

    // multiDrawIndirect + drawIndirectFirstInstance are enabled: vkCmdDrawIndirect() with many draws
    // (otherwise one vkCmdDraw() per draw command)
    bool multi_draw_indirect;

    // The window still belongs to another gpu api (VK_ERROR_NATIVE_WINDOW_IN_USE_KHR)
    // Win32: the pixel format of opengl stays on the window after its context is destroyed
    // -> vulkan can only use the window after a restart (or with a new window)
    bool window_in_use;

    // Swapchain images (image_capacity elements each)
    uint32 image_capacity;
    uint32 image_count;
    uint32 image_index;
    VkImage* images;
    VkImageView* image_views;
    VkFramebuffer* framebuffers;

    // Signaled when the rendering into the swapchain image finished (one per image, the present waits for it)
    VkSemaphore* render_finished;

    // Frames in flight (frame_count elements)
    uint32 frame_count;
    uint32 frame_index;
    VulkanFrame* frames;
};

/**
 * Memory of the context arrays
 *
 * @param uint32 image_capacity Max. swapchain images
 * @param uint32 frame_count    Frames in flight
 *
 * @return size_t
 */
CONSTEXPR FORCE_INLINE
size_t vulkan_ctx_memory_size(uint32 image_capacity, uint32 frame_count) NO_EXCEPT
{
    return (sizeof(VkImage) + sizeof(VkImageView) + sizeof(VkFramebuffer) + sizeof(VkSemaphore)) * image_capacity
        + sizeof(VulkanFrame) * frame_count;
}

/**
 * Distributes the memory of the context arrays (vulkan_ctx_memory_size() bytes, 8 byte aligned)
 *
 * @param VulkanContext*    ctx             Context
 * @param byte*             memory          Memory (zeroed)
 * @param uint32            image_capacity  Max. swapchain images
 * @param uint32            frame_count     Frames in flight
 *
 * @return void
 */
static inline
void vulkan_ctx_memory_set(VulkanContext* const __restrict ctx, byte* __restrict memory, uint32 image_capacity, uint32 frame_count) NO_EXCEPT
{
    ctx->image_capacity = image_capacity;
    ctx->frame_count = frame_count;

    ctx->frames = (VulkanFrame *) memory;
    memory += sizeof(VulkanFrame) * frame_count;

    ctx->images = (VkImage *) memory;
    memory += sizeof(VkImage) * image_capacity;

    ctx->image_views = (VkImageView *) memory;
    memory += sizeof(VkImageView) * image_capacity;

    ctx->framebuffers = (VkFramebuffer *) memory;
    memory += sizeof(VkFramebuffer) * image_capacity;

    ctx->render_finished = (VkSemaphore *) memory;
}

/**
 * Creates the instance with the surface extensions of the platform
 *
 * @param VulkanContext*    ctx         Context
 * @param const char*       app_name    Application name
 *
 * @return bool
 */
static inline
bool vulkan_ctx_instance_create(VulkanContext* const __restrict ctx, const char* const __restrict app_name) NO_EXCEPT
{
    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        #if __ANDROID__
            VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,
        #elif _WIN32
            VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
        #elif __linux__
            vulkan_linux_surface_extension(),
        #endif
    };

    VkApplicationInfo app_info = {};
    app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app_info.pApplicationName = app_name;
    app_info.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.pEngineName = "cOMS";
    app_info.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create_info.pApplicationInfo = &app_info;
    create_info.enabledExtensionCount = ARRAY_COUNT(extensions);
    create_info.ppEnabledExtensionNames = extensions;

    const VkResult result = vkCreateInstance(&create_info, NULL, &ctx->instance);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateInstance: %d", (int32) result);
        ctx->instance = VK_NULL_HANDLE;

        return false;
    }

    return true;
}

#if __ANDROID__
    /**
     * Creates the surface of a native window
     *
     * @param VulkanContext*    ctx     Context
     * @param ANativeWindow*    window  Native window
     *
     * @return bool
     */
    static inline
    bool vulkan_ctx_surface_create(VulkanContext* const __restrict ctx, ANativeWindow* const __restrict window) NO_EXCEPT
    {
        VkAndroidSurfaceCreateInfoKHR create_info = {};
        create_info.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        create_info.window = window;

        const VkResult result = vkCreateAndroidSurfaceKHR(ctx->instance, &create_info, NULL, &ctx->surface);
        if (result != VK_SUCCESS) {
            LOG_1("[ERROR] Vulkan vkCreateAndroidSurfaceKHR: %d", (int32) result);
            ctx->surface = VK_NULL_HANDLE;

            return false;
        }

        return true;
    }
#elif _WIN32
    /**
     * Creates the surface of a window
     *
     * @param VulkanContext*    ctx         Context
     * @param HINSTANCE         instance    Module
     * @param HWND              hwnd        Window
     *
     * @return bool
     */
    static inline
    bool vulkan_ctx_surface_create(VulkanContext* const ctx, HINSTANCE instance, HWND hwnd) NO_EXCEPT
    {
        VkWin32SurfaceCreateInfoKHR create_info = {};
        create_info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        create_info.hinstance = instance;
        create_info.hwnd = hwnd;

        const VkResult result = vkCreateWin32SurfaceKHR(ctx->instance, &create_info, NULL, &ctx->surface);
        if (result != VK_SUCCESS) {
            LOG_1("[ERROR] Vulkan vkCreateWin32SurfaceKHR: %d", (int32) result);
            ctx->surface = VK_NULL_HANDLE;

            return false;
        }

        return true;
    }
#elif __linux__
    /**
     * Creates the surface of a window
     *
     * The connection of the window must be bound with display_server_bind() before the instance is created
     *
     * @param VulkanContext*        ctx             Context
     * @param const WindowPlatform* platform_window Window
     *
     * @return bool
     */
    static inline
    bool vulkan_ctx_surface_create(VulkanContext* const __restrict ctx, const WindowPlatform* const __restrict platform_window) NO_EXCEPT
    {
        ctx->wl_window = platform_window->wl_surface ? platform_window : NULL;

        return vulkan_linux_surface_create(ctx->instance, platform_window, &ctx->surface);
    }
#endif

/**
 * Destroys the surface (the swapchain must be destroyed before)
 *
 * @param VulkanContext* ctx Context
 *
 * @return void
 */
static inline
void vulkan_ctx_surface_destroy(VulkanContext* const ctx) NO_EXCEPT
{
    if (ctx->surface) {
        vkDestroySurfaceKHR(ctx->instance, ctx->surface, NULL);
        ctx->surface = VK_NULL_HANDLE;
    }
}

/**
 * Does the physical device support the swapchain extension?
 *
 * @param VkPhysicalDevice    physical_device Physical device
 * @param BufferMemory*       scratch         Temporary memory (the head doesn't move)
 *
 * @return bool false also if the extension list doesn't fit into scratch
 */
static inline
bool vulkan_ctx_device_swapchain_support(VkPhysicalDevice physical_device, BufferMemory* const scratch) NO_EXCEPT
{
    uint32 count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical_device, NULL, &count, NULL) != VK_SUCCESS || !count) {
        return false;
    }

    const size_t size = sizeof(VkExtensionProperties) * count;
    if (!buffer_has_space(scratch, size, alignof(VkExtensionProperties))) {
        LOG_1("[ERROR] Vulkan: %d device extensions don't fit into the scratch memory", (int32) count);

        return false;
    }

    VkExtensionProperties* const properties = (VkExtensionProperties *) memory_get_temp(
        scratch, size, alignof(VkExtensionProperties)
    );
    vkEnumerateDeviceExtensionProperties(physical_device, NULL, &count, properties);

    bool found = false;
    for (uint32 i = 0; i < count; ++i) {
        if (str_compare(properties[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
            found = true;
            break;
        }
    }

    return found;
}

/**
 * Finishes a created device: memory properties, queue + command pool
 *
 * Also used if the device was created by someone else (e.g. the OpenXR runtime, gpuapi/openxr/OpenXRContext.h),
 * ctx->physical_device, ctx->device + ctx->queue_family must be set.
 *
 * @param VulkanContext* ctx Context
 *
 * @return bool
 */
static inline
bool vulkan_ctx_device_queue_init(VulkanContext* const ctx) NO_EXCEPT
{
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(ctx->physical_device, &properties);
    vkGetPhysicalDeviceMemoryProperties(ctx->physical_device, &ctx->memory_properties);

    LOG_1(
        "[INFO] Vulkan device: %s (api %d.%d.%d)",
        properties.deviceName,
        (int32) VK_VERSION_MAJOR(properties.apiVersion),
        (int32) VK_VERSION_MINOR(properties.apiVersion),
        (int32) VK_VERSION_PATCH(properties.apiVersion)
    );

    vkGetDeviceQueue(ctx->device, ctx->queue_family, 0, &ctx->queue);

    VkCommandPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = ctx->queue_family;

    const VkResult result = vkCreateCommandPool(ctx->device, &pool_info, NULL, &ctx->command_pool);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateCommandPool: %d", (int32) result);
        ctx->command_pool = VK_NULL_HANDLE;

        return false;
    }

    return true;
}

/**
 * First graphics queue family of a physical device (no present support required)
 *
 * @param VkPhysicalDevice physical_device Physical device
 *
 * @return int32 Queue family, -1 if there is none
 */
static inline
int32 vulkan_ctx_graphics_queue_family(VkPhysicalDevice physical_device) NO_EXCEPT
{
    VkQueueFamilyProperties families[VULKAN_CTX_MAX_QUEUE_FAMILIES];
    uint32 family_count = ARRAY_COUNT(families);
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &family_count, families);

    for (uint32 f = 0; f < family_count; ++f) {
        if (families[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            return (int32) f;
        }
    }

    return -1;
}

/**
 * Optional device features that are enabled if the device supports them (sets the flags of the context)
 *
 * @param VulkanContext*            ctx         Context (physical_device must be set)
 * @param VkPhysicalDeviceFeatures* features    Features to enable (output)
 *
 * @return void
 */
static inline
void vulkan_ctx_device_features(VulkanContext* const __restrict ctx, VkPhysicalDeviceFeatures* const __restrict features) NO_EXCEPT
{
    VkPhysicalDeviceFeatures supported;
    vkGetPhysicalDeviceFeatures(ctx->physical_device, &supported);

    *features = {};

    // Many draw commands from a buffer with one call (e.g. not on older mobile gpus)
    ctx->multi_draw_indirect = supported.multiDrawIndirect && supported.drawIndirectFirstInstance;
    if (ctx->multi_draw_indirect) {
        features->multiDrawIndirect = VK_TRUE;
        features->drawIndirectFirstInstance = VK_TRUE;
    }
}

/**
 * Picks the physical device + queue family (graphics + present of the surface) and creates the device,
 * the queue and the command pool
 *
 * The surface must exist.
 *
 * @param VulkanContext*  ctx     Context
 * @param BufferMemory*   scratch Temporary memory (the head doesn't move)
 *
 * @return bool
 */
static inline
bool vulkan_ctx_device_create(VulkanContext* const __restrict ctx, BufferMemory* const __restrict scratch) NO_EXCEPT
{
    VkPhysicalDevice devices[VULKAN_CTX_MAX_DEVICES];
    uint32 device_count = ARRAY_COUNT(devices);

    VkResult result = vkEnumeratePhysicalDevices(ctx->instance, &device_count, devices);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || !device_count) {
        LOG_1("[ERROR] Vulkan: no physical device (%d)", (int32) result);

        return false;
    }

    int32 best_score = -1;
    for (uint32 d = 0; d < device_count; ++d) {
        VkQueueFamilyProperties families[VULKAN_CTX_MAX_QUEUE_FAMILIES];
        uint32 family_count = ARRAY_COUNT(families);
        vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &family_count, families);

        int32 family = -1;
        for (uint32 f = 0; f < family_count; ++f) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(devices[d], f, ctx->surface, &present);

            if ((families[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                family = (int32) f;
                break;
            }
        }

        if (family < 0 || !vulkan_ctx_device_swapchain_support(devices[d], scratch)) {
            continue;
        }

        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(devices[d], &properties);

        const int32 score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3
            : (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2
            : (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? 0 : 1));

        if (score > best_score) {
            best_score = score;
            ctx->physical_device = devices[d];
            ctx->queue_family = (uint32) family;
        }
    }

    if (best_score < 0) {
        LOG_1("[ERROR] Vulkan: no device can present to the surface");

        return false;
    }

    const f32 priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {};
    queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info.queueFamilyIndex = ctx->queue_family;
    queue_info.queueCount = 1;
    queue_info.pQueuePriorities = &priority;

    const char* extensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkPhysicalDeviceFeatures features;
    vulkan_ctx_device_features(ctx, &features);

    VkDeviceCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create_info.queueCreateInfoCount = 1;
    create_info.pQueueCreateInfos = &queue_info;
    create_info.enabledExtensionCount = ARRAY_COUNT(extensions);
    create_info.ppEnabledExtensionNames = extensions;
    create_info.pEnabledFeatures = &features;

    result = vkCreateDevice(ctx->physical_device, &create_info, NULL, &ctx->device);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateDevice: %d", (int32) result);
        ctx->device = VK_NULL_HANDLE;

        return false;
    }

    return vulkan_ctx_device_queue_init(ctx);
}

/**
 * Creates the command buffers + sync objects of the frames in flight
 *
 * @param VulkanContext* ctx Context
 *
 * @return bool
 */
static inline
bool vulkan_ctx_frames_create(VulkanContext* const ctx) NO_EXCEPT
{
    for (uint32 i = 0; i < ctx->frame_count; ++i) {
        VulkanFrame* const frame = &ctx->frames[i];

        VkCommandBufferAllocateInfo alloc_info = {};
        alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        alloc_info.commandPool = ctx->command_pool;
        alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc_info.commandBufferCount = 1;

        VkFenceCreateInfo fence_info = {};
        fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        VkSemaphoreCreateInfo semaphore_info = {};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        if (vkAllocateCommandBuffers(ctx->device, &alloc_info, &frame->cmd) != VK_SUCCESS
            || vkCreateFence(ctx->device, &fence_info, NULL, &frame->fence) != VK_SUCCESS
            || vkCreateSemaphore(ctx->device, &semaphore_info, NULL, &frame->image_available) != VK_SUCCESS
        ) {
            LOG_1("[ERROR] Vulkan: frame %d sync objects", (int32) i);

            return false;
        }
    }

    ctx->frame_index = 0;

    return true;
}

/**
 * Returns the memory type index or UINT32_MAX
 *
 * @param const VulkanContext*  ctx         Context
 * @param uint32                type_bits   Allowed types (VkMemoryRequirements::memoryTypeBits)
 * @param VkMemoryPropertyFlags properties  Required properties
 *
 * @return uint32
 */
static inline
uint32 vulkan_ctx_memory_type(const VulkanContext* const ctx, uint32 type_bits, VkMemoryPropertyFlags properties) NO_EXCEPT
{
    for (uint32 i = 0; i < ctx->memory_properties.memoryTypeCount; ++i) {
        if ((type_bits & (1U << i))
            && (ctx->memory_properties.memoryTypes[i].propertyFlags & properties) == properties
        ) {
            return i;
        }
    }

    return UINT32_MAX;
}

/**
 * Creates a 2D image + its memory + view
 *
 * @return bool
 */
static inline
bool vulkan_ctx_image_create(
    const VulkanContext* const __restrict ctx,
    VulkanImage* const __restrict image,
    uint32 width, uint32 height,
    VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect
) NO_EXCEPT
{
    VkImageCreateInfo image_info = {};
    image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType = VK_IMAGE_TYPE_2D;
    image_info.extent = { width, height, 1 };
    image_info.mipLevels = 1;
    image_info.arrayLayers = 1;
    image_info.format = format;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    image_info.usage = usage;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(ctx->device, &image_info, NULL, &image->image) != VK_SUCCESS) {
        image->image = VK_NULL_HANDLE;

        return false;
    }

    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(ctx->device, image->image, &requirements);

    VkMemoryAllocateInfo alloc_info = {};
    alloc_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.allocationSize = requirements.size;
    alloc_info.memoryTypeIndex = vulkan_ctx_memory_type(ctx, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (alloc_info.memoryTypeIndex == UINT32_MAX
        || vkAllocateMemory(ctx->device, &alloc_info, NULL, &image->memory) != VK_SUCCESS
    ) {
        image->memory = VK_NULL_HANDLE;

        return false;
    }

    vkBindImageMemory(ctx->device, image->image, image->memory, 0);

    VkImageViewCreateInfo view_info = {};
    view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image = image->image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format = format;
    view_info.subresourceRange.aspectMask = aspect;
    view_info.subresourceRange.levelCount = 1;
    view_info.subresourceRange.layerCount = 1;

    if (vkCreateImageView(ctx->device, &view_info, NULL, &image->view) != VK_SUCCESS) {
        image->view = VK_NULL_HANDLE;

        return false;
    }

    return true;
}

static inline
void vulkan_ctx_image_destroy(const VulkanContext* const __restrict ctx, VulkanImage* const __restrict image) NO_EXCEPT
{
    if (image->view) {
        vkDestroyImageView(ctx->device, image->view, NULL);
    }

    if (image->image) {
        vkDestroyImage(ctx->device, image->image, NULL);
    }

    if (image->memory) {
        vkFreeMemory(ctx->device, image->memory, NULL);
    }

    *image = {};
}

/**
 * Creates a render pass with the conventions of the context (color + depth, both cleared)
 *
 * All render passes of one color format are compatible -> the pipelines of ctx->render_pass also work with them.
 *
 * @param const VulkanContext*  ctx             Context (ctx->depth_format must be set)
 * @param VkFormat              color_format    Color format
 * @param VkImageLayout         final_layout    Layout of the color image afterwards
 *                                              (swapchain: VK_IMAGE_LAYOUT_PRESENT_SRC_KHR)
 *
 * @return VkRenderPass VK_NULL_HANDLE on failure
 */
static inline
VkRenderPass vulkan_ctx_color_render_pass_create(
    const VulkanContext* const ctx, VkFormat color_format, VkImageLayout final_layout
) NO_EXCEPT
{
    VkAttachmentDescription attachments[2] = {};
    attachments[0].format = color_format;
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[0].finalLayout = final_layout;

    attachments[1].format = ctx->depth_format;
    attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference color_ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference depth_ref = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color_ref;
    subpass.pDepthStencilAttachment = &depth_ref;

    // The color/depth writes wait for the image (acquire semaphore) + the previous frame's depth usage
    VkSubpassDependency dependency = {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    create_info.attachmentCount = ARRAY_COUNT(attachments);
    create_info.pAttachments = attachments;
    create_info.subpassCount = 1;
    create_info.pSubpasses = &subpass;
    create_info.dependencyCount = 1;
    create_info.pDependencies = &dependency;

    VkRenderPass render_pass;
    const VkResult result = vkCreateRenderPass(ctx->device, &create_info, NULL, &render_pass);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateRenderPass: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return render_pass;
}

/**
 * Creates the render pass of the swapchain (the color image is presented afterwards)
 *
 * @param VulkanContext* ctx Context
 *
 * @return bool
 */
static inline
bool vulkan_ctx_render_pass_create(VulkanContext* const ctx) NO_EXCEPT
{
    ctx->render_pass = vulkan_ctx_color_render_pass_create(
        ctx, ctx->surface_format.format, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
    );

    return ctx->render_pass != VK_NULL_HANDLE;
}

/**
 * Picks the depth format (once)
 *
 * @param VulkanContext* ctx Context
 *
 * @return bool false = no supported depth format
 */
static inline
bool vulkan_ctx_depth_format_select(VulkanContext* const ctx) NO_EXCEPT
{
    if (ctx->depth_format) {
        return true;
    }

    const VkFormat depth_formats[] = { VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM };
    for (uint32 i = 0; i < (uint32) ARRAY_COUNT(depth_formats); ++i) {
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(ctx->physical_device, depth_formats[i], &properties);

        if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            ctx->depth_format = depth_formats[i];

            return true;
        }
    }

    LOG_1("[ERROR] Vulkan: no depth format");

    return false;
}

/**
 * Destroys the swapchain + everything that depends on its images (not the render pass)
 *
 * @param VulkanContext* ctx Context
 *
 * @return void
 */
static inline
void vulkan_ctx_swapchain_destroy(VulkanContext* const ctx) NO_EXCEPT
{
    if (!ctx->device) {
        return;
    }

    vkDeviceWaitIdle(ctx->device);

    for (uint32 i = 0; i < ctx->image_count; ++i) {
        if (ctx->framebuffers[i]) {
            vkDestroyFramebuffer(ctx->device, ctx->framebuffers[i], NULL);
            ctx->framebuffers[i] = VK_NULL_HANDLE;
        }

        if (ctx->image_views[i]) {
            vkDestroyImageView(ctx->device, ctx->image_views[i], NULL);
            ctx->image_views[i] = VK_NULL_HANDLE;
        }

        if (ctx->render_finished[i]) {
            vkDestroySemaphore(ctx->device, ctx->render_finished[i], NULL);
            ctx->render_finished[i] = VK_NULL_HANDLE;
        }
    }

    vulkan_ctx_image_destroy(ctx, &ctx->depth);

    if (ctx->swapchain) {
        vkDestroySwapchainKHR(ctx->device, ctx->swapchain, NULL);
        ctx->swapchain = VK_NULL_HANDLE;
    }

    ctx->image_count = 0;
}

/**
 * Creates (or re-creates) the swapchain, the depth buffer + the framebuffers
 *
 * The render pass is created on the first call, it stays the same as long as the formats don't change.
 * A different color format (rare, e.g. another surface) creates a new render pass -> the caller must
 * re-create its pipelines if ctx->render_pass changed.
 *
 * @param VulkanContext*    ctx     Context
 * @param uint32            width   Window width (used if the surface has no fixed size)
 * @param uint32            height  Window height
 * @param bool              vsync   Vertical sync (fifo) or the lowest latency mode the surface supports
 *
 * @return bool false = no swapchain (e.g. the window has no size, the surface is lost)
 */
static inline
bool vulkan_ctx_swapchain_create(VulkanContext* const ctx, uint32 width, uint32 height, bool vsync) NO_EXCEPT
{
    vulkan_ctx_swapchain_destroy(ctx);

    ctx->swapchain_dirty = false;
    ctx->vsync = vsync;

    if (!ctx->surface) {
        return false;
    }

    VkSurfaceCapabilitiesKHR caps;
    VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx->physical_device, ctx->surface, &caps);
    if (result != VK_SUCCESS) {
        // Surface lost = the window is being closed (win32) or the app moved to the background (android)
        // -> expected, the render thread retries every frame, no log spam
        if (result != VK_ERROR_SURFACE_LOST_KHR) {
            LOG_1("[ERROR] Vulkan surface capabilities: %d", (int32) result);
        }

        return false;
    }

    // Size: the surface size, the window size if the surface doesn't define one
    VkExtent2D extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = oms_clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = oms_clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }

    // The identity transform keeps the orientation of the window, the compositor rotates the image if the
    // display is rotated (android) -> the swapchain has the size of the window
    // (the surface size may be the size in the natural orientation of the display)
    VkSurfaceTransformFlagBitsKHR transform = caps.currentTransform;
    if (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) {
        if (caps.currentTransform != VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR && width && height) {
            extent.width = width;
            extent.height = height;
        }

        transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    }

    if (!extent.width || !extent.height) {
        return false;
    }

    // Format: sRGB if possible (the shaders write linear colors)
    VkSurfaceFormatKHR formats[VULKAN_CTX_MAX_SURFACE_FORMATS];
    uint32 format_count = ARRAY_COUNT(formats);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(ctx->physical_device, ctx->surface, &format_count, formats);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || !format_count) {
        LOG_1("[ERROR] Vulkan surface formats: %d", (int32) result);

        return false;
    }

    VkSurfaceFormatKHR surface_format = formats[0];
    for (uint32 i = 0; i < format_count; ++i) {
        if ((formats[i].format == VK_FORMAT_R8G8B8A8_SRGB || formats[i].format == VK_FORMAT_B8G8R8A8_SRGB)
            && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR
        ) {
            surface_format = formats[i];
            break;
        }
    }

    ctx->srgb = surface_format.format == VK_FORMAT_R8G8B8A8_SRGB || surface_format.format == VK_FORMAT_B8G8R8A8_SRGB;

    // Present mode: fifo is always supported
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync) {
        VkPresentModeKHR modes[VULKAN_CTX_MAX_PRESENT_MODES];
        uint32 mode_count = ARRAY_COUNT(modes);
        vkGetPhysicalDeviceSurfacePresentModesKHR(ctx->physical_device, ctx->surface, &mode_count, modes);

        for (uint32 i = 0; i < mode_count; ++i) {
            if (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
                present_mode = modes[i];
                break;
            }

            if (modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
                present_mode = modes[i];
            }
        }
    }

    #if __linux__ && !__ANDROID__
        // Fifo blocks the render thread as long as the window is hidden
        ctx->wl_vsync = false;
        if (vsync && ctx->wl_window) {
            VkPresentModeKHR modes[VULKAN_CTX_MAX_PRESENT_MODES];
            uint32 mode_count = ARRAY_COUNT(modes);
            vkGetPhysicalDeviceSurfacePresentModesKHR(ctx->physical_device, ctx->surface, &mode_count, modes);

            for (uint32 i = 0; i < mode_count; ++i) {
                if (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
                    present_mode = modes[i];
                    ctx->wl_vsync = true;
                    break;
                }
            }
        }
    #endif

    uint32 image_count = caps.minImageCount + 1;
    if (caps.maxImageCount && image_count > caps.maxImageCount) {
        image_count = caps.maxImageCount;
    }

    if (image_count > ctx->image_capacity) {
        image_count = ctx->image_capacity;
    }

    VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & composite)) {
        composite = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
            ? VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
            : (VkCompositeAlphaFlagBitsKHR) (caps.supportedCompositeAlpha & (~caps.supportedCompositeAlpha + 1));
    }

    VkSwapchainCreateInfoKHR create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    create_info.surface = ctx->surface;
    create_info.minImageCount = image_count;
    create_info.imageFormat = surface_format.format;
    create_info.imageColorSpace = surface_format.colorSpace;
    create_info.imageExtent = extent;
    create_info.imageArrayLayers = 1;
    create_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    // Optional: copies of the frame (FrameCapture.h)
    ctx->swapchain_readable = (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
    if (ctx->swapchain_readable) {
        create_info.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }

    create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    create_info.preTransform = transform;
    create_info.compositeAlpha = composite;
    create_info.presentMode = present_mode;
    create_info.clipped = VK_TRUE;

    result = vkCreateSwapchainKHR(ctx->device, &create_info, NULL, &ctx->swapchain);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateSwapchainKHR: %d", (int32) result);
        ctx->swapchain = VK_NULL_HANDLE;
        ctx->window_in_use = result == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR;

        return false;
    }

    ctx->extent = extent;

    image_count = ctx->image_capacity;
    result = vkGetSwapchainImagesKHR(ctx->device, ctx->swapchain, &image_count, ctx->images);
    if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
        LOG_1("[ERROR] Vulkan swapchain images: %d", (int32) result);
        vulkan_ctx_swapchain_destroy(ctx);

        return false;
    }

    ctx->image_count = image_count;

    vulkan_ctx_depth_format_select(ctx);

    // Render pass (first call / other color format)
    if (!ctx->render_pass || ctx->surface_format.format != surface_format.format) {
        if (ctx->render_pass) {
            vkDestroyRenderPass(ctx->device, ctx->render_pass, NULL);
            ctx->render_pass = VK_NULL_HANDLE;
        }

        ctx->surface_format = surface_format;
        if (!vulkan_ctx_render_pass_create(ctx)) {
            vulkan_ctx_swapchain_destroy(ctx);

            return false;
        }
    }

    if (!vulkan_ctx_image_create(
            ctx, &ctx->depth, extent.width, extent.height,
            ctx->depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT
        )
    ) {
        LOG_1("[ERROR] Vulkan depth buffer");
        vulkan_ctx_swapchain_destroy(ctx);

        return false;
    }

    for (uint32 i = 0; i < ctx->image_count; ++i) {
        VkImageViewCreateInfo view_info = {};
        view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view_info.image = ctx->images[i];
        view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view_info.format = surface_format.format;
        view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        view_info.subresourceRange.levelCount = 1;
        view_info.subresourceRange.layerCount = 1;

        if (vkCreateImageView(ctx->device, &view_info, NULL, &ctx->image_views[i]) != VK_SUCCESS) {
            LOG_1("[ERROR] Vulkan swapchain image view");
            vulkan_ctx_swapchain_destroy(ctx);

            return false;
        }

        const VkImageView attachments[2] = { ctx->image_views[i], ctx->depth.view };

        VkFramebufferCreateInfo framebuffer_info = {};
        framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebuffer_info.renderPass = ctx->render_pass;
        framebuffer_info.attachmentCount = ARRAY_COUNT(attachments);
        framebuffer_info.pAttachments = attachments;
        framebuffer_info.width = extent.width;
        framebuffer_info.height = extent.height;
        framebuffer_info.layers = 1;

        VkSemaphoreCreateInfo semaphore_info = {};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        if (vkCreateFramebuffer(ctx->device, &framebuffer_info, NULL, &ctx->framebuffers[i]) != VK_SUCCESS
            || vkCreateSemaphore(ctx->device, &semaphore_info, NULL, &ctx->render_finished[i]) != VK_SUCCESS
        ) {
            LOG_1("[ERROR] Vulkan framebuffer");
            vulkan_ctx_swapchain_destroy(ctx);

            return false;
        }
    }

    LOG_1(
        "[INFO] Vulkan swapchain %dx%d, %d images, format %d, present mode %d",
        (int32) extent.width, (int32) extent.height, (int32) ctx->image_count,
        (int32) surface_format.format, (int32) present_mode
    );

    return true;
}

/**
 * Waits for the frame slot, acquires the next swapchain image + starts the command buffer
 *
 * @param VulkanContext* ctx Context
 *
 * @return VkCommandBuffer NULL = no frame (swapchain out of date -> ctx->swapchain_dirty, timeout, surface lost)
 */
static inline
VkCommandBuffer vulkan_ctx_frame_begin(VulkanContext* const ctx) NO_EXCEPT
{
    if (!ctx->swapchain) {
        return VK_NULL_HANDLE;
    }

    VulkanFrame* const frame = &ctx->frames[ctx->frame_index];

    // The resources of this slot (command buffer, per frame buffers) are free afterwards
    vkWaitForFences(ctx->device, 1, &frame->fence, VK_TRUE, UINT64_MAX);

    // Limited wait: the window may be gone (app in the background)
    const VkResult result = vkAcquireNextImageKHR(
        ctx->device, ctx->swapchain, 1000000000ULL, frame->image_available, VK_NULL_HANDLE, &ctx->image_index
    );

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        ctx->swapchain_dirty = true;

        return VK_NULL_HANDLE;
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        // Timeout / not ready: the semaphore wasn't signaled, nothing to undo
        if (result == VK_ERROR_SURFACE_LOST_KHR) {
            ctx->swapchain_dirty = true;
        }

        return VK_NULL_HANDLE;
    }

    vkResetFences(ctx->device, 1, &frame->fence);
    vkResetCommandBuffer(frame->cmd, 0);

    VkCommandBufferBeginInfo begin_info = {};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(frame->cmd, &begin_info);

    return frame->cmd;
}

/**
 * Waits for the frame slot + starts the command buffer, without a swapchain image
 *
 * For frames that render into images of someone else (e.g. the OpenXR swapchains), submitted with
 * vulkan_ctx_frame_submit().
 *
 * @param VulkanContext* ctx Context
 *
 * @return VkCommandBuffer
 */
static inline
VkCommandBuffer vulkan_ctx_frame_begin_offscreen(VulkanContext* const ctx) NO_EXCEPT
{
    VulkanFrame* const frame = &ctx->frames[ctx->frame_index];

    // The resources of this slot (command buffer, per frame buffers) are free afterwards
    vkWaitForFences(ctx->device, 1, &frame->fence, VK_TRUE, UINT64_MAX);
    vkResetFences(ctx->device, 1, &frame->fence);
    vkResetCommandBuffer(frame->cmd, 0);

    VkCommandBufferBeginInfo begin_info = {};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(frame->cmd, &begin_info);

    return frame->cmd;
}

/**
 * Starts a render pass of the context conventions (color + depth cleared) + sets the viewport/scissor
 * to the whole framebuffer
 *
 * @param VkCommandBuffer   cmd             Command buffer
 * @param VkRenderPass      render_pass     Render pass from vulkan_ctx_color_render_pass_create()
 * @param VkFramebuffer     framebuffer     Framebuffer
 * @param VkExtent2D        extent          Size of the framebuffer
 * @param const f32*        clear           Clear color (rgba, linear)
 *
 * @return void
 */
static inline
void vulkan_ctx_framebuffer_pass_begin(
    VkCommandBuffer cmd, VkRenderPass render_pass, VkFramebuffer framebuffer,
    VkExtent2D extent, const f32* const clear
) NO_EXCEPT
{
    VkClearValue clear_values[2] = {};
    clear_values[0].color.float32[0] = clear[0];
    clear_values[0].color.float32[1] = clear[1];
    clear_values[0].color.float32[2] = clear[2];
    clear_values[0].color.float32[3] = clear[3];
    clear_values[1].depthStencil.depth = 1.0f;

    VkRenderPassBeginInfo begin_info = {};
    begin_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    begin_info.renderPass = render_pass;
    begin_info.framebuffer = framebuffer;
    begin_info.renderArea.extent = extent;
    begin_info.clearValueCount = ARRAY_COUNT(clear_values);
    begin_info.pClearValues = clear_values;

    vkCmdBeginRenderPass(cmd, &begin_info, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport = {};
    viewport.width = (f32) extent.width;
    viewport.height = (f32) extent.height;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor = {};
    scissor.extent = extent;
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

/**
 * Starts the render pass of the acquired image + sets the viewport/scissor to the whole image
 *
 * @param const VulkanContext*  ctx     Context
 * @param VkCommandBuffer       cmd     Command buffer of vulkan_ctx_frame_begin()
 * @param const f32*            clear   Clear color (rgba, linear)
 *
 * @return void
 */
static inline
void vulkan_ctx_render_pass_begin(const VulkanContext* const __restrict ctx, VkCommandBuffer cmd, const f32* const __restrict clear) NO_EXCEPT
{
    vulkan_ctx_framebuffer_pass_begin(cmd, ctx->render_pass, ctx->framebuffers[ctx->image_index], ctx->extent, clear);
}

/**
 * Clears the depth buffer inside of the render pass (e.g. the ui is drawn over the scene)
 *
 * @return void
 */
static inline
void vulkan_ctx_depth_clear(const VulkanContext* const ctx, VkCommandBuffer cmd) NO_EXCEPT
{
    VkClearAttachment attachment = {};
    attachment.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    attachment.clearValue.depthStencil.depth = 1.0f;

    VkClearRect rect = {};
    rect.rect.extent = ctx->extent;
    rect.layerCount = 1;

    vkCmdClearAttachments(cmd, 1, &attachment, 1, &rect);
}

static inline
bool vulkan_ctx_buffer_create(
    const VulkanContext* const __restrict ctx,
    VulkanBuffer* const __restrict buffer,
    VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible
) NO_EXCEPT;

static inline
void vulkan_ctx_buffer_destroy(const VulkanContext* const __restrict ctx, VulkanBuffer* const __restrict buffer) NO_EXCEPT;

/**
 * Records the copy of the finished swapchain image if a copy of the frame was requested
 *
 * @param const VulkanContext*  ctx     Context
 * @param VkCommandBuffer       cmd     Command buffer of the frame, after the render pass
 * @param FrameCapture*         capture Request (Window::frame_capture)
 * @param VulkanBuffer*         buffer  Output: buffer the image is copied to
 *
 * @return bool false = no copy, otherwise vulkan_ctx_frame_capture_end() must follow after the submit
 */
static inline
bool vulkan_ctx_frame_capture_begin(
    const VulkanContext* const __restrict ctx, VkCommandBuffer cmd,
    FrameCapture* const __restrict capture, VulkanBuffer* const __restrict buffer
) NO_EXCEPT
{
    if (!frame_capture_begin(capture, (int32) ctx->extent.width, (int32) ctx->extent.height)) LIKELY {
        return false;
    }

    const VkFormat format = ctx->surface_format.format;
    const bool is_supported = ctx->swapchain_readable
        && (format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_B8G8R8A8_UNORM
            || format == VK_FORMAT_R8G8B8A8_SRGB || format == VK_FORMAT_R8G8B8A8_UNORM);

    if (!is_supported
        || !vulkan_ctx_buffer_create(
            ctx, buffer, (VkDeviceSize) ctx->extent.width * ctx->extent.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true
        )
    ) {
        frame_capture_end(capture, false, 0);

        return false;
    }

    // The render pass already changed the layout for the present
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = ctx->images[ctx->image_index];
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;

    // BOTTOM_OF_PIPE: the layout transition at the end of the render pass
    vkCmdPipelineBarrier(
        cmd,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, NULL, 0, NULL, 1, &barrier
    );

    VkBufferImageCopy region = {};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent = { ctx->extent.width, ctx->extent.height, 1 };
    vkCmdCopyImageToBuffer(
        cmd, barrier.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer->buffer, 1, &region
    );

    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = 0;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    // The cpu reads the buffer after the fence of the frame
    VkBufferMemoryBarrier buffer_barrier = {};
    buffer_barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    buffer_barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    buffer_barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    buffer_barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    buffer_barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    buffer_barrier.buffer = buffer->buffer;
    buffer_barrier.size = VK_WHOLE_SIZE;

    vkCmdPipelineBarrier(
        cmd,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT | VK_PIPELINE_STAGE_HOST_BIT,
        0, 0, NULL, 1, &buffer_barrier, 1, &barrier
    );

    return true;
}

/**
 * Waits for the frame + passes the copied image to the waiting thread
 *
 * @param const VulkanContext*  ctx         Context
 * @param VkFence               fence       Fence of the frame
 * @param bool                  submitted   The frame was submitted
 * @param FrameCapture*         capture     Request of vulkan_ctx_frame_capture_begin()
 * @param VulkanBuffer*         buffer      Buffer of vulkan_ctx_frame_capture_begin(), destroyed
 *
 * @return void
 */
static inline
void vulkan_ctx_frame_capture_end(
    const VulkanContext* const __restrict ctx, VkFence fence, bool submitted,
    FrameCapture* const __restrict capture, VulkanBuffer* const __restrict buffer
) NO_EXCEPT
{
    // The fence stays signaled, the next use of the frame slot waits for it + resets it
    const bool success = submitted
        && vkWaitForFences(ctx->device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;

    if (success) {
        memcpy(capture->pixels, buffer->mapped, (size_t) buffer->size);
    }

    vulkan_ctx_buffer_destroy(ctx, buffer);

    const VkFormat format = ctx->surface_format.format;
    const bool bgr = format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_B8G8R8A8_UNORM;
    frame_capture_end(capture, success, (bgr ? IMAGE_SETTING_PIXEL_BGR : 0) | 4);
}

/**
 * Ends the render pass, submits the frame + presents the image
 *
 * @param VulkanContext*    ctx     Context
 * @param VkCommandBuffer   cmd     Command buffer of vulkan_ctx_frame_begin()
 * @param FrameCapture*     capture Request for a copy of the frame (Window::frame_capture)
 *
 * @return bool false = the frame wasn't presented (the swapchain is marked dirty if it's out of date)
 */
static inline
bool vulkan_ctx_frame_end(VulkanContext* const __restrict ctx, VkCommandBuffer cmd, FrameCapture* const __restrict capture) NO_EXCEPT
{
    VulkanFrame* const frame = &ctx->frames[ctx->frame_index];

    vkCmdEndRenderPass(cmd);

    VulkanBuffer capture_buffer;
    const bool is_captured = vulkan_ctx_frame_capture_begin(ctx, cmd, capture, &capture_buffer);

    vkEndCommandBuffer(cmd);

    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSubmitInfo submit_info = {};
    submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.waitSemaphoreCount = 1;
    submit_info.pWaitSemaphores = &frame->image_available;
    submit_info.pWaitDstStageMask = &wait_stage;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers = &cmd;
    submit_info.signalSemaphoreCount = 1;
    submit_info.pSignalSemaphores = &ctx->render_finished[ctx->image_index];

    VkResult result = vkQueueSubmit(ctx->queue, 1, &submit_info, frame->fence);
    ctx->frame_index = (ctx->frame_index + 1) % ctx->frame_count;

    if (is_captured) UNLIKELY {
        vulkan_ctx_frame_capture_end(ctx, frame->fence, result == VK_SUCCESS, capture, &capture_buffer);
    }

    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkQueueSubmit: %d", (int32) result);

        return false;
    }

    VkPresentInfoKHR present_info = {};
    present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present_info.waitSemaphoreCount = 1;
    present_info.pWaitSemaphores = &ctx->render_finished[ctx->image_index];
    present_info.swapchainCount = 1;
    present_info.pSwapchains = &ctx->swapchain;
    present_info.pImageIndices = &ctx->image_index;

    #if __linux__ && !__ANDROID__
        if (ctx->wl_vsync) {
            wl_window_frame_sync(ctx->wl_window);
        }
    #endif

    result = vkQueuePresentKHR(ctx->queue, &present_info);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR) {
        ctx->swapchain_dirty = true;

        return false;
    }

    // Suboptimal is still presented: android reports it for every frame if the display is rotated
    // (identity transform, the compositor rotates) -> no re-creation, size changes are detected by the caller
    return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
}

/**
 * Submits the frame of vulkan_ctx_frame_begin_offscreen() (the render passes must be ended), nothing is presented
 *
 * @param VulkanContext*    ctx     Context
 * @param VkCommandBuffer   cmd     Command buffer of vulkan_ctx_frame_begin_offscreen()
 *
 * @return bool
 */
static inline
bool vulkan_ctx_frame_submit(VulkanContext* const ctx, VkCommandBuffer cmd) NO_EXCEPT
{
    VulkanFrame* const frame = &ctx->frames[ctx->frame_index];

    vkEndCommandBuffer(cmd);

    VkSubmitInfo submit_info = {};
    submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers = &cmd;

    const VkResult result = vkQueueSubmit(ctx->queue, 1, &submit_info, frame->fence);
    ctx->frame_index = (ctx->frame_index + 1) % ctx->frame_count;

    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkQueueSubmit: %d", (int32) result);

        return false;
    }

    return true;
}

/**
 * Creates a buffer
 *
 * @param const VulkanContext*  ctx             Context
 * @param VulkanBuffer*         buffer          Output
 * @param VkDeviceSize          size            Size in bytes
 * @param VkBufferUsageFlags    usage           Usage
 * @param bool                  host_visible    Host visible + coherent + persistently mapped (otherwise device local)
 *
 * @return bool
 */
static inline
bool vulkan_ctx_buffer_create(
    const VulkanContext* const __restrict ctx,
    VulkanBuffer* const __restrict buffer,
    VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible
) NO_EXCEPT
{
    *buffer = {};

    VkBufferCreateInfo buffer_info = {};
    buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size = size;
    // Host visible buffers may also be written by the command buffer if vulkan_ctx_buffer_write() can't use mapped memory
    buffer_info.usage = usage | (host_visible ? VK_BUFFER_USAGE_TRANSFER_DST_BIT : 0);
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(ctx->device, &buffer_info, NULL, &buffer->buffer) != VK_SUCCESS) {
        buffer->buffer = VK_NULL_HANDLE;
        LOG_1("[ERROR] Vulkan vkCreateBuffer: %l bytes", (int64) size);

        return false;
    }

    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(ctx->device, buffer->buffer, &requirements);

    const VkMemoryPropertyFlags properties = host_visible
        ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
        : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

    VkMemoryAllocateInfo alloc_info = {};
    alloc_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.allocationSize = requirements.size;
    alloc_info.memoryTypeIndex = vulkan_ctx_memory_type(ctx, requirements.memoryTypeBits, properties);

    if (alloc_info.memoryTypeIndex == UINT32_MAX
        || vkAllocateMemory(ctx->device, &alloc_info, NULL, &buffer->memory) != VK_SUCCESS
    ) {
        LOG_1("[ERROR] Vulkan buffer memory: %l bytes", (int64) size);
        vkDestroyBuffer(ctx->device, buffer->buffer, NULL);
        *buffer = {};

        return false;
    }

    vkBindBufferMemory(ctx->device, buffer->buffer, buffer->memory, 0);
    buffer->size = size;

    if (host_visible && vkMapMemory(ctx->device, buffer->memory, 0, size, 0, &buffer->mapped) != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkMapMemory");
        vkDestroyBuffer(ctx->device, buffer->buffer, NULL);
        vkFreeMemory(ctx->device, buffer->memory, NULL);
        *buffer = {};

        return false;
    }

    return true;
}

static inline
void vulkan_ctx_buffer_destroy(const VulkanContext* const __restrict ctx, VulkanBuffer* const __restrict buffer) NO_EXCEPT
{
    if (buffer->buffer) {
        vkDestroyBuffer(ctx->device, buffer->buffer, NULL);
    }

    if (buffer->memory) {
        // Unmapped implicitly
        vkFreeMemory(ctx->device, buffer->memory, NULL);
    }

    *buffer = {};
}

/**
 * Makes sure a host visible buffer has at least the requested size (grows by powers of 2)
 *
 * The buffer must not be in use by the gpu (e.g. the per frame buffers after vulkan_ctx_frame_begin()).
 *
 * @return bool false = the buffer couldn't be created (the old buffer is gone too)
 */
static inline
bool vulkan_ctx_buffer_reserve(
    const VulkanContext* const __restrict ctx,
    VulkanBuffer* const __restrict buffer,
    VkDeviceSize size, VkBufferUsageFlags usage
) NO_EXCEPT
{
    if (buffer->buffer && buffer->size >= size) {
        return true;
    }

    vulkan_ctx_buffer_destroy(ctx, buffer);

    VkDeviceSize capacity = 64 * 1024;
    while (capacity < size) {
        capacity *= 2;
    }

    return vulkan_ctx_buffer_create(ctx, buffer, capacity, usage, true);
}

/**
 * Starts a command buffer that is submitted once (setup, uploads)
 *
 * @param const VulkanContext* ctx Context
 *
 * @return VkCommandBuffer NULL on failure
 */
static inline
VkCommandBuffer vulkan_ctx_command_once_begin(const VulkanContext* const ctx) NO_EXCEPT
{
    VkCommandBufferAllocateInfo alloc_info = {};
    alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc_info.commandPool = ctx->command_pool;
    alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc_info.commandBufferCount = 1;

    VkCommandBuffer cmd;
    if (vkAllocateCommandBuffers(ctx->device, &alloc_info, &cmd) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    VkCommandBufferBeginInfo begin_info = {};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &begin_info);

    return cmd;
}

/**
 * Submits a command buffer of vulkan_ctx_command_once_begin(), waits for the queue + releases it
 *
 * @param const VulkanContext*  ctx Context
 * @param VkCommandBuffer       cmd Command buffer
 *
 * @return bool
 */
static inline
bool vulkan_ctx_command_once_submit(const VulkanContext* const ctx, VkCommandBuffer cmd) NO_EXCEPT
{
    vkEndCommandBuffer(cmd);

    VkSubmitInfo submit_info = {};
    submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers = &cmd;

    const VkResult result = vkQueueSubmit(ctx->queue, 1, &submit_info, VK_NULL_HANDLE);
    vkQueueWaitIdle(ctx->queue);

    vkFreeCommandBuffers(ctx->device, ctx->command_pool, 1, &cmd);

    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkQueueSubmit (once): %d", (int32) result);

        return false;
    }

    return true;
}

/**
 * Creates a device local buffer with initial data (setup, waits for the queue)
 *
 * The data is recorded into a command buffer (vkCmdUpdateBuffer, no staging memory) -> meant for small constant data
 * (e.g. index buffers). size must be a multiple of 4.
 *
 * @param const VulkanContext*  ctx     Context
 * @param VulkanBuffer*         buffer  Output
 * @param const void*           data    Data
 * @param VkDeviceSize          size    Size in bytes
 * @param VkBufferUsageFlags    usage   Usage (TRANSFER_DST is added)
 *
 * @return bool
 */
static inline
bool vulkan_ctx_buffer_create_data(
    const VulkanContext* const __restrict ctx,
    VulkanBuffer* const __restrict buffer,
    const void* const __restrict data, VkDeviceSize size, VkBufferUsageFlags usage
) NO_EXCEPT
{
    ASSERT_TRUE((size & 3) == 0);

    if (!vulkan_ctx_buffer_create(ctx, buffer, size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false)) {
        return false;
    }

    const VkCommandBuffer cmd = vulkan_ctx_command_once_begin(ctx);
    if (!cmd) {
        vulkan_ctx_buffer_destroy(ctx, buffer);

        return false;
    }

    // vkCmdUpdateBuffer limit
    const VkDeviceSize max_size = 65536;

    const byte* src = (const byte *) data;
    VkDeviceSize offset = 0;
    while (offset < size) {
        const VkDeviceSize chunk = size - offset < max_size ? size - offset : max_size;
        vkCmdUpdateBuffer(cmd, buffer->buffer, offset, chunk, src + offset);
        offset += chunk;
    }

    // vulkan_ctx_command_once_submit() waits for the copy -> no barrier for later command buffers
    if (!vulkan_ctx_command_once_submit(ctx, cmd)) {
        vulkan_ctx_buffer_destroy(ctx, buffer);

        return false;
    }

    return true;
}

/**
 * Writes data into a host visible buffer (vulkan_ctx_buffer_create(..., true))
 *
 * Normally a copy into the mapped memory. If the gpu doesn't see these writes (ctx->mapped_memory_unreliable)
 * the data is recorded into the command buffer (vkCmdUpdateBuffer, 64 KB per command).
 * That's why the write must happen outside of a render pass and vulkan_ctx_buffer_write_barrier() must follow
 * before the data is used. offset + size must be multiples of 4.
 *
 * @param const VulkanContext*  ctx     Context
 * @param VkCommandBuffer       cmd     Command buffer that uses the data
 * @param const VulkanBuffer*   buffer  Host visible buffer
 * @param VkDeviceSize          offset  Offset in bytes
 * @param const void*           data    Data
 * @param VkDeviceSize          size    Size in bytes
 *
 * @return void
 */
static inline
void vulkan_ctx_buffer_write(
    const VulkanContext* const __restrict ctx, VkCommandBuffer cmd,
    const VulkanBuffer* const __restrict buffer, VkDeviceSize offset,
    const void* const __restrict data, VkDeviceSize size
) NO_EXCEPT
{
    if (!ctx->mapped_memory_unreliable) LIKELY {
        memcpy((byte *) buffer->mapped + offset, data, (size_t) size);

        return;
    }

    // vkCmdUpdateBuffer limit
    const VkDeviceSize max_size = 65536;

    const byte* src = (const byte *) data;
    while (size) {
        const VkDeviceSize chunk = size < max_size ? size : max_size;
        vkCmdUpdateBuffer(cmd, buffer->buffer, offset, chunk, src);

        src += chunk;
        offset += chunk;
        size -= chunk;
    }
}

/**
 * Makes the vulkan_ctx_buffer_write() data of the command buffer visible to the following commands
 *
 * Only records a barrier if the data went through the command buffer.
 *
 * @param const VulkanContext*  ctx Context
 * @param VkCommandBuffer       cmd Command buffer
 *
 * @return void
 */
static inline
void vulkan_ctx_buffer_write_barrier(const VulkanContext* const ctx, VkCommandBuffer cmd) NO_EXCEPT
{
    if (!ctx->mapped_memory_unreliable) LIKELY {
        return;
    }

    vulkan_memory_barrier(
        cmd,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT
            | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT
            | VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT
    );
}

/**
 * Checks if the gpu sees the writes of the cpu into mapped (host visible + coherent) memory
 *
 * Known drivers with lost writes are always unreliable, otherwise the gpu copies a pattern from one mapped buffer
 * into another one and the cpu compares the result.
 * Sets ctx->mapped_memory_unreliable, call it once after vulkan_ctx_device_create().
 *
 * @param VulkanContext* ctx Context
 *
 * @return void
 */
static inline
void vulkan_ctx_mapped_memory_check(VulkanContext* const ctx) NO_EXCEPT
{
    ctx->mapped_memory_unreliable = false;

    // Android emulator: the writes of whole runs randomly don't reach the gpu, also after a successful self test
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(ctx->physical_device, &properties);
    if (str_find(properties.deviceName, "GFXStream") || str_find(properties.deviceName, "gfxstream")) {
        ctx->mapped_memory_unreliable = true;
        LOG_1("[INFO] Vulkan: emulator driver, the per frame data uses the command buffer");

        return;
    }

    uint32 pattern[64];
    const VkDeviceSize size = sizeof(pattern);
    for (uint32 i = 0; i < ARRAY_COUNT(pattern); ++i) {
        pattern[i] = 0x9E3779B9U * (i + 1);
    }

    VulkanBuffer src;
    VulkanBuffer dst;
    if (!vulkan_ctx_buffer_create(ctx, &src, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true)) {
        return;
    }

    if (!vulkan_ctx_buffer_create(ctx, &dst, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true)) {
        vulkan_ctx_buffer_destroy(ctx, &src);

        return;
    }

    memcpy(src.mapped, pattern, sizeof(pattern));
    memset(dst.mapped, 0, sizeof(pattern));

    const VkCommandBuffer cmd = vulkan_ctx_command_once_begin(ctx);
    if (cmd) {
        VkBufferCopy region = {};
        region.size = size;
        vkCmdCopyBuffer(cmd, src.buffer, dst.buffer, 1, &region);

        vulkan_memory_barrier(
            cmd,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT
        );

        if (vulkan_ctx_command_once_submit(ctx, cmd)
            && memcmp(dst.mapped, pattern, sizeof(pattern)) != 0
        ) {
            ctx->mapped_memory_unreliable = true;
            LOG_1("[WARN] Vulkan: the gpu doesn't see the writes into mapped memory, the per frame data uses the command buffer");
        }
    }

    vulkan_ctx_buffer_destroy(ctx, &dst);
    vulkan_ctx_buffer_destroy(ctx, &src);
}

/**
 * Creates a sampled 2D texture from tightly packed pixels (4 bytes per pixel, one mip level)
 *
 * Uploads through a staging buffer and waits for the queue (setup / asset reload, not per frame).
 *
 * @param const VulkanContext*  ctx     Context
 * @param VulkanTexture*        texture Output
 * @param int32                 width   Width
 * @param int32                 height  Height
 * @param VkFormat              format  Format (4 bytes per pixel)
 * @param const void*           pixels  Pixels
 *
 * @return bool
 */
static inline
bool vulkan_ctx_texture_create(
    const VulkanContext* const __restrict ctx,
    VulkanTexture* const __restrict texture,
    int32 width, int32 height, VkFormat format,
    const void* const __restrict pixels
) NO_EXCEPT
{
    *texture = {};

    const VkDeviceSize size = (VkDeviceSize) width * height * 4;

    VulkanBuffer staging;
    if (!vulkan_ctx_buffer_create(ctx, &staging, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true)) {
        return false;
    }

    VulkanImage image = {};
    if (!vulkan_ctx_image_create(
            ctx, &image, (uint32) width, (uint32) height, format,
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT
        )
    ) {
        LOG_1("[ERROR] Vulkan texture %dx%d", width, height);
        vulkan_ctx_image_destroy(ctx, &image);
        vulkan_ctx_buffer_destroy(ctx, &staging);

        return false;
    }

    const VkCommandBuffer cmd = vulkan_ctx_command_once_begin(ctx);
    if (!cmd) {
        LOG_1("[ERROR] Vulkan texture upload: no command buffer");
        vulkan_ctx_image_destroy(ctx, &image);
        vulkan_ctx_buffer_destroy(ctx, &staging);

        return false;
    }

    // The pixels go through the staging buffer (mapped memory or the command buffer)
    vulkan_ctx_buffer_write(ctx, cmd, &staging, 0, pixels, size);
    vulkan_ctx_buffer_write_barrier(ctx, cmd);

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image.image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, NULL, 0, NULL, 1, &barrier
    );

    VkBufferImageCopy region = {};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent = { (uint32) width, (uint32) height, 1 };

    vkCmdCopyBufferToImage(cmd, staging.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, NULL, 0, NULL, 1, &barrier
    );

    const bool uploaded = vulkan_ctx_command_once_submit(ctx, cmd);
    vulkan_ctx_buffer_destroy(ctx, &staging);

    if (!uploaded) {
        LOG_1("[ERROR] Vulkan texture upload");
        vulkan_ctx_image_destroy(ctx, &image);

        return false;
    }

    texture->image = image.image;
    texture->memory = image.memory;
    texture->view = image.view;
    texture->format = format;
    texture->width = width;
    texture->height = height;

    return true;
}

static inline
void vulkan_ctx_texture_destroy(const VulkanContext* const __restrict ctx, VulkanTexture* const __restrict texture) NO_EXCEPT
{
    VulkanImage image = { texture->image, texture->memory, texture->view };
    vulkan_ctx_image_destroy(ctx, &image);

    *texture = {};
}

/**
 * Creates an image, clears it to 0 + transitions it to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL (one time command)
 *
 * @param const VulkanContext*  ctx     Context
 * @param VulkanTexture*        texture Output
 * @param int32                 width   Width
 * @param int32                 height  Height
 * @param VkFormat              format  Format
 * @param VkImageUsageFlags     usage   Usage (VK_IMAGE_USAGE_TRANSFER_DST_BIT is added for the clear)
 *
 * @return bool
 */
static inline
bool vulkan_ctx_cleared_texture_create(
    const VulkanContext* const __restrict ctx,
    VulkanTexture* const __restrict texture,
    int32 width, int32 height, VkFormat format, VkImageUsageFlags usage
) NO_EXCEPT
{
    *texture = {};

    VulkanImage image = {};
    if (!vulkan_ctx_image_create(
            ctx, &image, (uint32) width, (uint32) height, format,
            usage | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT
        )
    ) {
        LOG_1("[ERROR] Vulkan texture %dx%d (format %d)", width, height, (int32) format);
        vulkan_ctx_image_destroy(ctx, &image);

        return false;
    }

    const VkCommandBuffer cmd = vulkan_ctx_command_once_begin(ctx);
    if (!cmd) {
        vulkan_ctx_image_destroy(ctx, &image);

        return false;
    }

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image.image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, NULL, 0, NULL, 1, &barrier
    );

    const VkClearColorValue zero = {};
    vkCmdClearColorImage(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &barrier.subresourceRange);

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, NULL, 0, NULL, 1, &barrier
    );

    if (!vulkan_ctx_command_once_submit(ctx, cmd)) {
        vulkan_ctx_image_destroy(ctx, &image);

        return false;
    }

    texture->image = image.image;
    texture->memory = image.memory;
    texture->view = image.view;
    texture->format = format;
    texture->width = width;
    texture->height = height;

    return true;
}

/**
 * Creates a sampled 2D texture whose content is updated by the frames with vulkan_ctx_texture_update()
 *
 * The texture is cleared to 0 and in VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL afterwards (setup, waits for the queue).
 * Any format with a size per pixel of 1, 2, 4, 8 or 16 bytes (e.g. R16_UNORM, R16G16_UNORM, R32G32B32A32_SFLOAT).
 *
 * @param const VulkanContext*  ctx     Context
 * @param VulkanTexture*        texture Output
 * @param int32                 width   Width
 * @param int32                 height  Height
 * @param VkFormat              format  Format
 *
 * @return bool
 */
FORCE_INLINE
bool vulkan_ctx_data_texture_create(
    const VulkanContext* const __restrict ctx,
    VulkanTexture* const __restrict texture,
    int32 width, int32 height, VkFormat format
) NO_EXCEPT
{
    return vulkan_ctx_cleared_texture_create(ctx, texture, width, height, format, VK_IMAGE_USAGE_SAMPLED_BIT);
}

/**
 * Creates the render pass of offscreen render targets (one color attachment, no depth)
 *
 * The content is overwritten (no load), afterwards the target is a texture (VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL).
 * The dependencies order the pass after earlier reads of the target and before later reads of it (vertex + fragment).
 *
 * @param const VulkanContext*  ctx     Context
 * @param VkFormat              format  Format of the targets
 *
 * @return VkRenderPass VK_NULL_HANDLE on failure
 */
static inline
VkRenderPass vulkan_ctx_target_render_pass_create(const VulkanContext* const ctx, VkFormat format) NO_EXCEPT
{
    VkAttachmentDescription attachment = {};
    attachment.format = format;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference color_ref = {};
    color_ref.attachment = 0;
    color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color_ref;

    VkSubpassDependency dependencies[2] = {};

    // Earlier reads of the target (write after read) + the transfers of the frame (e.g. data texture uploads)
    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
        | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // Later reads of the target
    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = 1;
    info.pAttachments = &attachment;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = ARRAY_COUNT(dependencies);
    info.pDependencies = dependencies;

    VkRenderPass render_pass = VK_NULL_HANDLE;
    if (vkCreateRenderPass(ctx->device, &info, NULL, &render_pass) != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan target render pass (format %d)", (int32) format);

        return VK_NULL_HANDLE;
    }

    return render_pass;
}

/**
 * Creates an offscreen render target (cleared to 0, a texture between its passes)
 *
 * @param const VulkanContext*  ctx         Context
 * @param VulkanRenderTarget*   target      Output
 * @param int32                 width       Width
 * @param int32                 height      Height
 * @param VkFormat              format      Format (same as the render pass)
 * @param VkRenderPass          render_pass Render pass of vulkan_ctx_target_render_pass_create()
 *
 * @return bool
 */
static inline
bool vulkan_ctx_render_target_create(
    const VulkanContext* const __restrict ctx,
    VulkanRenderTarget* const __restrict target,
    int32 width, int32 height, VkFormat format, VkRenderPass render_pass
) NO_EXCEPT
{
    target->framebuffer = VK_NULL_HANDLE;

    if (!vulkan_ctx_cleared_texture_create(
            ctx, &target->texture, width, height, format,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
        )
    ) {
        return false;
    }

    VkFramebufferCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = render_pass;
    info.attachmentCount = 1;
    info.pAttachments = &target->texture.view;
    info.width = (uint32) width;
    info.height = (uint32) height;
    info.layers = 1;

    if (vkCreateFramebuffer(ctx->device, &info, NULL, &target->framebuffer) != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan render target framebuffer %dx%d", width, height);
        target->framebuffer = VK_NULL_HANDLE;

        return false;
    }

    return true;
}

/**
 * Destroys an offscreen render target (the gpu must not use it anymore)
 *
 * @param const VulkanContext*  ctx     Context
 * @param VulkanRenderTarget*   target  Render target
 *
 * @return void
 */
static inline
void vulkan_ctx_render_target_destroy(const VulkanContext* const __restrict ctx, VulkanRenderTarget* const __restrict target) NO_EXCEPT
{
    if (target->framebuffer) {
        vkDestroyFramebuffer(ctx->device, target->framebuffer, NULL);
    }

    vulkan_ctx_texture_destroy(ctx, &target->texture);
    target->framebuffer = VK_NULL_HANDLE;
}

/**
 * Begins a pass into an offscreen render target (outside of the render pass of the context),
 * the whole target is the viewport. End it with vkCmdEndRenderPass().
 *
 * @param VkCommandBuffer           cmd         Command buffer
 * @param VkRenderPass              render_pass Render pass of vulkan_ctx_target_render_pass_create()
 * @param const VulkanRenderTarget* target      Render target
 *
 * @return void
 */
static inline
void vulkan_ctx_target_pass_begin(VkCommandBuffer cmd, VkRenderPass render_pass, const VulkanRenderTarget* const target) NO_EXCEPT
{
    VkRenderPassBeginInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = render_pass;
    info.framebuffer = target->framebuffer;
    info.renderArea.extent = { (uint32) target->texture.width, (uint32) target->texture.height };

    vkCmdBeginRenderPass(cmd, &info, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport = {};
    viewport.width = (f32) target->texture.width;
    viewport.height = (f32) target->texture.height;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor = {};
    scissor.extent = info.renderArea.extent;
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

/**
 * Makes textures of vulkan_ctx_data_texture_create() writable for the copies of the frame (one barrier for all)
 *
 * Waits for the shader reads of the previous frames (same queue, no stall on the cpu).
 * Must be recorded outside of a render pass, vulkan_ctx_textures_transfer_end() follows the copies.
 *
 * @param VkCommandBuffer               cmd         Command buffer of the frame
 * @param const VulkanTexture* const*   textures    Textures
 * @param int32                         count       Number of textures (max. VULKAN_CTX_TRANSFER_TEXTURES_MAX)
 *
 * @return void
 */
#define VULKAN_CTX_TRANSFER_TEXTURES_MAX 16

static inline
void vulkan_ctx_textures_transfer_begin(VkCommandBuffer cmd, const VulkanTexture* const* const textures, int32 count) NO_EXCEPT
{
    ASSERT_TRUE(count <= VULKAN_CTX_TRANSFER_TEXTURES_MAX);

    VkImageMemoryBarrier barriers[VULKAN_CTX_TRANSFER_TEXTURES_MAX];
    int32 n = 0;
    for (int32 i = 0; i < count && n < VULKAN_CTX_TRANSFER_TEXTURES_MAX; ++i) {
        if (!textures[i]->image) {
            continue;
        }

        VkImageMemoryBarrier* const barrier = &barriers[n++];
        *barrier = {};
        barrier->sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier->oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier->newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier->srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier->dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier->image = textures[i]->image;
        barrier->subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier->subresourceRange.levelCount = 1;
        barrier->subresourceRange.layerCount = 1;
        barrier->srcAccessMask = 0;
        barrier->dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    }

    if (!n) {
        return;
    }

    // Write after read: the previous frames sampled the textures
    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, NULL, 0, NULL, (uint32) n, barriers
    );
}

/**
 * The shaders of the frame see the copies into the textures of vulkan_ctx_textures_transfer_begin()
 *
 * @param VkCommandBuffer               cmd         Command buffer of the frame
 * @param const VulkanTexture* const*   textures    Same textures as vulkan_ctx_textures_transfer_begin()
 * @param int32                         count       Number of textures
 *
 * @return void
 */
static inline
void vulkan_ctx_textures_transfer_end(VkCommandBuffer cmd, const VulkanTexture* const* const textures, int32 count) NO_EXCEPT
{
    ASSERT_TRUE(count <= VULKAN_CTX_TRANSFER_TEXTURES_MAX);

    VkImageMemoryBarrier barriers[VULKAN_CTX_TRANSFER_TEXTURES_MAX];
    int32 n = 0;
    for (int32 i = 0; i < count && n < VULKAN_CTX_TRANSFER_TEXTURES_MAX; ++i) {
        if (!textures[i]->image) {
            continue;
        }

        VkImageMemoryBarrier* const barrier = &barriers[n++];
        *barrier = {};
        barrier->sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier->oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier->newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier->srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier->dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier->image = textures[i]->image;
        barrier->subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier->subresourceRange.levelCount = 1;
        barrier->subresourceRange.layerCount = 1;
        barrier->srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier->dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    }

    if (!n) {
        return;
    }

    vkCmdPipelineBarrier(
        cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, NULL, 0, NULL, (uint32) n, barriers
    );
}

/**
 * Records the copy of a region into a texture between vulkan_ctx_textures_transfer_begin() and _end()
 *
 * The pixels are copied into a staging buffer of the frame (host visible, VK_BUFFER_USAGE_TRANSFER_SRC_BIT) at
 * staging_offset (tightly packed), the copy into the image happens on the gpu.
 * The staging memory must stay unchanged until the frame finished (one staging buffer per frame in flight).
 *
 * @param const VulkanContext*  ctx             Context
 * @param VkCommandBuffer       cmd             Command buffer of the frame
 * @param const VulkanTexture*  texture         Texture (VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
 * @param const VulkanBuffer*   staging         Staging buffer of the frame
 * @param VkDeviceSize          staging_offset  Offset in the staging buffer (multiple of the pixel size and of 4)
 * @param const void*           pixels          First pixel of the region in the source
 * @param int32                 src_row_pixels  Pixels per row of the source
 * @param int32                 x               Region in the texture
 * @param int32                 y               Region in the texture
 * @param int32                 width           Width of the region
 * @param int32                 height          Height of the region
 * @param int32                 pixel_size      Bytes per pixel
 *
 * @return VkDeviceSize Bytes used in the staging buffer (0 = nothing recorded)
 */
static inline
VkDeviceSize vulkan_ctx_texture_write_region(
    const VulkanContext* const __restrict ctx, VkCommandBuffer cmd,
    const VulkanTexture* const __restrict texture,
    const VulkanBuffer* const __restrict staging, VkDeviceSize staging_offset,
    const void* const __restrict pixels, int32 src_row_pixels,
    int32 x, int32 y, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    const VkDeviceSize row_size = (VkDeviceSize) width * pixel_size;
    const VkDeviceSize size = row_size * height;
    if (!texture->image || !width || !height || staging_offset + size > staging->size) {
        return 0;
    }

    if (src_row_pixels == width) {
        vulkan_ctx_buffer_write(ctx, cmd, staging, staging_offset, pixels, size);
    } else {
        const byte* src = (const byte *) pixels;
        for (int32 row = 0; row < height; ++row) {
            vulkan_ctx_buffer_write(ctx, cmd, staging, staging_offset + row_size * row, src, row_size);
            src += (size_t) src_row_pixels * pixel_size;
        }
    }

    // Only recorded if the writes are commands (unreliable mapped memory)
    vulkan_ctx_buffer_write_barrier(ctx, cmd);

    VkBufferImageCopy region = {};
    region.bufferOffset = staging_offset;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = { x, y, 0 };
    region.imageExtent = { (uint32) width, (uint32) height, 1 };

    vkCmdCopyBufferToImage(cmd, staging->buffer, texture->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    return size;
}

/**
 * Records an update of a region of a texture of vulkan_ctx_data_texture_create() into the command buffer of a frame
 * (own barriers, several regions in one frame: vulkan_ctx_textures_transfer_begin() + vulkan_ctx_texture_write_region())
 *
 * @return VkDeviceSize Bytes used in the staging buffer (0 = nothing recorded)
 */
static inline
VkDeviceSize vulkan_ctx_texture_update_region(
    const VulkanContext* const __restrict ctx, VkCommandBuffer cmd,
    const VulkanTexture* const __restrict texture,
    const VulkanBuffer* const __restrict staging, VkDeviceSize staging_offset,
    const void* const __restrict pixels, int32 src_row_pixels,
    int32 x, int32 y, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    if (!texture->image || !width || !height || staging_offset + (VkDeviceSize) width * pixel_size * height > staging->size) {
        return 0;
    }

    // No &texture: gcc doesn't convert the address of a __restrict pointer
    const VulkanTexture* const textures[] = { texture };

    vulkan_ctx_textures_transfer_begin(cmd, textures, 1);
    const VkDeviceSize size = vulkan_ctx_texture_write_region(
        ctx, cmd, texture, staging, staging_offset, pixels, src_row_pixels, x, y, width, height, pixel_size
    );
    vulkan_ctx_textures_transfer_end(cmd, textures, 1);

    return size;
}

/**
 * Records an update of a texture of vulkan_ctx_data_texture_create(), region (0, 0) - (width, height)
 *
 * For a region at another position use vulkan_ctx_texture_update_region()
 *
 * @param const void* pixels Tightly packed pixels of the region
 *
 * @return VkDeviceSize Bytes used in the staging buffer (0 = nothing recorded)
 */
FORCE_INLINE
VkDeviceSize vulkan_ctx_texture_update(
    const VulkanContext* const __restrict ctx, VkCommandBuffer cmd,
    const VulkanTexture* const __restrict texture,
    const VulkanBuffer* const __restrict staging, VkDeviceSize staging_offset,
    const void* const __restrict pixels, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    return vulkan_ctx_texture_update_region(ctx, cmd, texture, staging, staging_offset, pixels, width, 0, 0, width, height, pixel_size);
}

/**
 * Creates a shader module from SPIR-V
 *
 * @param const VulkanContext*  ctx     Context
 * @param const void*           code    SPIR-V (4 byte aligned)
 * @param size_t                size    Size in bytes
 *
 * @return VkShaderModule VK_NULL_HANDLE on failure
 */
static inline
VkShaderModule vulkan_ctx_shader_create(const VulkanContext* const __restrict ctx, const void* const __restrict code, size_t size) NO_EXCEPT
{
    if (!code || !size || (size & 3)) {
        LOG_1("[ERROR] Vulkan: invalid SPIR-V (%l bytes)", (int64) size);

        return VK_NULL_HANDLE;
    }

    VkShaderModuleCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    create_info.codeSize = size;
    create_info.pCode = (const uint32 *) code;

    VkShaderModule module;
    const VkResult result = vkCreateShaderModule(ctx->device, &create_info, NULL, &module);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateShaderModule: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return module;
}

/**
 * Identifies the gpu + driver version (e.g. key of a pipeline cache file)
 *
 * @param const VulkanContext*  ctx     Context
 * @param uint64                seed    Hash to continue
 *
 * @return uint64
 */
static inline
uint64 vulkan_ctx_driver_hash(const VulkanContext* const ctx, uint64 seed) NO_EXCEPT
{
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(ctx->physical_device, &properties);

    const uint32 driver[] = { properties.vendorID, properties.deviceID, properties.driverVersion };
    seed = hash_murmur3_64(driver, sizeof(driver), seed);

    return hash_murmur3_64(properties.pipelineCacheUUID, sizeof(properties.pipelineCacheUUID), seed);
}

/**
 * Creates a pipeline cache
 *
 * The cache can be used by multiple threads at the same time.
 *
 * @param const VulkanContext*  ctx     Context
 * @param const void*           data    Data of an older cache from vkGetPipelineCacheData() (copied), NULL = empty cache
 * @param size_t                size    Size of the data
 *
 * @return VkPipelineCache VK_NULL_HANDLE on failure (the pipelines can be created without a cache)
 */
static inline
VkPipelineCache vulkan_ctx_pipeline_cache_create(const VulkanContext* const __restrict ctx, const void* const __restrict data, size_t size) NO_EXCEPT
{
    VkPipelineCacheCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    create_info.initialDataSize = data ? size : 0;
    create_info.pInitialData = data;

    VkPipelineCache cache;
    const VkResult result = vkCreatePipelineCache(ctx->device, &create_info, NULL, &cache);
    if (result != VK_SUCCESS) {
        LOG_1("[WARNING] Vulkan vkCreatePipelineCache: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return cache;
}

// Fixed function state of a graphics pipeline
struct VulkanPipelineDesc {
    VkShaderModule vertex;
    VkShaderModule fragment;
    VkPipelineLayout layout;

    const VkVertexInputBindingDescription* bindings;
    uint32 binding_count;

    const VkVertexInputAttributeDescription* attributes;
    uint32 attribute_count;

    VkPrimitiveTopology topology;
    VkCullModeFlags cull_mode;
    VkFrontFace front_face;

    bool depth_test;
    bool depth_write;
    VkCompareOp depth_compare;

    // Alpha blending (src alpha, 1 - src alpha)
    bool blend;

    // Render pass of the pipeline (VK_NULL_HANDLE = the render pass of the context)
    VkRenderPass render_pass;

    // Optional
    VkPipelineCache cache;
};

/**
 * Creates a graphics pipeline for the render pass of the context or VulkanPipelineDesc::render_pass
 * (viewport + scissor are dynamic)
 *
 * Can be called by multiple threads at the same time.
 *
 * @param const VulkanContext*      ctx     Context
 * @param const VulkanPipelineDesc* desc    Pipeline state
 *
 * @return VkPipeline VK_NULL_HANDLE on failure
 */
static inline
VkPipeline vulkan_ctx_pipeline_create(const VulkanContext* const __restrict ctx, const VulkanPipelineDesc* const __restrict desc) NO_EXCEPT
{
    VkPipelineShaderStageCreateInfo stages[2] = {};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = desc->vertex;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = desc->fragment;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertex_input = {};
    vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount = desc->binding_count;
    vertex_input.pVertexBindingDescriptions = desc->bindings;
    vertex_input.vertexAttributeDescriptionCount = desc->attribute_count;
    vertex_input.pVertexAttributeDescriptions = desc->attributes;

    VkPipelineInputAssemblyStateCreateInfo input_assembly = {};
    input_assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly.topology = desc->topology;

    VkPipelineViewportStateCreateInfo viewport_state = {};
    viewport_state.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport_state.viewportCount = 1;
    viewport_state.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer = {};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = desc->cull_mode;
    rasterizer.frontFace = desc->front_face;

    VkPipelineMultisampleStateCreateInfo multisampling = {};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depth_stencil = {};
    depth_stencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable = desc->depth_test ? VK_TRUE : VK_FALSE;
    depth_stencil.depthWriteEnable = desc->depth_write ? VK_TRUE : VK_FALSE;
    depth_stencil.depthCompareOp = desc->depth_compare;

    VkPipelineColorBlendAttachmentState blend_attachment = {};
    blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
        | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    if (desc->blend) {
        blend_attachment.blendEnable = VK_TRUE;
        blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend_attachment.colorBlendOp = VK_BLEND_OP_ADD;
        blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend_attachment.alphaBlendOp = VK_BLEND_OP_ADD;
    }

    VkPipelineColorBlendStateCreateInfo color_blending = {};
    color_blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blending.attachmentCount = 1;
    color_blending.pAttachments = &blend_attachment;

    const VkDynamicState dynamic_states[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic_state = {};
    dynamic_state.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic_state.dynamicStateCount = ARRAY_COUNT(dynamic_states);
    dynamic_state.pDynamicStates = dynamic_states;

    VkGraphicsPipelineCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    create_info.stageCount = ARRAY_COUNT(stages);
    create_info.pStages = stages;
    create_info.pVertexInputState = &vertex_input;
    create_info.pInputAssemblyState = &input_assembly;
    create_info.pViewportState = &viewport_state;
    create_info.pRasterizationState = &rasterizer;
    create_info.pMultisampleState = &multisampling;
    create_info.pDepthStencilState = &depth_stencil;
    create_info.pColorBlendState = &color_blending;
    create_info.pDynamicState = &dynamic_state;
    create_info.layout = desc->layout;
    create_info.renderPass = desc->render_pass ? desc->render_pass : ctx->render_pass;
    create_info.subpass = 0;

    VkPipeline pipeline;
    const VkResult result = vkCreateGraphicsPipelines(ctx->device, desc->cache, 1, &create_info, NULL, &pipeline);
    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan vkCreateGraphicsPipelines: %d", (int32) result);

        return VK_NULL_HANDLE;
    }

    return pipeline;
}

/**
 * Destroys the context (frames, swapchain, render pass, device, surface, instance)
 *
 * Works with partially created contexts. The resources of the caller (buffers, textures, pipelines)
 * must be destroyed before.
 *
 * @param VulkanContext* ctx Context
 *
 * @return void
 */
static inline
void vulkan_ctx_destroy(VulkanContext* const ctx) NO_EXCEPT
{
    if (ctx->device) {
        vkDeviceWaitIdle(ctx->device);

        vulkan_ctx_swapchain_destroy(ctx);

        for (uint32 i = 0; i < ctx->frame_count; ++i) {
            VulkanFrame* const frame = &ctx->frames[i];

            if (frame->fence) {
                vkDestroyFence(ctx->device, frame->fence, NULL);
            }

            if (frame->image_available) {
                vkDestroySemaphore(ctx->device, frame->image_available, NULL);
            }

            *frame = {};
        }

        if (ctx->render_pass) {
            vkDestroyRenderPass(ctx->device, ctx->render_pass, NULL);
            ctx->render_pass = VK_NULL_HANDLE;
        }

        // Frees the command buffers
        if (ctx->command_pool) {
            vkDestroyCommandPool(ctx->device, ctx->command_pool, NULL);
            ctx->command_pool = VK_NULL_HANDLE;
        }

        vkDestroyDevice(ctx->device, NULL);
        ctx->device = VK_NULL_HANDLE;
    }

    if (ctx->instance) {
        vulkan_ctx_surface_destroy(ctx);
        vkDestroyInstance(ctx->instance, NULL);
        ctx->instance = VK_NULL_HANDLE;
    }
}

#endif
