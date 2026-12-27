#include "../TestFramework.h"
#include "../../physics/collision/Hitbox.h"

/**
 * Tests for the upright boxes that block a movement
 */

static Hitbox hitbox_test_create(f32 x, f32 z, f32 yaw) {
    const ObjectBounds bounds = { { -2.0f, 0.0f, -0.25f }, { 2.0f, 1.0f, 0.25f } };
    const f32 position[3] = { x, 0.0f, z };
    const f32 rotation[4] = { 0.0f, sinf(yaw * 0.5f), 0.0f, cosf(yaw * 0.5f) };
    const f32 scale[3] = { 1.0f, 1.0f, 1.0f };

    Hitbox hitbox;
    hitbox_create(&bounds, position, rotation, scale, &hitbox);

    return hitbox;
}

static void test_hitbox_create() {
    const Hitbox hitbox = hitbox_test_create(3.0f, 4.0f, 0.7f);
    TEST_EQUALS_WITH_DELTA(hitbox.center[0], 3.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hitbox.center[1], 4.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hitbox.half[0], 2.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hitbox.half[1], 0.25f, 0.001f);
    TEST_EQUALS_WITH_DELTA(hitbox.top, 1.0f, 0.001f);
    TEST_EQUALS(hitbox.slot, -1);
}

static void test_hitbox_has_overlap() {
    // Two fences next to each other, turned they are too long
    const Hitbox a = hitbox_test_create(0.0f, 0.0f, 0.0f);
    const Hitbox b = hitbox_test_create(0.0f, 1.0f, 0.0f);
    const Hitbox c = hitbox_test_create(0.0f, 1.0f, OMS_PI_OVER_TWO_F32);
    TEST_FALSE(hitbox_has_overlap(&a, &b));
    TEST_TRUE(hitbox_has_overlap(&a, &c));
    TEST_TRUE(hitbox_has_overlap(&c, &a));
}

static void test_hitbox_ground() {
    // The corner of the square around a diagonal fence is free
    const Hitbox hitbox = hitbox_test_create(0.0f, 0.0f, OMS_PI_F32 * 0.25f);
    TEST_EQUALS_WITH_DELTA(hitbox_ground(&hitbox, 1, 1.2f, -1.2f, 0.1f, 2.0f), 1.0f, 0.001f);
    TEST_TRUE(hitbox_ground(&hitbox, 1, 1.2f, 1.2f, 0.1f, 2.0f) < -1000.0f);

    // Too high
    TEST_TRUE(hitbox_ground(&hitbox, 1, 1.2f, -1.2f, 0.1f, 0.5f) < -1000.0f);
}

static void test_hitbox_is_blocking() {
    const Hitbox hitbox = hitbox_test_create(0.0f, 0.0f, 0.0f);
    const f32 outside[2] = { 0.0f, 1.0f };
    const f32 border[2] = { 0.0f, 0.3f };
    const f32 center[2] = { 0.0f, 0.1f };
    TEST_TRUE(hitbox_is_blocking(&hitbox, 1, outside, border, 0.2f, 0.0f, 1.8f));

    // Above the hitbox
    TEST_FALSE(hitbox_is_blocking(&hitbox, 1, outside, border, 0.2f, 1.0f, 2.8f));

    // A body inside of the hitbox can leave it
    TEST_FALSE(hitbox_is_blocking(&hitbox, 1, center, border, 0.2f, 0.0f, 1.8f));
    TEST_TRUE(hitbox_is_blocking(&hitbox, 1, border, center, 0.2f, 0.0f, 1.8f));
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main PhysicsHitboxTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_hitbox_create);
    TEST_RUN(test_hitbox_has_overlap);
    TEST_RUN(test_hitbox_ground);
    TEST_RUN(test_hitbox_is_blocking);

    TEST_FINALIZE();

    return 0;
}
