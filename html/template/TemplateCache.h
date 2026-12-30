/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_HTML_TEMPLATE_H
#define COMS_HTML_TEMPLATE_H

#include "../../stdlib/Stdlib.h"
#include "../../stdlib/PerfectHashMap.h"
#include "../../memory/RingMemory.cpp"
#include "../../system/FileUtils.cpp"

// Max. length of a template path incl. \0
#define TEMPLATE_PATH_LENGTH 256

/**
 * Adds a template to the list of paths (handler of iterate_directory())
 *
 * @param const char*   path    Path of the template
 * @param va_list       args    char** paths, uint32* path_count, uint32* max_path_count, uint32* total_file_size, RingMemory* ring
 *
 * @return void
 */
static
void template_find(const char* path, va_list args) {
    char** paths = va_arg(args, char**);
    uint32* path_count = va_arg(args, uint32*);
    uint32* max_path_count = va_arg(args, uint32*);
    uint32* total_file_size = va_arg(args, uint32*);
    RingMemory* const ring = va_arg(args, RingMemory*);

    const size_t length = str_length(path);
    if (length >= TEMPLATE_PATH_LENGTH) {
        LOG_1("[ERROR] The path of a template is too long, it is ignored");

        return;
    }

    if (*path_count == *max_path_count) {
        const uint32 old_max_path_count = *max_path_count;

        *max_path_count += 1000;
        char* new_paths = (char *) memory_get(ring, (*max_path_count) * TEMPLATE_PATH_LENGTH * sizeof(char), sizeof(size_t));
        memcpy(new_paths, *paths, old_max_path_count * TEMPLATE_PATH_LENGTH * sizeof(char));
        *paths = new_paths;
    }

    *total_file_size += (uint32) file_size(path);
    memcpy(*paths + (size_t) *path_count * TEMPLATE_PATH_LENGTH, path, length + 1);
    ++(*path_count);
}

void template_cache_alloc(
    PerfectHashMapRef* cache,
    const char* basedir,
    const char* file_ending,
    RingMemory* const ring
) {
    // @todo limit the maximum cache size in the dynamic resize

    // the layout of the cache is as follows:
    //      * Perfect hash map memory which contains the offsets into this cache where the root AST node per template can be found (hash_entries)
    //      * Per template memory:
    //          * minified template string (64 byte aligned)
    //          * AST, with it'

    uint32 max_path_count = 1000;
    uint32 path_count = 0;
    char* paths = (char *) memory_get(ring, max_path_count * TEMPLATE_PATH_LENGTH * sizeof(char), sizeof(size_t));
    memset(paths, 0, max_path_count * TEMPLATE_PATH_LENGTH * sizeof(char));
    uint32 total_file_size = 0;

    iterate_directory(basedir, file_ending, template_find, &paths, &path_count, &max_path_count, &total_file_size, ring);

    perfect_hashmap_alloc(
        cache,
        path_count,
        oms_max((uint64) (total_file_size * 1.2f), (uint64) (total_file_size + 1 * KILOBYTE))
    );

    perfect_hashmap_prepare(&cache->hm, (const char*) paths, path_count, TEMPLATE_PATH_LENGTH, 10000, ring);

    LOG_1(
        "Created template cache for %n templates with %n B in uncompressed file size",
        {
            path_count,
            total_file_size
        }
    );
}

#endif