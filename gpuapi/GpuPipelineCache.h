/**
 * File of a gpu pipeline cache (the compiled pipelines of the driver, e.g. VkPipelineCache or the cached blobs of DirectX)
 *
 * The content is only valid for the exact driver + shaders it was created with. The caller puts both into the key,
 * a file with another key (or a damaged file) is ignored and replaced by the next write.
 *
 * File: GpuPipelineCacheHeader | data
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_GPU_PIPELINE_CACHE_H
#define COMS_GPUAPI_GPU_PIPELINE_CACHE_H

#include "../stdlib/Stdlib.h"
#include "../hash/GeneralHash.h"
#include "../log/Log.h"
#include "../system/FileUtils.cpp"
#include "../utils/StringUtils.h"

#define GPU_PIPELINE_CACHE_MAGIC 0x43505047 // GPPC
#define GPU_PIPELINE_CACHE_VERSION 1

struct GpuPipelineCacheHeader {
    uint32 magic;
    uint32 version;

    // Driver + shaders
    uint64 key;

    // Data behind the header
    uint64 size;
    uint64 hash;
};

/**
 * Reads a pipeline cache file
 *
 * @param const char*   path        File path
 * @param uint64        key         Expected key
 * @param byte*         buffer      Memory for the data (without header)
 * @param size_t        capacity    Size of the buffer
 *
 * @return size_t Size of the data (0 = no usable cache)
 */
inline
size_t gpu_pipeline_cache_read(const char* const __restrict path, uint64 key, byte* const __restrict buffer, size_t capacity) NO_EXCEPT
{
    FileHandle fp = file_read_handle_shared(path);
    if (!fp) {
        return 0;
    }

    GpuPipelineCacheHeader header = {};
    size_t size = 0;

    if (file_read_at(fp, 0, &header, sizeof(header)) == sizeof(header)
        && header.magic == GPU_PIPELINE_CACHE_MAGIC
        && header.version == GPU_PIPELINE_CACHE_VERSION
        && header.key == key
        && header.size && header.size <= capacity
        && file_read_at(fp, sizeof(header), buffer, (uint32) header.size) == (uint32) header.size
        && hash_murmur3_64(buffer, (size_t) header.size) == header.hash
    ) {
        size = (size_t) header.size;
    }

    file_close_handle(fp);

    return size;
}

/**
 * Writes a pipeline cache file (replaces the previous file), missing directories are created
 *
 * @param const char*   path    File path
 * @param uint64        key     Key
 * @param const byte*   data    Data
 * @param size_t        size    Size of the data
 *
 * @return bool
 */
inline
bool gpu_pipeline_cache_write(const char* const __restrict path, uint64 key, const byte* const __restrict data, size_t size) NO_EXCEPT
{
    GpuPipelineCacheHeader header = {};
    header.magic = GPU_PIPELINE_CACHE_MAGIC;
    header.version = GPU_PIPELINE_CACHE_VERSION;
    header.key = key;
    header.size = size;
    header.hash = hash_murmur3_64(data, size);

    char directory[PATH_MAX_LENGTH];
    str_copy(directory, path);

    char* last_slash = NULL;
    for (char* pos = directory; *pos; ++pos) {
        if (*pos == '/' || *pos == '\\') {
            last_slash = pos;
        }
    }

    if (last_slash && last_slash != directory) {
        *last_slash = '\0';
        relative_to_absolute(directory);
        directory_tree_create(directory);
    }

    // Written to a temporary file first -> a crash never leaves a partial cache
    char temp_path[PATH_MAX_LENGTH];
    str_concat_new(temp_path, path, ".tmp");

    // Fails if another instance of the application is writing the file or the directory is read only
    FileHandle fp = file_read_write_handle(temp_path, FILE_OPEN_MODE_TRUNCATE);
    if (!fp) {
        LOG_1("[WARNING] Couldn't create the pipeline cache %s", temp_path);

        return false;
    }

    const bool written = file_write_at(fp, 0, &header, sizeof(header))
        && file_write_at(fp, sizeof(header), data, (uint32) size);
    file_close_handle(fp);

    if (!written || !file_replace(temp_path, path)) {
        LOG_1("[WARNING] Couldn't write the pipeline cache %s", path);

        return false;
    }

    LOG_1("[INFO] Pipeline cache %s written (%n B)", path, (int64) size);

    return true;
}

#endif
