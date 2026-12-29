#include "../TestFramework.h"
#include "../../encoding/Hex.h"

static void test_hex_encode_decode()
{
    char hex_buffer[32] = {};

    const byte data[] = {0x00, 0x1F, 0x2A, 0xAB};
    TEST_EQUALS(hex_encode(data, sizeof(data), hex_buffer), 8);
    TEST_TRUE(strcmp(hex_buffer, "001f2aab") == 0);

    TEST_EQUALS(hex_encode_upper(data, sizeof(data), hex_buffer), 8);
    TEST_TRUE(strcmp(hex_buffer, "001F2AAB") == 0);

    byte decoded[4] = {};
    TEST_EQUALS(hex_decode("001F2aab", 8, decoded), 4);
    TEST_MEMORY_EQUALS(decoded, data, sizeof(data));

    char byte_hex[3] = {};
    hex_encode_byte_upper((byte) 0x0F, byte_hex);
    TEST_TRUE(strcmp(byte_hex, "0F") == 0);

    wchar_t wide_hex[16] = {};
    TEST_EQUALS(hex_encode_upper(data, 2, wide_hex), 4);
    TEST_TRUE(wcscmp(wide_hex, L"001F") == 0);

    TEST_EQUALS(hex_decode("0G", 2, decoded), -1);
    TEST_EQUALS(hex_decode("ABC", 3, decoded), -1);
}

static void test_hex_int()
{
    char hex_buffer[32] = {};

    TEST_EQUALS(int_to_hex((uint32) 0xDEADBEEF, hex_buffer), 8);
    TEST_TRUE(strcmp(hex_buffer, "DEADBEEF") == 0);

    TEST_EQUALS(int_to_hex((uint64) 0, hex_buffer), 1);
    TEST_TRUE(strcmp(hex_buffer, "0") == 0);

    TEST_EQUALS(int_to_hex((byte) 0x0F, hex_buffer), 1);
    TEST_TRUE(strcmp(hex_buffer, "F") == 0);

    CONSTINIT_INT_TO_HEX(compile_time_hex, 0xBEEF, 8);
    TEST_TRUE(strcmp(compile_time_hex, "BEEF") == 0);

    TEST_EQUALS(hex_to_int("1A2B"), 0x1A2B);
    TEST_EQUALS(hex_to_int("ff"), 0xFF);
    TEST_EQUALS(hex_to_int("0"), 0);
    TEST_EQUALS(hex_to_int("xyz"), 0);
    TEST_EQUALS(hex_to_int("FF8000FF"), (int64) 0xFF8000FF);
}

static void test_hex_color()
{
    TEST_TRUE(hex_is_color("#A1B2C3"));
    TEST_TRUE(hex_is_color("#a1b2c3"));
    TEST_FALSE(hex_is_color("A1B2C3"));
    TEST_FALSE(hex_is_color("#GG0000"));

    v4_f32 color = {};
    hex_to_rgba(&color, "#FF8000FF");
    TEST_EQUALS_WITH_DELTA(color.r, 1.0f, 0.0001);
    TEST_EQUALS_WITH_DELTA(color.g, 128.0f / 255.0f, 0.0001);
    TEST_EQUALS_WITH_DELTA(color.b, 0.0f, 0.0001);
    TEST_EQUALS_WITH_DELTA(color.a, 1.0f, 0.0001);
}

static void test_hex_decode_exact() {
    byte out[4] = {};
    const byte expected[4] = {0x01, 0xAB, 0xFF, 0x20};

    TEST_TRUE(hex_decode_exact("01abFF20", out, sizeof(out)));
    TEST_MEMORY_EQUALS(out, expected, sizeof(out));

    // Too short, too long, empty and invalid
    TEST_FALSE(hex_decode_exact("01abFF", out, sizeof(out)));
    TEST_FALSE(hex_decode_exact("01abFF2", out, sizeof(out)));
    TEST_FALSE(hex_decode_exact("01abFF2030", out, sizeof(out)));
    TEST_FALSE(hex_decode_exact("", out, sizeof(out)));
    TEST_FALSE(hex_decode_exact("01abFFxx", out, sizeof(out)));
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main EncodingHexTest
#endif

int main() {
    TEST_INIT(64);

    TEST_RUN(test_hex_encode_decode);
    TEST_RUN(test_hex_decode_exact);
    TEST_RUN(test_hex_int);
    TEST_RUN(test_hex_color);

    TEST_FINALIZE();

    return 0;
}
