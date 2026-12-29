#pragma once
#ifndef COMS_SORT_QUICK_SORT_H
#define COMS_SORT_QUICK_SORT_H

#include "../stdlib/Stdlib.h"
#include "../utils/Utils.h"
#include "SortDefine.h"

/**
 * Median of three values
 *
 * Used as pivot, the last value would be the worst possible pivot for (almost) sorted arrays.
 *
 * @param char*             a       First value
 * @param char*             b       Second value
 * @param char*             c       Third value
 * @param SortCompareFunc   compare Compare function
 *
 * @return char* a, b or c
 */
inline
char* quicksort_median(char* a, char* b, char* c, SortCompareFunc compare) NO_EXCEPT
{
    if (compare(a, b) < 0) {
        if (compare(b, c) < 0) {
            return b;
        }

        return compare(a, c) < 0 ? c : a;
    }

    if (compare(a, c) < 0) {
        return a;
    }

    return compare(b, c) < 0 ? c : b;
}

size_t quicksort_partition(void* arr, size_t size, size_t low, size_t high, SortCompareFunc compare) NO_EXCEPT
{
    char* base = (char*) arr;
    char* const pivot = base + high * size;

    // The partition loop expects the pivot at the end
    char* const median = quicksort_median(base + low * size, base + (low + ((high - low) >> div_pow2(2))) * size, pivot, compare);
    if (median != pivot) {
        intrin_swap_memory(median, pivot, size);
    }

    size_t i = low;

    for (size_t j = low; j < high; ++j) {
        if (compare(base + j * size, pivot) < 0) {
            intrin_swap_memory(base + i * size, base + j * size, size);
            ++i;
        }
    }

    intrin_swap_memory(base + i * size, pivot, size);

    return i;
}

void quicksort(void* arr, size_t size, size_t low, size_t high, SortCompareFunc compare) NO_EXCEPT
{
    if (low < high) {
        size_t pi = quicksort_partition(arr, size, low, high, compare);

        if (pi > 0) {
            // Sort the left subarray
            quicksort(arr, size, low, pi - 1, compare);
        }

        // Sort the right subarray
        quicksort(arr, size, pi + 1, high, compare);
    }
}

size_t quicksort_partition_small(void* arr, size_t size, size_t low, size_t high, SortCompareFunc compare) NO_EXCEPT
{
    char* base = (char*) arr;
    char* const pivot = base + high * size;

    // The partition loop expects the pivot at the end
    char* const median = quicksort_median(base + low * size, base + (low + ((high - low) >> div_pow2(2))) * size, pivot, compare);
    if (median != pivot) {
        swap_memory(median, pivot, size);
    }

    size_t i = low;

    for (size_t j = low; j < high; ++j) {
        if (compare(base + j * size, pivot) < 0) {
            swap_memory(base + i * size, base + j * size, size);
            ++i;
        }
    }

    swap_memory(base + i * size, pivot, size);
    return i;
}

void quicksort_small(void* arr, size_t size, size_t low, size_t high, SortCompareFunc compare) NO_EXCEPT
{
    if (low < high) {
        size_t pi = quicksort_partition_small(arr, size, low, high, compare);

        if (pi > 0) {
            // Sort the left subarray
            quicksort_small(arr, size, low, pi - 1, compare);
        }

        // Sort the right subarray
        quicksort_small(arr, size, pi + 1, high, compare);
    }
}

#endif