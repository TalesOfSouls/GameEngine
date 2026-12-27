/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_DIRECTX_SHADER_UTILS_H
#define COMS_GPUAPI_DIRECTX_SHADER_UTILS_H

#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

#include "../../stdlib/Stdlib.h"
#include "Pipeline.h"
#include "../../asset/AssetArchive.cpp"
#include "../../log/Log.h"
#include "../../log/Stats.h"
#include "../../log/PerformanceProfiler.h"
#include "../../object/Vertex.h"
#include "../../utils/StringUtils.h"
#include "../../log/Log.h"
#include "../ShaderType.h"
#include "../GpuAttributeType.h"
#include "../ShaderOptimize.h"

#pragma comment(lib, "d3dcompiler.lib")

CONSTEXPR const char* d3_shader_type_index(ShaderType type)
{
    switch (type) {
        case SHADER_TYPE_VERTEX:
            return "vs_5_0";
        case SHADER_TYPE_FRAGMENT:
            return "ps_5_0";
        default:
            UNREACHABLE();
    }
}

ID3DBlob* gpuapi_shader_make(const char* __restrict type, const char* __restrict source, int32 source_size)
{
    LOG_1("Create shader");
    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        uint32 compileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
    #else
        uint32 compileFlags = 0;
    #endif

    ID3DBlob* blob;
    ID3DBlob* errMsgs;
    HRESULT hr;

    if (FAILED(hr = D3DCompile2(source, source_size, NULL, NULL, NULL, "main", type, compileFlags, 0, 0, NULL, 0, &blob, &errMsgs))) {
        LOG_1("DirectX12 D3DCompile2: %d, %s", hr, errMsgs->GetBufferPointer());
        ASSERT_THROW();
    }

    if (errMsgs) {
        errMsgs->Release();
    }

    LOG_1("Created shader");

    return blob;
}


ID3D12PipelineState* gpuapi_pipeline_make(
    ID3D12Device* device,
    ID3D12PipelineState** pipeline,
    ID3D12RootSignature* pipeline_layout,
    D3D12_INPUT_ELEMENT_DESC* descriptor_set_layouts, uint32 layout_count,
    ID3DBlob* vertex_shader,
    ID3DBlob* fragment_shader,
    ID3DBlob*
) {
    PROFILE_DEBUG(PROFILE_PIPELINE_MAKE, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    LOG_1("Create pipeline");

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipeline_state_info = {};
    pipeline_state_info.InputLayout = { descriptor_set_layouts, layout_count };
    pipeline_state_info.pRootSignature = pipeline_layout;
    pipeline_state_info.VS = {
        vertex_shader->GetBufferPointer(), // .pShaderBytecode =
        vertex_shader->GetBufferSize() // .BytecodeLength =
    };
    pipeline_state_info.PS = {
        fragment_shader->GetBufferPointer(), // .pShaderBytecode =
        fragment_shader->GetBufferSize() // .BytecodeLength =
    };
    pipeline_state_info.RasterizerState = {
        D3D12_FILL_MODE_SOLID, // .FillMode =
        D3D12_CULL_MODE_BACK, // .CullMode =
        false, // .FrontCounterClockwise =
        D3D12_DEFAULT_DEPTH_BIAS, // .DepthBias =
        D3D12_DEFAULT_DEPTH_BIAS_CLAMP, // .DepthBiasClamp =
        D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS, // .SlopeScaledDepthBias =
        true, // .DepthClipEnable =
        false, // .MultisampleEnable =
        false, // .AntialiasedLineEnable =
        0, // .ForcedSampleCount =
        D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF // .ConservativeRaster =
    };

    const D3D12_RENDER_TARGET_BLEND_DESC defaultRenderTargetBlendDesc = {
        false,false,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP,
        D3D12_COLOR_WRITE_ENABLE_ALL,
    };
    pipeline_state_info.BlendState = {
        false, // .AlphaToCoverageEnable =
        false, // .IndependentBlendEnable =
        { // .RenderTarget =
            defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc,
            defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc, defaultRenderTargetBlendDesc
        }
    };
    pipeline_state_info.DepthStencilState.DepthEnable = false;
    pipeline_state_info.DepthStencilState.StencilEnable = false;
    pipeline_state_info.SampleMask = UINT_MAX;
    pipeline_state_info.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pipeline_state_info.NumRenderTargets = 1;
    pipeline_state_info.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pipeline_state_info.SampleDesc.Count = 1;

    HRESULT hr;
    if (FAILED(hr = device->CreateGraphicsPipelineState(&pipeline_state_info, IID_PPV_ARGS(pipeline)))) {
        LOG_1("DirectX12 CreateGraphicsPipelineState: %d", hr);
        ASSERT_THROW();
    }

    // @question When do I ->Release() vertex_shader and fragment_shader?
    LOG_1("Created pipeline");

    return *pipeline;
}

FORCE_INLINE
void gpuapi_pipeline_use(ID3D12GraphicsCommandList* __restrict command_buffer, ID3D12PipelineState* __restrict pipelineState)
{
    command_buffer->SetPipelineState(pipelineState);
}

// In DirectX Attribute info and descriptor set layout are combined into one
CONSTEXPR
void gpuapi_attribute_info_create(GpuAttributeType type, D3D12_INPUT_ELEMENT_DESC* attr)
{
    switch (type) {
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3D, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3D, normal), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[2] = {
                NULL, // .SemanticName =
                2, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3D, tex_coord), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[3] = {
                NULL, // .SemanticName =
                3, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32A32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3D, color), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_NORMAL: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DNormal, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DNormal, normal), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_COLOR: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DColor, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32A32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DColor, color), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_TEXTURE_COLOR: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DTextureColor, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DTextureColor, tex_coord), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[2] = {
                NULL, // .SemanticName =
                2, // .SemanticIndex =
                DXGI_FORMAT_R8G8B8A8_UNORM, // .Format = 0xRRGGBBAA -> float4(a, b, g, r) on little endian, the shader swizzles
                0, // .InputSlot
                offsetof(Vertex3DTextureColor, color), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_SAMPLER_TEXTURE_COLOR: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32B32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DSamplerTextureColor, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32_SINT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DSamplerTextureColor, sampler), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[2] = {
                NULL, // .SemanticName =
                2, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex3DSamplerTextureColor, tex_coord), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[3] = {
                NULL, // .SemanticName =
                3, // .SemanticIndex =
                DXGI_FORMAT_R8G8B8A8_UNORM, // .Format = 0xRRGGBBAA -> float4(a, b, g, r) on little endian, the shader swizzles
                0, // .InputSlot
                offsetof(Vertex3DSamplerTextureColor, color), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_2D_TEXTURE: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex2DTexture, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex2DTexture, tex_coord), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        case GPU_ATTRIBUTE_TYPE_VERTEX_2D_SAMPLER_TEXTURE_COLOR: {
            attr[0] = {
                NULL, // .SemanticName =
                0, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex2DSamplerTextureColor, position), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[1] = {
                NULL, // .SemanticName =
                1, // .SemanticIndex =
                DXGI_FORMAT_R32_SINT, // .Format =
                0, // .InputSlot
                offsetof(Vertex2DSamplerTextureColor, sampler), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[2] = {
                NULL, // .SemanticName =
                2, // .SemanticIndex =
                DXGI_FORMAT_R32G32_FLOAT, // .Format =
                0, // .InputSlot
                offsetof(Vertex2DSamplerTextureColor, tex_coord), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };

            attr[3] = {
                NULL, // .SemanticName =
                3, // .SemanticIndex =
                DXGI_FORMAT_R8G8B8A8_UNORM, // .Format = 0xRRGGBBAA -> float4(a, b, g, r) on little endian, the shader swizzles
                0, // .InputSlot
                offsetof(Vertex2DSamplerTextureColor, color), // .AlignedByteOffset =
                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, // .InputSlotClass =
                0, // .InstanceDataStepRate =
            };
        } return;
        default:
            UNREACHABLE();
    };
}

CONSTEXPR FORCE_INLINE
int32 directx_program_optimize(const char* __restrict input, char* __restrict output) NO_EXCEPT
{
    return shader_program_optimize(input, output);
}

template <typename T>
void* cmd_pipeline_load_sync(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* const __restrict shader_ids,
    ID3D12Device* const __restrict device,
    ID3D12PipelineState** const __restrict pipeline_state,
    ID3D12RootSignature* const __restrict pipeline_layout,
    D3D12_INPUT_ELEMENT_DESC* const __restrict descriptor_set_layouts,
    int32 layout_count
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_SHADER_LOAD_SYNC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    char asset_id[9];

    ID3DBlob* shader_assets_id[SHADER_TYPE_SIZE];
    for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
        shader_assets_id[i] = NULL;
    }

    int shader_count = 0;
    Asset* shader_assets[SHADER_TYPE_SIZE];

    for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
        if (!shader_ids[i]) {
            continue;
        } else if (shader_ids[i] < 0) {
            break;
        }

        // Load sub asset
        int_to_hex(shader_ids[i], asset_id);
        shader_assets[i] = asset_archive_asset_load(
            &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(shader_ids[i])],
            shader_ids[i],
            NULL,
            mem
        );

        // Make sub shader
        shader_assets_id[i] = gpuapi_shader_make(
            d3_shader_type_index((ShaderType) (i + 1)),
            (char *) shader_assets[i]->self,
            shader_assets[i]->data_size
        );

        shader_assets[i]->state |= ASSET_MEMORY_STATE_RAM_GC;
        shader_assets[i]->state |= ASSET_MEMORY_STATE_VRAM_GC;

        ++shader_count;
    }

    // Make shader/program
    pipeline->id = gpuapi_pipeline_make(
        device, pipeline_state, pipeline_layout,
        descriptor_set_layouts, layout_count,
        shader_assets_id[0], shader_assets_id[1], shader_assets_id[2]
    );

    // We don't need the shader any longer in memory
    for (int i = 0; i < shader_count; ++i) {
        chunk_free_elements(mem, (byte *) shader_assets[i], shader_assets[i]->chunk_count);
    }

    // @question do I release shader_assets[..]?

    return NULL;
}

#endif
