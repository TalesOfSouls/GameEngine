/**
 * Presents the color buffer of the software rasterizer in a window (X11 + Wayland)
 *
 * The color buffer is BGRX8, top-down = the layout of 24 bit X11 visuals + WL_SHM_FORMAT_XRGB8888 -> no conversion.
 * The buffer is stretched to the window size (render scale), X11/Wayland can't do that for us.
 *
 * X11:     shared memory image (XShm), without it (e.g. remote display) the image is sent to the X server
 * Wayland: shared memory buffers (wl_shm), a frame is dropped if the compositor still uses all buffers
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_LINUX_PRESENT_H
#define COMS_GPUAPI_SOFTWARE_LINUX_PRESENT_H

#include <sys/mman.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../log/Log.h"
#include "../../../system/Window.h"
#include "../../../system/Allocator.h"
#include "../../../platform/linux/DisplayServer.cpp"
#include "../SoftwareRenderer.h"

// Window buffers, zero initialized
struct SoftPresent {
    // Size of the buffers (= window)
    int32 width;
    int32 height;

    // X11
    void* x11_gc;
    X11Image* x11_image;
    X11ShmSegmentInfo x11_shm;

    // XShm isn't available, the image memory is x11_pixels
    bool x11_shm_disabled;
    void* x11_pixels;

    // Wayland: one memory block for all buffers
    void* wl_buffers[DISPLAY_SERVER_SHM_BUFFERS];
    byte* wl_pixels;
    size_t wl_size;
};

/**
 * Releases the window buffers
 *
 * @param SoftPresent* present Window buffers
 *
 * @return void
 */
static inline
void soft_present_free(SoftPresent* const present) NO_EXCEPT
{
    DisplayServer* const server = _display_server;

    if (present->x11_image) {
        if (present->x11_shm.shmaddr) {
            pXShmDetach(server->x11_display, &present->x11_shm);
            pXSync(server->x11_display, 0);
            shmdt(present->x11_shm.shmaddr);
        }

        // The pixels are ours (XDestroyImage would free them)
        pXFree(present->x11_image);
    }

    if (present->x11_pixels) {
        platform_aligned_free(&present->x11_pixels);
    }

    if (present->x11_gc) {
        pXFreeGC(server->x11_display, present->x11_gc);
    }

    for (int32 i = 0; i < DISPLAY_SERVER_SHM_BUFFERS; ++i) {
        if (present->wl_buffers[i]) {
            wl_buffer_destroy(present->wl_buffers[i]);
        }
    }

    if (present->wl_pixels) {
        munmap(present->wl_pixels, present->wl_size);
    }

    const bool shm_disabled = present->x11_shm_disabled;
    memset(present, 0, sizeof(*present));
    present->x11_shm_disabled = shm_disabled;
}

/**
 * Creates the shared memory of the X11 image
 */
static inline
bool soft_present_x11_shm_create(SoftPresent* const present, void* const visual, int32 depth, int32 width, int32 height) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (present->x11_shm_disabled || !pXShmQueryExtension || !pXShmQueryExtension(server->x11_display)) {
        return false;
    }

    X11Image* const image = pXShmCreateImage(
        server->x11_display, visual, (uint32) depth, X11_Z_PIXMAP, NULL,
        &present->x11_shm, (uint32) width, (uint32) height
    );
    if (!image) {
        return false;
    }

    X11ShmSegmentInfo* const shm = &present->x11_shm;
    shm->shmid = shmget(IPC_PRIVATE, (size_t) image->bytes_per_line * image->height, IPC_CREAT | 0600);
    shm->shmaddr = shm->shmid >= 0 ? (char *) shmat(shm->shmid, NULL, 0) : (char *) -1;
    shm->read_only = 0;

    bool success = false;
    if (shm->shmaddr != (char *) -1) {
        // The X server may not be able to attach the memory (e.g. remote display) -> asynchronous error
        server->x11_error_code.store(0);
        success = pXShmAttach(server->x11_display, shm) != 0;
        pXSync(server->x11_display, 0);
        success = success && server->x11_error_code.load() == 0;
    }

    // Released automatically once we + the X server detach it (also after a crash)
    if (shm->shmid >= 0) {
        shmctl(shm->shmid, IPC_RMID, NULL);
    }

    if (!success) {
        if (shm->shmaddr != (char *) -1) {
            shmdt(shm->shmaddr);
        }

        pXFree(image);
        memset(shm, 0, sizeof(*shm));

        return false;
    }

    image->data = shm->shmaddr;
    present->x11_image = image;

    return true;
}

static inline
bool soft_present_x11_create(SoftPresent* const __restrict present, const WindowPlatform* const __restrict platform_window, int32 width, int32 height) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    void* const visual = pXDefaultVisual(server->x11_display, server->x11_screen);
    const int32 depth = pXDefaultDepth(server->x11_display, server->x11_screen);

    if (!soft_present_x11_shm_create(present, visual, depth, width, height)) {
        if (!present->x11_shm_disabled) {
            LOG_1("[INFO] X11: no shared memory images");
            present->x11_shm_disabled = true;
        }

        const size_t size = (size_t) width * height * sizeof(uint32);
        present->x11_pixels = platform_alloc_aligned(size, size, ASSUMED_CACHE_LINE_SIZE);
        present->x11_image = pXCreateImage(
            server->x11_display, visual, (uint32) depth, X11_Z_PIXMAP, 0,
            (char *) present->x11_pixels, (uint32) width, (uint32) height, 32, 0
        );
    }

    if (!present->x11_image || present->x11_image->bits_per_pixel != 32) {
        LOG_1("[ERROR] X11: the software renderer needs a 24 bit display");

        return false;
    }

    present->x11_gc = pXCreateGC(server->x11_display, platform_window->x11_window, 0, NULL);

    return present->x11_gc != NULL;
}

static inline
bool soft_present_wayland_create(SoftPresent* const present, int32 width, int32 height) NO_EXCEPT
{
    DisplayServer* const server = _display_server;
    if (!server->wl_shm) {
        return false;
    }

    const int32 stride = width * (int32) sizeof(uint32);
    const int32 buffer_size = stride * height;
    const size_t size = (size_t) buffer_size * DISPLAY_SERVER_SHM_BUFFERS;

    const int32 fd = memfd_create("window_buffers", MFD_CLOEXEC);
    if (fd < 0) {
        return false;
    }

    void* pixels = MAP_FAILED;
    if (ftruncate(fd, (off_t) size) == 0) {
        pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    }

    void* const pool = pixels != MAP_FAILED ? wl_shm_create_pool(server->wl_shm, fd, (int32) size) : NULL;
    close(fd);

    if (!pool) {
        if (pixels != MAP_FAILED) {
            munmap(pixels, size);
        }

        return false;
    }

    present->wl_pixels = (byte *) pixels;
    present->wl_size = size;

    for (int32 i = 0; i < DISPLAY_SERVER_SHM_BUFFERS; ++i) {
        server->wl_buffer_used[i].store(0);
        present->wl_buffers[i] = wl_shm_pool_create_buffer(pool, buffer_size * i, width, height, stride, WL_SHM_FORMAT_XRGB8888);
        if (present->wl_buffers[i]) {
            // The listener of the module that owns the connection (this library can be reloaded)
            wl_listener_add(present->wl_buffers[i], server->wl_buffer_listener, &server->wl_buffer_used[i]);
        }
    }

    wl_shm_pool_destroy(pool);

    return true;
}

/**
 * Copies the visible part of the color buffer, stretched to the size of the window (nearest pixel)
 */
static inline
void soft_present_copy(const SoftRenderer* const __restrict r, byte* const __restrict pixels, int32 stride, int32 width, int32 height) NO_EXCEPT
{
    // 16.16 fixed point
    const uint32 step_x = (uint32) (((uint64) r->width << 16) / (uint32) width);

    int32 last_src_y = -1;
    for (int32 y = 0; y < height; ++y) {
        const int32 src_y = (int32) ((int64) y * r->height / height);
        uint32* const dst = (uint32 *) (pixels + (size_t) y * stride);

        if (src_y == last_src_y) {
            // Same source row (upscaling)
            memcpy(dst, pixels + (size_t) (y - 1) * stride, (size_t) width * sizeof(uint32));

            continue;
        }

        last_src_y = src_y;
        const uint32* const src = (const uint32 *) r->color + (size_t) src_y * r->buffer_width;

        if (width == r->width) {
            memcpy(dst, src, (size_t) width * sizeof(uint32));

            continue;
        }

        uint32 src_x = step_x / 2;
        for (int32 x = 0; x < width; ++x) {
            dst[x] = src[src_x >> 16];
            src_x += step_x;
        }
    }
}

/**
 * Copies the visible part of the color buffer into the window
 *
 * @param const SoftRenderer*       r               Renderer
 * @param SoftPresent*              present         Window buffers
 * @param const WindowPlatform*     platform_window Window
 * @param int32                     width           Window client width
 * @param int32                     height          Window client height
 *
 * @return void
 */
static inline
void soft_present(
    const SoftRenderer* const __restrict r,
    SoftPresent* const __restrict present,
    const WindowPlatform* const __restrict platform_window,
    int32 width, int32 height
) NO_EXCEPT
{
    // soft_resize() before the first frame
    ASSERT_TRUE(r->width);

    if (width <= 0 || height <= 0 || !display_server_bind(platform_window->display_server)) {
        return;
    }

    DisplayServer* const server = _display_server;
    const bool is_wayland = server->type == DISPLAY_SERVER_TYPE_WAYLAND;

    if (is_wayland) {
        // The size must be a multiple of the buffer scale, otherwise the compositor closes the connection
        width = oms_max(width - width % platform_window->scale, platform_window->scale);
        height = oms_max(height - height % platform_window->scale, platform_window->scale);
    }

    if (width != present->width || height != present->height) {
        soft_present_free(present);

        // Also set if it failed -> no new attempt per frame
        present->width = width;
        present->height = height;

        const bool success = is_wayland
            ? soft_present_wayland_create(present, width, height)
            : soft_present_x11_create(present, platform_window, width, height);

        if (!success) {
            LOG_1("[ERROR] Couldn't create the window buffers");
        }
    }

    if (is_wayland) {
        if (!present->wl_pixels) {
            return;
        }

        for (int32 i = 0; i < DISPLAY_SERVER_SHM_BUFFERS; ++i) {
            if (!present->wl_buffers[i] || server->wl_buffer_used[i].load(memory_order_acquire)) {
                continue;
            }

            const int32 stride = width * (int32) sizeof(uint32);
            soft_present_copy(r, present->wl_pixels + (size_t) stride * height * i, stride, width, height);

            server->wl_buffer_used[i].store(1, memory_order_relaxed);
            wl_surface_attach(platform_window->wl_surface, present->wl_buffers[i], 0, 0);
            wl_surface_damage(platform_window->wl_surface, 0, 0, width, height);
            wl_surface_commit(platform_window->wl_surface);
            pWlDisplayFlush(server->wl_display);

            return;
        }

        return;
    }

    if (!present->x11_gc) {
        return;
    }

    X11Image* const image = present->x11_image;
    soft_present_copy(r, (byte *) image->data, image->bytes_per_line, width, height);

    if (present->x11_shm.shmaddr) {
        pXShmPutImage(
            server->x11_display, platform_window->x11_window, present->x11_gc, image,
            0, 0, 0, 0, (uint32) width, (uint32) height, 0
        );
    } else {
        pXPutImage(
            server->x11_display, platform_window->x11_window, present->x11_gc, image,
            0, 0, 0, 0, (uint32) width, (uint32) height
        );
    }

    // The X server must have read the image before the next frame overwrites it
    pXSync(server->x11_display, 0);
}

#endif
