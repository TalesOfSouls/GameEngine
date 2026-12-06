/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_GPU_INFO_C
#define COMS_GPUAPI_OPENGL_GPU_INFO_C

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"
#include "OpenglUtils.h"
#include "../GPUInfo.h"

/**
 * Copies a GPU/driver string into a fixed-size buffer and always null terminates
 *
 * @param char*         dest        Destination buffer
 * @param int32         capacity    Characters dest can hold (incl. the null terminator)
 * @param const char*   src         Source string (may be NULL)
 *
 * @return void
 */
static inline
void gpu_info_string_set(char* const __restrict dest, int32 capacity, const char* const __restrict src) NO_EXCEPT
{
    if (!dest || capacity <= 0) {
        return;
    }

    int32 length = 0;

    if (src) {
        while (src[length] && length < capacity - 1) {
            ++length;
        }
    }

    if (length > 0) {
        memcpy(dest, src, length);
    }

    dest[length] = '\0';
}

uint64 gpu_info_features() {
    uint64 features = 0;

    if (gl_has_extension("GL_ARB_bindless_texture")) {
        features |= GPU_FEATURE_BINDLESS_TEXTURE;
    }

    ASSERT_GPU_API();

    if (gl_has_extension("GL_ARB_sparse_texture")) {
        features |= GPU_FEATURE_SPARSE_TEXTURE;
    }

    if (gl_has_extension("GL_ARB_buffer_storage")) {
        features |= GPU_FEATURE_PERSISTENT_BUFFERS;
    }

    if (gl_has_extension("GL_ARB_shader_storage_buffer_object")) {
        features |= GPU_FEATURE_SHADER_STORAGE_BUFFER_OBJECTS;
    }

    if (gl_has_extension("GL_EXT_texture_compression_s3tc")
        || gl_has_extension("GL_EXT_texture_compression_dxt1")
    ) {
        features |= GPU_FEATURE_COMPRESSION_BC;
    }

    if (gl_has_extension("GL_KHR_texture_compression_astc_ldr")) {
        features |= GPU_FEATURE_COMPRESSION_ASTC;
    }

    if (gl_has_extension("GL_OES_compressed_ETC1_RGB8_texture")) {
        features |= GPU_FEATURE_COMPRESSION_ETC;
    }

    if (gl_has_extension("GL_EXT_texture_filter_anisotropic")) {
        features |= GPU_FEATURE_ANISOTROPIC_FILTERING;
    }

    if (gl_has_extension("GL_ARB_texture_gather")) {
        features |= GPU_FEATURE_TEXTURE_GATHER;
    }

    if (gl_has_extension("GL_EXT_texture_array")
        || gl_has_extension("GL_ARB_texture_cube_map_array")
    ) {
        features |= GPU_FEATURE_TEXTURE_ARRAYS;
    }

    if (gl_has_extension("GL_ARB_draw_indirect")) {
        features |= GPU_FEATURE_INDIRECT_DRAW;
    }

    if (gl_has_extension("GL_ARB_occlusion_query")
        || gl_has_extension("GL_ARB_occlusion_query2")
    ) {
        features |= GPU_FEATURE_OCCLUSION_RENDERING;
    }

    if (gl_has_extension("GL_EXT_transform_feedback")) {
        features |= GPU_FEATURE_TRANSFORM_FEEDBACK;
    }

    if (gl_has_extension("GL_ARB_gpu_shader_fp64")) {
        features |= GPU_FEATURE_FP64;
    }

    if (gl_has_extension("GL_AMD_gpu_shader_half_float")
        || gl_has_extension("GL_NV_gpu_shader5")
    ) {
        features |= GPU_FEATURE_FP16;
    }

    if (gl_has_extension("GL_ARB_shader_bit_encoding")) {
        features |= GPU_FEATURE_SHADER_BITFIELD;
    }

    if (gl_has_extension("GL_ARB_gpu_shader_int64")) {
        features |= GPU_FEATURE_SHADER_INT64;
    }

    if (gl_has_extension("GL_EXT_shader_integer_mix")) {
        features |= GPU_FEATURE_SHADER_INT16;
    }

    return features;
}

void gpuapi_info_get(GpuInfo* info) {
    const char* vendor  = (const char*) glGetString(GL_VENDOR);
    const char* renderer = (const char*) glGetString(GL_RENDERER);
    const char* version = (const char*) glGetString(GL_VERSION);
    const char* shader_version = (const char*) glGetString(GL_SHADING_LANGUAGE_VERSION);

    gpu_info_string_set(info->vendor, (int32) sizeof(info->vendor), vendor);
    gpu_info_string_set(info->name, (int32) sizeof(info->name), renderer);
    gpu_info_string_set(info->api_version, (int32) sizeof(info->api_version), version);
    gpu_info_string_set(info->shader_version, (int32) sizeof(info->shader_version), shader_version);

    GLint vramKB = 0;
    if (gl_has_extension("GL_NVX_gpu_memory_info")) {
        glGetIntegerv(0x9048 /*GL_GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX*/, &vramKB);
    } else if (gl_has_extension("GL_ATI_meminfo")) {
        glGetIntegerv(0x9167 /*GL_TEXTURE_FREE_MEMORY_ATI*/, &vramKB);
    }

    // @question What do we do if vramKB is still 0?
    info->vram = (uint32_t) (vramKB / 1024);

    GLint align = 0;
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &align);
    info->alignment = (uint32_t) align;

    info->features = gpu_info_features();

    ASSERT_GPU_API();
}

void gpu_info_render(char* __restrict buf, const GpuInfo* const __restrict info) NO_EXCEPT
{
    sprintf_fast(
        buf,
        4096,
        "Name: %s\n"
        "Vendor: %s\n"
        "API Version: %s\n"
        "Shader Version: %s\n"
        "Alignment: %d\n"
        "VRAM: %d\n"
        "Features: %d\n",
        info->name,
        info->vendor,
        info->api_version,
        info->shader_version,
        info->alignment,
        info->vram,
        info->features
    );
}

#endif