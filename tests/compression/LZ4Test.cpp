#include "../TestFramework.h"
#include "../../compression/LZ4.h"

/**
 * LZ4 tests
 *
 * Every block is decoded into an output that has exactly the decompressed size, the bytes behind it must not change.
 */

#define LZ4_TEST_SIZE 4096
#define LZ4_TEST_GUARD 64

static byte lz4_test_in[LZ4_TEST_SIZE];
static byte lz4_test_encoded[LZ4_TEST_SIZE * 2];
static byte lz4_test_out[LZ4_TEST_SIZE + LZ4_TEST_GUARD];

// Decodes into an output with out_capacity bytes, -2 if something was written behind it
static int32 lz4_test_decode(const byte* encoded, uint32 encoded_size, uint32 out_capacity) {
    memset(lz4_test_out, 0xCD, sizeof(lz4_test_out));
    const int32 decoded = lz4_decode_safe(encoded, encoded_size, lz4_test_out, out_capacity);

    for (uint32 i = out_capacity; i < out_capacity + LZ4_TEST_GUARD; ++i) {
        if (lz4_test_out[i] != 0xCD) {
            return -2;
        }
    }

    return decoded;
}

// Both encoders
static bool lz4_test_round_trip(uint32 size) {
    static uint32 table[LZ4_FAST_HASH_SIZE];

    const uint32 encoded_size[] = {
        lz4_encode(lz4_test_in, size, lz4_test_encoded),
        lz4_encode_fast(lz4_test_in, size, lz4_test_encoded + LZ4_TEST_SIZE, LZ4_TEST_SIZE, table)
    };

    for (int32 i = 0; i < 2; ++i) {
        const byte* const encoded = lz4_test_encoded + i * LZ4_TEST_SIZE;
        if (!encoded_size[i]
            || lz4_test_decode(encoded, encoded_size[i], size) != (int32) size
            || memcmp(lz4_test_in, lz4_test_out, size) != 0
        ) {
            return false;
        }

        // One byte too small
        if (lz4_test_decode(encoded, encoded_size[i], size - 1) != -1) {
            return false;
        }
    }

    return true;
}

static void test_lz4_patterns() {
    // The distance of the matches is the period, the decoder has different copies for short + long distances
    bool is_ok = true;
    for (uint32 period = 1; period <= 40; ++period) {
        for (uint32 size = 1; size <= 600; size += 1 + size / 40) {
            for (uint32 i = 0; i < size; ++i) {
                lz4_test_in[i] = (byte) ((i % period) * 37 + 1);
            }

            is_ok &= lz4_test_round_trip(size);
        }
    }

    TEST_TRUE(is_ok);
}

static void test_lz4_random() {
    // Incompressible, then mixed with repetitions
    uint32 seed = 1;
    bool is_ok = true;
    for (uint32 repeat = 0; repeat < 4; ++repeat) {
        for (uint32 i = 0; i < 3000; ++i) {
            seed = seed * 1664525 + 1013904223;
            lz4_test_in[i] = repeat && i > 100 && (i / 50) % (repeat + 1)
                ? lz4_test_in[i - 100]
                : (byte) (seed >> 24);
        }

        is_ok &= lz4_test_round_trip(3000);
    }

    TEST_TRUE(is_ok);
}

static void test_lz4_corrupted() {
    for (uint32 i = 0; i < 1000; ++i) {
        lz4_test_in[i] = (byte) ((i % 23) * (i / 200 + 1));
    }

    const uint32 encoded_size = lz4_encode(lz4_test_in, 1000, lz4_test_encoded);

    // Every byte is replaced with a few values, the content can be wrong but nothing is written behind the output
    bool is_ok = true;
    const byte values[] = { 0x00, 0x0F, 0xF0, 0xFF };
    for (uint32 i = 0; i < encoded_size; ++i) {
        const byte original = lz4_test_encoded[i];
        for (int32 j = 0; j < (int32) ARRAY_COUNT(values); ++j) {
            lz4_test_encoded[i] = values[j];
            const int32 decoded = lz4_test_decode(lz4_test_encoded, encoded_size, 1000);
            is_ok &= decoded >= -1 && decoded <= 1000;
        }
        lz4_test_encoded[i] = original;
    }

    // Missing end
    for (uint32 i = 0; i < encoded_size; ++i) {
        const int32 decoded = lz4_test_decode(lz4_test_encoded, i, 1000);
        is_ok &= decoded >= -1 && decoded < 1000;
    }

    TEST_TRUE(is_ok);

    // Match in front of the output, match without a distance
    const byte before_output[] = { 0x10, 'a', 0x02, 0x00 };
    const byte no_distance[] = { 0x10, 'a', 0x00, 0x00 };
    TEST_EQUALS(lz4_test_decode(before_output, sizeof(before_output), 100), -1);
    TEST_EQUALS(lz4_test_decode(no_distance, sizeof(no_distance), 100), -1);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main CompressionLZ4Test
#endif

int main() {
    TEST_INIT(10);

    TEST_RUN(test_lz4_patterns);
    TEST_RUN(test_lz4_random);
    TEST_RUN(test_lz4_corrupted);

    TEST_FINALIZE();

    return 0;
}
