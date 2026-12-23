#include "../TestFramework.h"
#include "../../compression/Huffman.h"

/**
 * Huffman tests
 *
 * The table is always dumped + loaded, the decoder only knows the loaded table.
 */

// Returns the encoded size in bits, -1 on any failure
static int64 huffman_test_round_trip(const byte* text, int64 length, byte* encoded, byte* decoded) {
    Huffman hf;
    huffman_init(&hf, text);

    byte table[HUFFMAN_TABLE_SIZE];
    huffman_dump(&hf, table);

    // Garbage in the output buffer must not have an influence
    memset(encoded, 0xFF, (size_t) length * 2 + 1);
    const int64 bits = huffman_encode(&hf, text, encoded);

    Huffman loaded;
    memset(&loaded, 0xCC, sizeof(loaded));
    if (!huffman_load(&loaded, table)
        || huffman_decode(&loaded, encoded, decoded, (uint64) bits) != length
        || memcmp(text, decoded, (size_t) length + 1) != 0
    ) {
        return -1;
    }

    return bits;
}

static void test_huffman_text() {
    byte encoded[256];
    byte decoded[256];

    // Frequencies 5, 2, 2, 1, 1 -> 23 bits
    const char* const abra = "abracadabra";
    TEST_EQUALS(huffman_test_round_trip((const byte *) abra, 11, encoded, decoded), 23);

    const char* const text = "The quick brown fox jumps over the lazy dog, again and again and again.";
    const int64 bits = huffman_test_round_trip((const byte *) text, (int64) strlen(text), encoded, decoded);
    TEST_TRUE(bits > 0);
    TEST_TRUE(bits < (int64) strlen(text) * 8);
}

static void test_huffman_edge_cases() {
    byte encoded[64];
    byte decoded[64];

    TEST_EQUALS(huffman_test_round_trip((const byte *) "", 0, encoded, decoded), 0);
    TEST_EQUALS(huffman_test_round_trip((const byte *) "a", 1, encoded, decoded), 1);
    TEST_EQUALS(huffman_test_round_trip((const byte *) "aaaaaaaaaa", 10, encoded, decoded), 10);
    TEST_EQUALS(huffman_test_round_trip((const byte *) "ab", 2, encoded, decoded), 2);
}

static void test_huffman_all_characters() {
    static byte text[255 * 16 + 1];
    static byte encoded[sizeof(text) * 2];
    static byte decoded[sizeof(text) * 8 + 1];

    for (int32 i = 0; i < 255 * 16; ++i) {
        text[i] = (byte) (1 + (i * 7) % 255);
    }
    text[255 * 16] = 0;

    // 255 equally frequent characters: 1 code with 7 bits, 254 with 8 bits
    TEST_EQUALS(huffman_test_round_trip(text, 255 * 16, encoded, decoded), 16 * (7 + 254 * 8));
}

// Fibonacci frequencies create the longest codes
static void test_huffman_long_codes() {
    static byte text[50000];
    static byte encoded[sizeof(text) * 2 + 1];
    static byte decoded[sizeof(text) * 8 + 1];

    int32 length = 0;
    int32 a = 1;
    int32 b = 1;
    int32 characters = 0;
    while (length + a < (int32) sizeof(text)) {
        memset(text + length, 1 + characters++, a);
        length += a;

        const int32 next = a + b;
        a = b;
        b = next;
    }
    text[length] = 0;

    Huffman hf;
    huffman_init(&hf, text);
    TEST_EQUALS((int32) hf.code_length[1], characters - 1);
    TEST_TRUE(characters - 1 > 16);

    TEST_TRUE(huffman_test_round_trip(text, length, encoded, decoded) > 0);
}

static void test_huffman_invalid() {
    Huffman hf;
    huffman_init(&hf, (const byte *) "abracadabra");

    // Unknown character
    byte encoded[16];
    TEST_EQUALS(huffman_encode(&hf, (const byte *) "abx", encoded), -1);

    // Data ends within a code
    byte decoded[128];
    const int64 bits = huffman_encode(&hf, (const byte *) "c", encoded);
    TEST_TRUE(bits > 1);
    TEST_EQUALS(huffman_decode(&hf, encoded, decoded, (uint64) bits - 1), -1);

    // The second code of a table with 1 character doesn't exist
    huffman_init(&hf, (const byte *) "aaa");
    encoded[0] = 0xFF;
    TEST_EQUALS(huffman_decode(&hf, encoded, decoded, 3), -1);

    // Too many codes, too long codes, unused codes
    byte table[HUFFMAN_TABLE_SIZE] = {};
    TEST_TRUE(huffman_load(&hf, table));
    table['a'] = table['b'] = table['c'] = 1;
    TEST_FALSE(huffman_load(&hf, table));
    table['b'] = table['c'] = 2;
    TEST_TRUE(huffman_load(&hf, table));
    table['c'] = 3;
    TEST_FALSE(huffman_load(&hf, table));
    table['a'] = 0;
    table['c'] = 2;
    TEST_FALSE(huffman_load(&hf, table));
    table['a'] = HUFFMAN_CODE_LENGTH_MAX + 1;
    TEST_FALSE(huffman_load(&hf, table));
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main CompressionHuffmanTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_huffman_text);
    TEST_RUN(test_huffman_edge_cases);
    TEST_RUN(test_huffman_all_characters);
    TEST_RUN(test_huffman_long_codes);
    TEST_RUN(test_huffman_invalid);

    TEST_FINALIZE();

    return 0;
}
