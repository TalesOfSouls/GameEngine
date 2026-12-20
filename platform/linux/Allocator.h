/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_ALLOCATOR_H
#define COMS_PLATFORM_LINUX_ALLOCATOR_H

#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include "../../stdlib/Stdlib.h"
#include "../../log/DebugMemory.h"
#include "../../log/Stats.h"
#include "../../log/Log.h"

static int32 _page_size = 0;

struct platform_alloc_header {
    size_t reserved_size;
    size_t committed_size;
};

// Returns zeroed memory (anonymous mappings are zero filled)
inline
void* platform_alloc_aligned(
    size_t initial_size,
    size_t reserve_size = 0,
    int32 alignment = sizeof(void*)
) NO_EXCEPT
{
    ASSERT_TRUE((size_t) alignment >= sizeof(void*));

    if (!reserve_size) {
        reserve_size = initial_size;
    }

    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    reserve_size = ALIGN_UP(
        reserve_size + sizeof(platform_alloc_header) + sizeof(void*) + alignment,
        _page_size
    );

    initial_size = ALIGN_UP(
        initial_size + sizeof(platform_alloc_header) + sizeof(void*) + alignment,
        _page_size
    );

    ASSERT_TRUE(initial_size <= reserve_size);

    void* base = mmap(
        NULL,
        reserve_size,
        PROT_NONE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );
    ASSERT_TRUE(base != MAP_FAILED);

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect(base, initial_size, PROT_READ | PROT_WRITE);
    ASSERT_TRUE(protect_result == 0);

    platform_alloc_header* hdr = (platform_alloc_header *) base;
    hdr->reserved_size  = reserve_size;
    hdr->committed_size = initial_size;

    uintptr_t raw = (uintptr_t)base + sizeof(platform_alloc_header) + sizeof(void*);
    void* aligned = (void*)ALIGN_UP(raw, alignment);

    ((void**)aligned)[-1] = base;

    STATS_INCREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, initial_size);

    return aligned;
}

inline
bool platform_alloc_aligned_grow(void* aligned_ptr, size_t new_user_size) NO_EXCEPT
{
    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    void* base = ((void**)aligned_ptr)[-1];
    platform_alloc_header* hdr = (platform_alloc_header *) base;

    // The user memory starts behind the header + the alignment padding of the aligned pointer
    const size_t new_committed = ALIGN_UP(((uintptr_t) aligned_ptr - (uintptr_t) base) + new_user_size, _page_size);

    ASSERT_TRUE(new_committed > hdr->committed_size);
    ASSERT_TRUE(new_committed <= hdr->reserved_size);

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect(hdr, new_committed, PROT_READ | PROT_WRITE);
    ASSERT_TRUE(protect_result == 0);

    STATS_INCREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, new_committed - hdr->committed_size);

    hdr->committed_size = new_committed;
    LOG_3("[INFO] Grown aligned allocation to %n B", hdr->committed_size);

    return true;
}

inline
bool platform_alloc_aligned_shrink(void* aligned_ptr, size_t new_user_size) NO_EXCEPT
{
    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    void* base = ((void**)aligned_ptr)[-1];
    platform_alloc_header* hdr = (platform_alloc_header *) base;

    // The user memory starts behind the header + the alignment padding of the aligned pointer
    const size_t new_committed = ALIGN_UP(((uintptr_t) aligned_ptr - (uintptr_t) base) + new_user_size, _page_size);

    ASSERT_TRUE(new_committed < hdr->committed_size);

    const size_t delta = hdr->committed_size - new_committed;

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect((uint8_t*)hdr + new_committed, delta, PROT_NONE);
    ASSERT_TRUE(protect_result == 0);

    madvise(
        (uint8_t*)hdr + new_committed,
        delta,
        MADV_DONTNEED
    );

    hdr->committed_size = new_committed;
    STATS_DECREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, delta);

    return true;
}

// Same as platform/win32/Allocator.h
inline
bool platform_alloc_aligned_resize(void* aligned_ptr, size_t new_user_size) NO_EXCEPT
{
    ASSERT_TRUE(aligned_ptr);

    if (!_page_size) {
        _page_size = (int32) sysconf(_SC_PAGESIZE);
    }

    const void* const base = ((void **) aligned_ptr)[-1];
    const platform_alloc_header* const hdr = (const platform_alloc_header *) base;

    // The user memory starts behind the header + the alignment padding of the aligned pointer
    const size_t new_committed = ALIGN_UP(((uintptr_t) aligned_ptr - (uintptr_t) base) + new_user_size, _page_size);

    if (new_committed == hdr->committed_size) {
        return true;
    } else if (new_committed > hdr->committed_size) {
        return platform_alloc_aligned_grow(aligned_ptr, new_user_size);
    }

    return platform_alloc_aligned_shrink(aligned_ptr, new_user_size);
}

inline
void platform_aligned_free(void** aligned_ptr) NO_EXCEPT
{
    if (!aligned_ptr || !*aligned_ptr) {
        return;
    }

    // Base address stored just before aligned pointer
    void* base = ((void**)(*aligned_ptr))[-1];
    platform_alloc_header* hdr = (platform_alloc_header*)base;

    munmap(base, hdr->reserved_size);

    *aligned_ptr = NULL;
}

inline
void* platform_shared_alloc(
    int32* __restrict fd,
    const char* __restrict name,
    size_t initial_size,
    size_t reserve_size = 0
) NO_EXCEPT
{
    if (!reserve_size) {
        reserve_size = initial_size;
    }

    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    #if __ANDROID__
        // Android has no POSIX shared memory (shm_open) -> anonymous memory file
        // Other processes can only get it through the file descriptor (no lookup by name)
        *fd = memfd_create(name, MFD_CLOEXEC);
    #else
        *fd = shm_open(name, O_CREAT | O_RDWR, 0666);
    #endif
    ASSERT_TRUE(*fd != -1);

    reserve_size = ALIGN_UP(
        reserve_size + sizeof(platform_alloc_header),
        _page_size
    );
    initial_size = ALIGN_UP(
        initial_size + sizeof(platform_alloc_header),
        _page_size
    );

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 truncate_result = ftruncate(*fd, reserve_size);
    ASSERT_TRUE(truncate_result == 0);

    void* base = mmap(
        NULL,
        reserve_size,
        PROT_NONE,
        MAP_SHARED,
        *fd,
        0
    );
    ASSERT_TRUE(base != MAP_FAILED);

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect(base, initial_size, PROT_READ | PROT_WRITE);
    ASSERT_TRUE(protect_result == 0);

    platform_alloc_header* hdr = (platform_alloc_header *) base;
    hdr->reserved_size  = reserve_size;
    hdr->committed_size = initial_size;

    return (void*)((uintptr_t)base + sizeof(platform_alloc_header));
}

inline
bool platform_shared_alloc_grow(
    void* ptr,
    size_t new_size
) NO_EXCEPT
{
    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    platform_alloc_header* hdr = (platform_alloc_header*)((uintptr_t)ptr - sizeof(platform_alloc_header));

    const size_t new_committed = ALIGN_UP(new_size + sizeof(platform_alloc_header), _page_size);

    ASSERT_TRUE(new_committed > hdr->committed_size);
    ASSERT_TRUE(new_committed <= hdr->reserved_size);

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect(hdr, new_committed, PROT_READ | PROT_WRITE);
    ASSERT_TRUE(protect_result == 0);

    STATS_INCREMENT_BY_DEBUG(
        DEBUG_COUNTER_MEM_ALLOC,
        new_committed - hdr->committed_size
    );

    hdr->committed_size = new_committed;
    return true;
}

inline
bool platform_shared_alloc_shrink(
    void* ptr,
    size_t new_size
) NO_EXCEPT
{
    if (!_page_size) {
        _page_size = (int32)sysconf(_SC_PAGESIZE);
    }

    platform_alloc_header* hdr =
        (platform_alloc_header*)((uintptr_t)ptr - sizeof(platform_alloc_header));

    const size_t new_committed =
        ALIGN_UP(new_size + sizeof(platform_alloc_header), _page_size);

    ASSERT_TRUE(new_committed < hdr->committed_size);

    const size_t delta = hdr->committed_size - new_committed;

    // Not inside of ASSERT_TRUE: the assert (incl. its expression) is removed in release builds
    MAYBE_UNUSED const int32 protect_result = mprotect((uint8_t*)hdr + new_committed, delta, PROT_NONE);
    ASSERT_TRUE(protect_result == 0);

    madvise(
        (uint8_t*)hdr + new_committed,
        delta,
        MADV_DONTNEED
    );

    hdr->committed_size = new_committed;
    STATS_DECREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, delta);

    return true;
}

inline
void* platform_shared_open(int32* __restrict fd, const char* __restrict name, size_t size) NO_EXCEPT
{
    #if __ANDROID__
        // Android: no lookup by name (see platform_shared_alloc)
        PSEUDO_USE(name);
        *fd = -1;

        return NULL;
    #else
        *fd = shm_open(name, O_RDWR, 0666);
    #endif
    ASSERT_TRUE(*fd != -1);

    size = ALIGN_UP(size + sizeof(size_t), _page_size);

    void* shm_ptr = mmap(NULL, size, PROT_READ, MAP_SHARED, *fd, 0);
    ASSERT_TRUE(shm_ptr);
    LOG_3("[INFO] Shared opened %n B", size);

    *((size_t *) shm_ptr) = size;

    return (void *) ((uintptr_t) shm_ptr + sizeof(size_t));
}

inline
void platform_shared_free(int32 fd, const char* __restrict name, void** __restrict ptr) NO_EXCEPT
{
    if (!ptr || !*ptr) {
        return;
    }

    platform_alloc_header* hdr = (platform_alloc_header*)((uintptr_t)(*ptr) - sizeof(platform_alloc_header));

    munmap(hdr, hdr->reserved_size);

    *ptr = NULL;

    close(fd);

    #if __ANDROID__
        PSEUDO_USE(name);
    #else
        shm_unlink(name);
    #endif
}

FORCE_INLINE
void platform_shared_close(int32 fd) NO_EXCEPT
{
    close(fd);
}

#endif