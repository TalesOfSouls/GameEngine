#include "../TestFramework.h"
#include "../../camera/ViewCone.h"

/**
 * View cone tests
 *
 * Camera at the origin looking along -z, 90° vertical fov, square viewport
 * -> half angle of the screen diagonal = atan(sqrt(2)) ~ 54.7° (+ margin)
 */

static ViewCone test_cone(f32 margin = 0.0f) {
    Camera camera = {};
    camera.location = { 0.0f, 0.0f, 0.0f };
    camera.front = { 0.0f, 0.0f, -1.0f };
    camera.fov = OMS_PI_OVER_TWO_F32;
    camera.aspect = 1.0f;

    ViewCone cone;
    view_cone_create(&cone, &camera, margin);

    return cone;
}

static void test_view_cone_create() {
    const ViewCone cone = test_cone();

    TEST_EQUALS(cone.position.x, 0.0f);
    TEST_EQUALS(cone.direction.z, -1.0f);
    TEST_EQUALS_WITH_DELTA(cone.cos_angle, cosf(atanf(sqrtf(2.0f))), 0.0001f);
    TEST_EQUALS_WITH_DELTA(cone.sin_angle * cone.sin_angle + cone.cos_angle * cone.cos_angle, 1.0f, 0.0001f);

    // The margin widens the cone
    TEST_TRUE(test_cone(0.05f).cos_angle < cone.cos_angle);

    // The viewport is the fallback for the aspect ratio
    Camera camera = {};
    camera.front = { 0.0f, 0.0f, -1.0f };
    camera.fov = OMS_PI_OVER_TWO_F32;
    camera.viewport = { 200.0f, 100.0f };

    ViewCone wide;
    view_cone_create(&wide, &camera, 0.0f);
    TEST_EQUALS_WITH_DELTA(wide.cos_angle, cosf(atanf(sqrtf(5.0f))), 0.0001f);
}

static void test_view_cone_sphere_visible() {
    const ViewCone cone = test_cone();

    // In front of the camera
    TEST_TRUE(view_cone_sphere_is_visible(&cone, { 0.0f, 0.0f, -10.0f }, 1.0f));

    // Behind the camera
    TEST_FALSE(view_cone_sphere_is_visible(&cone, { 0.0f, 0.0f, 10.0f }, 1.0f));

    // The camera is inside of the sphere (also behind the camera)
    TEST_TRUE(view_cone_sphere_is_visible(&cone, { 0.0f, 0.0f, 1.0f }, 2.0f));

    // Outside of the cone (80° to the side), but a large sphere reaches into it
    TEST_FALSE(view_cone_sphere_is_visible(&cone, { 10.0f, 0.0f, -1.76f }, 1.0f));
    TEST_TRUE(view_cone_sphere_is_visible(&cone, { 10.0f, 0.0f, -1.76f }, 6.0f));
}

static void test_view_cone_sphere_inside() {
    const ViewCone cone = test_cone();

    TEST_TRUE(view_cone_sphere_is_inside(&cone, { 0.0f, 0.0f, -10.0f }, 1.0f));

    // Visible but crossing the cone surface
    TEST_TRUE(view_cone_sphere_is_visible(&cone, { 0.0f, 0.0f, -10.0f }, 9.0f));
    TEST_FALSE(view_cone_sphere_is_inside(&cone, { 0.0f, 0.0f, -10.0f }, 9.0f));

    // Inside implies visible
    int32 wrong = 0;
    for (int32 i = 0; i < 64; ++i) {
        const v3_f32 center = { (f32) (i % 8) - 4.0f, (f32) (i / 8) - 4.0f, -6.0f };
        wrong += view_cone_sphere_is_inside(&cone, center, 0.5f) && !view_cone_sphere_is_visible(&cone, center, 0.5f);
    }
    TEST_EQUALS(wrong, 0);
}

int main() {
    TEST_INIT(16);

    TEST_RUN(test_view_cone_create);
    TEST_RUN(test_view_cone_sphere_visible);
    TEST_RUN(test_view_cone_sphere_inside);

    TEST_FINALIZE();

    return 0;
}
