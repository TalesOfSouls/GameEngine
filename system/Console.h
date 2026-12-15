/**
 * Terminal output without the C library (replacement of printf()/fprintf(stderr, ...)/fputs())
 *
 * The format is the one of sprintf_fast() (e.g. %s, %d, %u, %l = int64, %f2 = 2 decimals, %T = hh:mm:ss), not the
 * one of printf(): no widths/padding, no %x/%e/%g/%p. Keep printf() where a format can't be expressed (and don't mix
 * both in one program: printf() is buffered, these functions write right away -> the order can change).
 *
 * Every call is one write of the OS: lines of parallel threads don't mix, no fflush() needed.
 * A line longer than CONSOLE_LINE_LENGTH - 1 bytes is cut.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SYSTEM_CONSOLE_H
#define COMS_SYSTEM_CONSOLE_H

#include <stdarg.h>

#include "../stdlib/Stdlib.h"
#include "../utils/StringUtils.h"
#include "../utils/SimpleStringUtils.h"

#if _WIN32
    #include "../platform/win32/Console.h"
#elif __linux__
    #include "../platform/linux/Console.h"
#endif

#ifndef CONSOLE_LINE_LENGTH
    #define CONSOLE_LINE_LENGTH 4096
#endif

inline
int32 printf_fast(const char* __restrict format, ...) NO_EXCEPT
{
    char buffer[CONSOLE_LINE_LENGTH];

    va_list args;
    va_start(args, format);
    const int32 length = vsprintf_fast(buffer, (int32) sizeof(buffer), format, args);
    va_end(args);

    console_write(buffer, length);

    return length;
}

inline
int32 eprintf_fast(const char* __restrict format, ...) NO_EXCEPT
{
    char buffer[CONSOLE_LINE_LENGTH];

    va_list args;
    va_start(args, format);
    const int32 length = vsprintf_fast(buffer, (int32) sizeof(buffer), format, args);
    va_end(args);

    console_write_error(buffer, length);

    return length;
}

/**
 * Formatted output to the debug output (compiler_debug_print(): debugger on msvc, logcat on android, else stdout)
 *
 * For messages without log memory (e.g. before the setup or after the cleanup), otherwise use LOG_*
 */
inline
int32 debug_printf_fast(const char* __restrict format, ...) NO_EXCEPT
{
    char buffer[CONSOLE_LINE_LENGTH];

    va_list args;
    va_start(args, format);
    const int32 length = vsprintf_fast(buffer, (int32) sizeof(buffer), format, args);
    va_end(args);

    compiler_debug_print(buffer);

    return length;
}

FORCE_INLINE
void print_fast(const char* __restrict text, int32 length) NO_EXCEPT
{
    console_write(text, length);
}

// Line reader of the standard input (replacement of fgets(), the memory is provided by the caller)
struct ConsoleInput {
    // Text read by console_read() that isn't returned as line yet
    char* buffer;
    int32 capacity;
    int32 length;
    int32 pos;

    // A redirected input can start with a UTF-8 BOM (e.g. a PowerShell pipe), it is skipped once
    bool is_started;
};

/**
 * @param ConsoleInput* input    Line reader
 * @param char*         buffer   Read buffer (e.g. the max. line length)
 * @param int32         capacity Size of buffer in bytes (min. 4)
 *
 * @return void
 */
inline
void console_input_init(ConsoleInput* const __restrict input, char* const __restrict buffer, int32 capacity) NO_EXCEPT
{
    ASSERT_TRUE(capacity >= 4);

    input->buffer = buffer;
    input->capacity = capacity;
    input->length = 0;
    input->pos = 0;
    input->is_started = false;
}

/**
 * Reads the next line of the standard input (blocks until a line is complete)
 *
 * The line break (\n or \r\n) isn't part of the line. A line longer than capacity - 1 bytes is cut, the rest of the
 * line is skipped. The last line of a pipe/file doesn't need a line break.
 *
 * @param ConsoleInput* input    Line reader
 * @param char*         line     Output line (\0 terminated)
 * @param int32         capacity Size of line in bytes (incl. the null terminator)
 *
 * @return int32 Length of the line, -1 at the end of the input
 */
inline
int32 console_read_line(ConsoleInput* const __restrict input, char* const __restrict line, int32 capacity) NO_EXCEPT
{
    int32 length = 0;
    bool has_text = false;

    for (;;) {
        if (input->pos >= input->length) {
            input->pos = 0;
            input->length = console_read(input->buffer, input->capacity);

            if (input->length <= 0) {
                input->length = 0;

                // End of the input, a last line without line break is still returned
                if (!has_text) {
                    return -1;
                }

                break;
            }

            if (!input->is_started) {
                input->is_started = true;

                if (input->length >= 3
                    && (byte) input->buffer[0] == 0xEF
                    && (byte) input->buffer[1] == 0xBB
                    && (byte) input->buffer[2] == 0xBF
                ) {
                    input->pos = 3;
                }
            }

            continue;
        }

        const char c = input->buffer[input->pos++];
        has_text = true;

        if (c == '\n') {
            break;
        }

        if (length < capacity - 1) {
            line[length++] = c;
        }
    }

    if (length && line[length - 1] == '\r') {
        --length;
    }

    line[length] = '\0';

    return length;
}

#endif
