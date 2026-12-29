#include "../TestFramework.h"
#include "../../light/DynamicLightList.h"
#include "../../light/DynamicLightGrid.h"

/**
 * Tests for the point lights of a frame (list, selection, grid)
 */

static void test_dynamic_light_list_add() {
    static DynamicLightList<4> list = {};
    dynamic_light_list_start(&list, { 10.0f, 0.0f, 0.0f }, 20.0f);

    const f32 white[3] = { 1.0f, 1.0f, 1.0f };
    const f32 black[3] = {};
    const f32 near_position[3] = { 12.0f, 0.0f, 0.0f };
    const f32 far_position[3] = { 31.0f, 0.0f, 0.0f };

    // Too far away, invisible or without a range
    dynamic_light_list_add(&list, far_position, 5.0f, white);
    dynamic_light_list_add(&list, near_position, 5.0f, black);
    dynamic_light_list_add(&list, near_position, 0.0f, white);
    TEST_EQUALS(list.count, 0);

    const f32 plane[4] = { 0.0f, 1.0f, 0.0f, 0.5f };
    dynamic_light_list_add(&list, near_position, 5.0f, white, 2.0f, plane);
    TEST_EQUALS(list.count, 1);
    TEST_EQUALS(list.distances2[0], 4.0f);
    TEST_EQUALS(list.lights[0].position[3], 5.0f);
    TEST_EQUALS(list.lights[0].color[3], 2.0f);
    TEST_EQUALS(list.lights[0].plane[1], 1.0f);

    const EmitterLight emitter = { { 11.0f, 0.0f, 0.0f }, { 0.5f, 0.25f, 0.0f }, 3.0f, 1.5f };
    dynamic_light_list_add(&list, &emitter);
    TEST_EQUALS(list.lights[1].color[1], 0.25f);
    TEST_EQUALS(list.lights[1].color[3], 1.5f);
    TEST_EQUALS(list.lights[1].plane[3], 1.0f);

    for (int32 i = 0; i < 10; ++i) {
        dynamic_light_list_add(&list, &emitter);
    }
    TEST_EQUALS(list.count, 4);
}

static void test_dynamic_light_list_select() {
    static DynamicLightList<64> list = {};
    dynamic_light_list_start(&list, {}, 100.0f);

    const f32 color[3] = { 1.0f, 1.0f, 1.0f };
    for (int32 i = 0; i < 64; ++i) {
        const f32 position[3] = { (f32) (64 - i), 0.0f, 0.0f };
        dynamic_light_list_add(&list, position, 4.0f, color);
    }

    DynamicLight lights[16];
    const int32 count = dynamic_light_list_select(&list, 16, 1.0, lights);
    TEST_TRUE(count > 8 && count <= 16);

    // Sorted, the nearest one has its full brightness + the last ones fade out
    TEST_EQUALS(lights[0].position[0], 1.0f);
    TEST_EQUALS(lights[0].color[0], 1.0f);
    bool is_sorted = true;
    for (int32 i = 1; i < count; ++i) {
        is_sorted &= lights[i].position[0] > lights[i - 1].position[0] && lights[i].color[0] <= lights[i - 1].color[0];
    }
    TEST_TRUE(is_sorted);
    TEST_TRUE(lights[count - 1].color[0] < 0.5f);

    dynamic_light_list_start(&list, {}, 100.0f);
    TEST_EQUALS(dynamic_light_list_select(&list, 16, 1.1, lights), 0);
}

// Every point that a light reaches must be in a cell with the bit of the light
static void test_dynamic_light_grid() {
    static DynamicLightBuffer buffer = {};
    const v3_f32 focus = { 100.0f, 10.0f, -50.0f };
    const f32 positions[][4] = {
        { 100.0f, 10.0f, -50.0f, 8.0f }, { 60.0f, 0.0f, -20.0f, 12.0f }, { 131.0f, 5.0f, -81.0f, 2.0f }
    };
    buffer.count[0] = ARRAY_COUNT(positions);
    for (int32 i = 0; i < ARRAY_COUNT(positions); ++i) {
        memcpy(buffer.lights[i].position, positions[i], sizeof(positions[i]));
    }

    dynamic_light_grid_create(&buffer, focus, 48.0f);

    int32 missing = 0;
    int32 used = 0;
    for (int32 i = 0; i < ARRAY_COUNT(positions); ++i) {
        for (int32 j = 0; j < 64 * 64; ++j) {
            const f32 x = positions[i][0] + ((f32) (j % 64) / 32.0f - 1.0f) * positions[i][3];
            const f32 z = positions[i][2] + ((f32) (j >> 6) / 32.0f - 1.0f) * positions[i][3];
            const f32 dx = x - positions[i][0];
            const f32 dz = z - positions[i][2];
            const f32 distance = sqrtf(dx * dx + dz * dz);
            if (distance > positions[i][3] * 0.999f) {
                continue;
            }

            const int32 cx = (int32) floorf((x - buffer.grid[0]) * buffer.grid[2]);
            const int32 cz = (int32) floorf((z - buffer.grid[1]) * buffer.grid[2]);
            const int32 cell = cz * DYNAMIC_LIGHT_GRID_SIZE + cx;
            missing += !(buffer.masks[cell][0] & (1U << i));
            missing += distance < oms_min(DYNAMIC_LIGHT_NEAR_END, positions[i][3]) * 0.999f
                && !(buffer.near_masks[cell][0] & (1U << i));
        }
    }
    for (int32 i = 0; i < DYNAMIC_LIGHT_GRID_SIZE * DYNAMIC_LIGHT_GRID_SIZE; ++i) {
        used += buffer.masks[i][0] != 0;
    }

    TEST_EQUALS(missing, 0);
    TEST_TRUE(used < 100);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main DynamicLightTest
#endif

int main() {
    TEST_INIT(200);

    TEST_RUN(test_dynamic_light_list_add);
    TEST_RUN(test_dynamic_light_list_select);
    TEST_RUN(test_dynamic_light_grid);

    TEST_FINALIZE();

    return 0;
}
