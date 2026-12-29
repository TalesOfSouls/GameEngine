#include "../TestFramework.h"
#include "../../color/ColorSpace.h"

static void test_srgb_color_tint() {
    TEST_EQUALS(srgb_color_tint(0x123456, 0xFFFFFF), (uint32) 0x123456);
    TEST_EQUALS(srgb_color_tint(0xFFFFFF, 0x80FF00), (uint32) 0x80FF00);
    TEST_EQUALS(srgb_color_tint(0x123456, 0x000000), (uint32) 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main ColorSpaceTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_srgb_color_tint);

    TEST_FINALIZE();

    return 0;
}
