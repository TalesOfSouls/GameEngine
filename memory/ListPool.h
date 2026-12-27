/**
 * Pool of lists with a different number of elements, an owner only stores the 2 byte handle of its list
 *
 * All lists are stored one after another -> the elements of a list are one contiguous block of memory.
 *
 * A list is never changed: every edit creates a new list and the owner gets its handle. Copies of the owner (e.g. an undo
 * history) keep the old handle and need no copy of the elements.
 * If the pool is full the lists that aren't used anymore are removed. A list is used as long as its handle is part of a
 * registered array (list_pool_root_add()).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MEMORY_LIST_POOL_H
#define COMS_MEMORY_LIST_POOL_H

#include "../stdlib/Stdlib.h"

// Arrays that can contain handles
#define LIST_POOL_ROOTS_MAX 8

struct ListPoolEntry {
    // First element in the active buffer
    uint32 first;

    // 0 = free
    uint32 count;
};

// Handles in an array of structs
struct ListPoolRoot {
    const byte* handles;
    uint32 stride;
    uint32 count;
};

struct ListPool {
    // Bytes per element
    uint32 element_size;

    // Max. elements of a single list + of all lists
    uint32 list_max;
    uint32 capacity;

    // Handle = index, 0 is never used
    uint32 entry_count;
    ListPoolEntry* entries;

    // Scratch of the collection, one per entry
    bool* is_used;

    // The search for a free list starts here
    uint32 entry_next;

    int32 root_count;
    ListPoolRoot roots[LIST_POOL_ROOTS_MAX];

    // The used lists are copied into the other buffer if this one is full
    int32 active;
    uint32 used;
    byte* elements[2];
};

/**
 * Memory of a pool
 *
 * @param uint32 element_size   Bytes per element
 * @param uint32 entry_count    Max. number of lists + 1
 * @param uint32 capacity       Max. elements of all lists
 *
 * @return size_t
 */
inline
size_t list_pool_memory_size(uint32 element_size, uint32 entry_count, uint32 capacity) NO_EXCEPT
{
    return ALIGN_UP(sizeof(ListPoolEntry) * entry_count, 64)
        + ALIGN_UP(sizeof(bool) * entry_count, 64)
        + 2 * ALIGN_UP((size_t) element_size * capacity, 64);
}

/**
 * Removes all lists, the registered arrays stay
 *
 * @param ListPool* pool Pool
 *
 * @return void
 */
inline
void list_pool_clear(ListPool* const pool) NO_EXCEPT
{
    memset(pool->entries, 0, sizeof(ListPoolEntry) * pool->entry_count);
    pool->entry_next = 1;
    pool->used = 0;
}

/**
 * Initializes an empty pool
 *
 * @param ListPool* pool            Pool
 * @param byte*     memory          list_pool_memory_size() bytes (64 byte aligned)
 * @param uint32    element_size    Bytes per element
 * @param uint32    entry_count     Max. number of lists + 1
 * @param uint32    capacity        Max. elements of all lists
 * @param uint32    list_max        Max. elements of a single list
 *
 * @return void
 */
inline
void list_pool_init(
    ListPool* const __restrict pool, byte* __restrict memory,
    uint32 element_size, uint32 entry_count, uint32 capacity, uint32 list_max
) NO_EXCEPT
{
    // The handles have 16 bit
    ASSERT_TRUE(entry_count > 1 && entry_count <= UINT16_MAX + 1U);

    *pool = {};
    pool->element_size = element_size;
    pool->list_max = list_max;
    pool->capacity = capacity;
    pool->entry_count = entry_count;

    pool->entries = (ListPoolEntry *) memory;
    memory += ALIGN_UP(sizeof(ListPoolEntry) * entry_count, 64);
    pool->is_used = (bool *) memory;
    memory += ALIGN_UP(sizeof(bool) * entry_count, 64);
    pool->elements[0] = memory;
    memory += ALIGN_UP((size_t) element_size * capacity, 64);
    pool->elements[1] = memory;

    list_pool_clear(pool);
}

/**
 * Registers an array that contains handles, only lists with a registered handle survive a full pool
 *
 * @param ListPool*     pool    Pool
 * @param const uint16* handles Handle of the first element
 * @param uint32        stride  Size of an element
 * @param uint32        count   Number of elements
 *
 * @return void
 */
inline
void list_pool_root_add(ListPool* const pool, const uint16* const handles, uint32 stride, uint32 count) NO_EXCEPT
{
    ASSERT_TRUE(pool->root_count < LIST_POOL_ROOTS_MAX);
    pool->roots[pool->root_count++] = { (const byte *) handles, stride, count };
}

/**
 * Elements of a list
 *
 * The pointer is valid until the next list is created.
 *
 * @param const ListPool*   pool    Pool
 * @param uint16            handle  Handle, 0 = no list
 * @param int32*            count   Output: number of elements
 *
 * @return const void* NULL if there are no elements
 */
FORCE_INLINE
const void* list_pool_get(const ListPool* const pool, uint16 handle, int32* const count) NO_EXCEPT
{
    if (!handle || handle >= pool->entry_count || !pool->entries[handle].count) {
        *count = 0;

        return NULL;
    }

    *count = (int32) pool->entries[handle].count;

    return pool->elements[pool->active] + (size_t) pool->entries[handle].first * pool->element_size;
}

/**
 * Removes the lists that aren't used anymore and closes the gaps
 *
 * @param ListPool* pool Pool
 *
 * @return void
 */
inline
void list_pool_collect(ListPool* const pool) NO_EXCEPT
{
    memset(pool->is_used, 0, sizeof(bool) * pool->entry_count);
    for (int32 i = 0; i < pool->root_count; ++i) {
        const ListPoolRoot* const root = &pool->roots[i];
        for (uint32 j = 0; j < root->count; ++j) {
            uint16 handle;
            memcpy(&handle, root->handles + (size_t) j * root->stride, sizeof(handle));
            if (handle < pool->entry_count) {
                pool->is_used[handle] = true;
            }
        }
    }

    const byte* const source = pool->elements[pool->active];
    byte* const target = pool->elements[pool->active ^ 1];
    uint32 used = 0;

    for (uint32 i = 1; i < pool->entry_count; ++i) {
        ListPoolEntry* const entry = &pool->entries[i];
        if (!pool->is_used[i]) {
            entry->count = 0;
        }

        if (!entry->count) {
            continue;
        }

        memcpy(
            target + (size_t) used * pool->element_size,
            source + (size_t) entry->first * pool->element_size,
            (size_t) entry->count * pool->element_size
        );
        entry->first = used;
        used += entry->count;
    }

    pool->active ^= 1;
    pool->used = used;
}

/**
 * Searches a free list
 *
 * @param ListPool* pool Pool
 *
 * @return uint16 Handle, 0 = all lists are used
 */
static inline
uint16 list_pool_entry_free(ListPool* const pool) NO_EXCEPT
{
    for (uint32 i = 1; i < pool->entry_count; ++i) {
        const uint32 handle = pool->entry_next;
        pool->entry_next = handle + 1 < pool->entry_count ? handle + 1 : 1;

        if (!pool->entries[handle].count) {
            return (uint16) handle;
        }
    }

    return 0;
}

/**
 * Creates a list, the caller has to put the handle into a registered array before the next list is created
 *
 * @param ListPool*     pool        Pool
 * @param const void*   elements    Elements (not part of the pool), NULL = the list is zeroed
 * @param int32         count       Number of elements
 *
 * @return uint16 Handle, 0 = no elements or the pool is full
 */
inline
uint16 list_pool_create(ListPool* const __restrict pool, const void* const __restrict elements, int32 count) NO_EXCEPT
{
    if (count <= 0 || (uint32) count > pool->list_max) {
        return 0;
    }

    uint16 handle = pool->used + (uint32) count <= pool->capacity ? list_pool_entry_free(pool) : (uint16) 0;
    if (!handle) {
        list_pool_collect(pool);
        handle = pool->used + (uint32) count <= pool->capacity ? list_pool_entry_free(pool) : (uint16) 0;
    }

    if (!handle) {
        return 0;
    }

    byte* const target = pool->elements[pool->active] + (size_t) pool->used * pool->element_size;
    if (elements) {
        memcpy(target, elements, (size_t) pool->element_size * count);
    } else {
        memset(target, 0, (size_t) pool->element_size * count);
    }

    pool->entries[handle] = { pool->used, (uint32) count };
    pool->used += (uint32) count;

    return handle;
}

#endif
