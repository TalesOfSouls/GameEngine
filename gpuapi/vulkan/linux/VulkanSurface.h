/**
 * Vulkan surface of a linux window (X11 or Wayland, depending on the display server of the window)
 *
 * vulkan_xlib.h isn't used: it needs the X11 headers and their type names (Window) collide with ours.
 * -> the create infos are declared here (same layout), the functions are loaded from the instance
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_VULKAN_LINUX_SURFACE_H
#define COMS_GPUAPI_VULKAN_LINUX_SURFACE_H

#include <vulkan/vulkan.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../log/Log.h"
#include "../../../system/Window.h"
#include "../../../platform/linux/DisplayServer.cpp"
#include "../../../platform/linux/WaylandFrame.h"

// VkXlibSurfaceCreateInfoKHR (dpy = Display*, window = X11 window)
struct VulkanXlibSurfaceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    void* dpy;
    unsigned long window;
};

// VkWaylandSurfaceCreateInfoKHR (display = wl_display*, surface = wl_surface*)
struct VulkanWaylandSurfaceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    void* display;
    void* surface;
};

typedef VkResult (VKAPI_PTR *VulkanLinuxSurfaceCreate_t)(VkInstance, const void*, const VkAllocationCallbacks*, VkSurfaceKHR*);

/**
 * Instance extension of the active display server (display_server_bind() must be called before)
 *
 * @return const char*
 */
static inline
const char* vulkan_linux_surface_extension() NO_EXCEPT
{
    return _display_server->type == DISPLAY_SERVER_TYPE_WAYLAND ? "VK_KHR_wayland_surface" : "VK_KHR_xlib_surface";
}

/**
 * Creates the surface of a window
 *
 * @param VkInstance            instance        Instance (created with vulkan_linux_surface_extension())
 * @param const WindowPlatform* platform_window Window
 * @param VkSurfaceKHR*         surface         Surface
 *
 * @return bool
 */
static inline
bool vulkan_linux_surface_create(
    VkInstance instance,
    const WindowPlatform* const __restrict platform_window,
    VkSurfaceKHR* const __restrict surface
) NO_EXCEPT
{
    *surface = VK_NULL_HANDLE;
    if (!display_server_bind(platform_window->display_server)) {
        LOG_1("[ERROR] No window for vulkan");

        return false;
    }

    const bool is_wayland = _display_server->type == DISPLAY_SERVER_TYPE_WAYLAND;
    const VulkanLinuxSurfaceCreate_t surface_create = (VulkanLinuxSurfaceCreate_t) vkGetInstanceProcAddr(
        instance,
        is_wayland ? "vkCreateWaylandSurfaceKHR" : "vkCreateXlibSurfaceKHR"
    );

    if (!surface_create) {
        LOG_1("[ERROR] Vulkan: the driver doesn't support the display server");

        return false;
    }

    VkResult result;
    if (is_wayland) {
        VulkanWaylandSurfaceCreateInfo create_info = {};
        create_info.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
        create_info.display = _display_server->wl_display;
        create_info.surface = platform_window->wl_surface;
        result = surface_create(instance, &create_info, NULL, surface);
    } else {
        VulkanXlibSurfaceCreateInfo create_info = {};
        create_info.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        create_info.dpy = _display_server->x11_display;
        create_info.window = platform_window->x11_window;
        result = surface_create(instance, &create_info, NULL, surface);
    }

    if (result != VK_SUCCESS) {
        LOG_1("[ERROR] Vulkan surface create: %d", (int32) result);
        *surface = VK_NULL_HANDLE;

        return false;
    }

    return true;
}

#endif
