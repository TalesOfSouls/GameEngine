#include "../TestFramework.h"
#include "../../object/ObjectFar.h"

/**
 * Tests for the far objects: size limit, updated files, resident regions, copied regions
 */

static const char* const OBJECT_FAR_TEST_DIRECTORY = "build/tmp/object_far_test";

static void object_far_test_write(int32 x, uint64 revision, const MapObject* records, int32 count) {
    ObjectSaveBatch batch = {};
    sprintf_fast(batch.directory, (int32) sizeof(batch.directory), "%s", OBJECT_FAR_TEST_DIRECTORY);
    batch.file_version = 1;
    batch.records = (MapObject *) records;

    ObjectSaveRegion region = {};
    region.region_x = x;
    region.count = count;
    region.revision = revision;
    TEST_TRUE(object_region_write(&batch, &region));
}

static MapObject object_far_test_object(uint64 id, f32 scale) {
    const f32 position[3] = { 10.0f, 1.0f, 20.0f };
    MapObject object;
    map_object_init(&object, 1, position, 0.0f);
    object.id = id;
    object.scale[0] = object.scale[1] = object.scale[2] = scale;

    return object;
}

static bool object_far_test_update(ObjectFar* const objects, const ObjectStore* const store, f32 x) {
    if (!object_far_prepare(objects, store, x, 10.0f, 4000.0f, 384.0f)) {
        return false;
    }

    object_far_build(objects);
    objects->running.store(2);
    object_far_publish(objects);

    return true;
}

static void test_object_far() {
    // Visible up to 500 (always too small for region 8), 1500, 5000
    MapObject records[3] = {
        object_far_test_object(1, 1.0f), object_far_test_object(2, 3.0f), object_far_test_object(3, 10.0f)
    };
    records[1].section_colors[2] = 0x123456 | MAP_OBJECT_SECTION_COLOR_SET;
    object_far_test_write(0, 1, records, 3);
    object_far_test_write(2, 1, records, 3);
    object_far_test_write(8, 1, records, 3);
    object_far_test_write(14, 1, records, 3);

    // Window of 4 x 4 regions around the origin, only region 2 (outside of the window) and farther ones are far
    ObjectStore* const store = (ObjectStore *) calloc(1, sizeof(ObjectStore));
    ObjectRegion regions[16] = {};
    store->regions = regions;
    store->file_version = 1;
    store->window = { 4, 4, 16, -2, -2, -2, -2, 256.0f, 0.25f };
    sprintf_fast(store->directory, (int32) sizeof(store->directory), "%s", OBJECT_FAR_TEST_DIRECTORY);

    ObjectFar* const objects = (ObjectFar *) calloc(1, sizeof(ObjectFar));
    byte* const memory = (byte *) calloc(1, object_far_memory_size(64, 8, 2) + 64);
    object_far_init(objects, (byte *) ALIGN_UP((uintptr_t) memory, 64), 64, 8, 2);
    objects->type_distances[1] = 500.0f;

    TEST_TRUE(object_far_test_update(objects, store, 10.0f));
    const ObjectFarSet* set = &objects->sets[objects->published];

    // Always resident
    TEST_TRUE(object_far_region(set, 0, 0) == NULL);

    // ~500 away: everything that can be visible from the margin, ~2040 away: only the largest object
    const ObjectFarRegion* region = object_far_region(set, 2, 0);
    TEST_TRUE(region != NULL);
    TEST_EQUALS(region->count, 3);
    region = object_far_region(set, 8, 0);
    TEST_EQUALS(region->count, 2);
    region = object_far_region(set, 14, 0);
    TEST_EQUALS(region->count, 1);
    TEST_EQUALS(set->instances[region->first].seed, (uint32) (records[2].id * 2654435761ULL));
    TEST_EQUALS_WITH_DELTA(set->instances[region->first].position[0], 10.0f, 0.001f);

    // Nearest region first, nothing to do without a movement
    TEST_EQUALS(object_far_region(set, 2, 0)->first, 0);
    TEST_FALSE(object_far_test_update(objects, store, 50.0f));

    // Farther away: the copied region keeps its colors, the file isn't read again (revision 5 isn't noticed)
    object_far_test_write(2, 5, records, 1);
    TEST_TRUE(object_far_test_update(objects, store, 10.0f - OBJECT_FAR_MOVE_DISTANCE));
    set = &objects->sets[objects->published];
    region = object_far_region(set, 2, 0);
    TEST_EQUALS(region->count, 3);
    const uint32 sections = set->instances[region->first + 1].sections;
    TEST_TRUE(sections != OBJECT_FAR_SECTIONS_NONE);
    TEST_EQUALS(set->sections[sections][2], (uint32) (0x123456 | MAP_OBJECT_SECTION_COLOR_SET));

    // The camera moved with the window: region 2 is resident with the saved revision -> read again, only once
    store->window.absolute_x = 0;
    const f32 x = 10.0f - OBJECT_FAR_MOVE_DISTANCE - 2.0f * 256.0f;
    TEST_FALSE(object_far_test_update(objects, store, x));
    regions[2 * 4 + 2].resident = true;
    regions[2 * 4 + 2].revision = 5;
    TEST_TRUE(object_far_test_update(objects, store, x));
    set = &objects->sets[objects->published];
    TEST_EQUALS(object_far_region(set, 2, 0)->count, 1);
    TEST_FALSE(object_far_test_update(objects, store, x));

    // An empty region has no file
    object_far_test_write(2, 6, records, 0);
    regions[2 * 4 + 2].revision = 6;
    TEST_TRUE(object_far_test_update(objects, store, x));
    TEST_EQUALS(object_far_region(&objects->sets[objects->published], 2, 0)->count, 0);
    TEST_FALSE(object_far_test_update(objects, store, x));

    // A reset discards the running build
    TEST_TRUE(object_far_prepare(objects, store, x + 1000.0f, 10.0f, 4000.0f, 384.0f));
    object_far_reset(objects);
    object_far_build(objects);
    object_far_publish(objects);
    TEST_EQUALS(objects->published, -1);

    object_far_test_write(0, 1, records, 0);
    object_far_test_write(8, 1, records, 0);
    object_far_test_write(14, 1, records, 0);
    free(memory);
    free(objects);
    free(store);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main ObjectFarTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_object_far);

    TEST_FINALIZE();

    return 0;
}
