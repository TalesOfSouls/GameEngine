#include "../../TestFramework.h"
#include "../../../entity/voxel/VoxelSpace.h"

static void test_voxel_space() {
    int32 wrong = 0;
    for (int32 v = -100; v <= 100; ++v) {
        wrong += voxel_coord(voxel_world(v)) != v;
        wrong += voxel_coord(voxel_world(v) + VOXEL_WORLD_SIZE * 0.49f) != v;
        wrong += voxel_coord(voxel_world(v) - VOXEL_WORLD_SIZE * 0.49f) != v;

        // The feet on the top of the voxel v are in the voxel above
        const f32 feet[3] = { voxel_world(v), voxel_world(v) + VOXEL_WORLD_SIZE * 0.5f, voxel_world(v) };
        const v3_int32 voxel = voxel_coord_feet(feet);
        wrong += voxel.x != v || voxel.y != v + 1 || voxel.z != v;
    }
    TEST_EQUALS(wrong, 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main VoxelSpaceTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_voxel_space);

    TEST_FINALIZE();

    return 0;
}
