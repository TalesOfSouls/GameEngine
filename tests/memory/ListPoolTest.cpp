#include "../TestFramework.h"
#include "../../memory/ListPool.h"

/**
 * Tests for lists of different lengths in one pool
 */

struct ListPoolTestElement {
    int32 id;
    f32 values[3];
};

static void test_list_pool() {
    CONSTEXPR uint32 CAPACITY = 1024;
    CONSTEXPR int32 LIST_MAX = 100;
    const uint32 element_size = (uint32) sizeof(ListPoolTestElement);
    byte* const memory = (byte *) calloc(1, list_pool_memory_size(element_size, 16, CAPACITY));

    ListPool pool;
    uint16 handles[2] = {};
    list_pool_init(&pool, memory, element_size, 16, CAPACITY, LIST_MAX);
    list_pool_root_add(&pool, handles, sizeof(uint16), ARRAY_COUNT(handles));

    static ListPoolTestElement elements[LIST_MAX + 1];
    for (int32 i = 0; i < ARRAY_COUNT(elements); ++i) {
        elements[i].id = i;
    }

    TEST_EQUALS((int32) list_pool_create(&pool, elements, 0), 0);
    TEST_EQUALS((int32) list_pool_create(&pool, elements, LIST_MAX + 1), 0);

    // The first list stays, the second one is replaced until the pool was full several times
    handles[0] = list_pool_create(&pool, elements + 7, 3);
    const uint16 first = handles[0];
    bool ok = first != 0;
    for (int32 i = 0; i < 100; ++i) {
        handles[1] = list_pool_create(&pool, elements, LIST_MAX);
        ok &= handles[1] != 0 && handles[1] != first;
    }
    TEST_TRUE(ok);

    int32 count;
    const void* list = list_pool_get(&pool, first, &count);
    TEST_EQUALS(count, 3);
    TEST_TRUE(memcmp(list, elements + 7, 3 * sizeof(ListPoolTestElement)) == 0);

    list = list_pool_get(&pool, handles[1], &count);
    TEST_EQUALS(count, LIST_MAX);
    TEST_TRUE(memcmp(list, elements, LIST_MAX * sizeof(ListPoolTestElement)) == 0);

    TEST_TRUE(list_pool_get(&pool, 0, &count) == NULL);
    TEST_EQUALS(count, 0);

    // Unused lists are removed
    handles[1] = 0;
    list_pool_collect(&pool);
    TEST_EQUALS(pool.used, (uint32) 3);

    free(memory);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main ListPoolTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_list_pool);

    TEST_FINALIZE();

    return 0;
}
