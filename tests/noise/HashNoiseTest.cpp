#include "../TestFramework.h"
#include "../../noise/HashNoise.h"

/**
 * Tests for the hash noise, all SIMD paths must return the same values
 */

static void test_hash_noise_range() {
    f32 sum = 0.0f;
    int32 wrong = 0;
    for (int32 i = 0; i < 4096; ++i) {
        const v3_f32 p = { (f32) (i & 15), (f32) ((i >> 4) & 15), (f32) (i >> 8) };
        const f32 hash = noise_hash13(p);
        const v3_f32 hash3 = noise_hash33(p);
        wrong += hash < 0.0f || hash >= 1.0f;
        for (int32 j = 0; j < 3; ++j) {
            wrong += hash3.vec[j] < 0.0f || hash3.vec[j] >= 1.0f;
        }
        sum += hash;

        // The noise is the hash at the integer positions
        wrong += noise_value_3d(p) != hash;
    }

    TEST_EQUALS(wrong, 0);
    TEST_EQUALS_WITH_DELTA(sum / 4096.0f, 0.5f, 0.03f);
}

static void test_hash_noise_simd() {
    CONSTEXPR int32 COUNT = 1024;
    alignas(64) static f32 x[COUNT];
    alignas(64) static f32 y[COUNT];
    alignas(64) static f32 z[COUNT];
    for (int32 i = 0; i < COUNT; ++i) {
        x[i] = (f32) i * 0.37f - 150.0f;
        y[i] = (f32) (i % 61) * 1.13f;
        z[i] = (f32) (i % 17) * 0.59f + 7.0f;
    }

    int32 wrong = 0;
    #if defined(__SSE4_2__) || defined(__ARM_NEON)
    for (int32 i = 0; i + 4 <= COUNT; i += 4) {
        alignas(64) f32 result[4];
        const f32_4 vx = load_f32_4(&x[i]);
        const f32_4 vy = load_f32_4(&y[i]);
        const f32_4 vz = load_f32_4(&z[i]);
        unload_f32_4(noise_value_3d_4(vx, vy, vz), result);
        for (int32 j = 0; j < 4; ++j) {
            wrong += fabsf(result[j] - noise_value_3d({ x[i + j], y[i + j], z[i + j] })) > 0.002f;
        }
    }
    #endif
    #ifdef __AVX2__
    for (int32 i = 0; i + 8 <= COUNT; i += 8) {
        alignas(64) f32 result[8];
        const f32_8 vx = load_f32_8(&x[i]);
        const f32_8 vy = load_f32_8(&y[i]);
        const f32_8 vz = load_f32_8(&z[i]);
        unload_f32_8(noise_value_3d_8(vx, vy, vz), result);
        for (int32 j = 0; j < 8; ++j) {
            wrong += fabsf(result[j] - noise_value_3d({ x[i + j], y[i + j], z[i + j] })) > 0.002f;
        }
    }
    #endif
    #ifdef __AVX512F__
    for (int32 i = 0; i + 16 <= COUNT; i += 16) {
        alignas(64) f32 result[16];
        const f32_16 vx = load_f32_16(&x[i]);
        const f32_16 vy = load_f32_16(&y[i]);
        const f32_16 vz = load_f32_16(&z[i]);
        unload_f32_16(noise_value_3d_16(vx, vy, vz), result);
        for (int32 j = 0; j < 16; ++j) {
            wrong += fabsf(result[j] - noise_value_3d({ x[i + j], y[i + j], z[i + j] })) > 0.002f;
        }
    }
    #endif
    TEST_EQUALS(wrong, 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main HashNoiseTest
#endif

int main() {
    TEST_INIT(200);

    TEST_RUN(test_hash_noise_range);
    TEST_RUN(test_hash_noise_simd);

    TEST_FINALIZE();

    return 0;
}
