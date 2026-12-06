/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_CONSOLE_H
#define COMS_PLATFORM_LINUX_CONSOLE_H

#include <unistd.h>
#include <errno.h>

#include "../../stdlib/Stdlib.h"

/**
 * Writes text to a file descriptor (no formatting, no buffering: the text is handed to the OS right away)
 *
 * Same api as platform/win32/Console.h. Unlike printf() there is no C library buffer in between: a line written
 * with one call doesn't mix with the lines of other threads, and nothing has to be flushed.
 *
 * @param int         fd     STDOUT_FILENO or STDERR_FILENO
 * @param const char* text   Text (UTF-8, not \0 terminated)
 * @param int32       length Bytes
 */
static inline
void console_write_handle(int fd, const char* __restrict text, int32 length) NO_EXCEPT
{
    // A pipe may take less than everything at once, a signal may interrupt the call
    while (length > 0) {
        const ssize_t written = write(fd, text, (size_t) length);
        if (written < 0 && errno == EINTR) {
            continue;
        }

        if (written <= 0) {
            return;
        }

        text += written;
        length -= (int32) written;
    }
}

/**
 * Writes text to the standard output
 */
FORCE_INLINE
void console_write(const char* __restrict text, int32 length) NO_EXCEPT
{
    console_write_handle(STDOUT_FILENO, text, length);
}

/**
 * Writes text to the standard error output
 */
FORCE_INLINE
void console_write_error(const char* __restrict text, int32 length) NO_EXCEPT
{
    console_write_handle(STDERR_FILENO, text, length);
}

/**
 * Reads the available text of the standard input (blocks until there is some)
 *
 * Same api as platform/win32/Console.h. A terminal returns one line per call (incl. its line break), a pipe/file
 * whatever is available (several lines or a part of a line). console_read_line() splits the text into lines.
 *
 * @param char*  buffer   Output (UTF-8, not \0 terminated)
 * @param int32  capacity Size of buffer in bytes
 *
 * @return int32 Bytes read, 0 at the end of the input (closed pipe/file, Ctrl+D in the terminal) or on an error
 */
static inline
int32 console_read(char* const buffer, int32 capacity) NO_EXCEPT
{
    for (;;) {
        const ssize_t length = read(STDIN_FILENO, buffer, (size_t) capacity);
        if (length < 0 && errno == EINTR) {
            continue;
        }

        return length > 0 ? (int32) length : 0;
    }
}

#endif
