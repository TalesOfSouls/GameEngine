#include "../TestFramework.h"
#include "../../object/MapObject.h"

/**
 * Tests for placed objects: transform, bounds + picking
 */

static void test_map_object_init() {
    const f32 position[3] = { 1.0f, 2.0f, 3.0f };
    MapObject object;
    map_object_init(&object, 4, position, OMS_PI_OVER_TWO_F32);
    TEST_EQUALS(object.type, (uint32) 4);
    TEST_EQUALS(object.scale[1], 1.0f);
    TEST_EQUALS_WITH_DELTA(object_yaw_from_rotation(object.rotation), OMS_PI_OVER_TWO_F32, 0.0001f);

    // An id + a known type are required
    TEST_FALSE(map_object_is_valid(&object, 5));
    object.id = 1;
    TEST_TRUE(map_object_is_valid(&object, 5));
    TEST_FALSE(map_object_is_valid(&object, 4));

    object.scale[2] = 0.0f;
    TEST_FALSE(map_object_is_valid(&object, 5));
    object.scale[2] = 1.0f;
    object.position[0] = NAN;
    TEST_FALSE(map_object_is_valid(&object, 5));
}

static void test_object_angles() {
    const f32 angles[][3] = { { 0.0f, 0.0f, 0.0f }, { 30.0f, -70.0f, 120.0f }, { -80.0f, 170.0f, -10.0f } };
    for (int32 i = 0; i < ARRAY_COUNT(angles); ++i) {
        f32 rotation[4];
        f32 result[3];
        object_rotation_from_angles(angles[i], rotation);
        object_angles_from_rotation(rotation, result);
        for (int32 j = 0; j < 3; ++j) {
            TEST_EQUALS_WITH_DELTA(result[j], angles[i][j], 0.01f);
        }
    }
}

static void test_map_object_ray_hit() {
    const f32 position[3] = { 10.0f, 0.0f, 0.0f };
    MapObject object;
    map_object_init(&object, 1, position, OMS_PI_OVER_TWO_F32);
    object.scale[2] = 2.0f;

    // Turned by 90 degrees: the long z axis of the model is the x axis of the world
    const ObjectBounds bounds = { { -0.5f, 0.0f, -1.0f }, { 0.5f, 1.0f, 1.0f } };
    f32 lo[3];
    f32 hi[3];
    object_box(&bounds, object.position, object.rotation, object.scale, lo, hi);
    TEST_EQUALS_WITH_DELTA(lo[0], 8.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hi[0], 12.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hi[2], 0.5f, 0.001f);

    const f32 origin[3] = { 0.0f, 0.5f, 0.0f };
    const f32 above[3] = { 0.0f, 1.5f, 0.0f };
    const f32 dir[3] = { 1.0f, 0.0f, 0.0f };
    TEST_EQUALS_WITH_DELTA(map_object_ray_hit(&object, &bounds, origin, dir, 100.0f), 8.0f, 0.001f);
    TEST_TRUE(map_object_ray_hit(&object, &bounds, origin, dir, 5.0f) < 0.0f);
    TEST_TRUE(map_object_ray_hit(&object, &bounds, above, dir, 100.0f) < 0.0f);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main MapObjectTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_map_object_init);
    TEST_RUN(test_object_angles);
    TEST_RUN(test_map_object_ray_hit);

    TEST_FINALIZE();

    return 0;
}
