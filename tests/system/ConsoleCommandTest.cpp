#include "../TestFramework.h"
#include "../../system/ConsoleCommand.h"

/**
 * Tests for the text command table (cOMS/system/ConsoleCommand.h)
 */

struct ConsoleCommandTestData {
    int32 calls;
    char word[16];
    const char* rest;
};

static int16 console_command_test_echo(void* const data, const char* arguments, ConsoleOutput* const out) NO_EXCEPT
{
    ConsoleCommandTestData* const test = (ConsoleCommandTestData *) data;
    ++test->calls;

    console_argument_word(&arguments, test->word, sizeof(test->word));
    test->rest = arguments;

    console_output_printf(out, "echo %s\n", test->word);

    return CONSOLE_STATUS_OK;
}

static int16 console_command_test_fail(void* const data, const char* const arguments, ConsoleOutput* const out) NO_EXCEPT
{
    (void) data;
    (void) arguments;
    console_output_append(out, simple_string_literal<const char>("bad\n"));

    return CONSOLE_STATUS_INVALID_ARGUMENT;
}

static const ConsoleCommand _console_command_test_table[] = {
    {"echo", "<word> [rest]", "Echoes the first word", console_command_test_echo},
    {"fail", "", "Always fails", console_command_test_fail},
};

static void test_console_output_append()
{
    char text[8];
    ConsoleOutput out;
    console_output_init(&out, text, sizeof(text));

    TEST_EQUALS(out.length, 0);
    TEST_EQUALS(text[0], '\0');

    console_output_append(&out, simple_string_literal<const char>("abc"));
    TEST_EQUALS(out.length, 3);
    TEST_FALSE(out.truncated);
    TEST_EQUALS(strcmp(text, "abc"), 0);

    // 7 characters + \0 fit, the rest is cut
    console_output_append(&out, simple_string_literal<const char>("defghij"));
    TEST_EQUALS(out.length, 7);
    TEST_TRUE(out.truncated);
    TEST_EQUALS(strcmp(text, "abcdefg"), 0);

    console_output_clear(&out);
    TEST_EQUALS(out.length, 0);
    TEST_FALSE(out.truncated);
    TEST_EQUALS(text[0], '\0');
}

static void test_console_output_printf()
{
    char text[16];
    ConsoleOutput out;
    console_output_init(&out, text, sizeof(text));

    console_output_printf(&out, "%d-%s", 42, "ab");
    TEST_EQUALS(out.length, 5);
    TEST_EQUALS(strcmp(text, "42-ab"), 0);

    // Cut at the end of the output
    console_output_printf(&out, "%s", "0123456789abcdef");
    TEST_EQUALS(out.length, 15);
    TEST_TRUE(out.truncated);
    TEST_EQUALS(strcmp(text, "42-ab0123456789"), 0);
}

static void test_console_output_list()
{
    char text[64];
    ConsoleOutput out;
    console_output_init(&out, text, sizeof(text));

    console_output_list_add(&out, "alpha", 5, 16);
    console_output_list_add(&out, "beta", 4, 16);
    // "  alpha, beta" + ", gamma" > 16 -> new line
    console_output_list_add(&out, "gamma", 5, 16);
    console_output_list_end(&out);

    TEST_EQUALS(strcmp(text, "  alpha, beta\n  gamma\n"), 0);

    // Already ends with a line break
    console_output_list_end(&out);
    TEST_EQUALS(strcmp(text, "  alpha, beta\n  gamma\n"), 0);
}

static void test_console_argument_word()
{
    const char* arguments = "  first\tsecond  rest of line";
    char word[6];

    TEST_EQUALS(console_argument_word(&arguments, word, sizeof(word)), 5);
    TEST_EQUALS(strcmp(word, "first"), 0);

    // Cut at capacity - 1, the rest of the word is skipped
    TEST_EQUALS(console_argument_word(&arguments, word, sizeof(word)), 5);
    TEST_EQUALS(strcmp(word, "secon"), 0);
    TEST_EQUALS(strcmp(arguments, "rest of line"), 0);

    const char* empty = "   ";
    TEST_EQUALS(console_argument_word(&empty, word, sizeof(word)), 0);
    TEST_EQUALS(word[0], '\0');
}

static void test_console_argument_uint()
{
    uint64 value = 0;

    const char* arguments = "123 x";
    TEST_TRUE(console_argument_uint(&arguments, &value));
    TEST_EQUALS(value, 123);
    TEST_FALSE(console_argument_uint(&arguments, &value));

    const char* missing = "";
    TEST_FALSE(console_argument_uint(&missing, &value));

    const char* too_long = "12345678901234567890";
    TEST_FALSE(console_argument_uint(&too_long, &value));
}

static void test_console_text_sanitize()
{
    char text[] = "a\nb\tc\x1b";
    console_text_sanitize(text);

    TEST_EQUALS(strcmp(text, "a?b?c?"), 0);
}

static void test_console_command_find()
{
    const char* arguments = NULL;

    const ConsoleCommand* command = console_command_find(
        _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "echo  hello world", &arguments
    );
    TEST_TRUE(command == &_console_command_test_table[0]);
    TEST_EQUALS(strcmp(arguments, "hello world"), 0);

    command = console_command_find(
        _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "fail", &arguments
    );
    TEST_TRUE(command == &_console_command_test_table[1]);
    TEST_EQUALS(arguments[0], '\0');

    // Only full names match
    command = console_command_find(
        _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "ech", &arguments
    );
    TEST_TRUE(command == NULL);
}

static void test_console_command_execute()
{
    char text[256];
    ConsoleOutput out;
    console_output_init(&out, text, sizeof(text));

    ConsoleCommandTestData data = {};

    int16 status = console_command_execute(
        &data, _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "echo hi there", "", &out
    );
    TEST_EQUALS(status, CONSOLE_STATUS_OK);
    TEST_EQUALS(data.calls, 1);
    TEST_EQUALS(strcmp(data.word, "hi"), 0);
    TEST_EQUALS(strcmp(data.rest, "there"), 0);
    TEST_EQUALS(strcmp(text, "echo hi\n"), 0);

    // The status of the handler is returned
    console_output_clear(&out);
    status = console_command_execute(
        &data, _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "fail", "", &out
    );
    TEST_EQUALS(status, CONSOLE_STATUS_INVALID_ARGUMENT);
    TEST_EQUALS(strcmp(text, "bad\n"), 0);

    // Unknown: no output, the caller decides
    console_output_clear(&out);
    status = console_command_execute(
        &data, _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "nope 1", "", &out
    );
    TEST_EQUALS(status, CONSOLE_STATUS_UNKNOWN_COMMAND);
    TEST_EQUALS(out.length, 0);

    // Built-in help (with the name prefix)
    console_output_clear(&out);
    status = console_command_execute(
        &data, _console_command_test_table, (int32) ARRAY_COUNT(_console_command_test_table), "help", "/", &out
    );
    TEST_EQUALS(status, CONSOLE_STATUS_OK);
    TEST_EQUALS(
        strcmp(text, "/help - This list\n/echo <word> [rest] - Echoes the first word\n/fail - Always fails\n"), 0
    );
    TEST_EQUALS(data.calls, 1);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main SystemConsoleCommandTest
#endif

int main() {
    TEST_INIT(64);

    TEST_RUN(test_console_output_append);
    TEST_RUN(test_console_output_printf);
    TEST_RUN(test_console_output_list);
    TEST_RUN(test_console_argument_word);
    TEST_RUN(test_console_argument_uint);
    TEST_RUN(test_console_text_sanitize);
    TEST_RUN(test_console_command_find);
    TEST_RUN(test_console_command_execute);

    TEST_FINALIZE();

    return 0;
}
