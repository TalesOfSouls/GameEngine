#include "../TestFramework.h"
#include "../../animation/Animation.h"
#include "../../animation/SlotAnimator.h"

/**
 * Tests for the crossfade between animation slots + the smooth step
 */

static void test_smoothstep() {
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 1.0f), 0.0f);
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 2.0f), 0.0f);
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 3.0f), 0.5f);
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 4.0f), 1.0f);
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 9.0f), 1.0f);

    // Slower than the linear interpolation at the start, faster in the middle
    TEST_EQUALS(smoothstep(2.0f, 4.0f, 2.5f), 0.15625f);
    TEST_EQUALS(smoothstep(0.25f), 0.15625f);
}

static void test_slot_animator_crossfade() {
    SlotAnimator animator = {};
    slot_animator_play(&animator, 1, 1.0f, 0.5f);
    TEST_EQUALS(animator.blend, 1.0f);
    TEST_EQUALS(animator.prev_slot, (uint32) 0);
    slot_animator_tick(&animator, 0.25f);

    slot_animator_play(&animator, 2, 2.0f, 0.5f);
    slot_animator_tick(&animator, 0.25f);
    TEST_EQUALS(animator.slot, (uint32) 2);
    TEST_EQUALS(animator.prev_slot, (uint32) 1);
    TEST_EQUALS_WITH_DELTA(animator.time, 0.5f, 0.001f);
    TEST_EQUALS_WITH_DELTA(animator.prev_time, 0.5f, 0.001f);
    TEST_EQUALS_WITH_DELTA(animator.blend, 0.5f, 0.001f);

    // The same slot only changes its speed
    slot_animator_play(&animator, 2, 0.0f, 0.5f);
    slot_animator_tick(&animator, 0.25f);
    TEST_EQUALS_WITH_DELTA(animator.time, 0.5f, 0.001f);
    TEST_EQUALS(animator.blend, 1.0f);
    TEST_EQUALS(animator.prev_slot, (uint32) 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main SlotAnimatorTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_smoothstep);
    TEST_RUN(test_slot_animator_crossfade);

    TEST_FINALIZE();

    return 0;
}
