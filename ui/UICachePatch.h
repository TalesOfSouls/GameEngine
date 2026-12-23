/**
 * What an ui_cache() changed in its output (vertices + indices)
 *
 * The application only copies/uploads the changed ranges. The changed elements are usually spread over the whole
 * output (e.g. a label at the start and the cursor at the end), several ranges avoid copying everything in between.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_CACHE_PATCH_H
#define COMS_UI_CACHE_PATCH_H

#include "../stdlib/Stdlib.h"

// Max. changed ranges per patch (vertices and indices each)
// More ranges copy/upload less unchanged data but every range is its own copy + buffer flush.
// If a patch has more changes than ranges, the ranges with the smallest gap between them are merged.
#define UI_CACHE_PATCH_RANGES 4

// Ranges with fewer unchanged vertices/indices between them are always merged, copying them is cheaper than another range
#define UI_CACHE_PATCH_MERGE_GAP 64

static_assert(UI_CACHE_PATCH_RANGES > 0, "A patch needs at least one range");

// [start, end)
struct UICacheRange {
    int32 start;
    int32 end;
};

struct UICachePatch {
    // true = everything changed, the ranges are not used
    bool full;

    // 0 = nothing changed
    int32 vertex_range_count;
    int32 index_range_count;

    // Not sorted, they never overlap
    UICacheRange vertex_ranges[UI_CACHE_PATCH_RANGES];
    UICacheRange index_ranges[UI_CACHE_PATCH_RANGES];
};

/**
 * Adds a changed range, it is merged with the ranges it overlaps or almost touches
 *
 * @param UICacheRange* ranges  Changed ranges
 * @param int32*        count   Amount of ranges
 * @param int32         start   Start of the changed range
 * @param int32         end     End of the changed range (exclusive), nothing happens if the range is empty
 */
inline
void ui_cache_range_add(
    UICacheRange ranges[UI_CACHE_PATCH_RANGES], int32* const count,
    int32 start, int32 end
) NO_EXCEPT
{
    if (start >= end) {
        return;
    }

    UICacheRange range = {start, end};
    while (true) {
        // Closest range
        int32 closest = -1;
        int32 closest_gap = INT32_MAX;
        for (int32 i = 0; i < *count; ++i) {
            // Negative = overlapping
            const int32 gap = oms_max(range.start, ranges[i].start) - oms_min(range.end, ranges[i].end);
            if (gap < closest_gap) {
                closest_gap = gap;
                closest = i;
            }
        }

        if (closest < 0 || (closest_gap > UI_CACHE_PATCH_MERGE_GAP && *count < UI_CACHE_PATCH_RANGES)) {
            ranges[(*count)++] = range;

            return;
        }

        // The merged range replaces the old one, it might reach other ranges now
        range.start = oms_min(range.start, ranges[closest].start);
        range.end = oms_max(range.end, ranges[closest].end);
        ranges[closest] = ranges[--(*count)];
    }
}

#endif
