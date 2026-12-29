/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MEMORY_HEAP_H
#define COMS_MEMORY_HEAP_H

#include "../stdlib/Stdlib.h"
#include "../log/DebugMemory.h"
#include "BufferMemory.cpp"
#include "../system/Allocator.h"

struct Heap {
    byte* elements;
    byte* helper_mem;
    uint32 element_size;
    uint64 capacity;
    uint64 size;
    int32 (*compare) (const void*, const void*);
};

inline
void heap_alloc(
    Heap* heap,
    uint32 element_size,
    uint64 capacity, uint64 max_capacity,
    int32 (*compare)(const void*, const void*)
) {
    ASSERT_TRUE(element_size && capacity);

    // +1 element for the swap helper memory
    heap->elements = (byte *) platform_alloc_aligned(
        element_size * capacity + element_size,
        element_size * max_capacity + element_size,
        sizeof(size_t)
    );

    if (!heap->elements) {
        return;
    }

    heap->element_size = element_size;
    heap->capacity = capacity;
    heap->size = 0;
    heap->compare = compare;

    // WARNING: The helper memory is the element behind the last heap element,
    //          using a real element corrupts the heap
    heap->helper_mem = heap->elements + element_size * capacity;
}

inline
void heap_free(Heap* heap)
{
    DEBUG_MEMORY_DELETE((uintptr_t) heap->elements, heap->element_size * heap->capacity);
    platform_aligned_free((void **) &heap->elements);

    heap->helper_mem = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

inline
void heap_init(
    Heap* heap,
    BufferMemory* const buf,
    uint32 element_size,
    uint64 capacity,
    int32 (*compare)(const void*, const void*)
) {
    ASSERT_TRUE(element_size && capacity);

    // +1 element for the swap helper memory
    heap->elements = memory_get(buf, element_size * capacity + element_size, sizeof(size_t));
    if (!heap->elements) {
        return;
    }

    heap->element_size = element_size;
    heap->capacity = capacity;
    heap->size = 0;
    heap->compare = compare;
    heap->helper_mem = heap->elements + element_size * capacity;
}

inline
void heap_swap(void* a, void* b, uint32 size, void* helper_mem) {
    memcpy(helper_mem, a, size);
    memcpy(a, b, size);
    memcpy(b, helper_mem, size);
}

/**
 * Moves the free slot at index down until element fits and stores element there
 *
 * Only the children are copied up while we search the position, the element itself is copied once at the end.
 *
 * @param Heap*         heap        Heap
 * @param uint64        index       Free slot
 * @param const void*   element     Element to store, must not be one of the elements [index, size)
 */
static inline
void heap_sift_down(Heap* const heap, uint64 index, const void* const element) NO_EXCEPT
{
    const uint32 element_size = heap->element_size;
    byte* slot = heap->elements + index * element_size;

    while (true) {
        uint64 child_index = 2 * index + 1;
        if (child_index >= heap->size) {
            break;
        }

        byte* child = heap->elements + child_index * element_size;
        if (child_index + 1 < heap->size && heap->compare(child + element_size, child) > 0) {
            ++child_index;
            child += element_size;
        }

        if (heap->compare(child, element) <= 0) {
            break;
        }

        memcpy(slot, child, element_size);
        slot = child;
        index = child_index;
    }

    memcpy(slot, element, element_size);
}

// Same as heap_sift_down() but towards the root, element must not be part of the heap
static inline
void heap_sift_up(Heap* const heap, uint64 index, const void* const element) NO_EXCEPT
{
    const uint32 element_size = heap->element_size;
    byte* slot = heap->elements + index * element_size;

    while (index > 0) {
        index = (index - 1) >> div_pow2(2);
        byte* const parent = heap->elements + index * element_size;
        if (heap->compare(element, parent) <= 0) {
            break;
        }

        memcpy(slot, parent, element_size);
        slot = parent;
    }

    memcpy(slot, element, element_size);
}

// Restores the heap order after the element at index got smaller
inline
void heapify_down(Heap* heap, uint64 index) {
    memcpy(heap->helper_mem, heap->elements + index * heap->element_size, heap->element_size);
    heap_sift_down(heap, index, heap->helper_mem);
}

// Restores the heap order after the element at index got bigger
inline
void heapify_up(Heap* heap, uint64 index) {
    memcpy(heap->helper_mem, heap->elements + index * heap->element_size, heap->element_size);
    heap_sift_up(heap, index, heap->helper_mem);
}

inline
void heap_push(Heap* heap, const void* element) {
    if (heap->size >= heap->capacity) {
        return;
    }

    heap_sift_up(heap, heap->size, element);
    ++heap->size;
}

inline
void heap_pop(Heap* heap, void* out) {
    if (heap->size == 0) {
        return;
    }

    DEBUG_MEMORY_READ((uintptr_t) heap->elements, heap->element_size);

    memcpy(out, heap->elements, heap->element_size);
    --heap->size;

    // The last element fills the gap at the root, it's already outside of the heap at this point
    if (heap->size > 0) {
        heap_sift_down(heap, 0, heap->elements + heap->size * heap->element_size);
    }
}

inline
void* heap_peek(Heap* heap) {
    DEBUG_MEMORY_READ((uintptr_t) heap->elements, heap->element_size);

    return heap->elements;
}

#endif