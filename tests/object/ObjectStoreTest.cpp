#include "../TestFramework.h"
#include "../../object/ObjectStore.h"

/**
 * Tests for the regions of the objects: slots, files, streaming, moving window
 */

struct ObjectStoreTestAction {
    f32 value;
};

static void object_store_test_clamp(void* action) {
    ObjectStoreTestAction* const a = (ObjectStoreTestAction *) action;
    a->value = oms_min(a->value, 5.0f);
}

struct ObjectStoreTestData {
    ObjectStore store;
    ObjectSaveBatch batch;
    byte* memory;
};

static const char* const OBJECT_STORE_TEST_DIRECTORY = "build/tmp/object_store_test";

// A failed run can leave files that would be loaded by the next one
static void object_store_test_files_delete() {
    for (int32 z = -4; z < 4; ++z)
    for (int32 x = -4; x < 4; ++x) {
        char path[PATH_MAX_LENGTH];
        object_region_path_absolute(OBJECT_STORE_TEST_DIRECTORY, x, z, path);
        if (file_exists(path)) {
            file_delete(path);
        }
    }
}

// 4 x 4 regions with 10 units around the origin
static void object_store_test_create(ObjectStoreTestData* const test, int32 absolute_x) {
    CONSTEXPR int32 CAPACITY = 64;
    CONSTEXPR int32 REGIONS = 16;
    const uint32 action_size = (uint32) sizeof(ObjectStoreTestAction);
    const size_t store_size = object_store_memory_size(CAPACITY, REGIONS);
    const size_t list_size = list_pool_memory_size(action_size, 32, 128);

    test->memory = (byte *) calloc(1, store_size + list_size + object_save_batch_memory_size(CAPACITY, REGIONS, action_size, 128) + 64);
    byte* const memory = (byte *) ALIGN_UP((uintptr_t) test->memory, 64);
    object_store_init(&test->store, memory, CAPACITY, REGIONS, 5, 1);
    list_pool_init(&test->store.actions, memory + store_size, action_size, 32, 128, 16);
    list_pool_root_add(&test->store.actions, &test->store.objects[0].actions, (uint32) sizeof(MapObject), CAPACITY);
    object_save_batch_init(&test->batch, memory + store_size + list_size, &test->store);
    test->store.action_clamp = object_store_test_clamp;

    const ObjectRegionWindow window = { 4, 4, 16, -2, -2, absolute_x, -2, 10.0f, 0.5f };
    object_store_open(&test->store, OBJECT_STORE_TEST_DIRECTORY, 1, &window);
}

static uint64 object_store_test_add(ObjectStore* const store, f32 x, f32 z) {
    const f32 position[3] = { x, 1.0f, z };
    MapObject object;
    map_object_init(&object, 1, position, 0.0f);

    return object_store_add(store, &object)->id;
}

static void test_object_store_regions() {
    object_store_test_files_delete();

    ObjectStoreTestData test;
    object_store_test_create(&test, -2);
    ObjectStore* const store = &test.store;

    // The border of a region is half a unit in front of its origin, positions outside belong to the outer regions
    const f32 inside[3] = { -0.4f, 0.0f, 0.0f };
    const f32 before[3] = { -0.6f, 0.0f, 0.0f };
    const f32 outside[3] = { 500.0f, 0.0f, -500.0f };
    TEST_EQUALS(object_region_index(&store->window, inside), 2 * 4 + 2);
    TEST_EQUALS(object_region_index(&store->window, before), 2 * 4 + 1);
    TEST_EQUALS(object_region_index(&store->window, outside), 3);
    TEST_EQUALS_WITH_DELTA(object_region_distance2(&store->window, 2 * 4 + 2, -3.5f, 5.0f), 9.0f, 0.001f);
    TEST_EQUALS(object_region_distance2(&store->window, 2 * 4 + 2, 5.0f, 5.0f), 0.0f);

    // An update moves the object into its new region
    const uint64 id = object_store_test_add(store, 5.0f, 5.0f);
    const uint64 other = object_store_test_add(store, 6.0f, 5.0f);
    TEST_NOT_EQUALS(id, other);
    MapObject object = store->objects[object_store_find(store, id)];
    object.position[0] = -5.0f;
    TEST_TRUE(object_store_update(store, &object) != NULL);
    TEST_EQUALS(store->regions[2 * 4 + 1].count, 1);
    TEST_EQUALS(store->regions[2 * 4 + 2].count, 1);
    TEST_EQUALS((int32) store->slot_region[object_store_find(store, id)], 2 * 4 + 1);

    int32 regions[16];
    TEST_EQUALS(object_store_regions_near(store, 5.0f, 5.0f, 1.0f, regions), 1);
    TEST_EQUALS(object_store_regions_near(store, 5.0f, 5.0f, 8.0f, regions), 2);

    // The nearest region is first
    TEST_EQUALS(regions[0], 2 * 4 + 2);
    TEST_EQUALS(regions[1], 2 * 4 + 1);
    TEST_EQUALS(object_store_regions_near(store, -5.0f, 5.0f, 8.0f, regions), 2);
    TEST_EQUALS(regions[0], 2 * 4 + 1);

    TEST_TRUE(object_store_remove(store, id, &object));
    TEST_EQUALS(object_store_find(store, id), -1);
    TEST_EQUALS(store->count, 1);

    // The pool is full
    int32 added = 0;
    const f32 position[3] = {};
    map_object_init(&object, 1, position, 0.0f);
    while (added < 1000 && object_store_add(store, &object)) {
        ++added;
    }
    TEST_EQUALS(added, store->capacity - 1);

    free(test.memory);
}

static void test_object_store_files() {
    object_store_test_files_delete();

    ObjectStoreTestData test;
    object_store_test_create(&test, -2);
    ObjectStore* const store = &test.store;

    const uint64 id = object_store_test_add(store, 5.0f, 5.0f);
    const uint64 far_id = object_store_test_add(store, -15.0f, 5.0f);
    const ObjectStoreTestAction actions[2] = { { 3.0f }, { 100.0f } };
    MapObject object = store->objects[object_store_find(store, id)];
    object.actions = list_pool_create(&store->actions, actions, 2);
    object_store_update(store, &object);

    TEST_TRUE(object_store_is_dirty(store));
    TEST_EQUALS(object_store_snapshot(store, &test.batch), 2);
    TEST_TRUE(object_save_batch_write(&test.batch));
    TEST_FALSE(object_store_is_dirty(store));
    free(test.memory);

    // The window is one region further to the right, the files keep their position in the whole map
    object_store_test_create(&test, -1);
    TEST_TRUE(object_store_stream(store, -5.0f, 5.0f, 1.0f, 2.0f, 0.5f, true) > 0);
    int32 slot = object_store_find(store, id);
    TEST_TRUE(slot >= 0);
    TEST_EQUALS(store->objects[slot].position[0], -5.0f);
    TEST_EQUALS(store->next_id, id + 1);

    // The loaded list was corrected
    int32 count;
    const ObjectStoreTestAction* const loaded = (const ObjectStoreTestAction *) list_pool_get(&store->actions, store->objects[slot].actions, &count);
    TEST_EQUALS(count, 2);
    TEST_EQUALS(loaded[0].value, 3.0f);
    TEST_EQUALS(loaded[1].value, 5.0f);

    // Nothing to do without a movement, far regions are unloaded
    TEST_EQUALS(object_store_stream(store, -5.0f, 5.0f, 1.0f, 2.0f, 0.5f, true), 0);
    TEST_TRUE(object_store_stream(store, 15.0f, 5.0f, 1.0f, 2.0f, 0.5f, true) > 0);
    TEST_EQUALS(object_store_find(store, id), -1);
    free(test.memory);

    // The window moves one region to the left: the object keeps its slot + gets a new local position
    object_store_test_create(&test, -2);
    object_store_stream(store, 5.0f, 5.0f, 1.0f, 2.0f, 0.5f, true);
    slot = object_store_find(store, id);
    TEST_TRUE(object_store_shift_clean(store, -1, 0));
    object_store_shift(store, -1, 0);
    TEST_EQUALS(object_store_find(store, id), slot);
    TEST_EQUALS(store->objects[slot].position[0], 15.0f);
    TEST_EQUALS((int32) store->slot_region[slot], object_region_index(&store->window, store->objects[slot].position));
    TEST_EQUALS(store->regions[store->slot_region[slot]].first, slot);

    // Empty regions have no file, the far object was in the first region of the window
    object_store_remove(store, id, NULL);
    const f32 far_position[3] = { -5.0f, 0.0f, 5.0f };
    object_store_require(store, far_position);
    TEST_TRUE(object_store_remove(store, far_id, NULL));
    TEST_EQUALS(object_store_snapshot(store, &test.batch), 2);
    TEST_TRUE(object_save_batch_write(&test.batch));
    for (int32 i = 0; i < test.batch.region_count; ++i) {
        char path[PATH_MAX_LENGTH];
        object_region_path(store, test.batch.regions[i].region, path);
        TEST_FALSE(file_exists(path));
    }
    free(test.memory);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main ObjectStoreTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_object_store_regions);
    TEST_RUN(test_object_store_files);

    TEST_FINALIZE();

    return 0;
}
