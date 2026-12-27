#include "../TestFramework.h"
#include "../../light/LightLimit.h"
#include "../../utils/RandomUtils.h"

/**
 * Tests for the limit of the point lights per frame (no light disappears + appears again)
 */

static const int32 LIGHT_LIMIT_TEST_MAX = 64;
static const f32 LIGHT_LIMIT_TEST_DISTANCE = 96.0f;

static f32 light_limit_test_update(LightLimit* limit, const f32* distances2, int32 count, f64 time) {
    static uint32 order[1024];
    light_limit_sort(distances2, count, order);

    return light_limit_update(limit, distances2, order, count, LIGHT_LIMIT_TEST_MAX, LIGHT_LIMIT_TEST_DISTANCE, time);
}

static void test_light_limit_sort() {
    const f32 distances2[] = { 400.0f, 1.0f, 9000.0f, 25.0f, 0.0f };
    uint32 order[2 * ARRAY_COUNT(distances2)];
    light_limit_sort(distances2, ARRAY_COUNT(distances2), order);

    TEST_EQUALS(order[0] & 0xFFFF, 4);
    TEST_EQUALS(order[1] & 0xFFFF, 1);
    TEST_EQUALS(order[2] & 0xFFFF, 3);
    TEST_EQUALS(order[3] & 0xFFFF, 0);
    TEST_EQUALS(order[4] & 0xFFFF, 2);
}

static void test_light_limit_few() {
    LightLimit limit = {};
    const f32 distances2[] = { 100.0f, 400.0f };

    TEST_EQUALS_WITH_DELTA(light_limit_test_update(&limit, distances2, 0, 1.0), LIGHT_LIMIT_TEST_DISTANCE, 0.001f);
    TEST_EQUALS_WITH_DELTA(light_limit_test_update(&limit, distances2, 2, 1.1), LIGHT_LIMIT_TEST_DISTANCE, 0.001f);
    TEST_EQUALS_WITH_DELTA(light_limit_fade(10.0f, limit.radius), 1.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(light_limit_fade(LIGHT_LIMIT_TEST_DISTANCE, limit.radius), 0.0f, 0.001f);
}

// The number of lights jumps around the limit every few frames
static void test_light_limit_flicker() {
    // Lights that are always there: below the free part, inside of it, at the limit + far above it
    const int32 counts[] = { 50, 58, 63, 64, 200 };
    for (int32 c = 0; c < ARRAY_COUNT(counts); ++c) {
        LightLimit limit = {};
        f32 distances2[256];
        for (int32 i = 0; i < counts[c]; ++i) {
            const f32 distance = 4.0f + 90.0f * (f32) i / (f32) counts[c];
            distances2[i] = distance * distance;
        }

        f32 change_max = 0.0f;
        int32 used_max = 0;
        f32 previous[256] = {};
        for (int32 frame = 0; frame < 1200; ++frame) {
            // 0 - 6 particles next to the camera
            const int32 moving = (int32) (rand_hash((uint32) (frame / 3)) % 7);
            for (int32 i = 0; i < moving; ++i) {
                distances2[counts[c] + i] = 9.0f + (f32) i;
            }

            const f32 radius = light_limit_test_update(&limit, distances2, counts[c] + moving, 5.0 + (f64) frame / 60.0);

            int32 used = 0;
            for (int32 i = 0; i < counts[c] + moving; ++i) {
                used += light_limit_fade(sqrtf(distances2[i]), radius) > 0.0f;
            }
            used_max = oms_max(used_max, used);

            for (int32 i = 0; i < counts[c]; ++i) {
                const f32 fade = light_limit_fade(sqrtf(distances2[i]), radius);
                // The radius settles in the first seconds
                if (frame > 300) {
                    change_max = oms_max(change_max, fabsf(fade - previous[i]));
                }
                previous[i] = fade;
            }
        }

        TEST_TRUE(used_max <= LIGHT_LIMIT_TEST_MAX);
        TEST_TRUE(change_max < 0.02f);
    }
}

// Runs into an area with many lights + leaves it again
static void test_light_limit_move() {
    LightLimit limit = {};
    f32 positions[400];
    for (int32 i = 0; i < ARRAY_COUNT(positions); ++i) {
        positions[i] = 200.0f + 0.5f * (f32) i;
    }

    f32 change_max = 0.0f;
    f32 radius_min = LIGHT_LIMIT_TEST_DISTANCE;
    int32 used_max = 0;
    f32 previous[ARRAY_COUNT(positions)] = {};
    for (int32 frame = 0; frame < 60 * 70; ++frame) {
        const f32 camera = 10.0f * (f32) frame / 60.0f;

        f32 distances2[ARRAY_COUNT(positions)];
        int32 count = 0;
        for (int32 i = 0; i < ARRAY_COUNT(positions); ++i) {
            const f32 d = positions[i] - camera;
            if (d * d < LIGHT_LIMIT_TEST_DISTANCE * LIGHT_LIMIT_TEST_DISTANCE) {
                distances2[count++] = d * d;
            }
        }

        const f32 radius = light_limit_test_update(&limit, distances2, count, 1.0 + (f64) frame / 60.0);
        radius_min = oms_min(radius_min, radius);

        int32 used = 0;
        for (int32 i = 0; i < ARRAY_COUNT(positions); ++i) {
            const f32 fade = light_limit_fade(fabsf(positions[i] - camera), radius);
            used += fade > 0.0f;
            change_max = oms_max(change_max, fabsf(fade - previous[i]));
            previous[i] = fade;
        }
        used_max = oms_max(used_max, used);
    }

    TEST_TRUE(used_max <= LIGHT_LIMIT_TEST_MAX);
    TEST_TRUE(radius_min < 20.0f);
    TEST_TRUE(change_max < 0.15f);

    // All lights are used again after the area
    TEST_EQUALS_WITH_DELTA(limit.radius, LIGHT_LIMIT_TEST_DISTANCE, 0.001f);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main LightLimitTest
#endif

int main() {
    TEST_INIT(200);

    TEST_RUN(test_light_limit_sort);
    TEST_RUN(test_light_limit_few);
    TEST_RUN(test_light_limit_flicker);
    TEST_RUN(test_light_limit_move);

    TEST_FINALIZE();

    return 0;
}
