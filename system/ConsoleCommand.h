/**
 * Text command table (admin commands of the servers, console of the editor/game, chat commands, ...)
 *
 * An application has one (or more) tables of ConsoleCommand entries. A command line is "<name> <arguments>"
 * (a leading '/' of chat/console input is removed by the caller), the handler parses its arguments itself
 * (console_argument_word()/console_argument_uint(), the rest of the line is the remaining arguments string) and
 * writes its text output (console_output_append()/console_output_printf()). How the output is shown (network
 * response, log, console window) and what happens with unknown commands (error, forwarding, queue for another
 * library) is up to the caller.
 *
 * @example
 *      static CONSTEXPR const ConsoleCommand _auth_admin_commands[] = {
 *          {"status", "", "Workers, connections, jobs", auth_admin_status},
 *          {"revoke", "<account_id>", "End the session of an account", auth_admin_revoke},
 *      };
 *
 *      char text[1024];
 *      ConsoleOutput output;
 *      console_output_init(&output, text, sizeof(text));
 *
 *      const int16 status = console_command_execute(app, _auth_admin_commands, ARRAY_COUNT(_auth_admin_commands), line, &output);
 *
 *      // A handler casts the data of its application (the caller of the table decides what it is)
 *      static int16 auth_admin_status(void* const data, const char* const arguments, ConsoleOutput* const out) NO_EXCEPT
 *      {
 *          AppData* const app = (AppData *) data;
 *          ...
 *      }
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SYSTEM_CONSOLE_COMMAND_H
#define COMS_SYSTEM_CONSOLE_COMMAND_H

#include <stdarg.h>

#include "../stdlib/Stdlib.h"
#include "../utils/StringUtils.h"
#include "../utils/SimpleStringUtils.h"

// Max. length of a command name
#define CONSOLE_COMMAND_NAME_LENGTH 32

// Max. length of one console_output_printf() output (longer output is cut)
#define CONSOLE_OUTPUT_PRINTF_LENGTH 512

// Applications may define more (negative) codes, e.g. AdminStatus uses the same values
enum ConsoleStatus : int16 {
    CONSOLE_STATUS_OK = 0,

    CONSOLE_STATUS_FAILURE = -1,
    CONSOLE_STATUS_UNKNOWN_COMMAND = -2,
    CONSOLE_STATUS_INVALID_ARGUMENT = -3,
    CONSOLE_STATUS_NOT_FOUND = -4,
};

// Text output of a command, cut at capacity - 1 characters (the memory is provided by the caller)
struct ConsoleOutput {
    char* text;

    // Characters text can hold (incl. the null terminator)
    int32 capacity;
    int32 length;

    bool truncated;
};

/**
 * @param void*             data      Data of the application (e.g. its AppData), passed through by the caller of the
 *                                    table, the handler casts it
 * @param const char*       arguments Rest of the command line after the name (never NULL)
 * @param ConsoleOutput*    out       Text output
 *
 * @return int16 ConsoleStatus (or a status of the application)
 */
typedef int16 (*ConsoleCommandHandler)(void* data, const char* arguments, ConsoleOutput* out);

// @question Consider to replace with hash map for faster lookups
struct ConsoleCommand {
    const char* name;

    // Usage of the arguments for the help, e.g. "<character_id>" or "[on|off]"
    const char* arguments;
    const char* description;

    ConsoleCommandHandler handler;
};

/**
 * @param ConsoleOutput*    out         Output
 * @param char*             text        Memory of the output
 * @param int32             capacity    Characters text can hold (incl. the null terminator)
 *
 * @return void
 */
inline
void console_output_init(ConsoleOutput* const __restrict out, char* const __restrict text, int32 capacity) NO_EXCEPT
{
    ASSERT_TRUE(capacity > 0);

    out->text = text;
    out->capacity = capacity;
    out->length = 0;
    out->truncated = false;
    text[0] = '\0';
}

/**
 * Removes the output (e.g. a list is replaced by an error message)
 */
FORCE_INLINE
void console_output_clear(ConsoleOutput* const out) NO_EXCEPT
{
    out->length = 0;
    out->truncated = false;
    out->text[0] = '\0';
}

/**
 * Appends text to the output, a full output is cut (the output stays \0 terminated)
 */
inline
void console_output_append(ConsoleOutput* const __restrict out, const char* const __restrict text, int32 length) NO_EXCEPT
{
    const int32 remaining = out->capacity - 1 - out->length;

    const int32 copy = length < remaining ? length : remaining;
    memcpy(out->text + out->length, text, copy);

    out->length += copy;
    out->text[out->length] = '\0';

    if (copy < length) {
        out->truncated = true;
    }
}

/**
 * String literal: console_output_append(out, simple_string_literal<const char>("text\n")), the length is known at
 * compile time
 */
FORCE_INLINE
void console_output_append(ConsoleOutput* const __restrict out, SimpleString<const char> text) NO_EXCEPT
{
    console_output_append(out, text.str, text.length);
}

/**
 * Appends formatted text (format of sprintf_fast(), one call is cut at CONSOLE_OUTPUT_PRINTF_LENGTH characters)
 */
inline
void console_output_printf(ConsoleOutput* const __restrict out, const char* __restrict format, ...) NO_EXCEPT
{
    char text[CONSOLE_OUTPUT_PRINTF_LENGTH];

    va_list args;
    va_start(args, format);
    const int32 length = vsprintf_fast(text, (int32) sizeof(text), format, args);
    va_end(args);

    console_output_append(out, text, length);
}

/**
 * Appends an item to a comma separated list that is wrapped at line_length characters
 * (e.g. the names of all settings), console_output_list_end() finishes the last line
 *
 * @param ConsoleOutput*    out         Output
 * @param const char*       text        Item
 * @param int32             length      Length of the item
 * @param int32             line_length Max. characters per line
 *
 * @return void
 */
inline
void console_output_list_add(ConsoleOutput* const __restrict out, const char* const __restrict text, int32 length, int32 line_length) NO_EXCEPT
{
    // Length of the current line
    int32 line_start = out->length;
    while (line_start > 0 && out->text[line_start - 1] != '\n') {
        --line_start;
    }

    const int32 current = out->length - line_start;

    if (current && current + 2 + length >= line_length) {
        console_output_append(out, simple_string_literal<const char>("\n  "));
    } else if (current) {
        console_output_append(out, simple_string_literal<const char>(", "));
    } else {
        console_output_append(out, simple_string_literal<const char>("  "));
    }

    console_output_append(out, text, length);
}

/**
 * Finishes the current line of a list (no-op if the output already ends with a line break)
 */
inline
void console_output_list_end(ConsoleOutput* const out) NO_EXCEPT
{
    if (out->length && out->text[out->length - 1] != '\n') {
        console_output_append(out, simple_string_literal<const char>("\n"));
    }
}

/**
 * Replaces control characters (e.g. of untrusted names or command lines before they are logged/printed)
 */
inline
void console_text_sanitize(char* text) NO_EXCEPT
{
    for (; *text; ++text) {
        if ((byte) *text < 0x20) {
            *text = '?';
        }
    }
}

/**
 * Reads the next word of the arguments (separated by spaces/tabs)
 *
 * @param const char** arguments    Arguments, moved past the word
 * @param char*        word         Output word (\0 terminated, cut at capacity - 1 characters)
 * @param int32        capacity     Characters word can hold (incl. the null terminator)
 *
 * @return int32 Length of the word, 0 if there is none
 */
inline
int32 console_argument_word(
    const char** const __restrict arguments,
    char* const __restrict word, int32 capacity
) NO_EXCEPT
{
    str_skip_whitespace(arguments);

    int32 length = 0;
    while (**arguments && **arguments != ' ' && **arguments != '\t') {
        if (length < capacity - 1) {
            word[length++] = **arguments;
        }

        ++*arguments;
    }

    word[length] = '\0';

    // The arguments of the next word / the rest of the line start at the next word
    str_skip_whitespace(arguments);

    return length;
}

/**
 * Reads the next word of the arguments as unsigned number
 *
 * @return bool False if the word is missing or not a number
 */
inline
bool console_argument_uint(
    const char** const __restrict arguments,
    uint64* const __restrict value
) NO_EXCEPT
{
    char word[24];
    const int32 length = console_argument_word(arguments, word, sizeof(word));

    if (!length || length > 19) {
        return false;
    }

    for (int32 i = 0; i < length; ++i) {
        if (word[i] < '0' || word[i] > '9') {
            return false;
        }
    }

    *value = (uint64) str_to_int(word);

    return true;
}

/**
 * Finds the command of a command line
 *
 * @param const ConsoleCommand* commands     Command table
 * @param int32                 count        Amount of commands
 * @param const char*           line         Command line ("<name> <arguments>")
 * @param const char**          arguments    Output: rest of the line after the name
 *
 * @return const ConsoleCommand* NULL if the name isn't in the table
 */
inline
const ConsoleCommand* console_command_find(
    const ConsoleCommand* const __restrict commands,
    int32 count,
    const char* __restrict line,
    const char** const __restrict arguments
) NO_EXCEPT
{
    char name[CONSOLE_COMMAND_NAME_LENGTH];
    console_argument_word(&line, name, sizeof(name));

    *arguments = line;

    for (int32 i = 0; i < count; ++i) {
        if (str_compare(commands[i].name, name) == 0) {
            return &commands[i];
        }
    }

    return NULL;
}

/**
 * Writes the command list (one line per command: "<prefix><name> <arguments> - <description>")
 *
 * @param const ConsoleCommand* commands    Command table
 * @param int32                 count       Amount of commands
 * @param const char*           prefix      Prefix of the names (e.g. "/" for console/chat input, "" = none)
 * @param ConsoleOutput*        out         Output
 *
 * @return void
 */
inline
void console_command_help(
    const ConsoleCommand* const __restrict commands,
    int32 count,
    const char* const __restrict prefix,
    ConsoleOutput* const __restrict out
) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        const ConsoleCommand* const command = &commands[i];

        if (command->arguments[0]) {
            console_output_printf(out, "%s%s %s - %s\n", prefix, command->name, command->arguments, command->description);
        } else {
            console_output_printf(out, "%s%s - %s\n", prefix, command->name, command->description);
        }
    }
}

/**
 * Executes a command line
 *
 * "help" lists the commands of the table (unless the table has its own "help" command).
 * Unknown commands write no output, the caller decides what happens with them (error message, forwarding, ...).
 *
 * @param void*                 data        Data of the application (passed to the handler)
 * @param const ConsoleCommand* commands    Command table
 * @param int32                 count       Amount of commands
 * @param const char*           line        Command line ("<name> <arguments>")
 * @param const char*           prefix      Prefix of the names in the help (e.g. "/", "" = none)
 * @param ConsoleOutput*        out         Output
 *
 * @return int16 Status of the handler, CONSOLE_STATUS_UNKNOWN_COMMAND if the name isn't in the table
 */
inline
int16 console_command_execute(
    void* const __restrict data,
    const ConsoleCommand* const __restrict commands,
    int32 count,
    const char* const __restrict line,
    const char* const __restrict prefix,
    ConsoleOutput* const __restrict out
) NO_EXCEPT
{
    const char* arguments;
    const ConsoleCommand* const command = console_command_find(commands, count, line, &arguments);
    if (command) {
        return command->handler(data, arguments, out);
    }

    const char* rest = line;
    char name[CONSOLE_COMMAND_NAME_LENGTH];
    console_argument_word(&rest, name, sizeof(name));

    if (str_compare(name, "help") == 0) {
        console_output_printf(out, "%shelp - This list\n", prefix);
        console_command_help(commands, count, prefix, out);

        return CONSOLE_STATUS_OK;
    }

    return CONSOLE_STATUS_UNKNOWN_COMMAND;
}

#endif
