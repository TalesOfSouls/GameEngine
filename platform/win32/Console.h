/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_CONSOLE_H
#define COMS_PLATFORM_WIN32_CONSOLE_H

#include "../../stdlib/Stdlib.h"
#include <windows.h>

/**
 * Writes text to a standard handle (no formatting, no buffering: the text is handed to the OS right away)
 *
 * Unlike printf() there is no CRT buffer in between: a line written with one call doesn't mix with the lines of
 * other threads, and nothing has to be flushed.
 *
 * @param DWORD       std_handle STD_OUTPUT_HANDLE or STD_ERROR_HANDLE
 * @param const char* text       Text (UTF-8, not \0 terminated)
 * @param int32       length     Bytes
 */
static inline
void console_write_handle(DWORD std_handle, const char* __restrict text, int32 length) NO_EXCEPT
{
    const HANDLE handle = GetStdHandle(std_handle);

    // No console (e.g. a GUI application without redirection) -> the output is dropped
    if (!handle || handle == INVALID_HANDLE_VALUE) {
        return;
    }

    // A pipe may take less than everything at once
    while (length > 0) {
        DWORD written = 0;
        if (!WriteFile(handle, text, (DWORD) length, &written, NULL) || !written) {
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
    console_write_handle(STD_OUTPUT_HANDLE, text, length);
}

/**
 * Writes text to the standard error output
 */
FORCE_INLINE
void console_write_error(const char* __restrict text, int32 length) NO_EXCEPT
{
    console_write_handle(STD_ERROR_HANDLE, text, length);
}

/**
 * Reads the available text of the standard input (blocks until there is some)
 *
 * An interactive console returns one line per call (incl. its line break), a pipe/file whatever is available
 * (several lines or a part of a line). console_read_line() splits the text into lines.
 *
 * @param char*  buffer   Output (UTF-8, not \0 terminated)
 * @param int32  capacity Size of buffer in bytes (min. 4)
 *
 * @return int32 Bytes read, 0 at the end of the input (closed pipe/file, Ctrl+Z in the console) or on an error
 */
static inline
int32 console_read(char* const buffer, int32 capacity) NO_EXCEPT
{
    const HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);
    if (!handle || handle == INVALID_HANDLE_VALUE) {
        return 0;
    }

    DWORD mode;
    if (GetConsoleMode(handle, &mode)) {
        // Interactive console: UTF-16 -> UTF-8 (ReadFile() would return the text in the console code page)
        // A UTF-16 unit is at most 3 UTF-8 bytes
        wchar_t text[256];
        const DWORD count = (DWORD) oms_min((int32) ARRAY_COUNT(text), capacity / 3);

        DWORD read = 0;
        if (!ReadConsoleW(handle, text, count, &read, NULL) || !read) {
            return 0;
        }

        // Ctrl+Z at the start of a line = end of the input
        if (text[0] == 0x1A) {
            return 0;
        }

        return (int32) WideCharToMultiByte(CP_UTF8, 0, text, (int32) read, buffer, capacity, NULL, NULL);
    }

    // Pipe/file (a closed pipe is an error of ReadFile() -> end of the input)
    DWORD read = 0;
    if (!ReadFile(handle, buffer, (DWORD) capacity, &read, NULL)) {
        return 0;
    }

    return (int32) read;
}

#endif
