/**
 * DirectX 12 context of a render backend: factory, adapter + device, queue, frames in flight, swapchain
 * (+ depth buffer, render target views), buffers, textures, root signatures and pipelines
 *
 * Nothing asserts: every function reports the failure (log + return value),
 * the caller decides what happens (e.g. fall back to another gpu api if directx isn't available).
 *
 * The arrays (swapchain images, frames in flight) are memory of the caller, see directx_ctx_memory_size().
 *
 * Conventions (same as VulkanContext.h):
 *      - One "render pass": the back buffer (cleared) + the depth buffer (cleared), presented afterwards
 *      - The back buffers are R8G8B8A8_UNORM, the render target views are sRGB -> the hardware encodes
 *        the linear shader output (flip model swapchains can't have sRGB buffers)
 *      - Viewport + scissor cover the whole back buffer
 *      - The caller re-creates the swapchain on size changes (swapchain_dirty)
 *      - Per frame data lives in persistently mapped upload heap buffers (one set per frame in flight),
 *        the frame slot is free once directx_ctx_frame_begin() waited for its fence
 *      - vsync off = tearing (if supported), the vsync setting doesn't need a new swapchain
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_DIRECTX_CONTEXT_H
#define COMS_GPUAPI_DIRECTX_CONTEXT_H

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../system/FrameCapture.h"
#include "../../utils/StringUtils.h"
#include "../../hash/GeneralHash.h"

#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>

#include "DirectXUtils.h"
#include "FramesInFlightContainer.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    #include <dxgidebug.h>
    #pragma comment(lib, "dxguid.lib")
#endif

// Max. adapters that are checked
#define DIRECTX_CTX_MAX_ADAPTERS 8

// Min. size of the growing upload buffers
#define DIRECTX_CTX_BUFFER_MIN_SIZE (64 * 1024)

struct DirectXBuffer {
    ID3D12Resource* resource;
    uint64 size;

    // Persistently mapped (upload heap), NULL = gpu local buffer
    void* mapped;
};

struct DirectXTexture {
    ID3D12Resource* resource;
    DXGI_FORMAT format;
    int32 width;
    int32 height;
};

struct DirectXContext {
    IDXGIFactory6* factory;
    IDXGIAdapter1* adapter;
    ID3D12Device* device;
    ID3D12CommandQueue* queue;

    // One command list for all frames, reset with the allocator of the frame slot
    ID3D12GraphicsCommandList* cmd;

    ID3D12Fence* fence;
    HANDLE fence_event;

    // Last signaled fence value
    uint64 fence_value;

    // Window of the application (parent of the surface window)
    HWND parent;

    // Surface window of the swapchain: a disabled child window covering the client area of the parent
    // A flip model swapchain keeps its window even after its release (deferred by windows)
    //      -> other gpu apis (OpenGL) can't present to that window anymore (the window shows the last frame)
    //      -> directx never presents to the application window, every context has its own surface window
    // Created + destroyed by the thread of the context (render thread), the mouse input goes to the parent
    HWND hwnd;

    IDXGISwapChain3* swapchain;
    uint32 width;
    uint32 height;

    ID3D12DescriptorHeap* rtv_heap;
    uint32 rtv_size;
    ID3D12DescriptorHeap* dsv_heap;
    ID3D12Resource* depth;

    // Format of the back buffers + of their render target views (sRGB view of the unorm buffer)
    DXGI_FORMAT buffer_format;
    DXGI_FORMAT rtv_format;
    DXGI_FORMAT depth_format;

    // The render target views are sRGB -> the hardware encodes the linear shader output
    // false = the shaders have to encode the output themselves
    bool srgb;

    bool vsync;

    // Present with DXGI_PRESENT_ALLOW_TEARING if vsync is off (variable refresh rate displays)
    bool tearing;

    // Size changed -> directx_ctx_swapchain_create() before the next frame
    bool swapchain_dirty;

    // The window still belongs to another gpu api (CreateSwapChainForHwnd: E_ACCESSDENIED)
    // -> directx can only use the window after a restart (or with a new window)
    bool window_in_use;

    // The device was removed (driver crash/update, gpu reset) -> the context can't be used anymore
    bool device_lost;

    // Swapchain images (image_capacity elements)
    uint32 image_capacity;
    uint32 image_count;
    uint32 image_index;
    ID3D12Resource** images;

    // Frames in flight (frame_count elements)
    uint32 frame_count;
    uint32 frame_index;
    DirectXFrame* frames;
};

/**
 * Releases a COM object + sets the pointer to NULL
 *
 * @param T** object Object (may point to NULL)
 *
 * @return void
 */
template <typename T>
FORCE_INLINE
void directx_release(T** const object) NO_EXCEPT
{
    if (*object) {
        (*object)->Release();
        *object = NULL;
    }
}

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
/**
 * Logs the dxgi/d3d12 objects that are still alive (debug layer only, call after directx_ctx_destroy)
 *
 * A swapchain that is still alive keeps the flip model presentation of its window
 *      -> other gpu apis can't present to that window
 *
 * @return void
 */
static inline
void directx_ctx_live_objects_log() NO_EXCEPT
{
    IDXGIDebug1* debug = NULL;
    IDXGIInfoQueue* queue = NULL;
    if (FAILED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&debug)))
        || FAILED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&queue)))
    ) {
        directx_release(&debug);

        return;
    }

    queue->ClearStoredMessages(DXGI_DEBUG_ALL);
    debug->ReportLiveObjects(DXGI_DEBUG_ALL, (DXGI_DEBUG_RLO_FLAGS) (DXGI_DEBUG_RLO_SUMMARY | DXGI_DEBUG_RLO_IGNORE_INTERNAL));

    const uint64 count = queue->GetNumStoredMessages(DXGI_DEBUG_ALL);
    LOG_1("[INFO] DirectX live objects report: %d messages", (int32) count);

    alignas(8) byte buffer[1024];
    for (uint64 i = 0; i < count; ++i) {
        SIZE_T length = 0;
        if (FAILED(queue->GetMessage(DXGI_DEBUG_ALL, i, NULL, &length)) || length > sizeof(buffer)) {
            continue;
        }

        DXGI_INFO_QUEUE_MESSAGE* const message = (DXGI_INFO_QUEUE_MESSAGE *) buffer;
        if (SUCCEEDED(queue->GetMessage(DXGI_DEBUG_ALL, i, message, &length))) {
            LOG_1("[WARNING] DirectX live object: %s", message->pDescription);
        }
    }

    queue->ClearStoredMessages(DXGI_DEBUG_ALL);
    queue->Release();
    debug->Release();
}
#endif

/**
 * Memory of the context arrays
 *
 * @param uint32 image_capacity Max. swapchain images
 * @param uint32 frame_count    Frames in flight
 *
 * @return size_t
 */
CONSTEXPR FORCE_INLINE
size_t directx_ctx_memory_size(uint32 image_capacity, uint32 frame_count) NO_EXCEPT
{
    return sizeof(DirectXFrame) * frame_count + sizeof(ID3D12Resource *) * image_capacity;
}

/**
 * Distributes the memory of the context arrays (directx_ctx_memory_size() bytes, 8 byte aligned)
 *
 * @param DirectXContext*   ctx             Context
 * @param byte*             memory          Memory (zeroed)
 * @param uint32            image_capacity  Max. swapchain images
 * @param uint32            frame_count     Frames in flight
 *
 * @return void
 */
static inline
void directx_ctx_memory_set(DirectXContext* const __restrict ctx, byte* __restrict memory, uint32 image_capacity, uint32 frame_count) NO_EXCEPT
{
    ctx->image_capacity = image_capacity;
    ctx->frame_count = frame_count;

    ctx->frames = (DirectXFrame *) memory;
    memory += sizeof(DirectXFrame) * frame_count;

    ctx->images = (ID3D12Resource **) memory;
}

/**
 * Checks a result of the device/swapchain for a device removal (sets ctx->device_lost)
 *
 * @param DirectXContext*   ctx     Context
 * @param HRESULT           hr      Result
 *
 * @return bool true = the device is gone
 */
static inline
bool directx_ctx_device_lost_check(DirectXContext* const ctx, HRESULT hr) NO_EXCEPT
{
    if (hr != DXGI_ERROR_DEVICE_REMOVED && hr != DXGI_ERROR_DEVICE_RESET && hr != DXGI_ERROR_DEVICE_HUNG) {
        return false;
    }

    if (!ctx->device_lost) {
        ctx->device_lost = true;
        LOG_1(
            "[ERROR] DirectX device lost: %d (reason %d)",
            (int32) hr, ctx->device ? (int32) ctx->device->GetDeviceRemovedReason() : 0
        );
    }

    return true;
}

/**
 * Creates the dxgi factory (+ enables the debug layer in debug/internal builds if it is installed)
 *
 * @param DirectXContext* ctx Context
 *
 * @return bool
 */
static inline
bool directx_ctx_instance_create(DirectXContext* const ctx) NO_EXCEPT
{
    uint32 factory_flags = 0;

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        // Only available if the "Graphics Tools" of windows are installed
        ID3D12Debug* debug = NULL;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) {
            debug->EnableDebugLayer();
            factory_flags |= DXGI_CREATE_FACTORY_DEBUG;
            debug->Release();
        }
    #endif

    HRESULT hr = CreateDXGIFactory2(factory_flags, IID_PPV_ARGS(&ctx->factory));
    if (FAILED(hr) && factory_flags) {
        // The dxgi debug layer may be missing even if the d3d12 debug layer exists
        hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&ctx->factory));
    }

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX CreateDXGIFactory2: %d", (int32) hr);
        ctx->factory = NULL;

        return false;
    }

    // Tearing (vsync off on variable refresh rate displays + in windowed mode)
    IDXGIFactory5* factory5 = NULL;
    if (SUCCEEDED(ctx->factory->QueryInterface(IID_PPV_ARGS(&factory5)))) {
        BOOL tearing = FALSE;
        if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
            ctx->tearing = tearing != FALSE;
        }

        factory5->Release();
    }

    return true;
}

/**
 * Picks the adapter (high performance first, no software adapters) and creates the device, the queue,
 * the command allocators of the frames, the command list and the fence
 *
 * @param DirectXContext* ctx Context
 *
 * @return bool
 */
static inline
bool directx_ctx_device_create(DirectXContext* const ctx) NO_EXCEPT
{
    HRESULT hr;

    for (uint32 i = 0; i < DIRECTX_CTX_MAX_ADAPTERS; ++i) {
        IDXGIAdapter1* adapter = NULL;
        if (FAILED(ctx->factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)))) {
            break;
        }

        DXGI_ADAPTER_DESC1 desc;
        adapter->GetDesc1(&desc);

        // WARP: the software renderer is the better fallback
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            adapter->Release();

            continue;
        }

        if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&ctx->device)))) {
            ctx->adapter = adapter;

            char name[sizeof(desc.Description)];
            wchar_to_char(name, desc.Description, (int32) sizeof(name) - 1);
            LOG_1("[INFO] DirectX device: %s (%d MB vram)", name, (int32) (desc.DedicatedVideoMemory >> div_pow2(MEGABYTE)));

            break;
        }

        adapter->Release();
    }

    if (!ctx->device) {
        LOG_1("[ERROR] DirectX: no adapter supports directx 12");

        return false;
    }

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        // The debug layer reports into the debugger output, errors break if a debugger is attached
        ID3D12InfoQueue* info_queue = NULL;
        if (SUCCEEDED(ctx->device->QueryInterface(IID_PPV_ARGS(&info_queue)))) {
            if (IsDebuggerPresent()) {
                info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
                info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
            }

            info_queue->Release();
        }
    #endif

    D3D12_COMMAND_QUEUE_DESC queue_desc = {};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;

    if (FAILED(hr = ctx->device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&ctx->queue)))) {
        LOG_1("[ERROR] DirectX CreateCommandQueue: %d", (int32) hr);
        ctx->queue = NULL;

        return false;
    }

    for (uint32 i = 0; i < ctx->frame_count; ++i) {
        if (FAILED(hr = ctx->device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&ctx->frames[i].allocator)))) {
            LOG_1("[ERROR] DirectX CreateCommandAllocator: %d", (int32) hr);
            ctx->frames[i].allocator = NULL;

            return false;
        }

        ctx->frames[i].fence_value = 0;
    }

    if (FAILED(hr = ctx->device->CreateCommandList(
            0, D3D12_COMMAND_LIST_TYPE_DIRECT, ctx->frames[0].allocator, NULL, IID_PPV_ARGS(&ctx->cmd)
        ))
    ) {
        LOG_1("[ERROR] DirectX CreateCommandList: %d", (int32) hr);
        ctx->cmd = NULL;

        return false;
    }

    // Command lists are created in the recording state
    ctx->cmd->Close();

    if (FAILED(hr = ctx->device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&ctx->fence)))) {
        LOG_1("[ERROR] DirectX CreateFence: %d", (int32) hr);
        ctx->fence = NULL;

        return false;
    }

    ctx->fence_value = 0;
    ctx->fence_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!ctx->fence_event) {
        LOG_1("[ERROR] DirectX: fence event (%d)", (int32) GetLastError());

        return false;
    }

    ctx->frame_index = 0;
    ctx->buffer_format = DXGI_FORMAT_R8G8B8A8_UNORM;
    ctx->rtv_format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    ctx->depth_format = DXGI_FORMAT_D32_FLOAT;
    ctx->srgb = true;

    ctx->rtv_size = ctx->device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    ctx->rtv_heap = directx_descriptor_heap_create(ctx->device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, ctx->image_capacity);
    ctx->dsv_heap = directx_descriptor_heap_create(ctx->device, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1);
    if (!ctx->rtv_heap || !ctx->dsv_heap) {
        return false;
    }

    return true;
}

/**
 * Waits until the gpu finished everything that was submitted
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
static inline
void directx_ctx_wait_idle(DirectXContext* const ctx) NO_EXCEPT
{
    if (!ctx->queue || !ctx->fence) {
        return;
    }

    const uint64 value = ++ctx->fence_value;
    if (FAILED(ctx->queue->Signal(ctx->fence, value))) {
        return;
    }

    if (ctx->fence->GetCompletedValue() < value
        && SUCCEEDED(ctx->fence->SetEventOnCompletion(value, ctx->fence_event))
    ) {
        WaitForSingleObject(ctx->fence_event, INFINITE);
    }
}

/**
 * Waits until the gpu reached a fence value
 *
 * @param DirectXContext*   ctx     Context
 * @param uint64            value   Fence value
 *
 * @return void
 */
static inline
void directx_ctx_fence_wait(DirectXContext* const ctx, uint64 value) NO_EXCEPT
{
    if (!value || ctx->fence->GetCompletedValue() >= value) {
        return;
    }

    if (SUCCEEDED(ctx->fence->SetEventOnCompletion(value, ctx->fence_event))) {
        WaitForSingleObject(ctx->fence_event, INFINITE);
    }
}

/**
 * Releases the swapchain images + the depth buffer (the swapchain itself stays)
 *
 * The gpu must not use them anymore, call directx_ctx_wait_idle() before.
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
static inline
void directx_ctx_swapchain_images_release(DirectXContext* const ctx) NO_EXCEPT
{
    for (uint32 i = 0; i < ctx->image_count; ++i) {
        directx_release(&ctx->images[i]);
    }

    directx_release(&ctx->depth);
    ctx->image_count = 0;
}

/**
 * Destroys the swapchain + everything that depends on its images
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
static inline
void directx_ctx_swapchain_destroy(DirectXContext* const ctx) NO_EXCEPT
{
    directx_ctx_wait_idle(ctx);
    directx_ctx_swapchain_images_release(ctx);
    directx_release(&ctx->swapchain);

    ctx->width = 0;
    ctx->height = 0;
}

/**
 * Creates the render target views of the swapchain images + the depth buffer
 *
 * @param DirectXContext* ctx Context
 *
 * @return bool
 */
static inline
bool directx_ctx_swapchain_images_create(DirectXContext* const ctx) NO_EXCEPT
{
    HRESULT hr;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = ctx->rtv_heap->GetCPUDescriptorHandleForHeapStart();

    D3D12_RENDER_TARGET_VIEW_DESC rtv_desc = {};
    rtv_desc.Format = ctx->rtv_format;
    rtv_desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;

    for (uint32 i = 0; i < ctx->image_count; ++i) {
        if (FAILED(hr = ctx->swapchain->GetBuffer(i, IID_PPV_ARGS(&ctx->images[i])))) {
            LOG_1("[ERROR] DirectX swapchain GetBuffer: %d", (int32) hr);
            ctx->images[i] = NULL;

            return false;
        }

        ctx->device->CreateRenderTargetView(ctx->images[i], &rtv_desc, rtv);
        rtv.ptr += ctx->rtv_size;
    }

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC depth_desc = {};
    depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depth_desc.Width = ctx->width;
    depth_desc.Height = ctx->height;
    depth_desc.DepthOrArraySize = 1;
    depth_desc.MipLevels = 1;
    depth_desc.Format = ctx->depth_format;
    depth_desc.SampleDesc.Count = 1;
    depth_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    depth_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;

    D3D12_CLEAR_VALUE depth_clear = {};
    depth_clear.Format = ctx->depth_format;
    depth_clear.DepthStencil.Depth = 1.0f;

    if (FAILED(hr = ctx->device->CreateCommittedResource(
            &heap, D3D12_HEAP_FLAG_NONE, &depth_desc, D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &depth_clear, IID_PPV_ARGS(&ctx->depth)
        ))
    ) {
        LOG_1("[ERROR] DirectX depth buffer: %d", (int32) hr);
        ctx->depth = NULL;
        directx_ctx_device_lost_check(ctx, hr);

        return false;
    }

    D3D12_DEPTH_STENCIL_VIEW_DESC dsv_desc = {};
    dsv_desc.Format = ctx->depth_format;
    dsv_desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    ctx->device->CreateDepthStencilView(ctx->depth, &dsv_desc, ctx->dsv_heap->GetCPUDescriptorHandleForHeapStart());

    return true;
}

/**
 * Window class name of the surface windows
 */
#define DIRECTX_SURFACE_WINDOW_CLASS L"DirectXSurfaceWindow"

/**
 * Creates the surface window of the swapchain or resizes it (DirectXContext::hwnd)
 *
 * The window is disabled (mouse input goes to the parent) and has no redirection bitmap (flip model only).
 *
 * @param DirectXContext*   ctx     Context
 * @param HWND              parent  Application window
 * @param uint32            width   Client width of the parent
 * @param uint32            height  Client height of the parent
 *
 * @return bool
 */
static inline
bool directx_ctx_surface_window_update(DirectXContext* const ctx, HWND parent, uint32 width, uint32 height) NO_EXCEPT
{
    if (ctx->hwnd && ctx->parent == parent) {
        SetWindowPos(
            ctx->hwnd, NULL, 0, 0, (int32) width, (int32) height,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER
        );

        return true;
    }

    if (ctx->hwnd) {
        DestroyWindow(ctx->hwnd);
        ctx->hwnd = NULL;
    }

    // The class stays registered (module of the executable, the render library may be replaced)
    HINSTANCE const instance = GetModuleHandleW(NULL);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = instance;
    wc.lpszClassName = DIRECTX_SURFACE_WINDOW_CLASS;

    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        LOG_1("[ERROR] DirectX surface window class: %d", (int32) GetLastError());

        return false;
    }

    ctx->hwnd = CreateWindowExW(
        WS_EX_NOPARENTNOTIFY | WS_EX_NOREDIRECTIONBITMAP,
        DIRECTX_SURFACE_WINDOW_CLASS, L"",
        WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_CLIPSIBLINGS,
        0, 0, (int32) width, (int32) height,
        parent, NULL, instance, NULL
    );

    if (!ctx->hwnd) {
        LOG_1("[ERROR] DirectX surface window: %d", (int32) GetLastError());

        return false;
    }

    ctx->parent = parent;

    return true;
}

/**
 * Destroys the surface window (thread of the context)
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
static inline
void directx_ctx_surface_window_destroy(DirectXContext* const ctx) NO_EXCEPT
{
    if (ctx->hwnd) {
        DestroyWindow(ctx->hwnd);
    }

    ctx->hwnd = NULL;
    ctx->parent = NULL;
}

/**
 * Handles the messages of the surface window (thread of the context, once per frame)
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
FORCE_INLINE
void directx_ctx_surface_window_messages(const DirectXContext* const ctx) NO_EXCEPT
{
    if (!ctx->hwnd) {
        return;
    }

    MSG msg;
    while (PeekMessageW(&msg, ctx->hwnd, 0, 0, PM_REMOVE)) {
        DispatchMessageW(&msg);
    }
}

/**
 * Creates (or resizes) the swapchain of a window, the render target views + the depth buffer
 *
 * @param DirectXContext*   ctx     Context
 * @param HWND              hwnd    Application window (parent of the surface window)
 * @param uint32            width   Window width
 * @param uint32            height  Window height
 * @param bool              vsync   Vertical sync (otherwise tearing if supported)
 *
 * @return bool false = no swapchain (e.g. the window has no size, the window belongs to another gpu api)
 */
static inline
bool directx_ctx_swapchain_create(DirectXContext* const ctx, HWND hwnd, uint32 width, uint32 height, bool vsync) NO_EXCEPT
{
    ctx->swapchain_dirty = false;
    ctx->vsync = vsync;

    if (!width || !height) {
        return false;
    }

    HRESULT hr;
    const uint32 flags = ctx->tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

    // Flip model: 2 images minimum, 3 = the cpu can record the next frame while one image is presented
    const uint32 image_count = oms_clamp(3U, 2U, ctx->image_capacity);

    // The swapchain is presented in our own surface window (DirectXContext::hwnd), never directly in the application window
    if (!directx_ctx_surface_window_update(ctx, hwnd, width, height)) {
        return false;
    }

    if (ctx->swapchain) {
        // Resize: no references to the images may exist
        directx_ctx_wait_idle(ctx);
        directx_ctx_swapchain_images_release(ctx);

        if (FAILED(hr = ctx->swapchain->ResizeBuffers(image_count, width, height, ctx->buffer_format, flags))) {
            LOG_1("[ERROR] DirectX ResizeBuffers: %d", (int32) hr);

            if (!directx_ctx_device_lost_check(ctx, hr)) {
                directx_ctx_swapchain_destroy(ctx);
            }

            return false;
        }
    } else {
        directx_ctx_swapchain_destroy(ctx);

        DXGI_SWAP_CHAIN_DESC1 desc = {};
        desc.Width = width;
        desc.Height = height;
        desc.Format = ctx->buffer_format;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = image_count;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
        desc.Flags = flags;

        IDXGISwapChain1* swapchain1 = NULL;
        if (FAILED(hr = ctx->factory->CreateSwapChainForHwnd(ctx->queue, ctx->hwnd, &desc, NULL, NULL, &swapchain1))) {
            LOG_1("[ERROR] DirectX CreateSwapChainForHwnd: %d", (int32) hr);
            ctx->window_in_use = hr == E_ACCESSDENIED;
            directx_ctx_device_lost_check(ctx, hr);

            return false;
        }

        hr = swapchain1->QueryInterface(IID_PPV_ARGS(&ctx->swapchain));
        swapchain1->Release();

        if (FAILED(hr)) {
            LOG_1("[ERROR] DirectX IDXGISwapChain3: %d", (int32) hr);
            ctx->swapchain = NULL;

            return false;
        }

        // The window handles fullscreen itself (borderless), no exclusive fullscreen by alt + enter
        ctx->factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    }

    ctx->width = width;
    ctx->height = height;
    ctx->image_count = image_count;

    if (!directx_ctx_swapchain_images_create(ctx)) {
        directx_ctx_swapchain_destroy(ctx);

        return false;
    }

    LOG_1(
        "[INFO] DirectX swapchain %dx%d, %d images, tearing %d",
        (int32) width, (int32) height, (int32) image_count, (int32) ctx->tearing
    );

    return true;
}

/**
 * Waits for the frame slot + starts the command list
 *
 * @param DirectXContext* ctx Context
 *
 * @return ID3D12GraphicsCommandList* NULL = no frame (no swapchain, device lost)
 */
static inline
ID3D12GraphicsCommandList* directx_ctx_frame_begin(DirectXContext* const ctx) NO_EXCEPT
{
    if (!ctx->swapchain || ctx->device_lost) {
        return NULL;
    }

    DirectXFrame* const frame = &ctx->frames[ctx->frame_index];

    // The resources of this slot (allocator, per frame buffers) are free afterwards
    directx_ctx_fence_wait(ctx, frame->fence_value);

    HRESULT hr;
    if (FAILED(hr = frame->allocator->Reset())
        || FAILED(hr = ctx->cmd->Reset(frame->allocator, NULL))
    ) {
        LOG_1("[ERROR] DirectX command list reset: %d", (int32) hr);
        directx_ctx_device_lost_check(ctx, hr);

        return NULL;
    }

    ctx->image_index = ctx->swapchain->GetCurrentBackBufferIndex();

    return ctx->cmd;
}

/**
 * Transitions the back buffer to a render target, binds + clears the back buffer and the depth buffer,
 * sets the viewport/scissor to the whole back buffer
 *
 * @param const DirectXContext*         ctx     Context
 * @param ID3D12GraphicsCommandList*    cmd     Command list of directx_ctx_frame_begin()
 * @param const f32*                    clear   Clear color (rgba, linear)
 *
 * @return void
 */
static inline
void directx_ctx_render_pass_begin(
    const DirectXContext* const __restrict ctx,
    ID3D12GraphicsCommandList* const __restrict cmd,
    const f32* const __restrict clear
) NO_EXCEPT
{
    const D3D12_RESOURCE_BARRIER barrier = directx_transition(
        ctx->images[ctx->image_index], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET
    );
    cmd->ResourceBarrier(1, &barrier);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = ctx->rtv_heap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (size_t) ctx->image_index * ctx->rtv_size;
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = ctx->dsv_heap->GetCPUDescriptorHandleForHeapStart();

    cmd->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
    cmd->ClearRenderTargetView(rtv, clear, 0, NULL);
    cmd->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);

    D3D12_VIEWPORT viewport = {};
    viewport.Width = (f32) ctx->width;
    viewport.Height = (f32) ctx->height;
    viewport.MaxDepth = 1.0f;
    cmd->RSSetViewports(1, &viewport);

    D3D12_RECT scissor = {};
    scissor.right = (LONG) ctx->width;
    scissor.bottom = (LONG) ctx->height;
    cmd->RSSetScissorRects(1, &scissor);
}

/**
 * Clears the depth buffer inside of the "render pass" (e.g. the ui is drawn over the scene)
 *
 * @return void
 */
static inline
void directx_ctx_depth_clear(const DirectXContext* const __restrict ctx, ID3D12GraphicsCommandList* const __restrict cmd) NO_EXCEPT
{
    cmd->ClearDepthStencilView(ctx->dsv_heap->GetCPUDescriptorHandleForHeapStart(), D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
}

/**
 * Records the copy of the finished back buffer if a copy of the frame was requested
 *
 * @param const DirectXContext*         ctx     Context
 * @param ID3D12GraphicsCommandList*    cmd     Command list of the frame, the back buffer is in the state COPY_SOURCE
 * @param FrameCapture*                 capture Request of frame_capture_begin()
 *
 * @return ID3D12Resource* Buffer the image is copied to, NULL = failed (the request is completed),
 *                         otherwise directx_ctx_frame_capture_end() must follow after the submit
 */
static inline
ID3D12Resource* directx_ctx_frame_capture_record(
    const DirectXContext* const __restrict ctx,
    ID3D12GraphicsCommandList* const __restrict cmd,
    FrameCapture* const __restrict capture
) NO_EXCEPT
{
    ID3D12Resource* const image = ctx->images[ctx->image_index];

    // The rows of the buffer are aligned (D3D12_TEXTURE_DATA_PITCH_ALIGNMENT)
    const D3D12_RESOURCE_DESC image_desc = image->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
    uint64 size;
    ctx->device->GetCopyableFootprints(&image_desc, 0, 1, 0, &footprint, NULL, NULL, &size);

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_READBACK;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ID3D12Resource* buffer = NULL;
    const HRESULT hr = ctx->device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, NULL, IID_PPV_ARGS(&buffer)
    );

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX frame capture buffer: %d", (int32) hr);
        frame_capture_end(capture, false, 0);

        return NULL;
    }

    D3D12_TEXTURE_COPY_LOCATION dst = {};
    dst.pResource = buffer;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint = footprint;

    D3D12_TEXTURE_COPY_LOCATION src = {};
    src.pResource = image;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;

    cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, NULL);

    return buffer;
}

/**
 * Waits for the frame + passes the copied image to the waiting thread
 *
 * @param DirectXContext*   ctx         Context
 * @param FrameCapture*     capture     Request
 * @param ID3D12Resource*   buffer      Buffer of directx_ctx_frame_capture_record(), released
 * @param uint64            fence_value Fence value of the frame, 0 = the frame wasn't submitted
 *
 * @return void
 */
static inline
void directx_ctx_frame_capture_end(
    DirectXContext* const __restrict ctx, FrameCapture* const __restrict capture,
    ID3D12Resource* buffer, uint64 fence_value
) NO_EXCEPT
{
    directx_ctx_fence_wait(ctx, fence_value);

    // A removed device also signals the fence
    byte* mapped = NULL;
    const bool success = fence_value
        && ctx->device->GetDeviceRemovedReason() == S_OK
        && SUCCEEDED(buffer->Map(0, NULL, (void **) &mapped));

    if (success) {
        const size_t row_size = (size_t) capture->width * 4;
        const size_t pitch = (row_size + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~((size_t) D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
        for (int32 y = 0; y < capture->height; ++y) {
            memcpy(capture->pixels + y * row_size, mapped + y * pitch, row_size);
        }

        // The cpu didn't write anything
        const D3D12_RANGE written = {};
        buffer->Unmap(0, &written);
    }

    directx_release(&buffer);

    // DirectXContext::buffer_format is always R8G8B8A8
    frame_capture_end(capture, success, 4);
}

/**
 * Transitions the back buffer to present, submits the frame + presents the image
 *
 * @param DirectXContext*               ctx     Context
 * @param ID3D12GraphicsCommandList*    cmd     Command list of directx_ctx_frame_begin()
 * @param FrameCapture*                 capture Request for a copy of the frame (Window::frame_capture)
 *
 * @return bool false = the frame wasn't presented
 */
static inline
bool directx_ctx_frame_end(
    DirectXContext* const __restrict ctx,
    ID3D12GraphicsCommandList* const __restrict cmd,
    FrameCapture* const __restrict capture
) NO_EXCEPT
{
    DirectXFrame* const frame = &ctx->frames[ctx->frame_index];

    ID3D12Resource* capture_buffer = NULL;
    D3D12_RESOURCE_STATES image_state = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (frame_capture_begin(capture, (int32) ctx->width, (int32) ctx->height)) UNLIKELY {
        const D3D12_RESOURCE_BARRIER copy_barrier = directx_transition(
            ctx->images[ctx->image_index], image_state, D3D12_RESOURCE_STATE_COPY_SOURCE
        );
        cmd->ResourceBarrier(1, &copy_barrier);
        image_state = D3D12_RESOURCE_STATE_COPY_SOURCE;

        capture_buffer = directx_ctx_frame_capture_record(ctx, cmd, capture);
    }

    const D3D12_RESOURCE_BARRIER barrier = directx_transition(
        ctx->images[ctx->image_index], image_state, D3D12_RESOURCE_STATE_PRESENT
    );
    cmd->ResourceBarrier(1, &barrier);

    HRESULT hr = cmd->Close();
    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX command list Close: %d", (int32) hr);
        directx_ctx_device_lost_check(ctx, hr);

        if (capture_buffer) {
            directx_ctx_frame_capture_end(ctx, capture, capture_buffer, 0);
        }

        return false;
    }

    ID3D12CommandList* const lists[] = { cmd };
    ctx->queue->ExecuteCommandLists(ARRAY_COUNT(lists), lists);

    // The surface window belongs to this thread
    directx_ctx_surface_window_messages(ctx);

    hr = ctx->vsync
        ? ctx->swapchain->Present(1, 0)
        : ctx->swapchain->Present(0, ctx->tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);

    // The slot is free once the gpu passed this value (also if the present failed)
    frame->fence_value = ++ctx->fence_value;
    ctx->queue->Signal(ctx->fence, frame->fence_value);
    ctx->frame_index = (ctx->frame_index + 1) % ctx->frame_count;

    if (capture_buffer) UNLIKELY {
        directx_ctx_frame_capture_end(ctx, capture, capture_buffer, frame->fence_value);
    }

    if (FAILED(hr)) {
        if (!directx_ctx_device_lost_check(ctx, hr)) {
            LOG_1("[ERROR] DirectX Present: %d", (int32) hr);
            ctx->swapchain_dirty = true;
        }

        return false;
    }

    return true;
}

/**
 * Creates a persistently mapped upload heap buffer
 *
 * @param const DirectXContext* ctx     Context
 * @param DirectXBuffer*        buffer  Output
 * @param uint64                size    Size in bytes
 *
 * @return bool
 */
static inline
bool directx_ctx_buffer_create(
    const DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    uint64 size
) NO_EXCEPT
{
    *buffer = {};

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    HRESULT hr = ctx->device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, IID_PPV_ARGS(&buffer->resource)
    );

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX buffer (%l bytes): %d", (int64) size, (int32) hr);
        *buffer = {};

        return false;
    }

    // The cpu never reads the buffer
    const D3D12_RANGE read_range = {};
    if (FAILED(hr = buffer->resource->Map(0, &read_range, &buffer->mapped))) {
        LOG_1("[ERROR] DirectX buffer Map: %d", (int32) hr);
        directx_release(&buffer->resource);
        *buffer = {};

        return false;
    }

    buffer->size = size;

    return true;
}

/**
 * Creates a gpu local buffer (default heap), written by copies (e.g. from an upload buffer)
 *
 * The buffer starts in D3D12_RESOURCE_STATE_COMMON. Buffers decay to COMMON at the end of every
 * ExecuteCommandLists() -> every command list finds it in COMMON (explicit transitions start from COMMON).
 *
 * @param const DirectXContext* ctx     Context
 * @param DirectXBuffer*        buffer  Output
 * @param uint64                size    Size in bytes
 *
 * @return bool
 */
static inline
bool directx_ctx_buffer_create_local(
    const DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    uint64 size
) NO_EXCEPT
{
    *buffer = {};

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    const HRESULT hr = ctx->device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, NULL, IID_PPV_ARGS(&buffer->resource)
    );

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX gpu buffer (%l bytes): %d", (int64) size, (int32) hr);
        *buffer = {};

        return false;
    }

    buffer->size = size;

    return true;
}

static inline
void directx_ctx_buffer_destroy(DirectXBuffer* const buffer) NO_EXCEPT
{
    // Unmapped implicitly
    directx_release(&buffer->resource);
    *buffer = {};
}

/**
 * Makes sure an upload buffer has at least the requested size (grows by powers of 2)
 *
 * The buffer must not be in use by the gpu (e.g. the per frame buffers after directx_ctx_frame_begin()).
 *
 * @return bool false = the buffer couldn't be created (the old buffer is gone too)
 */
static inline
bool directx_ctx_buffer_reserve(
    const DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    uint64 size
) NO_EXCEPT
{
    if (buffer->resource && buffer->size >= size) {
        return true;
    }

    directx_ctx_buffer_destroy(buffer);

    uint64 capacity = DIRECTX_CTX_BUFFER_MIN_SIZE;
    while (capacity < size) {
        capacity *= 2;
    }

    return directx_ctx_buffer_create(ctx, buffer, capacity);
}

/**
 * Writes data into an upload buffer (the gpu reads it directly from the mapped memory)
 *
 * @param const DirectXBuffer*  buffer  Upload buffer
 * @param uint64                offset  Offset in bytes
 * @param const void*           data    Data
 * @param uint64                size    Size in bytes
 *
 * @return void
 */
FORCE_INLINE
void directx_ctx_buffer_write(
    const DirectXBuffer* const __restrict buffer, uint64 offset,
    const void* const __restrict data, uint64 size
) NO_EXCEPT
{
    memcpy((byte *) buffer->mapped + offset, data, (size_t) size);
}

/**
 * Starts the creation of a gpu local buffer (default heap) with initial data
 *
 * The caller writes the initial data into staging->mapped (upload heap, size bytes), directx_ctx_buffer_create_end()
 * copies it into the buffer. Lets the caller generate large data directly in the upload memory.
 *
 * @param DirectXContext*   ctx     Context
 * @param DirectXBuffer*    buffer  Output
 * @param DirectXBuffer*    staging Output: upload memory of the initial data
 * @param uint64            size    Size in bytes
 *
 * @return bool
 */
static inline
bool directx_ctx_buffer_create_begin(
    DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    DirectXBuffer* const __restrict staging,
    uint64 size
) NO_EXCEPT
{
    if (!directx_ctx_buffer_create_local(ctx, buffer, size)) {
        return false;
    }

    if (!directx_ctx_buffer_create(ctx, staging, size)) {
        directx_ctx_buffer_destroy(buffer);

        return false;
    }

    return true;
}

/**
 * Finishes directx_ctx_buffer_create_begin(): copies the upload memory into the buffer
 * (own command list, waits for the gpu, releases the upload memory)
 *
 * The buffer is in D3D12_RESOURCE_STATE_COMMON afterwards: buffers are promoted implicitly to the read states
 * (vertex/index buffer, srv) by their first use in a command list.
 *
 * @param DirectXContext*   ctx     Context
 * @param DirectXBuffer*    buffer  Buffer of directx_ctx_buffer_create_begin() (destroyed on failure)
 * @param DirectXBuffer*    staging Upload memory of directx_ctx_buffer_create_begin()
 *
 * @return bool
 */
static inline
bool directx_ctx_buffer_create_end(
    DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    DirectXBuffer* const __restrict staging
) NO_EXCEPT
{
    HRESULT hr;
    ID3D12CommandAllocator* allocator = NULL;
    ID3D12GraphicsCommandList* cmd = NULL;
    if (FAILED(hr = ctx->device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator)))
        || FAILED(hr = ctx->device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, NULL, IID_PPV_ARGS(&cmd)))
    ) {
        LOG_1("[ERROR] DirectX buffer upload: no command list (%d)", (int32) hr);
        directx_release(&allocator);
        directx_ctx_buffer_destroy(staging);
        directx_ctx_buffer_destroy(buffer);

        return false;
    }

    // COMMON -> COPY_DEST: implicit promotion (buffer)
    cmd->CopyBufferRegion(buffer->resource, 0, staging->resource, 0, staging->size);

    hr = cmd->Close();
    if (SUCCEEDED(hr)) {
        ID3D12CommandList* const lists[] = { cmd };
        ctx->queue->ExecuteCommandLists(ARRAY_COUNT(lists), lists);
        directx_ctx_wait_idle(ctx);
    }

    cmd->Release();
    allocator->Release();
    directx_ctx_buffer_destroy(staging);

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX buffer upload: %d", (int32) hr);
        directx_ctx_buffer_destroy(buffer);

        return false;
    }

    return true;
}

/**
 * Creates a gpu local buffer (default heap) with initial data (setup, own command list, waits for the gpu)
 *
 * To generate large data directly in the upload memory use directx_ctx_buffer_create_begin()
 *
 * @param DirectXContext*   ctx     Context
 * @param DirectXBuffer*    buffer  Output
 * @param const void*       data    Data
 * @param uint64            size    Size in bytes
 *
 * @return bool
 */
static inline
bool directx_ctx_buffer_create_data(
    DirectXContext* const __restrict ctx,
    DirectXBuffer* const __restrict buffer,
    const void* const __restrict data, uint64 size
) NO_EXCEPT
{
    DirectXBuffer staging;
    if (!directx_ctx_buffer_create_begin(ctx, buffer, &staging, size)) {
        return false;
    }

    memcpy(staging.mapped, data, (size_t) size);

    return directx_ctx_buffer_create_end(ctx, buffer, &staging);
}

/**
 * Creates a sampled 2D texture from tightly packed pixels (4 bytes per pixel, one mip level)
 *
 * Uploads through an upload buffer with its own command list and waits for the gpu
 * (setup / asset reload, not per frame).
 *
 * @param DirectXContext*   ctx     Context
 * @param DirectXTexture*   texture Output
 * @param int32             width   Width
 * @param int32             height  Height
 * @param DXGI_FORMAT       format  Format (4 bytes per pixel)
 * @param const void*       pixels  Pixels
 *
 * @return bool
 */
static inline
bool directx_ctx_texture_create(
    DirectXContext* const __restrict ctx,
    DirectXTexture* const __restrict texture,
    int32 width, int32 height, DXGI_FORMAT format,
    const void* const __restrict pixels
) NO_EXCEPT
{
    *texture = {};

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = (uint64) width;
    desc.Height = (uint32) height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

    ID3D12Resource* resource = NULL;
    HRESULT hr = ctx->device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, NULL, IID_PPV_ARGS(&resource)
    );

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX texture %dx%d: %d", width, height, (int32) hr);
        directx_ctx_device_lost_check(ctx, hr);

        return false;
    }

    // Rows of the upload buffer are D3D12_TEXTURE_DATA_PITCH_ALIGNMENT aligned
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
    uint64 row_size;
    uint64 upload_size;
    ctx->device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, NULL, &row_size, &upload_size);

    DirectXBuffer staging;
    if (!directx_ctx_buffer_create(ctx, &staging, upload_size)) {
        resource->Release();

        return false;
    }

    const byte* src = (const byte *) pixels;
    byte* dst = (byte *) staging.mapped + footprint.Offset;
    for (int32 y = 0; y < height; ++y) {
        memcpy(dst, src, (size_t) row_size);
        src += (size_t) width * 4;
        dst += footprint.Footprint.RowPitch;
    }

    ID3D12CommandAllocator* allocator = NULL;
    ID3D12GraphicsCommandList* cmd = NULL;
    if (FAILED(hr = ctx->device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator)))
        || FAILED(hr = ctx->device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, NULL, IID_PPV_ARGS(&cmd)))
    ) {
        LOG_1("[ERROR] DirectX texture upload: no command list (%d)", (int32) hr);
        directx_release(&allocator);
        directx_ctx_buffer_destroy(&staging);
        resource->Release();

        return false;
    }

    D3D12_TEXTURE_COPY_LOCATION copy_dst = {};
    copy_dst.pResource = resource;
    copy_dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    copy_dst.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION copy_src = {};
    copy_src.pResource = staging.resource;
    copy_src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    copy_src.PlacedFootprint = footprint;

    cmd->CopyTextureRegion(&copy_dst, 0, 0, 0, &copy_src, NULL);

    const D3D12_RESOURCE_BARRIER barrier = directx_transition(
        resource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
    );
    cmd->ResourceBarrier(1, &barrier);

    hr = cmd->Close();
    if (SUCCEEDED(hr)) {
        ID3D12CommandList* const lists[] = { cmd };
        ctx->queue->ExecuteCommandLists(ARRAY_COUNT(lists), lists);
        directx_ctx_wait_idle(ctx);
    }

    cmd->Release();
    allocator->Release();
    directx_ctx_buffer_destroy(&staging);

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX texture upload: %d", (int32) hr);
        resource->Release();

        return false;
    }

    texture->resource = resource;
    texture->format = format;
    texture->width = width;
    texture->height = height;

    return true;
}

static inline
void directx_ctx_texture_destroy(DirectXTexture* const texture) NO_EXCEPT
{
    directx_release(&texture->resource);
    *texture = {};
}

// Resource state of the data textures between their updates (sampled by vertex + pixel shaders)
#define DIRECTX_CTX_DATA_TEXTURE_STATE \
    (D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE)

/**
 * Creates a sampled 2D texture whose content is updated by the frames with directx_ctx_texture_update()
 *
 * Committed resources are zero initialized, the texture is in DIRECTX_CTX_DATA_TEXTURE_STATE.
 *
 * @param DirectXContext*   ctx     Context
 * @param DirectXTexture*   texture Output
 * @param int32             width   Width
 * @param int32             height  Height
 * @param DXGI_FORMAT       format  Format
 * @param D3D12_RESOURCE_FLAGS     flags   e.g. D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET if directx_ctx_target_pass_begin() renders into it
 *
 * @return bool
 */
static inline
bool directx_ctx_data_texture_create(
    DirectXContext* const __restrict ctx,
    DirectXTexture* const __restrict texture,
    int32 width, int32 height, DXGI_FORMAT format,
    D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE
) NO_EXCEPT
{
    *texture = {};

    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = (uint64) width;
    desc.Height = (uint32) height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.Flags = flags;

    const HRESULT hr = ctx->device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &desc, DIRECTX_CTX_DATA_TEXTURE_STATE, NULL, IID_PPV_ARGS(&texture->resource)
    );

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX data texture %dx%d (format %d): %d", width, height, (int32) format, (int32) hr);
        directx_ctx_device_lost_check(ctx, hr);
        texture->resource = NULL;

        return false;
    }

    texture->format = format;
    texture->width = width;
    texture->height = height;

    return true;
}

/**
 * Max. upload buffer memory of a directx_ctx_texture_update() (aligned rows + placement alignment)
 *
 * @param int32 width       Width of the region
 * @param int32 height      Height of the region
 * @param int32 pixel_size  Bytes per pixel
 *
 * @return uint64
 */
FORCE_INLINE
uint64 directx_ctx_texture_update_size(int32 width, int32 height, int32 pixel_size) NO_EXCEPT
{
    return ALIGN_UP((uint64) width * pixel_size, (uint64) D3D12_TEXTURE_DATA_PITCH_ALIGNMENT) * (uint64) height
        + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
}

#define DIRECTX_CTX_TRANSFER_TEXTURES_MAX 16

/**
 * Transitions textures of directx_ctx_data_texture_create() between their shader state and COPY_DEST
 * (one ResourceBarrier() call for all)
 *
 * @param ID3D12GraphicsCommandList*    cmd         Command list of the frame
 * @param const DirectXTexture* const*  textures    Textures
 * @param int32                         count       Number of textures (max. DIRECTX_CTX_TRANSFER_TEXTURES_MAX)
 * @param bool                          begin       true = writable for the copies, false = readable by the shaders again
 *
 * @return void
 */
static inline
void directx_ctx_textures_transfer(
    ID3D12GraphicsCommandList* const cmd, const DirectXTexture* const* const textures, int32 count, bool begin
) NO_EXCEPT
{
    ASSERT_TRUE(count <= DIRECTX_CTX_TRANSFER_TEXTURES_MAX);

    D3D12_RESOURCE_BARRIER barriers[DIRECTX_CTX_TRANSFER_TEXTURES_MAX];
    uint32 n = 0;
    for (int32 i = 0; i < count && n < DIRECTX_CTX_TRANSFER_TEXTURES_MAX; ++i) {
        if (!textures[i]->resource) {
            continue;
        }

        barriers[n++] = directx_transition(
            textures[i]->resource,
            begin ? DIRECTX_CTX_DATA_TEXTURE_STATE : D3D12_RESOURCE_STATE_COPY_DEST,
            begin ? D3D12_RESOURCE_STATE_COPY_DEST : DIRECTX_CTX_DATA_TEXTURE_STATE
        );
    }

    if (n) {
        cmd->ResourceBarrier(n, barriers);
    }
}

/**
 * Records the copy of a region into a texture of directx_ctx_data_texture_create() (in COPY_DEST,
 * directx_ctx_textures_transfer() transitions it before + after the copies)
 *
 * The pixels are copied into an upload buffer of the frame at staging_offset (aligned rows), the copy into the
 * texture happens on the gpu. The upload memory must stay unchanged until the frame finished.
 *
 * @param ID3D12GraphicsCommandList*    cmd             Command list of the frame
 * @param const DirectXTexture*         texture         Texture
 * @param const DirectXBuffer*          staging         Upload buffer of the frame
 * @param uint64                        staging_offset  Offset in the upload buffer
 * @param const void*                   pixels          First pixel of the region in the source
 * @param int32                         src_row_pixels  Pixels per row of the source
 * @param int32                         x               Region in the texture
 * @param int32                         y               Region in the texture
 * @param int32                         width           Width of the region
 * @param int32                         height          Height of the region
 * @param int32                         pixel_size      Bytes per pixel
 *
 * @return uint64 Bytes used in the upload buffer (incl. the alignment), 0 = nothing recorded
 */
static inline
uint64 directx_ctx_texture_write_region(
    ID3D12GraphicsCommandList* const __restrict cmd,
    const DirectXTexture* const __restrict texture,
    const DirectXBuffer* const __restrict staging, uint64 staging_offset,
    const void* const __restrict pixels, int32 src_row_pixels,
    int32 x, int32 y, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    const uint64 offset = ALIGN_UP(staging_offset, (uint64) D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    const uint64 row_size = (uint64) width * pixel_size;
    const uint64 row_pitch = ALIGN_UP(row_size, (uint64) D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);

    if (!texture->resource || !width || !height || offset + row_pitch * height > staging->size) {
        return 0;
    }

    const byte* src = (const byte *) pixels;
    byte* dst = (byte *) staging->mapped + offset;
    for (int32 row = 0; row < height; ++row) {
        memcpy(dst, src, (size_t) row_size);
        src += (size_t) src_row_pixels * pixel_size;
        dst += row_pitch;
    }

    D3D12_TEXTURE_COPY_LOCATION copy_dst = {};
    copy_dst.pResource = texture->resource;
    copy_dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    copy_dst.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION copy_src = {};
    copy_src.pResource = staging->resource;
    copy_src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    copy_src.PlacedFootprint.Offset = offset;
    copy_src.PlacedFootprint.Footprint.Format = texture->format;
    copy_src.PlacedFootprint.Footprint.Width = (uint32) width;
    copy_src.PlacedFootprint.Footprint.Height = (uint32) height;
    copy_src.PlacedFootprint.Footprint.Depth = 1;
    copy_src.PlacedFootprint.Footprint.RowPitch = (uint32) row_pitch;

    cmd->CopyTextureRegion(&copy_dst, (uint32) x, (uint32) y, 0, &copy_src, NULL);

    return offset - staging_offset + row_pitch * height;
}

/**
 * Records an update of a region of a texture of directx_ctx_data_texture_create() into the command list of a frame
 * (own transitions, several regions in one frame: directx_ctx_textures_transfer() + directx_ctx_texture_write_region())
 *
 * The state transitions order it after the shader reads of the previous frames (same queue) -> no stall on the cpu.
 *
 * @return uint64 Bytes used in the upload buffer (incl. the alignment), 0 = nothing recorded
 */
static inline
uint64 directx_ctx_texture_update_region(
    ID3D12GraphicsCommandList* const __restrict cmd,
    const DirectXTexture* const __restrict texture,
    const DirectXBuffer* const __restrict staging, uint64 staging_offset,
    const void* const __restrict pixels, int32 src_row_pixels,
    int32 x, int32 y, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    const uint64 offset = ALIGN_UP(staging_offset, (uint64) D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    const uint64 row_pitch = ALIGN_UP((uint64) width * pixel_size, (uint64) D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    if (!texture->resource || !width || !height || offset + row_pitch * height > staging->size) {
        return 0;
    }

    directx_ctx_textures_transfer(cmd, &texture, 1, true);
    const uint64 used = directx_ctx_texture_write_region(
        cmd, texture, staging, staging_offset, pixels, src_row_pixels, x, y, width, height, pixel_size
    );
    directx_ctx_textures_transfer(cmd, &texture, 1, false);

    return used;
}

/**
 * Records an update of a texture of directx_ctx_data_texture_create(), region (0, 0) - (width, height)
 *
 * For a region at another position use directx_ctx_texture_update_region()
 *
 * @param const void* pixels Tightly packed pixels of the region
 *
 * @return uint64 Bytes used in the upload buffer (incl. the alignment), 0 = nothing recorded
 */
FORCE_INLINE
uint64 directx_ctx_texture_update(
    ID3D12GraphicsCommandList* const __restrict cmd,
    const DirectXTexture* const __restrict texture,
    const DirectXBuffer* const __restrict staging, uint64 staging_offset,
    const void* const __restrict pixels, int32 width, int32 height, int32 pixel_size
) NO_EXCEPT
{
    return directx_ctx_texture_update_region(cmd, texture, staging, staging_offset, pixels, width, 0, 0, width, height, pixel_size);
}

/**
 * Writes the shader resource view of a texture into a descriptor heap
 *
 * @param const DirectXContext* ctx     Context
 * @param ID3D12DescriptorHeap* heap    CBV/SRV/UAV heap
 * @param uint32                index   Descriptor index
 * @param const DirectXTexture* texture Texture
 *
 * @return void
 */
static inline
void directx_ctx_texture_view_write(
    const DirectXContext* const __restrict ctx,
    ID3D12DescriptorHeap* const __restrict heap,
    uint32 index,
    const DirectXTexture* const __restrict texture
) NO_EXCEPT
{
    D3D12_SHADER_RESOURCE_VIEW_DESC desc = {};
    desc.Format = texture->format;
    desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    desc.Texture2D.MipLevels = 1;

    D3D12_CPU_DESCRIPTOR_HANDLE handle = heap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += (size_t) index * ctx->device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    ctx->device->CreateShaderResourceView(texture->resource, &desc, handle);
}

/**
 * Writes the render target view of a texture (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) into a descriptor heap
 *
 * @param const DirectXContext* ctx     Context
 * @param ID3D12DescriptorHeap* heap    RTV heap
 * @param uint32                index   Descriptor index
 * @param const DirectXTexture* texture Texture
 *
 * @return D3D12_CPU_DESCRIPTOR_HANDLE Handle of the view
 */
static inline
D3D12_CPU_DESCRIPTOR_HANDLE directx_ctx_target_view_write(
    const DirectXContext* const __restrict ctx,
    ID3D12DescriptorHeap* const __restrict heap,
    uint32 index,
    const DirectXTexture* const __restrict texture
) NO_EXCEPT
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = heap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += (size_t) index * ctx->rtv_size;

    ctx->device->CreateRenderTargetView(texture->resource, NULL, handle);

    return handle;
}

/**
 * Begins a pass into an offscreen render target (no depth buffer), the whole texture is the viewport
 *
 * The texture is a render target until directx_ctx_target_pass_end(), a texture (DIRECTX_CTX_DATA_TEXTURE_STATE) otherwise.
 * The render targets of the context have to be bound again afterwards with directx_ctx_render_pass_begin().
 *
 * @param ID3D12GraphicsCommandList*    cmd     Command list
 * @param const DirectXTexture*         texture Texture (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)
 * @param D3D12_CPU_DESCRIPTOR_HANDLE   rtv     Render target view of the texture, written by directx_ctx_target_view_write()
 *
 * @return void
 */
static inline
void directx_ctx_target_pass_begin(
    ID3D12GraphicsCommandList* const __restrict cmd,
    const DirectXTexture* const __restrict texture,
    D3D12_CPU_DESCRIPTOR_HANDLE rtv
) NO_EXCEPT
{
    const D3D12_RESOURCE_BARRIER barrier = directx_transition(
        texture->resource, DIRECTX_CTX_DATA_TEXTURE_STATE, D3D12_RESOURCE_STATE_RENDER_TARGET
    );
    cmd->ResourceBarrier(1, &barrier);

    cmd->OMSetRenderTargets(1, &rtv, FALSE, NULL);

    D3D12_VIEWPORT viewport = {};
    viewport.Width = (f32) texture->width;
    viewport.Height = (f32) texture->height;
    viewport.MaxDepth = 1.0f;
    cmd->RSSetViewports(1, &viewport);

    D3D12_RECT scissor = {};
    scissor.right = (LONG) texture->width;
    scissor.bottom = (LONG) texture->height;
    cmd->RSSetScissorRects(1, &scissor);
}

/**
 * Ends a pass into an offscreen render target: the texture can be read again
 *
 * @param ID3D12GraphicsCommandList*    cmd     Command list
 * @param const DirectXTexture*         texture Texture of directx_ctx_target_pass_begin()
 *
 * @return void
 */
static inline
void directx_ctx_target_pass_end(
    ID3D12GraphicsCommandList* const __restrict cmd,
    const DirectXTexture* const __restrict texture
) NO_EXCEPT
{
    const D3D12_RESOURCE_BARRIER barrier = directx_transition(
        texture->resource, D3D12_RESOURCE_STATE_RENDER_TARGET, DIRECTX_CTX_DATA_TEXTURE_STATE
    );
    cmd->ResourceBarrier(1, &barrier);
}

/**
 * Creates a root signature (version 1.0)
 *
 * @param const DirectXContext*         ctx     Context
 * @param const D3D12_ROOT_SIGNATURE_DESC* desc Root signature
 *
 * @return ID3D12RootSignature* NULL on failure
 */
static inline
ID3D12RootSignature* directx_ctx_root_signature_create(
    const DirectXContext* const __restrict ctx,
    const D3D12_ROOT_SIGNATURE_DESC* const __restrict desc
) NO_EXCEPT
{
    ID3DBlob* blob = NULL;
    ID3DBlob* error = NULL;

    HRESULT hr = D3D12SerializeRootSignature(desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error);
    if (FAILED(hr)) {
        LOG_1(
            "[ERROR] DirectX D3D12SerializeRootSignature: %d %s",
            (int32) hr, error ? (const char *) error->GetBufferPointer() : ""
        );

        directx_release(&error);
        directx_release(&blob);

        return NULL;
    }

    directx_release(&error);

    ID3D12RootSignature* signature = NULL;
    hr = ctx->device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&signature));
    blob->Release();

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX CreateRootSignature: %d", (int32) hr);

        return NULL;
    }

    return signature;
}

/**
 * Identifies the gpu + driver version (e.g. key of a pipeline cache file)
 *
 * @param const DirectXContext* ctx     Context
 * @param uint64                seed    Hash to continue
 *
 * @return uint64
 */
static inline
uint64 directx_ctx_driver_hash(const DirectXContext* const ctx, uint64 seed) NO_EXCEPT
{
    DXGI_ADAPTER_DESC1 desc = {};
    ctx->adapter->GetDesc1(&desc);

    // Version of the user mode driver
    LARGE_INTEGER version = {};
    ctx->adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &version);

    const uint32 driver[] = {
        desc.VendorId, desc.DeviceId, desc.SubSysId, desc.Revision,
        (uint32) version.LowPart, (uint32) version.HighPart
    };

    return hash_murmur3_64(driver, sizeof(driver), seed);
}

// Fixed function state of a graphics pipeline
struct DirectXPipelineDesc {
    // Compiled shaders (DXBC/DXIL)
    const void* vertex;
    size_t vertex_size;
    const void* pixel;
    size_t pixel_size;

    ID3D12RootSignature* root_signature;

    const D3D12_INPUT_ELEMENT_DESC* inputs;
    uint32 input_count;

    D3D12_PRIMITIVE_TOPOLOGY_TYPE topology;
    D3D12_CULL_MODE cull_mode;

    // Counter clockwise triangles are the front faces
    bool front_ccw;

    bool depth_test;
    bool depth_write;
    D3D12_COMPARISON_FUNC depth_compare;

    // Alpha blending (src alpha, 1 - src alpha)
    bool blend;

    // Offscreen render target (DXGI_FORMAT_UNKNOWN = the back buffer of the context + its depth buffer)
    // Offscreen targets have no depth buffer
    DXGI_FORMAT target_format;

    // Compiled pipeline of an earlier run from ID3D12PipelineState::GetCachedBlob(), optional
    const void* cached;
    size_t cached_size;
};

/**
 * Creates a graphics pipeline for the back buffer + depth buffer of the context or an offscreen render target
 * (DirectXPipelineDesc::target_format)
 *
 * Can be called by multiple threads at the same time.
 *
 * @param const DirectXContext*         ctx         Context
 * @param const DirectXPipelineDesc*    desc        Pipeline state
 * @param bool*                         cache_hit   true = created from DirectXPipelineDesc::cached (output, optional)
 *
 * @return ID3D12PipelineState* NULL on failure
 */
static inline
ID3D12PipelineState* directx_ctx_pipeline_create(
    const DirectXContext* const __restrict ctx,
    const DirectXPipelineDesc* const __restrict desc,
    bool* const __restrict cache_hit = NULL
) NO_EXCEPT
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC info = {};
    info.pRootSignature = desc->root_signature;
    info.VS.pShaderBytecode = desc->vertex;
    info.VS.BytecodeLength = desc->vertex_size;
    info.PS.pShaderBytecode = desc->pixel;
    info.PS.BytecodeLength = desc->pixel_size;
    info.InputLayout.pInputElementDescs = desc->inputs;
    info.InputLayout.NumElements = desc->input_count;
    info.PrimitiveTopologyType = desc->topology;

    info.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    info.RasterizerState.CullMode = desc->cull_mode;
    info.RasterizerState.FrontCounterClockwise = desc->front_ccw ? TRUE : FALSE;
    info.RasterizerState.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
    info.RasterizerState.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
    info.RasterizerState.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
    info.RasterizerState.DepthClipEnable = TRUE;

    D3D12_RENDER_TARGET_BLEND_DESC* const blend = &info.BlendState.RenderTarget[0];
    blend->RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    blend->SrcBlend = D3D12_BLEND_ONE;
    blend->DestBlend = D3D12_BLEND_ZERO;
    blend->BlendOp = D3D12_BLEND_OP_ADD;
    blend->SrcBlendAlpha = D3D12_BLEND_ONE;
    blend->DestBlendAlpha = D3D12_BLEND_ZERO;
    blend->BlendOpAlpha = D3D12_BLEND_OP_ADD;
    blend->LogicOp = D3D12_LOGIC_OP_NOOP;

    if (desc->blend) {
        blend->BlendEnable = TRUE;
        blend->SrcBlend = D3D12_BLEND_SRC_ALPHA;
        blend->DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        blend->SrcBlendAlpha = D3D12_BLEND_ONE;
        blend->DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    }

    info.DepthStencilState.DepthEnable = desc->depth_test ? TRUE : FALSE;
    info.DepthStencilState.DepthWriteMask = desc->depth_write ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    info.DepthStencilState.DepthFunc = desc->depth_compare;
    info.DSVFormat = desc->target_format == DXGI_FORMAT_UNKNOWN ? ctx->depth_format : DXGI_FORMAT_UNKNOWN;

    info.SampleMask = UINT32_MAX;
    info.NumRenderTargets = 1;
    info.RTVFormats[0] = desc->target_format == DXGI_FORMAT_UNKNOWN ? ctx->rtv_format : desc->target_format;
    info.SampleDesc.Count = 1;

    ID3D12PipelineState* pipeline = NULL;
    HRESULT hr = E_FAIL;

    if (desc->cached_size) {
        info.CachedPSO.pCachedBlob = desc->cached;
        info.CachedPSO.CachedBlobSizeInBytes = desc->cached_size;
        hr = ctx->device->CreateGraphicsPipelineState(&info, IID_PPV_ARGS(&pipeline));

        // The driver doesn't accept the blob (e.g. other driver version) -> normal compilation
        if (FAILED(hr)) {
            LOG_1("[WARNING] DirectX: cached pipeline not usable: %d", (int32) hr);
            info.CachedPSO = {};
        }
    }

    if (cache_hit) {
        *cache_hit = SUCCEEDED(hr);
    }

    if (FAILED(hr)) {
        hr = ctx->device->CreateGraphicsPipelineState(&info, IID_PPV_ARGS(&pipeline));
    }

    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX CreateGraphicsPipelineState: %d", (int32) hr);

        return NULL;
    }

    return pipeline;
}

/**
 * Destroys the context (swapchain, frames, command list, queue, device, factory)
 *
 * Works with partially created contexts. The resources of the caller (buffers, textures, pipelines,
 * root signatures, descriptor heaps) must be released before.
 *
 * @param DirectXContext* ctx Context
 *
 * @return void
 */
static inline
void directx_ctx_destroy(DirectXContext* const ctx) NO_EXCEPT
{
    directx_ctx_wait_idle(ctx);
    directx_ctx_swapchain_destroy(ctx);
    directx_ctx_surface_window_destroy(ctx);

    for (uint32 i = 0; i < ctx->frame_count; ++i) {
        directx_release(&ctx->frames[i].allocator);
        ctx->frames[i].fence_value = 0;
    }

    directx_release(&ctx->cmd);
    directx_release(&ctx->rtv_heap);
    directx_release(&ctx->dsv_heap);
    directx_release(&ctx->fence);

    if (ctx->fence_event) {
        CloseHandle(ctx->fence_event);
        ctx->fence_event = NULL;
    }

    directx_release(&ctx->queue);
    directx_release(&ctx->device);
    directx_release(&ctx->adapter);
    directx_release(&ctx->factory);
}

#endif
