#include "../TestFramework.h"
#include "../../input/KeyNames.h"

static void test_input_key_parse() {
    TEST_EQUALS(input_key_parse("W"), (uint16) (INPUT_KEYBOARD_PREFIX | 0x11));
    TEST_EQUALS(input_key_parse("w"), (uint16) (INPUT_KEYBOARD_PREFIX | 0x11));
    TEST_EQUALS(input_key_parse("0x11"), (uint16) (INPUT_KEYBOARD_PREFIX | 0x11));

    // Combined names: "Up / Num 8"
    TEST_EQUALS(input_key_parse("up"), (uint16) (INPUT_KEYBOARD_PREFIX | 0x48));
    TEST_EQUALS(input_key_parse("Page_Up"), (uint16) (INPUT_KEYBOARD_PREFIX | 0x49));

    TEST_EQUALS(input_key_parse("0x1FF"), 0);
    TEST_EQUALS(input_key_parse("0xZZ"), 0);
    TEST_EQUALS(input_key_parse("not a key"), 0);
    TEST_EQUALS(input_key_parse(""), 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main InputKeyNamesTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_input_key_parse);

    TEST_FINALIZE();

    return 0;
}
