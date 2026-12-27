#include "../../TestFramework.h"
#include "../../../entity/voxel/VoxelTree.h"

static VoxelTree _test_tree;
static VoxelTree _test_tree_other;

static const VoxelTreeParams _test_tree_params[] = {
    {VOXEL_TREE_SHAPE_BROADLEAF, 13, 19, 6, 9, 0, 1.1f, 0.4f, 0.12f, 0.45f, 0.45f, 3.6f, 0.75f},
    {VOXEL_TREE_SHAPE_BROADLEAF, 13, 17, 7, 9, 9, 1.3f, 0.5f, 0.1f, 0.5f, 0.5f, 3.2f, 0.6f},
    {VOXEL_TREE_SHAPE_CONIFER, 22, 34, 0, 0, 0, 0.9f, 0.35f, 0.02f, 0.0f, 0.0f, 5.0f, 1.0f},
    {VOXEL_TREE_SHAPE_PALM, 13, 20, 7, 10, 0, 0.6f, 0.0f, 0.3f, 0.45f, 0.5f, 0.0f, 0.0f},
};

static void test_voxel_tree_same_seed()
{
    for (int32 i = 0; i < ARRAY_COUNT(_test_tree_params); ++i) {
        voxel_tree_generate(&_test_tree, &_test_tree_params[i], 42);
        voxel_tree_generate(&_test_tree_other, &_test_tree_params[i], 42);
        TEST_EQUALS(memcmp(&_test_tree, &_test_tree_other, sizeof(_test_tree)), 0);

        voxel_tree_generate(&_test_tree_other, &_test_tree_params[i], 43);
        TEST_NOT_EQUALS(memcmp(&_test_tree, &_test_tree_other, sizeof(_test_tree)), 0);
    }
}

static void test_voxel_tree_shape()
{
    for (int32 i = 0; i < ARRAY_COUNT(_test_tree_params); ++i) {
        bool is_valid = true;

        // Seed 0 must work as well
        for (uint32 seed = 0; seed < 200; ++seed) {
            voxel_tree_generate(&_test_tree, &_test_tree_params[i], seed);

            // The trunk starts at the origin, the whole trunk height is used and nothing touches the border of the grid
            is_valid &= voxel_tree_get(&_test_tree, 0, 0, 0) == VOXEL_TREE_PART_WOOD;
            is_valid &= _test_tree.max.y >= _test_tree_params[i].height_min && _test_tree.max.y < VOXEL_TREE_HEIGHT - 1;
            is_valid &= _test_tree.min.x > -VOXEL_TREE_RADIUS && _test_tree.max.x < VOXEL_TREE_RADIUS;
            is_valid &= _test_tree.min.z > -VOXEL_TREE_RADIUS && _test_tree.max.z < VOXEL_TREE_RADIUS;

            int32 leaves = 0;
            for (int32 k = 0; k < VOXEL_TREE_SIZE; ++k) {
                leaves += _test_tree.parts[k] == VOXEL_TREE_PART_LEAVES;
            }

            is_valid &= leaves > 0 && leaves < _test_tree.count;
        }

        TEST_TRUE(is_valid);
    }
}

static void test_voxel_tree_without_leaves()
{
    VoxelTreeParams params = _test_tree_params[0];
    params.leaf_radius = 0.0f;
    voxel_tree_generate(&_test_tree, &params, 7);

    int32 leaves = 0;
    for (int32 k = 0; k < VOXEL_TREE_SIZE; ++k) {
        leaves += _test_tree.parts[k] == VOXEL_TREE_PART_LEAVES;
    }

    TEST_EQUALS(leaves, 0);
    TEST_TRUE(_test_tree.count > 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main VoxelTreeTest
#endif

int main() {
    TEST_INIT(20);

    TEST_RUN(test_voxel_tree_same_seed);
    TEST_RUN(test_voxel_tree_shape);
    TEST_RUN(test_voxel_tree_without_leaves);

    TEST_FINALIZE();

    return 0;
}
