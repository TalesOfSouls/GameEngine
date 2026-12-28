/**
 * Driver binaries of the OpenGL pipelines, one file per pipeline
 *
 * Every pipeline is created with gpuapi_pipeline_create() (ShaderUtils.h), which uses this cache.
 * The key contains the content of the shaders + defines and the driver, a file with another key (update of the
 * application or the driver) is ignored and replaced. The driver also validates the binary itself (glProgramBinary),
 * if it is refused the shaders are compiled.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_PIPELINE_CACHE_H
#define COMS_GPUAPI_OPENGL_PIPELINE_CACHE_H

#include "../../stdlib/Stdlib.h"
#include "../../hash/GeneralHash.h"
#include "../../log/Log.h"
#include "../../memory/BufferMemory.cpp"
#include "../../system/FileUtils.cpp"
#include "../../utils/StringUtils.h"
#include "../GpuPipelineCache.h"
#include "../ShaderType.h"
#include "Opengl.h"

// Largest driver binary that is cached
#define OPENGL_PIPELINE_BINARY_SIZE (4 * 1024 * 1024)

// Change this if the content of the cache files changes
#define OPENGL_PIPELINE_CACHE_VERSION 1

struct OpenglPipelineCache {
    // Absolute directory of the cache files
    char path[PATH_MAX_LENGTH];

    // Driver, part of the cache key. 0 = no cache (not initialized or the driver has no binaries)
    uint64 driver_key;
};

// Only changed by opengl_pipeline_cache_init(). Per library, the same as the gl functions
static OpenglPipelineCache _opengl_pipeline_cache;

// Everything a pipeline is compiled from
struct OpenglPipelineSource {
    // Unique, name of the cache file
    const char* label;

    // Index = ShaderType - 1 (compute = 0), NULL = none
    const char* shaders[SHADER_TYPE_SIZE];

    // Optional source after the #version line, NULL = none
    const char* defines;
    bool is_compute;
};

/**
 * Key of the driver, a binary only works with the driver that created it
 *
 * @return uint64 0 = the driver has no binaries
 */
static inline
uint64 opengl_pipeline_driver_key() NO_EXCEPT
{
    int32 formats = 0;
    glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &formats);
    if (formats <= 0) {
        LOG_1("[INFO] No opengl pipeline cache, the driver has no program binaries");

        return 0;
    }

    uint64 key = OPENGL_PIPELINE_CACHE_VERSION;
    const GLenum names[] = { GL_VENDOR, GL_RENDERER, GL_VERSION };
    for (int32 i = 0; i < ARRAY_COUNT(names); ++i) {
        const char* const name = (const char *) glGetString(names[i]);
        if (name) {
            key = hash_murmur3_64(name, str_length(name), key);
        }
    }

    return key ? key : 1;
}

/**
 * Initializes the cache (needs an active context), no pipeline is cached before
 *
 * @param const char* path Directory of the cache files (e.g. "./cache/shaders/opengl")
 *
 * @return void
 */
static inline
void opengl_pipeline_cache_init(const char* const path) NO_EXCEPT
{
    OpenglPipelineCache* const cache = &_opengl_pipeline_cache;

    relative_to_absolute(path, cache->path);
    cache->driver_key = opengl_pipeline_driver_key();
    if (cache->driver_key && !directory_tree_create(cache->path)) {
        LOG_1("[WARNING] Couldn't create the pipeline cache %s", cache->path);
        cache->driver_key = 0;
    }
}

// Cache key of a pipeline: driver + everything the shaders are compiled from, 0 = no cache
static inline
uint64 opengl_pipeline_cache_key(const OpenglPipelineSource* const source) NO_EXCEPT
{
    uint64 key = _opengl_pipeline_cache.driver_key;
    if (!key) {
        return 0;
    }

    if (source->defines) {
        key = hash_murmur3_64(source->defines, str_length(source->defines), key);
    }

    for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
        if (source->shaders[i]) {
            // The same source could be used for another stage
            key = hash_murmur3_64(&i, sizeof(i), key);
            key = hash_murmur3_64(source->shaders[i], str_length(source->shaders[i]), key);
        }
    }

    return key;
}

static inline
void opengl_pipeline_cache_file(const char* const __restrict label, char path[PATH_MAX_LENGTH]) NO_EXCEPT
{
    // The name only depends on the pipeline -> a changed shader replaces its old file
    int32 length = str_copy(path, _opengl_pipeline_cache.path, (int32) str_length(_opengl_pipeline_cache.path));
    length = str_append(path, length, "/", 1);
    length = str_append(path, length, label, (int32) str_length(label));
    str_append(path, length, ".cache", sizeof(".cache") - 1);
}

/**
 * Creates a program from its cache file
 *
 * Data of a cache file: format of the binary (cache line aligned) | binary
 *
 * @param const char*   label   Name of the pipeline
 * @param uint64        key     Key
 * @param BufferMemory* mem     Memory for the file (the complete buffer is used)
 *
 * @return uint32 Program, 0 = no usable file
 */
static inline
uint32 opengl_pipeline_cache_load(const char* const __restrict label, uint64 key, BufferMemory* const __restrict mem) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    opengl_pipeline_cache_file(label, path);
    if (!file_exists(path)) {
        return 0;
    }

    const size_t size = gpu_pipeline_cache_read(path, key, mem->memory, mem->size);
    if (size <= ASSUMED_CACHE_LINE_SIZE) {
        return 0;
    }

    uint32 format;
    memcpy(&format, mem->memory, sizeof(format));

    const uint32 program = glCreateProgram();
    glProgramBinary(program, format, mem->memory + ASSUMED_CACHE_LINE_SIZE, (GLsizei) (size - ASSUMED_CACHE_LINE_SIZE));

    // The driver may refuse a binary at any time (e.g. a driver update with the same version)
    int32 status = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status == GL_FALSE) {
        LOG_1("[INFO] The driver refused the cached pipeline %s", label);
        glDeleteProgram(program);

        // Error of an unknown format
        glGetError();

        return 0;
    }

    return program;
}

/**
 * Writes the cache file of a program
 *
 * @param const char*   label   Name of the pipeline
 * @param uint64        key     Key
 * @param uint32        program Linked program
 * @param BufferMemory* mem     Memory for the file (the complete buffer is used)
 *
 * @return void
 */
static inline
void opengl_pipeline_cache_store(
    const char* const __restrict label,
    uint64 key,
    uint32 program,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    int32 size = 0;
    glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &size);
    if (size <= 0 || (size_t) size + ASSUMED_CACHE_LINE_SIZE > mem->size) {
        LOG_1("[INFO] The pipeline %s isn't cached (%d B)", label, size);

        return;
    }

    GLsizei length = 0;
    GLenum format = 0;
    glGetProgramBinary(program, size, &length, &format, mem->memory + ASSUMED_CACHE_LINE_SIZE);
    if (length <= 0) {
        return;
    }

    memset(mem->memory, 0, ASSUMED_CACHE_LINE_SIZE);
    memcpy(mem->memory, &format, sizeof(format));

    char path[PATH_MAX_LENGTH];
    opengl_pipeline_cache_file(label, path);
    gpu_pipeline_cache_write(path, key, mem->memory, (size_t) length + ASSUMED_CACHE_LINE_SIZE);
}

#endif
