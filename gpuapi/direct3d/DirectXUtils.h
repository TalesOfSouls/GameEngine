/**
 * General purpose helpers around single DirectX 12 objects and commands
 *
 * They only need the objects they work with, everything that needs the state of the render backend
 * (device, swapchain, frames in flight, uploads) is part of DirectXContext.h.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_DIRECTX_UTILS_H
#define COMS_GPUAPI_DIRECTX_UTILS_H

#include <windows.h>
#include <d3d12.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"

/**
 * Describes the transition of a resource between two states
 *
 * Only fills the struct, multiple transitions should be recorded with one ResourceBarrier() call.
 *
 * @param ID3D12Resource*       resource    Resource (all subresources)
 * @param D3D12_RESOURCE_STATES before      Current state
 * @param D3D12_RESOURCE_STATES after       New state
 *
 * @return D3D12_RESOURCE_BARRIER
 */
FORCE_INLINE
D3D12_RESOURCE_BARRIER directx_transition(
    ID3D12Resource* const resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after
) NO_EXCEPT
{
    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;

    return barrier;
}

/**
 * Creates a descriptor heap
 *
 * @param ID3D12Device*                 device  Device
 * @param D3D12_DESCRIPTOR_HEAP_TYPE    type    Descriptor type
 * @param uint32                        count   Number of descriptors
 * @param D3D12_DESCRIPTOR_HEAP_FLAGS   flags   Flags (e.g. visible for the shaders)
 *
 * @return ID3D12DescriptorHeap* NULL on failure
 */
static inline
ID3D12DescriptorHeap* directx_descriptor_heap_create(
    ID3D12Device* const device, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32 count,
    D3D12_DESCRIPTOR_HEAP_FLAGS flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE
) NO_EXCEPT
{
    D3D12_DESCRIPTOR_HEAP_DESC desc = {};
    desc.Type = type;
    desc.NumDescriptors = count;
    desc.Flags = flags;

    ID3D12DescriptorHeap* heap = NULL;
    const HRESULT hr = device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&heap));
    if (FAILED(hr)) {
        LOG_1("[ERROR] DirectX CreateDescriptorHeap (type %d): %d", (int32) type, (int32) hr);

        return NULL;
    }

    return heap;
}

/**
 * Binds a vertex buffer to the input slot 0
 *
 * @param ID3D12GraphicsCommandList*    cmd     Command list
 * @param ID3D12Resource*               buffer  Buffer
 * @param uint64                        size    Used size in bytes
 * @param uint32                        stride  Size of a vertex/instance in bytes
 *
 * @return void
 */
FORCE_INLINE
void directx_vertex_buffer_bind(
    ID3D12GraphicsCommandList* const __restrict cmd, ID3D12Resource* const __restrict buffer, uint64 size, uint32 stride
) NO_EXCEPT
{
    D3D12_VERTEX_BUFFER_VIEW view;
    view.BufferLocation = buffer->GetGPUVirtualAddress();
    view.SizeInBytes = (uint32) size;
    view.StrideInBytes = stride;
    cmd->IASetVertexBuffers(0, 1, &view);
}

/**
 * Binds a buffer with 32 bit indices
 *
 * @param ID3D12GraphicsCommandList*    cmd     Command list
 * @param ID3D12Resource*               buffer  Buffer
 * @param uint64                        size    Used size in bytes
 *
 * @return void
 */
FORCE_INLINE
void directx_index_buffer_bind(
    ID3D12GraphicsCommandList* const __restrict cmd, ID3D12Resource* const __restrict buffer, uint64 size
) NO_EXCEPT
{
    D3D12_INDEX_BUFFER_VIEW view;
    view.BufferLocation = buffer->GetGPUVirtualAddress();
    view.SizeInBytes = (uint32) size;
    view.Format = DXGI_FORMAT_R32_UINT;
    cmd->IASetIndexBuffer(&view);
}

#endif
