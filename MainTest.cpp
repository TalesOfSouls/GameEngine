#define UBER_TEST 1
#define PERFORMANCE_TEST 0

// The higher level systems (ui, asset, drm, image, localization) are being ported
// to the current APIs, the priorities are utilities, memory and stdlib
#define TEST_SYSTEMS 1

// VoxelWorldMap still uses the removed HashMap (asset/entity refactor), not testable yet
#define TEST_VOXEL 0

// QoiTest + PngTest compare with stb_image.h of the private EngineDependencies repository (../EngineDependencies)
// The CI doesn't have it -> the CI builds with /D TEST_QOI=0 (-DTEST_QOI=0)
#ifndef TEST_QOI
    #define TEST_QOI 1
#endif

// winsock2.h must be included before windows.h (network tests)
#if _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
#endif

#include "stdlib/Stdlib.h"
#include "utils/RandomUtils.h"

/**
 * Test suite
 *
 * All tests are included into this file, every test file defines its own main()
 * which is renamed to the test function name via the UBER_TEST macro.
 *
 * The test order is: utilities, memory, stdlib (highest priority) followed by the
 * higher level systems
 *
 * Rules for new test files
 *      - the main macro is <Directory><FileName>Test, e.g. UtilsSimpleStringTest
 *      - every test function is prefixed with the module, e.g. test_simple_string_*
 *      - a test file must also compile and pass standalone (tests_iter.bat/.sh)
 */
#include "tests/math/EvaluatorTest.cpp"
#include "tests/math/MatrixTest.cpp"
#include "tests/math/RayTest.cpp"
#include "tests/input/KeyNamesTest.cpp"
#include "tests/color/ColorSpaceTest.cpp"
#include "tests/entity/voxel/VoxelSpaceTest.cpp"
#include "tests/noise/HashNoiseTest.cpp"
#include "tests/hash/HashTest.cpp"
#include "tests/sort/SortTest.cpp"
#include "tests/video/VideoTest.cpp"
#include "tests/compression/HuffmanTest.cpp"
#include "tests/compression/LZ4Test.cpp"
#include "tests/encoding/HexTest.cpp"
#include "tests/encryption/EncryptionTest.cpp"
#include "tests/network/NetTest.cpp"
#include "tests/network/NetBatchTest.cpp"

// Utilities
#include "tests/entity/voxel/VoxelTreeTest.cpp"
#include "tests/utils/BitUtilsTest.cpp"
#include "tests/utils/EndianUtilsTest.cpp"
#include "tests/utils/UtilsTest.cpp"
#include "tests/utils/MathUtilsTest.cpp"
#include "tests/utils/StringUtilsTest.cpp"
#include "tests/utils/TimeUtilsTest.cpp"
#include "tests/utils/SimpleStringTest.cpp"
#include "tests/utils/SimpleStringUtilsTest.cpp"
#include "tests/utils/RandomUtilsTest.cpp"
#include "tests/utils/RegexSimplifiedTest.cpp"
#include "tests/utils/ConstantTimeTest.cpp"
#include "tests/utils/SecureRandomTest.cpp"

// Memory
#include "tests/memory/BufferMemoryTest.cpp"
#include "tests/memory/RingMemoryTest.cpp"
#include "tests/memory/ChunkMemoryTest.cpp"
#include "tests/memory/ChunkMemoryTTest.cpp"
#include "tests/memory/QueueTest.cpp"
#include "tests/memory/MemoryArenaTest.cpp"
#include "tests/memory/HeapTest.cpp"
#include "tests/memory/PointerMemoryTest.cpp"
#include "tests/memory/FragmentMemoryTest.cpp"
#include "tests/memory/FragmentMemoryTTest.cpp"
#include "tests/memory/DataPoolTest.cpp"
#include "tests/memory/SPSCQueueTTest.cpp"
#include "tests/memory/MPSCQueueTTest.cpp"
#include "tests/memory/MPMCQueueTTest.cpp"
#include "tests/memory/ThrdChunkMemoryTest.cpp"
#include "tests/memory/ThrdChunkMemoryTTest.cpp"

// Stdlib
#include "tests/stdlib/HashMapTest.cpp"
#include "tests/stdlib/ArrayVectorTest.cpp"
#include "tests/stdlib/StdlibInternalTest.cpp"
#include "tests/stdlib/HelperTest.cpp"
#include "tests/stdlib/TypesTest.cpp"
#include "tests/stdlib/PerfectHashMapTest.cpp"
#include "tests/stdlib/ThrdHashMapTTest.cpp"
#include "tests/stdlib/FixedFloatTest.cpp"
#include "tests/stdlib/OctreeTest.cpp"
// The simd_* functions only exist for x86 (stdlib/Simd.h only includes arm_neon.h on ARM)
#ifndef __aarch64__
    #include "tests/stdlib/SimdTest.cpp"
#endif

// Object
#include "tests/object/ModelTest.cpp"
#include "tests/object/MapObjectTest.cpp"

// Pathfinding
#include "tests/pathfinding/JpsTest.cpp"

// Particles
#include "tests/light/LightLimitTest.cpp"
#include "tests/light/DynamicLightTest.cpp"
#include "tests/particle/ParticleEmitterTest.cpp"

// Entities + collision
#include "tests/memory/ListPoolTest.cpp"
#include "tests/entity/EntityPropertyTest.cpp"
#include "tests/entity/MapEntityWorldTest.cpp"
#include "tests/object/ObjectStoreTest.cpp"
#include "tests/object/ObjectFarTest.cpp"
#include "tests/physics/HitboxTest.cpp"
#include "tests/physics/ChainTest.cpp"
#include "tests/environment/WeatherTest.cpp"
#include "tests/animation/SlotAnimatorTest.cpp"

#if TEST_SYSTEMS
    #include "tests/localization/LanguageTest.cpp"
    #include "tests/ui/UILayoutTest.cpp"
    #include "tests/ui/UIThemeTest.cpp"
    #include "tests/ui/UITextTest.cpp"
    #include "tests/asset/AssetArchiveTest.cpp"
    #include "tests/audio/AudioCommandTest.cpp"
    // The DRM is only implemented for Windows (platform/win32/DRM.h)
    #if _WIN32
        #include "tests/system/DRMTest.cpp"
    #endif
    #include "tests/system/FileUtilsTest.cpp"
    #include "tests/system/ConsoleCommandTest.cpp"

    #if TEST_QOI
        #include "tests/image/QoiTest.cpp"
        #include "tests/image/PngTest.cpp"
    #endif
#endif

#if TEST_VOXEL
    #include "tests/entity/voxel/VoxelWorldMapTest.cpp"
#endif

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
#endif

int main() {
    TEST_HEADER();

    rand_setup();

    // Math
    MathEvaluatorTest();
    MathMatrixTest();
    MathRayTest();
    InputKeyNamesTest();
    ColorSpaceTest();
    VoxelSpaceTest();
    HashNoiseTest();

    // Sort
    SortSortTest();

    // Hash
    HashUtilsTest();

    // Compression
    CompressionHuffmanTest();
    CompressionLZ4Test();

    // Encoding
    EncodingHexTest();
    VideoVideoTest();

    // Encryption
    EncryptionEncryptionTest();

    // Network
    NetworkNetTest();
    NetworkNetBatchTest();

    // Utilities
    VoxelTreeTest();
    UtilsBitUtilsTest();
    UtilsEndianUtilsTest();
    UtilsUtilsTest();
    UtilsMathUtilsTest();
    UtilsStringUtilsTest();
    UtilsTimeUtilsTest();
    UtilsSimpleStringTest();
    UtilsSimpleStringUtilsTest();
    UtilsRandomUtilsTest();
    UtilsRegexSimplifiedTest();
    UtilsConstantTimeTest();
    UtilsSecureRandomTest();

    // Memory
    MemoryBufferMemoryTest();
    MemoryRingMemoryTest();
    MemoryChunkMemoryTest();
    MemoryChunkMemoryTTest();
    QueueTest();
    MemoryMemoryArenaTest();
    MemoryHeapTest();
    MemoryPointerMemoryTest();
    MemoryFragmentMemoryTest();
    MemoryFragmentMemoryTTest();
    MemoryDataPoolTest();
    MemorySPSCQueueTTest();
    MemoryMPSCQueueTTest();
    MemoryMPMCQueueTTest();
    MemoryThrdChunkMemoryTest();
    MemoryThrdChunkMemoryTTest();

    // Stdlib
    StdlibHashMapTest();
    StdlibArrayVectorTest();
    StdlibStdlibInternalTest();
    StdlibHelperTest();
    StdlibTypesTest();
    StdlibPerfectHashMapTest();
    StdlibThrdHashMapTTest();
    StdlibFixedFloatTest();
    StdlibOctreeTest();
    #ifndef __aarch64__
        StdlibSimdTest();
    #endif

    // Object
    ObjectModelTest();

    // Pathfinding
    PathfindingJpsTest();
    LightLimitTest();
    DynamicLightTest();
    ParticleEmitterTest();
    MapObjectTest();
    ListPoolTest();
    EntityPropertyTest();
    MapEntityWorldTest();
    ObjectStoreTest();
    ObjectFarTest();
    PhysicsHitboxTest();
    PhysicsChainTest();
    EnvironmentWeatherTest();
    SlotAnimatorTest();

    #if TEST_SYSTEMS
        // Systems
        LocalizationLanguageTest();
        UIUILayoutTest();
        UIUIThemeTest();
        UIUITextTest();
        AssetArchiveTest();
        AudioCommandTest();
        #if _WIN32
            DRMTest();
        #endif
        SystemFileUtilsTest();
        SystemConsoleCommandTest();

        #if TEST_QOI
            QoiTest();
            PngTest();
        #endif
    #endif

    #if TEST_VOXEL
        VoxelWorldMapTest();
    #endif

    TEST_FOOTER();

    return _test_global_assert_error_count ? 1 : 0;
}
