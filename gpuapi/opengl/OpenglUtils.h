/**
 * General helpers for the GPU API
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_UTILS_H
#define COMS_GPUAPI_OPENGL_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../../object/Texture.h"
#include "../../image/Image.cpp"
#include "../../utils/StringUtils.h"
#include "../../log/Log.h"
#include "../../log/Stats.h"
#include "../../log/PerformanceProfiler.h"
#include "../../system/FileUtils.cpp"
#include "../RenderUtils.h"
#include "Opengl.h"
#include "PersistentGpuBuffer.h"
#include "OpenglAtlasCache.h"

/**
 * OpenGL has a concept called DSA where you can interact with buffers and rendering objects in general
 * without binding them. This among other things reduces the amount of API interactions and
 * keeps the global state cleaner.
 *
 * You can still use the "legacy" way by requiring a bind of the respective object. The functions that use that
 * are called `*_legacy()`
 */

void opengl_debug_callback(GLenum, GLenum type, GLuint, GLenum severity, GLsizei length, const GLchar* __restrict message, const void* __restrict)
{
    // Tracks the debug groups (MARKER_GPU_API) to report where an error happened
    // The driver reports every push/pop as message (function static, only used by the callback)
    static thread_local char markers[16][48];
    static thread_local int32 marker_depth = 0;

    if (type == GL_DEBUG_TYPE_PUSH_GROUP) {
        if (marker_depth < (int32) ARRAY_COUNT(markers)) {
            const int32 len = oms_min((int32) (length < 0 ? str_length(message) : length), (int32) sizeof(markers[0]) - 1);
            memcpy(markers[marker_depth], message, len);
            markers[marker_depth][len] = '\0';
        }

        ++marker_depth;

        return;
    } else if (type == GL_DEBUG_TYPE_POP_GROUP) {
        marker_depth = oms_max(marker_depth - 1, 0);

        return;
    }

    // WARNING: The severity enums are NOT ordered by importance
    // GL_DEBUG_SEVERITY_HIGH = 0x9146, MEDIUM = 0x9147, LOW = 0x9148, NOTIFICATION = 0x826B
    // A check like severity < GL_DEBUG_SEVERITY_LOW ignores HIGH + MEDIUM and only reports LOW.
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }

    LOG_1(simple_string_init((char *) message, (int32) str_length(message)));

    if (marker_depth > 0) {
        const char* const marker = markers[oms_min(marker_depth, (int32) ARRAY_COUNT(markers)) - 1];
        LOG_1("[ERROR] GPU debug group: %s", marker);
    }

    // Only real API errors are fatal, performance/portability hints are just logged
    if (type == GL_DEBUG_TYPE_ERROR && severity == GL_DEBUG_SEVERITY_HIGH) {
        LOG_FLUSH();
        ASSERT_THROW();
    }
}

#if (defined(DEBUG) && DEBUG) || (defined(DEBUG_STRICT) && DEBUG_STRICT)
    void gpuapi_error()
    {
        GLenum err;
        while ((err = glGetError()) != GL_NO_ERROR) {
            switch (err) {
                case GL_INVALID_ENUM: {
                    LOG_1("[ERROR] Opengl invalid enumeration parameter");
                    break;
                }
                case GL_INVALID_VALUE: { // 1281
                    LOG_1("[ERROR] Opengl invalid parameter");
                    break;
                }
                case GL_INVALID_OPERATION: {
                    LOG_1("[ERROR] Opengl invalid state and parameter combination");
                    break;
                }
                case GL_STACK_OVERFLOW: {
                    LOG_1("[ERROR] Opengl stack overflow");
                    break;
                }
                case GL_STACK_UNDERFLOW: {
                    LOG_1("[ERROR] Opengl stack underflow");
                    break;
                }
                case GL_OUT_OF_MEMORY: {
                    LOG_1("[ERROR] Opengl couldn't allocate memory");
                    break;
                }
                case GL_INVALID_FRAMEBUFFER_OPERATION: {
                    LOG_1("[ERROR] Opengl reading/writing from/to incomplete framebuffer");
                    break;
                }
                default:
                    LOG_1("[ERROR] Opengl %d", (int32) err);
            }

            ASSERT_TRUE(err == GL_NO_ERROR);
        }
    }

    #define ASSERT_GPU_API() gpuapi_error()
    #define ENABLE_DEBUG_GPU_API() { \
        glEnable(GL_DEBUG_OUTPUT); \
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); \
        glDebugMessageCallback(opengl_debug_callback, NULL); \
    }
    #define LABEL_GPU_API(ref, type, name) glObjectLabel((type), (ref), -1, (name))
    #define LABEL_PTR_GPU_API(ref, name) glObjectPtrLabel((ref), -1, (name))
    #define MARKER_GPU_API(name) glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, (name))
    #define MARKER_GPU_API_END() glPopDebugGroup()
#else
    #define ASSERT_GPU_API(...) ((void) 0)
    #define ENABLE_DEBUG_GPU_API(...) ((void) 0)
    #define LABEL_GPU_API(...) ((void) 0)
    #define LABEL_PTR_GPU_API(...) ((void) 0)
    #define MARKER_GPU_API(...) ((void) 0)
    #define MARKER_GPU_API_END() ((void) 0)
#endif

/**
 * Parses the major and minor version from the leading GL_VERSION string
 *
 * The version string starts with "<major>.<minor>" on every desktop driver.
 *
 * @param const char*   version GL_VERSION string (may be NULL)
 * @param int32*        major   Parsed major version
 * @param int32*        minor   Parsed minor version
 *
 * @return void
 */
static inline
void opengl_version_parse(
    int32* const __restrict major,
    int32* const __restrict minor
) NO_EXCEPT
{
    const char* version = (const char *) glGetString(GL_VERSION);

    *major = 0;
    *minor = 0;

    if (!version) {
        return;
    }

    const char* pos = version;

    // Skip a non-numeric prefix (some drivers prepend e.g. "OpenGL ")
    while (*pos && (*pos < '0' || *pos > '9')) {
        ++pos;
    }

    while (*pos >= '0' && *pos <= '9') {
        *major = *major * 10 + (*pos - '0');
        ++pos;
    }

    if (*pos != '.') {
        return;
    }

    ++pos;

    while (*pos >= '0' && *pos <= '9') {
        *minor = *minor * 10 + (*pos - '0');
        ++pos;
    }
}

CONSTEXPR FORCE_INLINE
GpuFence gpuapi_fence_create() NO_EXCEPT
{
    return (GpuFence) 0;
}

FORCE_INLINE
void gpuapi_fence_lock(GpuFence* const fence) NO_EXCEPT
{
    if (!fence) {
        return;
    }

    ASSERT_TRUE(false);
    glDeleteSync(*fence);
    *fence = 0;
}

FORCE_INLINE
void gpuapi_fence_unlock(GpuFence* const fence) NO_EXCEPT
{
    // Fence already exists
    if (!fence || *fence) {
        return;
    }

    *fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}

// Checks if a fence is unlocked
inline
bool gpuapi_fence_is_unlocked(GpuFence* const fence) NO_EXCEPT
{
    if (!(*fence)) {
        return true;
    }

    // timeout 0 == poll
    const GLenum res = glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    if (res == GL_ALREADY_SIGNALED || res == GL_CONDITION_SATISFIED) {
        // The GPU is done with this slot, so we can delete the sync and mark it as free
        glDeleteSync(*fence);
        *fence = 0;

        return true;
    }

    ASSERT_TRUE(false);

    return false;
}

FORCE_INLINE
void gpuapi_fence_lock_wait(GpuFence* fence, int32 timeout = 1000000) NO_EXCEPT
{
    if (!(*fence)) {
        return;
    }

    // Never block the render thread forever if the driver never signals the
    // fence (e.g. after a GPU reset or on a slow integrated GPU).
    // 1000 * 1ms timeout = roughly one second.
    bool signaled = false;

    for (int32 attempt = 0; attempt < 1000; ++attempt) {
        const GLenum res = glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, timeout);

        if (res == GL_ALREADY_SIGNALED || res == GL_CONDITION_SATISFIED) {
            signaled = true;
            break;
        }

        if (res == GL_WAIT_FAILED) {
            break;
        }
    }

    if (!signaled) {
        LOG_1("[WARNING] GPU fence wait timed out");
    }

    glDeleteSync(*fence);
    *fence = 0;
}

FORCE_INLINE
void gpuapi_fence_delete(GpuFence* const fence) NO_EXCEPT
{
    glDeleteSync(*fence);
    *fence = 0;
}

FORCE_INLINE
void change_viewport(f32 width, f32 height, int32 offset_x = 0, int32 offset_y = 0) NO_EXCEPT
{
    glViewport(offset_x, offset_y, (int32) width, (int32) height);
}

FORCE_INLINE
void vsync_set(int32 on) NO_EXCEPT
{
    #if _WIN32
        // WGL_EXT_swap_control is optional
        if (wglSwapIntervalEXT) {
            wglSwapIntervalEXT((int32) on);
        }
    #else
        opengl_swap_interval_set((int32) on);
    #endif
}

FORCE_INLINE
void wireframe_mode(bool on) NO_EXCEPT
{
    glPolygonMode(GL_FRONT_AND_BACK, on ? GL_LINE : GL_FILL);
}

// @todo rename to gpuapi_*
CONSTEXPR inline
uint32 gpuapi_texture_data_type(uint32 texture_data_type) NO_EXCEPT
{
    switch (texture_data_type) {
        case TEXTURE_DATA_TYPE_2D: {
            return GL_TEXTURE_2D;
        }
        case TEXTURE_DATA_TYPE_1D: {
            return GL_TEXTURE_1D;
        }
        case TEXTURE_DATA_TYPE_3D: {
            return GL_TEXTURE_3D;
        }
        case TEXTURE_DATA_TYPE_1D_ARRAY: {
            return GL_TEXTURE_1D_ARRAY;
        }
        case TEXTURE_DATA_TYPE_2D_ARRAY: {
            return GL_TEXTURE_2D_ARRAY;
        }
        case TEXTURE_DATA_TYPE_2D_MULTISAMPLED: {
            return GL_TEXTURE_2D_MULTISAMPLE;
        }
        case TEXTURE_DATA_TYPE_2D_MULTISAMPLED_ARRAY: {
            return GL_TEXTURE_2D_MULTISAMPLE_ARRAY;
        }
        default: {
            return GL_TEXTURE_2D;
        }
    }
}

// 1. prepare_texture
// 2. define wrap
// 3. define filter
// 4. gpuapi_texture_to_gpu
// 5. texture_use

FORCE_INLINE
void gpuapi_prepare_texture_legacy(Texture* const texture) NO_EXCEPT
{
    const uint32 texture_data_type = gpuapi_texture_data_type(texture->texture_data_type);

    ASSERT_TRUE(texture->opengl_texture.sampler < 31);

    glGenTextures(1, (GLuint *) &texture->opengl_texture.texture_id);
    glActiveTexture(GL_TEXTURE0 + texture->opengl_texture.sampler);
    glBindTexture(texture_data_type, (GLuint) texture->opengl_texture.texture_id);
}

inline
void gpuapi_texture_to_gpu_legacy(const Texture* const texture, int32 mipmap_level = 0) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    // @todo also handle different texture formats (R, RG, RGB, 1 byte vs 4 byte per pixel)
    const uint32 texture_data_type = gpuapi_texture_data_type(texture->texture_data_type);
    glTexImage2D(
        texture_data_type, mipmap_level, GL_RGBA,
        texture->image.width, texture->image.height,
        0, GL_RGBA, GL_UNSIGNED_BYTE,
        texture->image.pixels
    );

    if (mipmap_level > -1) {
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    PROFILE_END_DEBUG(PROFILE_GPU);

    STATS_INCREMENT_BY_DEBUG(
        DEBUG_COUNTER_GPU_UPLOAD,
        texture->image.pixel_count * image_pixel_size_from_type(texture->image.image_settings)
    );
    STATS_INCREMENT_BY_PERSISTENT_DEBUG(
        DEBUG_COUNTER_VRAM_BYTES,
        texture->image.pixel_count * image_pixel_size_from_type(texture->image.image_settings)
    );
}

FORCE_INLINE
void gpuapi_prepare_texture(Texture* const texture) NO_EXCEPT
{
    const uint32 texture_data_type = gpuapi_texture_data_type(texture->texture_data_type);
    glCreateTextures(texture_data_type, 1, (GLuint *) &texture->opengl_texture.texture_id);
}

/**
 * Uploads an image to the GPU
 *
 * @param const Texture*    texture         Texture to upload
 * @param int32             mipmap_level    Mipmap level to upload, -1 = no mipmaps
 * @param bool              srgb            true = color texture (sRGB), false = data texture (linear)
 *
 * Color textures should be uploaded as sRGB. The GPU then decodes the stored values to linear
 * light when the texture is sampled, which means the shader works in linear space and the sRGB
 * framebuffer encodes the result again. Data textures (normal maps, masks, ...) must stay linear.
 */
inline
void gpuapi_texture_to_gpu(
    const Texture* const texture, int32 mipmap_level = 0, bool srgb = false
) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);

    const GLuint tex_id = (GLuint)texture->opengl_texture.texture_id;
    const bool use_mipmaps = (mipmap_level > -1);
    const int32 upload_level = use_mipmaps ? mipmap_level : 0;

    // Allocate immutable storage once
    // Note: If you call this function multiple times to update pixels, move glTextureStorage2D
    // to your prepare_texture function instead so it only allocates once.
    glTextureStorage2D(
        tex_id,
        use_mipmaps ? 4 : 1,
        srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,
        texture->image.width,
        texture->image.height
    );

    // Upload sub-data directly to the texture ID without binding
    glTextureSubImage2D(
        tex_id, upload_level,
        0, 0, texture->image.width, texture->image.height,
        GL_RGBA, GL_UNSIGNED_BYTE, texture->image.pixels
    );

    // Configure parameters and mipmaps
    glTextureParameteri(tex_id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (use_mipmaps) {
        glTextureParameteri(tex_id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateTextureMipmap(tex_id);
    } else {
        glTextureParameteri(tex_id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    }

    PROFILE_END_DEBUG(PROFILE_GPU);

    STATS_INCREMENT_BY_DEBUG(
        DEBUG_COUNTER_GPU_UPLOAD,
        texture->image.pixel_count * image_pixel_size_from_type(texture->image.image_settings)
    );
    STATS_INCREMENT_BY_PERSISTENT_DEBUG(
        DEBUG_COUNTER_VRAM_BYTES,
        texture->image.pixel_count * image_pixel_size_from_type(texture->image.image_settings)
    );
}

FORCE_INLINE
void gpuapi_texture_use_legacy(const Texture* const texture) NO_EXCEPT
{
    const uint32 texture_data_type = gpuapi_texture_data_type(texture->texture_data_type);

    glActiveTexture(GL_TEXTURE0 + texture->opengl_texture.sampler);
    glBindTexture(texture_data_type, (GLuint) texture->opengl_texture.texture_id);
}

FORCE_INLINE
void gpuapi_texture_use(const Texture* const texture) NO_EXCEPT
{
    glBindTextureUnit(texture->opengl_texture.sampler, (GLuint) texture->opengl_texture.texture_id);
}

// Deletes a texture and resets the id (0 is allowed, OpenGL ignores it)
FORCE_INLINE
void gpuapi_texture_delete(uint32* const texture) NO_EXCEPT
{
    glDeleteTextures(1, texture);
    *texture = 0;
}

FORCE_INLINE
void gpuapi_texture_delete(Texture* const texture) NO_EXCEPT
{
    gpuapi_texture_delete(&texture->opengl_texture.texture_id);
}

/**
 * Sets the filter and the wrap mode of a 2D texture without mipmaps
 *
 * @param uint32    texture Texture
 * @param GLint     filter  Min + mag filter (GL_NEAREST, GL_LINEAR)
 * @param GLint     wrap    Wrap mode of both axes (e.g. GL_CLAMP_TO_EDGE)
 *
 * @return void
 */
inline
void gpuapi_texture_sampling_set(uint32 texture, GLint filter, GLint wrap) NO_EXCEPT
{
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, filter);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, filter);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_S, wrap);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_T, wrap);
}

/**
 * Creates a 2D texture with immutable storage and one mip level (render targets, data textures)
 *
 * Image assets use gpuapi_prepare_texture() + gpuapi_texture_to_gpu() instead.
 *
 * @param GLenum    format  Sized internal format (e.g. GL_RGBA16F)
 * @param int32     width   Width
 * @param int32     height  Height
 * @param GLint     filter  Min + mag filter (GL_NEAREST, GL_LINEAR)
 * @param GLint     wrap    Wrap mode of both axes (e.g. GL_CLAMP_TO_EDGE)
 *
 * @return uint32 Texture
 */
inline
uint32 gpuapi_texture_create_2d(GLenum format, int32 width, int32 height, GLint filter, GLint wrap) NO_EXCEPT
{
    uint32 texture;
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, 1, format, width, height);
    gpuapi_texture_sampling_set(texture, filter, wrap);

    return texture;
}

/**
 * Creates a 3D texture with immutable storage (volumes, written by glTextureSubImage3D or a compute shader)
 *
 * @param GLenum    format  Sized internal format (e.g. GL_RGBA16F)
 * @param int32     width   Width
 * @param int32     height  Height
 * @param int32     depth   Depth
 * @param GLint     filter  Min + mag filter (GL_NEAREST, GL_LINEAR)
 * @param GLint     wrap    Wrap mode of all axes (e.g. GL_REPEAT)
 * @param int32     levels  Mip levels, the caller fills the smaller ones (e.g. glGenerateTextureMipmap)
 *
 * @return uint32 Texture
 */
inline
uint32 gpuapi_texture_create_3d(GLenum format, int32 width, int32 height, int32 depth, GLint filter, GLint wrap, int32 levels = 1) NO_EXCEPT
{
    uint32 texture;
    glCreateTextures(GL_TEXTURE_3D, 1, &texture);
    glTextureStorage3D(texture, levels, format, width, height, depth);
    gpuapi_texture_sampling_set(texture, filter, wrap);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_R, wrap);

    if (levels > 1) {
        glTextureParameteri(
            texture, GL_TEXTURE_MIN_FILTER,
            filter == GL_LINEAR ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST
        );
    }

    return texture;
}

CONSTEXPR FORCE_INLINE
int32 calculate_face_size(int components, int32 faces) NO_EXCEPT
{
    return sizeof(GLfloat) * 6 * components * faces;
}

// generates faces
// data is no longer needed after this
inline
uint32 gpuapi_buffer_generate_legacy(int32 type, int32 size, const void* data) NO_EXCEPT
{
    uint32 bo;

    glGenBuffers(1, &bo);
    glBindBuffer(type, bo);
    glBufferData(type, size, data, GL_STATIC_DRAW);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, size);

    return bo;
}

inline
uint32 gpuapi_buffer_generate_dynamic_legacy(int32 type, int32 size, const void* data) NO_EXCEPT
{
    uint32 bo;

    glGenBuffers(1, &bo);
    glBindBuffer(type, bo);
    glBufferData(type, size, data, GL_DYNAMIC_DRAW);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, size);

    return bo;
}

// type is GL_UNIFORM_BUFFER or GL_ARRAY_BUFFER
inline
void gpuapi_buffer_persistent_generate_legacy(int32 type, PersistentGpuBuffer* const buffer) NO_EXCEPT
{
    glGenBuffers(1, &buffer->bo);
    glBindBuffer(type, buffer->bo);
    glBufferStorage(
        type, buffer->size, NULL,
        GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_DYNAMIC_STORAGE_BIT
    );

    buffer->data = (byte *) glMapBufferRange(
        type, 0, buffer->size,
        GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_FLUSH_EXPLICIT_BIT
    );

    ASSERT_GPU_API();
    ASSERT_TRUE(buffer->data);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, buffer->size);
    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, buffer->size);
}

inline
uint32 gpuapi_buffer_generate_static(int32 size, const void* data) NO_EXCEPT
{
    uint32 bo;

    glCreateBuffers(1, &bo);

    // Uses fixed size buffer that can be updated
    glNamedBufferStorage(bo, size, data, GL_DYNAMIC_STORAGE_BIT);

    // Without data only the memory is reserved
    if (data) {
        STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
    }

    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, size);

    return bo;
}

inline
uint32 gpuapi_buffer_generate_dynamic(int32 size, const void* data) NO_EXCEPT
{
    uint32 bo;

    glCreateBuffers(1, &bo);
    glNamedBufferData(bo, size, data, GL_DYNAMIC_DRAW);

    // Without data only the memory is reserved
    if (data) {
        STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
    }

    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, size);

    return bo;
}

// type is GL_UNIFORM_BUFFER or GL_ARRAY_BUFFER - only needed at bind time,
// kept as a param in case callers store it on `buffer` for later binding.
inline
void gpuapi_buffer_persistent_generate(PersistentGpuBuffer* const buffer) NO_EXCEPT
{
    glCreateBuffers(1, &buffer->bo);
    glNamedBufferStorage(
        buffer->bo, buffer->size, NULL,
        GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_DYNAMIC_STORAGE_BIT
    );

    buffer->data = (byte *) glMapNamedBufferRange(
        buffer->bo, 0, buffer->size,
        GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_FLUSH_EXPLICIT_BIT
    );

    ASSERT_GPU_API();
    ASSERT_TRUE(buffer->data);

    STATS_INCREMENT_BY_PERSISTENT_DEBUG(DEBUG_COUNTER_VRAM_BYTES, buffer->size);
}

// Only required for the none-legacy functions.
// Must be called once per frame per buffer
inline
void gpuapi_buffer_bind(int32 type, uint32 index, uint32 bo) NO_EXCEPT
{
    glBindBufferBase(type, index, bo);
}

/**
 * Advances a persistent buffer to its next range and waits until the gpu no longer reads that range
 *
 * Write the data to the returned address, then call gpuapi_buffer_persistent_bind().
 * The fence of the range (fences[buffer->index]) has to be set with gpuapi_fence_unlock() after the last draw call that reads it.
 *
 * @param PersistentGpuBuffer*  buffer  Persistent buffer
 * @param GpuFence*             fences  Fences of the ranges (one per range)
 *
 * @return byte* Mapped memory of the range (write only)
 */
inline
byte* gpuapi_buffer_persistent_next(PersistentGpuBuffer* const __restrict buffer, GpuFence* const __restrict fences) NO_EXCEPT
{
    const uint32 range_count = (uint32) (buffer->size / buffer->range_stride);
    buffer->index = (buffer->index + 1) % range_count;

    gpuapi_fence_lock_wait(&fences[buffer->index]);

    return buffer->data + (size_t) buffer->range_stride * buffer->index;
}

/**
 * Flushes the current range of a persistent buffer and binds it
 *
 * @param GLenum                        type    GL_UNIFORM_BUFFER or GL_SHADER_STORAGE_BUFFER
 * @param uint32                        index   Binding index in the shader
 * @param const PersistentGpuBuffer*    buffer  Persistent buffer
 *
 * @return void
 */
inline
void gpuapi_buffer_persistent_bind(GLenum type, uint32 index, const PersistentGpuBuffer* const buffer) NO_EXCEPT
{
    const GLintptr offset = (GLintptr) buffer->range_stride * buffer->index;

    glFlushMappedNamedBufferRange(buffer->bo, offset, buffer->range_size);
    glBindBufferRange(type, index, buffer->bo, offset, buffer->range_size);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, buffer->range_size);
}

FORCE_INLINE
void gpuapi_buffer_persistent_delete_legacy(GLuint vbo) NO_EXCEPT
{
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glUnmapBuffer(GL_ARRAY_BUFFER);
}

FORCE_INLINE
void gpuapi_buffer_persistent_delete(GLuint vbo) NO_EXCEPT
{
    glUnmapNamedBuffer(vbo);
    glDeleteBuffers(1, &vbo);
}

// region_start is the start of that specific persistent buffer region
//      what i mean by this we may have one large persistent buffer where one part contains the camera matrix, another ui data etc.
//      and every region may have double/triple buffering
// frame_index usually 0, 1, 2 in triple buffer
// region_size size per sub-buffer (not the complete triple buffer but one of the triple buffers)
//      e.g. for a camera it would be 4x4 float matrix = 16*sizeof(float)
//      -> total subregion if we use triple buffering = 16*sizeof(float)*3
//      -> careful we are aligning the region_size to 16 bytes since some work better with that alignment or is even required in some cases
// WARNING: This doesn't check for locks in fences
//          You have to create your own fences and check them before calling this function
//          The reason for this is only you know which fence to use and how many you need for the entire region
//          Each subregion * count_of_buffers needs its own fence
/*
inline
void gpuapi_draw_buffer_subregion(void* region_start, int32 frame_index, size_t region_size) NO_EXCEPT
{
    region_size = ALIGN_UP(region_size, 16);
    size_t offset = frame_index * region_size;

    glDrawArrays(GL_TRIANGLES, 0, vertex_count);
}
*/

FORCE_INLINE
uint32 gpuapi_framebuffer_generate_legacy() NO_EXCEPT
{
    uint32 fbo;

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    return fbo;
}

FORCE_INLINE
uint32 gpuapi_framebuffer_generate() NO_EXCEPT
{
    uint32 fbo;
    glCreateFramebuffers(1, &fbo);

    return fbo;
}

/**
 * Creates a framebuffer that renders into a texture (color attachment 0, no depth buffer)
 *
 * @param uint32 texture Color texture
 *
 * @return uint32 Framebuffer
 */
inline
uint32 gpuapi_framebuffer_generate(uint32 texture) NO_EXCEPT
{
    const uint32 fbo = gpuapi_framebuffer_generate();
    glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, texture, 0);
    ASSERT_TRUE(glCheckNamedFramebufferStatus(fbo, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

    return fbo;
}

// Deletes a framebuffer and resets the id (0 is allowed, OpenGL ignores it)
FORCE_INLINE
void gpuapi_framebuffer_delete(uint32* const fbo) NO_EXCEPT
{
    glDeleteFramebuffers(1, fbo);
    *fbo = 0;
}

FORCE_INLINE
uint32 gpuapi_renderbuffer_generate_legacy() NO_EXCEPT
{
    uint32 rbo;

    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);

    return rbo;
}

FORCE_INLINE
uint32 gpuapi_renderbuffer_generate() NO_EXCEPT
{
    uint32 rbo;
    glCreateRenderbuffers(1, &rbo);

    return rbo;
}

// Deletes a renderbuffer and resets the id (0 is allowed, OpenGL ignores it)
FORCE_INLINE
void gpuapi_renderbuffer_delete(uint32* const rbo) NO_EXCEPT
{
    glDeleteRenderbuffers(1, rbo);
    *rbo = 0;
}

/**
 * Attaches a depth buffer to a framebuffer
 *
 * @param uint32    fbo     Framebuffer id
 * @param uint32*   rbo     Renderbuffer id (value gets updated)
 * @param v2_int32  dim     Buffer/screen dimensions
 * @param int32     samples MSAA sample count (0 or 1 for no MSAA)
 *
 * @return void
 */
inline
void gpuapi_framebuffer_attach_depth(uint32 fbo, uint32* rbo, v2_int32 dim, int32 samples) NO_EXCEPT
{
    if (!*rbo) {
        *rbo = gpuapi_renderbuffer_generate();
    }

    if (samples > 1) {
        glNamedRenderbufferStorageMultisample(*rbo, samples, GL_DEPTH24_STENCIL8, dim.width, dim.height);
    } else {
        glNamedRenderbufferStorage(*rbo, GL_DEPTH24_STENCIL8, dim.width, dim.height);
    }

    glNamedFramebufferRenderbuffer(fbo, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, *rbo);
}

// Deletes the render target of a full screen pass
inline
void gpuapi_post_target_delete(OpenGLFramebufferData* const target) NO_EXCEPT
{
    gpuapi_framebuffer_delete(&target->fbo);
    gpuapi_texture_delete(&target->color_textures[0]);
    gpuapi_renderbuffer_delete(&target->rbo);

    ZERO_PTR(target);
}

/**
 * (Re-)creates the render target of a full screen pass
 * Linear RGBA16F: the passes work in linear light, 8 bit linear would show banding in dark areas
 *
 * @param OpenGLFramebufferData*    target  Render target
 * @param v2_f32                    dim     Size in pixels
 * @param const char*               name    Debug label
 *
 * @return void
 */
inline
void gpuapi_post_target_create(
    OpenGLFramebufferData* const target, v2_f32 dim, MAYBE_UNUSED const char* const name
) NO_EXCEPT
{
    gpuapi_post_target_delete(target);

    target->color_attachment_count = 1;
    target->width = (int32) dim.width;
    target->height = (int32) dim.height;
    target->color_textures[0] = gpuapi_texture_create_2d(
        GL_RGBA16F, target->width, target->height, GL_LINEAR, GL_CLAMP_TO_EDGE
    );
    target->fbo = gpuapi_framebuffer_generate(target->color_textures[0]);

    LABEL_GPU_API(target->fbo, GL_FRAMEBUFFER, name);
    LABEL_GPU_API(target->color_textures[0], GL_TEXTURE, name);
    ASSERT_GPU_API();
}

FORCE_INLINE
void gpuapi_buffer_update_legacy(uint32 vbo, int32 size, const void* data) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, size, data, GL_DYNAMIC_DRAW);
    PROFILE_END_DEBUG(PROFILE_GPU);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
}

FORCE_INLINE
void gpuapi_buffer_update(uint32 vbo, int32 size, const void* data) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    glNamedBufferData(vbo, size, data, GL_DYNAMIC_DRAW);
    PROFILE_END_DEBUG(PROFILE_GPU);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
}

/**
 * Updates a part of a buffer, the rest of the buffer keeps its content (gpuapi_buffer_update() replaces the whole buffer)
 *
 * @param uint32        bo      Buffer
 * @param size_t        offset  Offset in the buffer in bytes
 * @param size_t        size    Size in bytes
 * @param const void*   data    Data that is written at the offset
 *
 * @return void
 */
FORCE_INLINE
void gpuapi_buffer_update_range(uint32 bo, size_t offset, size_t size, const void* const data) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    glNamedBufferSubData(bo, (GLintptr) offset, (GLsizeiptr) size, data);
    PROFILE_END_DEBUG(PROFILE_GPU);

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, size);
}

// @todo change name. vulkan and directx have different functions for vertex buffer updates
// @question vertex_count is a count where offset is bytes, this seems inconsistent
// WARNING: if the offset is 0 you MUST provide the max. number of vertices for rendering,
//  otherwise a subsequent call to the same vbo may fail if it has more vertices
inline
void gpuapi_vertex_buffer_update_legacy(
    uint32 vbo,
    const void* data, int32 vertex_size, int32 vertex_count, int32 offset = 0
) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    // @performance Does this if even make sense or is glBufferSubData always the better choice?
    if (offset) {
        // @bug press Ctrl+1 = hide and show debug info multiple times and this will trigger an exception
        //      First I thought I overflow the data but after a couple of tests I even got a bug with very small vertex_count numbers
        //      Maybe something happens to the void* data content, or the vbo gets unbound?
        glBufferSubData(GL_ARRAY_BUFFER, offset, vertex_size * vertex_count - offset, ((byte *) data) + offset);
    } else {
        glBufferData(GL_ARRAY_BUFFER, vertex_size * vertex_count, data, GL_DYNAMIC_DRAW);
    }
    PROFILE_END_DEBUG(PROFILE_GPU);
    ASSERT_GPU_API();

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, vertex_size * vertex_count - offset);
}

inline
void gpuapi_vertex_buffer_update(
    uint32 vbo,
    const void* data, int32 vertex_size, int32 vertex_count, int32 offset = 0
) NO_EXCEPT
{
    PROFILE_START_DEBUG(PROFILE_GPU);
    // @performance Does this if even make sense or is glNamedBufferSubData always the better choice?
    if (offset) {
        glNamedBufferSubData(vbo, offset, vertex_size * vertex_count - offset, ((byte *) data) + offset);
    } else {
        glNamedBufferData(vbo, vertex_size * vertex_count, data, GL_DYNAMIC_DRAW);
    }
    PROFILE_END_DEBUG(PROFILE_GPU);
    ASSERT_GPU_API();

    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, vertex_size * vertex_count - offset);
}

FORCE_INLINE
uint32 gpuapi_vertex_buffer_create_legacy() NO_EXCEPT
{
    uint32 vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    return vao;
}


FORCE_INLINE
uint32 gpuapi_vertex_buffer_create() NO_EXCEPT
{
    uint32 vao;
    glCreateVertexArrays(1, &vao);

    return vao;
}

FORCE_INLINE
void gpuapi_unbind_all() NO_EXCEPT
{
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

FORCE_INLINE
void gpuapi_buffer_delete(GLuint buffer) NO_EXCEPT
{
    glDeleteBuffers(1, &buffer);
}

FORCE_INLINE
void gpuapi_vertex_array_delete(GLuint buffer) NO_EXCEPT
{
    glDeleteVertexArrays(1, &buffer);
}

inline
int32 gpuapi_free_memory_get() NO_EXCEPT
{
    GLint available = 0;
    glGetIntegerv(GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX, &available);

    if (available != 0) {
        return available;
    }

    glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, &available);

    return available;
}

// WARNING: glGet* forces drivers with a render thread to finish all queued commands first.
//          Don't use this per frame, remember the framebuffer + viewport on the cpu side instead.
inline
void gpuapi_binds_cache(int* __restrict fbo, int* __restrict viewport) NO_EXCEPT
{
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, fbo);
    glGetIntegerv(GL_VIEWPORT, viewport);
}

inline
void gpuapi_binds_restore(int fbo, int* viewport) NO_EXCEPT
{
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint) fbo);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

/**
 * Sets up an attribute of the first vertex buffer of a vertex array
 *
 * @param uint32    vao             Vertex array
 * @param uint32    location        Attribute location
 * @param int32     offset          Byte offset in the vertex, -1 = the layout doesn't contain the attribute
 * @param int32     component_count Components of the attribute (1 - 4)
 * @param GLenum    type            Component type
 * @param bool      normalized      Normalized integer
 * @param bool      integer         Integer attribute (no conversion to float)
 *
 * @return void
 */
inline
void gpuapi_vertex_array_attribute(
    uint32 vao, uint32 location, int32 offset,
    int32 component_count, GLenum type, bool normalized, bool integer
) NO_EXCEPT
{
    if (offset < 0) {
        return;
    }

    glEnableVertexArrayAttrib(vao, location);
    if (integer) {
        glVertexArrayAttribIFormat(vao, location, component_count, type, (GLuint) offset);
    } else {
        glVertexArrayAttribFormat(
            vao,
            location,
            component_count,
            type,
            normalized ? GL_TRUE : GL_FALSE,
            (GLuint) offset
        );
    }

    glVertexArrayAttribBinding(vao, location, 0);
}

#endif