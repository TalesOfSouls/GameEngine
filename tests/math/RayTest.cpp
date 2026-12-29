#include "../TestFramework.h"
#include "../../math/matrix/Ray.h"
#include "../../utils/MathUtils.h"

/**
 * Tests for rays, the grid + rectangles
 */

static void test_ray_line_position() {
    const f32 origin[3] = { 0.0f, 0.0f, 10.0f };
    const f32 dir[3] = { 0.0f, 0.0f, -1.0f };
    const f32 start[3] = { -3.0f, 0.0f, 0.0f };
    const f32 line[3] = { 1.0f, 0.0f, 0.0f };

    f32 position = 0.0f;
    TEST_TRUE(ray_line_position(origin, dir, start, line, &position));
    TEST_EQUALS_WITH_DELTA(position, 3.0f, 0.0001f);

    // Parallel + behind the origin
    TEST_FALSE(ray_line_position(origin, dir, start, dir, &position));
    const f32 back[3] = { 0.0f, 0.0f, 1.0f };
    TEST_FALSE(ray_line_position(origin, back, start, line, &position));
}

static void test_ray_plane_angle() {
    const f32 origin[3] = { 0.0f, 2.0f, 10.0f };
    const f32 dir[3] = { 0.0f, 0.0f, -1.0f };
    const f32 center[3] = {};
    const f32 plane[2][3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

    f32 angle = 0.0f;
    TEST_TRUE(ray_plane_angle(origin, dir, center, plane, &angle));
    TEST_EQUALS_WITH_DELTA(angle, OMS_PI_F32 * 0.5f, 0.0001f);

    const f32 side[3] = { 1.0f, 0.0f, 0.0f };
    TEST_FALSE(ray_plane_angle(origin, side, center, plane, &angle));
}

static void test_ray_point_angle() {
    const f32 dir[3] = { 0.0f, 0.0f, -1.0f };
    const f32 front[3] = { 0.1f, 0.0f, -10.0f };
    const f32 behind[3] = { 0.1f, 0.0f, 10.0f };
    TEST_EQUALS_WITH_DELTA(ray_point_angle(front, dir), 0.01f, 0.0001f);
    TEST_EQUALS(ray_point_angle(behind, dir), OMS_PI_F32);
}

static void test_mat4_rotation_pivot() {
    // The pivot doesn't move, a quarter turn around z moves x to y
    alignas(16) f32 matrix[16];
    mat4_rotation(matrix, v3_f32{ 1.0f, 2.0f, 3.0f }, v3_f32{ 0.0f, 0.0f, 1.0f }, OMS_PI_F32 * 0.5f);

    f32 result[3];
    const f32 pivot[3] = { 1.0f, 2.0f, 3.0f };
    mat4_transform_point(matrix, pivot, result);
    TEST_EQUALS_WITH_DELTA(result[0], 1.0f, 0.0001f);
    TEST_EQUALS_WITH_DELTA(result[1], 2.0f, 0.0001f);
    TEST_EQUALS_WITH_DELTA(result[2], 3.0f, 0.0001f);

    const f32 point[3] = { 2.0f, 2.0f, 3.0f };
    mat4_transform_point(matrix, point, result);
    TEST_EQUALS_WITH_DELTA(result[0], 1.0f, 0.0001f);
    TEST_EQUALS_WITH_DELTA(result[1], 3.0f, 0.0001f);
}

static void test_grid_snap() {
    TEST_EQUALS_WITH_DELTA(grid_snap(1.3f, 0.5f), 1.5f, 0.0001f);
    TEST_EQUALS_WITH_DELTA(grid_snap(-1.3f, 0.5f), -1.5f, 0.0001f);
    TEST_EQUALS_WITH_DELTA(grid_snap(1.3f, 0.5f, 0.25f), 1.25f, 0.0001f);
}

static void test_rect_union() {
    int32 rect[4] = {};
    const int32 a[4] = { 5, 6, 8, 9 };
    const int32 b[4] = { 2, 7, 6, 12 };
    const int32 empty[4] = { 0, 0, 0, 4 };
    rect_union(rect, a);
    rect_union(rect, empty);
    TEST_EQUALS(rect[0], 5);
    TEST_EQUALS(rect[3], 9);

    rect_union(rect, b);
    TEST_EQUALS(rect[0], 2);
    TEST_EQUALS(rect[1], 6);
    TEST_EQUALS(rect[2], 8);
    TEST_EQUALS(rect[3], 12);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main MathRayTest
#endif

int main() {
    TEST_INIT(200);

    TEST_RUN(test_ray_line_position);
    TEST_RUN(test_ray_plane_angle);
    TEST_RUN(test_ray_point_angle);
    TEST_RUN(test_mat4_rotation_pivot);
    TEST_RUN(test_grid_snap);
    TEST_RUN(test_rect_union);

    TEST_FINALIZE();

    return 0;
}
