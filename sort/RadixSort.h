/**
 * Radix sort for integer keys
 *
 * Doesn't compare the values -> the time only depends on the number of values. Faster than the comparison sorts for more
 * than a few hundred values, needs a scratch buffer. Stable: values with the same key keep their order.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SORT_RADIX_SORT_H
#define COMS_SORT_RADIX_SORT_H

#include "../stdlib/Stdlib.h"

/**
 * Sorts by the upper 16 bits of the values (ascending)
 *
 * The lower 16 bits are payload, e.g. the index of the element the key belongs to.
 *
 * @param uint32*   values  Values, sorted afterwards
 * @param uint32*   scratch Scratch memory (count values)
 * @param int32     count   Number of values
 *
 * @return void
 */
inline
void radixsort_key16(uint32* const __restrict values, uint32* const __restrict scratch, int32 count) NO_EXCEPT
{
    // One pass per byte, both histograms are counted at once
    uint32 offsets[2][256] = {};
    for (int32 i = 0; i < count; ++i) {
        ++offsets[0][(values[i] >> 16) & 0xFF];
        ++offsets[1][values[i] >> 24];
    }

    uint32 sum[2] = {};
    for (int32 i = 0; i < 256; ++i) {
        for (int32 pass = 0; pass < 2; ++pass) {
            const uint32 first = sum[pass];
            sum[pass] += offsets[pass][i];
            offsets[pass][i] = first;
        }
    }

    for (int32 i = 0; i < count; ++i) {
        scratch[offsets[0][(values[i] >> 16) & 0xFF]++] = values[i];
    }
    for (int32 i = 0; i < count; ++i) {
        values[offsets[1][scratch[i] >> 24]++] = scratch[i];
    }
}

#endif
