/**
 * Tests for sort/Sort.h
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#include "../TestFramework.h"
#include "../../sort/Sort.h"

struct SortTestElement {
    uint32 key;
    uint32 index;
    uint32 payload;
};

#define SORT_TEST_COUNT 3000

static SortTestElement _sort_test_values[SORT_TEST_COUNT];

enum SortTestOrder : int32 {
    SORT_TEST_ORDER_SORTED,
    SORT_TEST_ORDER_REVERSED,
    SORT_TEST_ORDER_RANDOM,
    SORT_TEST_ORDER_DUPLICATES,
    SORT_TEST_ORDER_TWO_RUNS,
    SORT_TEST_ORDER_COUNT,
};

static int32 sort_test_compare(const void* __restrict a, const void* __restrict b) NO_EXCEPT
{
    const uint32 key_a = ((const SortTestElement *) a)->key;
    const uint32 key_b = ((const SortTestElement *) b)->key;

    return (key_a > key_b) - (key_a < key_b);
}

static void sort_test_fill(int32 order, int32 count)
{
    uint32 random = 12345;
    for (int32 i = 0; i < count; ++i) {
        random = random * 1664525U + 1013904223U;

        uint32 key = 0;
        switch (order) {
            case SORT_TEST_ORDER_SORTED: key = (uint32) i * 300; break;
            case SORT_TEST_ORDER_REVERSED: key = (uint32) (count - i) * 300; break;
            case SORT_TEST_ORDER_RANDOM: key = random >> 12; break;
            case SORT_TEST_ORDER_DUPLICATES: key = (random >> 12) % 7; break;
            case SORT_TEST_ORDER_TWO_RUNS: key = (uint32) i * 100 + ((i / 10) & 1) * 500000; break;
            default: break;
        }

        _sort_test_values[i] = { key, (uint32) i, key ^ (uint32) i };
    }
}

// Sorted + every element still exists exactly once
static bool sort_test_is_valid(int32 count)
{
    static bool found[SORT_TEST_COUNT];
    memset(found, 0, sizeof(found));

    for (int32 i = 0; i < count; ++i) {
        const SortTestElement* const value = &_sort_test_values[i];
        if (value->index >= (uint32) count || found[value->index] || value->payload != (value->key ^ value->index)) {
            return false;
        }
        found[value->index] = true;

        if (i > 0 && value[-1].key > value->key) {
            return false;
        }
    }

    return true;
}

static const int32 SORT_TEST_COUNTS[] = { 1, 2, 3, 15, 16, 17, 100, SORT_TEST_COUNT };

static void test_sort_introsort()
{
    for (int32 order = 0; order < SORT_TEST_ORDER_COUNT; ++order) {
        for (int32 i = 0; i < ARRAY_COUNT(SORT_TEST_COUNTS); ++i) {
            const int32 count = SORT_TEST_COUNTS[i];

            sort_test_fill(order, count);
            sort_introsort(_sort_test_values, count, sizeof(SortTestElement), sort_test_compare);
            TEST_TRUE(sort_test_is_valid(count));

            sort_test_fill(order, count);
            sort_introsort_small(_sort_test_values, count, sizeof(SortTestElement), sort_test_compare);
            TEST_TRUE(sort_test_is_valid(count));
        }
    }
}

static void test_sort_quicksort()
{
    for (int32 order = 0; order < SORT_TEST_ORDER_COUNT; ++order) {
        for (int32 i = 0; i < ARRAY_COUNT(SORT_TEST_COUNTS); ++i) {
            const int32 count = SORT_TEST_COUNTS[i];

            sort_test_fill(order, count);
            sort_quicksort(_sort_test_values, count, sizeof(SortTestElement), sort_test_compare);
            TEST_TRUE(sort_test_is_valid(count));

            sort_test_fill(order, count);
            sort_quicksort_small(_sort_test_values, count, sizeof(SortTestElement), sort_test_compare);
            TEST_TRUE(sort_test_is_valid(count));
        }
    }
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main SortSortTest
#endif

int main() {
    TEST_INIT(256);

    TEST_RUN(test_sort_introsort);
    TEST_RUN(test_sort_quicksort);

    TEST_FINALIZE();

    return 0;
}
