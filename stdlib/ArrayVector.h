/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_ARRAY_VECTOR_H
#define COMS_STDLIB_ARRAY_VECTOR_H

#include "Stdlib.h"
#include "../memory/BufferMemory.cpp"

template<typename T>
struct ArrayVector {
    int32 capacity;
    int32 max_capacity;
    int32 count;
    T* elements;
};

// This allows us to create a vector in global space without separate allocation
template<typename T, int32 N>
struct FixedArrayVector {
    T elements_storage[N];
    ArrayVector<T> view;

    FixedArrayVector() : view{ N, N, 0, elements_storage } {}
};

template<typename T>
FORCE_INLINE
void array_vector_alloc(ArrayVector<T>* vec, int capacity, int max_capacity, int alignment = sizeof(size_t)) NO_EXCEPT
{
    ASSERT_TRUE(capacity);
    ASSERT_TRUE(max_capacity >= capacity);

    vec->capacity = capacity;
    vec->max_capacity = max_capacity;
    vec->count = 0;
    vec->elements = (T *) platform_alloc_aligned(capacity * sizeof(T), max_capacity * sizeof(T), alignment);
}

template<typename T>
FORCE_INLINE
void array_vector_free(ArrayVector<T>* vec) NO_EXCEPT
{
    platform_aligned_free((void **) &vec->elements);
    vec->capacity = 0;
    vec->max_capacity = 0;
    vec->count = 0;
}

template<typename T>
FORCE_INLINE
void array_vector_init(ArrayVector<T>* vec, BufferMemory* buf, int capacity, int alignment = sizeof(size_t)) NO_EXCEPT
{
    ASSERT_TRUE(capacity);

    vec->capacity = capacity;
    vec->max_capacity = capacity;
    vec->count = 0;
    vec->elements = (T *) memory_get(buf, capacity * sizeof(T), alignment);
}

template<typename T>
FORCE_INLINE
void array_vector_insert(ArrayVector<T>* vec, const T& element) NO_EXCEPT
{
    vec->elements[vec->count++] = element;
}

template<typename T>
FORCE_INLINE
T& array_vector_reserve_one(ArrayVector<T>* vec) NO_EXCEPT
{
    return vec->elements[vec->count++];
}

template<typename T>
FORCE_INLINE
T* array_vector_reserve(ArrayVector<T>* vec, int32 count) NO_EXCEPT
{
    T* v = &vec->elements[vec->count];
    vec->count += count;

    return v;
}

template<typename T>
FORCE_INLINE
void array_vector_insert(ArrayVector<T>* __restrict vec, const T* __restrict element) NO_EXCEPT
{
    memcpy(vec->elements + vec->count, element, sizeof(T));
    ++vec->count;
}

template<typename T>
FORCE_INLINE
void array_vector_insert(ArrayVector<T>* __restrict vec, const T* __restrict element, int count) NO_EXCEPT
{
    memcpy(vec->elements + vec->count, element, count * sizeof(T));
    vec->count += count;
}

template<typename T>
FORCE_INLINE
bool array_vector_insert_safe(ArrayVector<T>* vec, T element) NO_EXCEPT
{
    if (vec->count >= vec->capacity) {
        return false;
    }

    vec->elements[vec->count++] = element;

    return true;
}

template<typename T>
FORCE_INLINE
bool array_vector_insert_safe(ArrayVector<T>* __restrict vec, const T* __restrict element) NO_EXCEPT
{
    if (vec->count >= vec->capacity) {
        return false;
    }

    memcpy(vec->elements + vec->count, element, sizeof(T));
    ++vec->count;

    return true;
}

template<typename T>
FORCE_INLINE
bool array_vector_insert_safe(ArrayVector<T>* __restrict vec, const T* __restrict element, int count) NO_EXCEPT
{
    if (vec->count + count > vec->capacity) {
        return false;
    }

    memcpy(vec->elements + vec->count, element, count * sizeof(T));
    vec->count += count;

    return true;
}

template<typename T>
FORCE_INLINE
T array_vector_get(ArrayVector<T>* const vec, int index) NO_EXCEPT
{
    return vec->elements[index];
}

template<typename T>
FORCE_INLINE
void array_vector_reset(ArrayVector<T>* const vec) NO_EXCEPT
{
    vec->count = 0;
}

template<typename T>
CONSTEXPR FORCE_INLINE
bool array_vector_has_value(const ArrayVector<T>* const vec, T value) NO_EXCEPT
{
    for (int i = 0; i < vec->count; ++i) {
        if (vec->elements[i] == value) {
            return true;
        }
    }

    return false;
}

template<typename T>
FORCE_INLINE
void array_vector_remove_value(ArrayVector<T>* vec, T value) NO_EXCEPT
{
    int32 i = 0;
    while (i < vec->count) {
        if (vec->elements[i] != value) {
            ++i;

            continue;
        }

        // Move elements after the found element forward
        if (i < vec->count - 1) {
            memmove(vec->elements + i, vec->elements + i + 1, sizeof(T) * (vec->count - i - 1));
        }

        --vec->count;
    }
}

template<typename T>
FORCE_INLINE
void array_vector_remove_index(ArrayVector<T>* vec, int32 index) NO_EXCEPT
{
    // Move elements after the found element forward
    if (index < vec->count - 1) {
        memmove(vec->elements + index, vec->elements + index + 1, sizeof(T) * (vec->count - index - 1));
    }

    --vec->count;
}

#define array_vector_iterate_start(vec, element_ptr) {   \
    for (int _i = 0; _i < vec.count; ++_i) {                 \
        element_ptr = vec.elements + _i;

#define array_vector_iterate_ptr_start(vec, element_ptr) {   \
    for (int _i = 0; _i < vec->count; ++_i) {                 \
        element_ptr = vec->elements + _i;

#define array_vector_iterate_end }}

#endif