/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_LIBRARY_C
#define COMS_PLATFORM_LINUX_LIBRARY_C

#include <dlfcn.h>
#include <unistd.h>

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"
#include "../../utils/RandomUtils.h"
#include "../../system/Library.h"
#include "../../system/FileUtils.cpp"

#if __ANDROID__
    #include "../android/Android.h"
#endif

#if __ANDROID__
    // The libraries are part of the apk (lib/<abi>/lib<name>_android.so), the apk only installs files named lib*.so
    // They are loaded by their name from the library directory of the app (read only -> no hot reload copies)
    // Library::dir is ignored, Library::dst is the name without the "lib" prefix
    const char _platform_suffix[] = "_android";
#else
    const char _platform_suffix[] = "_linux";
#endif
const char _library_extension[] = ".so";

// Same api as platform/win32/Library.cpp

inline
bool library_dyn_load(LibraryHandle* const __restrict lib, const char* const __restrict name) NO_EXCEPT
{
    *lib = dlopen(name, RTLD_LAZY | RTLD_LOCAL);
    if (!*lib) {
        LOG_1("[WARNING] Couldn't load library");
        return false;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);

    return true;
}

inline
void library_dyn_unload(LibraryHandle* const lib) NO_EXCEPT
{
    if (*lib) {
        dlclose(*lib);
        STATS_DECREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);
    }

    *lib = NULL;
}

inline
void* library_dyn_proc(LibraryHandle const __restrict lib, const char* const __restrict name) NO_EXCEPT
{
    return dlsym(lib, name);
}

inline static
void* library_get_symbol(Library* lib, const char* symbol) NO_EXCEPT
{
    if (!lib || !lib->handle || !symbol) {
        return NULL;
    }

    return dlsym(lib->handle, symbol);
}

/**
 * Loads the library (dir + dst), the functions are bound by library_bind_functions()
 */
/**
 * Checks if the library file of lib (dir + dst) exists, without loading it
 *
 * @param const Library* lib Library
 *
 * @return bool
 */
inline
bool library_exists(const Library* const lib) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];

    #if __ANDROID__
        int32 length = str_concat_new(
            path,
            _android.native_lib_dir, _android.native_lib_dir_length,
            "lib", (int32) (sizeof("lib") - 1)
        );
        str_append(path, length, lib->dst.str, lib->dst.length);
    #else
        str_concat_new(path, lib->dir.str, lib->dir.length, lib->dst.str, lib->dst.length);
    #endif

    return file_exists(path);
}

#if __ANDROID__
    /**
     * Android: loads lib<dst> from the library directory of the app (see top of the file)
     */
    inline
    bool library_load(Library* const lib) NO_EXCEPT
    {
        char name[PATH_MAX_LENGTH];
        str_concat_new(name, "lib", (int32) (sizeof("lib") - 1), lib->dst.str, lib->dst.length);

        #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
            lib->last_load = 0;
        #endif

        if (lib->handle) {
            dlclose(lib->handle);
            lib->handle = NULL;
        }

        lib->handle = dlopen(name, RTLD_NOW | RTLD_LOCAL);
        if (!lib->handle) {
            lib->is_valid = false;
            ASSERT_THROW();

            const char* const error = dlerror();
            LOG_1("[ERROR] Couldn't load library %s: %s", name, (error ? error : "unknown"));

            return false;
        }

        lib->is_valid = true;
        STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);

        return true;
    }
#else
inline
bool library_load(Library* const lib) NO_EXCEPT
{
    SimpleStringBuffer<char, PATH_MAX_LENGTH> dst;
    dst.length = str_concat_new(
        dst.str,
        lib->dir.str, lib->dir.length,
        lib->dst.str, lib->dst.length
    );

    // In debug mode, we create a copy at runtime, so we can recompile & reload it
    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        SimpleStringBuffer<char, PATH_MAX_LENGTH> src;
        str_copy(src.str, dst.str, dst.length);
        src.length = dst.length;

        dst.length = str_insert(
            dst.str, dst.length,
            dst.length - (int32) (sizeof(".so") - 1),
            "_temp", (int32) (sizeof("_temp") - 1)
        );

        lib->last_load = file_last_modified(src.str);
        file_copy(src.str, dst.str);
    #endif

    // Unload any previous instance of the library if it's already loaded
    if (lib->handle) {
        dlclose(lib->handle);
        lib->handle = NULL;
        thread_usleep(100 * MILLI_MICRO);
    }

    lib->handle = dlopen(dst.str, RTLD_LAZY | RTLD_LOCAL);
    if (!lib->handle) {
        lib->is_valid = false;
        ASSERT_THROW();

        const char* const error = dlerror();
        LOG_1("[ERROR] Couldn't load library %s: %s", dst.str, (error ? error : "unknown"));

        return false;
    }

    lib->is_valid = true;
    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);

    return true;
}

#endif

inline static
bool library_bind_functions(Library* const lib) NO_EXCEPT
{
    lib->is_valid = true;
    for (int32 c = 0; c < lib->function_count; ++c) {
        void* const function = dlsym(lib->handle, lib->function_names[c]);
        if (function) {
            lib->functions[c] = function;
        } else {
            ASSERT_THROW();
            lib->is_valid = false;

            LOG_1("[ERROR] Couldn't load library function %s", lib->function_names[c]);
        }
    }

    return lib->is_valid;
}

inline
const LibraryModuleDescriptor* library_descriptor_load(Library* const lib) NO_EXCEPT
{
    const LibraryModuleDescriptor* desc = (LibraryModuleDescriptor *) library_get_symbol(lib, LIBRARY_MODULE_DESCRIPTOR_SYMBOL);
    lib->function_names = desc->function_names;
    lib->function_count = desc->function_count;
    lib->functions = (void **) desc->functions;

    library_bind_functions(lib);

    return desc;
}

inline
void library_unload(Library* const lib) NO_EXCEPT
{
    if (lib->handle) {
        dlclose(lib->handle);
        lib->handle = NULL;
        STATS_DECREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);
    }

    for (int32 c = 0; c < lib->function_count; ++c) {
        lib->functions[c] = NULL;
    }
}

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    /**
     * Checks if the library file was rebuilt since it was loaded (same as the win32 version)
     * Only debug/internal builds load a copy of the library, which allows to rebuild the original file
     *
     * @param const Library* lib Library
     *
     * @return bool
     */
    inline
    bool library_has_changed(const Library* const lib) NO_EXCEPT
    {
        if (!lib->handle) {
            return false;
        }

        SimpleStringBuffer<char, PATH_MAX_LENGTH> src;
        src.length = str_concat_new(
            src.str,
            lib->dir.str, lib->dir.length,
            lib->dst.str, lib->dst.length
        );

        const uint64 modified = file_last_modified(src.str);

        return modified && modified != lib->last_load;
    }

    /**
     * Loads the current version of the library file in addition to the already loaded version
     * The library struct is not changed, the new version only replaces it in library_swap()
     *
     * Every version gets its own copy: dlopen() returns the already loaded library for a path that is still open.
     *
     * @param const Library*    lib         Library
     * @param uint64*           last_load   Modification time of the loaded file
     *
     * @return LibraryHandle NULL if the file couldn't be loaded (e.g. the linker is still writing it)
     */
    inline
    LibraryHandle library_load_next(const Library* const __restrict lib, uint64* const __restrict last_load) NO_EXCEPT
    {
        SimpleStringBuffer<char, PATH_MAX_LENGTH> src;
        src.length = str_concat_new(
            src.str,
            lib->dir.str, lib->dir.length,
            lib->dst.str, lib->dst.length
        );

        char rand_name[7];
        str_random(
            rand_name, ARRAY_COUNT(rand_name) - 1,
            "abcdefghijklmnopqrstuvwxyz0123456789",
            ARRAY_COUNT("abcdefghijklmnopqrstuvwxyz0123456789") - 1
        );

        SimpleStringBuffer<char, PATH_MAX_LENGTH> dst;
        str_copy(dst.str, src.str, src.length);
        dst.length = src.length;
        dst.length = str_insert(
            dst.str, dst.length,
            dst.length - (int32) (sizeof(".so") - 1),
            rand_name, ARRAY_COUNT(rand_name) - 1
        );

        const uint64 modified = file_last_modified(src.str);
        if (!file_copy(src.str, dst.str)) {
            LOG_1("[ERROR] Couldn't copy library %s", src.str);

            return NULL;
        }

        // A file the linker is still writing fails to load, the next check tries again
        LibraryHandle const handle = dlopen(dst.str, RTLD_LAZY | RTLD_LOCAL);
        if (!handle) {
            const char* const error = dlerror();
            LOG_1("[ERROR] Couldn't load library %s: %s", dst.str, (error ? error : "unknown"));

            return NULL;
        }

        STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_LIB_HANDLE_COUNT);
        *last_load = modified;

        return handle;
    }

    /**
     * Binds the functions of a library version loaded by library_load_next() (same as the win32 version)
     * Unlike library_bind_functions() a missing function is not an assert, it only fails the binding
     *
     * @param LibraryHandle         handle          Library
     * @param const char* const*    function_names  Names of the functions
     * @param int32                 function_count  Number of functions
     * @param void**                functions       Output: function pointers
     *
     * @return bool
     */
    inline
    bool library_bind_next(
        LibraryHandle handle,
        const char* const* const __restrict function_names,
        int32 function_count,
        void** const __restrict functions
    ) NO_EXCEPT
    {
        for (int32 c = 0; c < function_count; ++c) {
            functions[c] = dlsym(handle, function_names[c]);
            if (!functions[c]) {
                LOG_1("[ERROR] Couldn't find library function %s", function_names[c]);

                return false;
            }
        }

        return true;
    }

    /**
     * Replaces the loaded version of the library with a version loaded by library_load_next() (same as win32)
     *
     * The previous version is NOT unloaded, it is returned instead.
     * Other memory (e.g. log and profiler entries) may still reference strings or code of the previous version.
     *
     * @param Library*          lib         Library
     * @param LibraryHandle     handle      New version
     * @param void* const*      functions   Functions of the new version (lib->function_count)
     * @param uint64            last_load   Modification time of the new version
     *
     * @return LibraryHandle Previous version
     */
    inline
    LibraryHandle library_swap(
        Library* const __restrict lib,
        LibraryHandle handle,
        void* const* const __restrict functions,
        uint64 last_load
    ) NO_EXCEPT
    {
        LibraryHandle const previous = lib->handle;

        memcpy(lib->functions, functions, sizeof(void *) * lib->function_count);
        lib->handle = handle;
        lib->last_load = last_load;
        lib->is_valid = true;

        return previous;
    }
#endif

#endif
