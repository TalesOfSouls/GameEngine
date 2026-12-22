/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_TEST_UTILS_H
#define COMS_UTILS_TEST_UTILS_H

#include "../stdlib/Defines.h"
#include "../compiler/CompilerUtils.h"
#include <stdint.h>

#if defined(DEBUG) && DEBUG
    #define ASSERT_TRUE(a) if (!(a)) UNLIKELY {      \
        /* cppcheck-suppress nullPointer */ \
        *(volatile int *)0 = 0;             \
    }

    #define ASSERT_TRUE_CONST(a) IF_CONSTEXPR(!(a)) {    \
        /* cppcheck-suppress nullPointer */              \
        *(volatile int *)0 = 0;                          \
    }

    #define ASSERT_TRUE_STATIC(a) static_assert((a))

    #define ASSERT_MEM_ZERO(ptr, size) do {    \
        const char *p_ = (const char *)(ptr);  \
        size_t chunk_size = (size);            \
                                               \
        while (chunk_size >= sizeof(size_t)) { \
            if (*(const size_t *)p_ != 0) {    \
                *(volatile int *)0 = 0;        \
                break;                         \
            }                                  \
            p_ += sizeof(size_t);              \
            chunk_size -= sizeof(size_t);      \
        }                                      \
                                               \
        while (chunk_size > 0) {               \
            if (*p_ != 0) {                    \
                *(volatile int *)0 = 0;        \
                break;                         \
            }                                  \
            ++p_;                              \
            --chunk_size;                      \
        }                                      \
    } while (0)

    // Used to force a throw in debug builds
    #define ASSERT_THROW() {      \
        /* cppcheck-suppress nullPointer */ \
        *(volatile int *)0 = 0;             \
    }
#else
    #define ASSERT_TRUE(a) ((void)0)
    #define ASSERT_TRUE_CONST(a) ((void)0)
    #define ASSERT_TRUE_STATIC(a) static_assert(a)
    #define ASSERT_MEM_ZERO(ptr, size) ((void)0)
    #define ASSERT_THROW() ((void)0)
#endif

#if defined(DEBUG_STRICT) && DEBUG_STRICT
    // This macro is only used during strict debugging
    // Strict debugging is a mode that performs a lot of assertions
    // This slows down the application by a lot and is therefore not applicable for normal debugging
    #define ASSERT_STRICT ASSERT_TRUE
#else
    #define ASSERT_STRICT(a) ((void)0)
#endif

// TODO system that automatically fails compilation for todos older than N days
////////////////////////////////////////////////////////////////////////////////

// Maximum TODO age in days
#ifndef TODO_DEADLINE
    #define TODO_DEADLINE 9999999
#endif

// Current date (compiler build date), __DATE__ = "Mmm dd yyyy" (day is space padded)
#define TODO_CURRENT_YEAR                \
    ((__DATE__[7] - '0') * 1000          \
     + (__DATE__[8] - '0') * 100         \
     + (__DATE__[9] - '0') * 10          \
     + (__DATE__[10] - '0'))

#define TODO_CURRENT_MONTH                                                     \
    (__DATE__[0] == 'J' && __DATE__[1] == 'a' ? 1                              \
    : __DATE__[0] == 'F' ? 2                                                   \
    : __DATE__[0] == 'M' && __DATE__[2] == 'r' ? 3                             \
    : __DATE__[0] == 'A' && __DATE__[1] == 'p' ? 4                             \
    : __DATE__[0] == 'M' ? 5                                                   \
    : __DATE__[0] == 'J' && __DATE__[2] == 'n' ? 6                             \
    : __DATE__[0] == 'J' ? 7                                                   \
    : __DATE__[0] == 'A' ? 8                                                   \
    : __DATE__[0] == 'S' ? 9                                                   \
    : __DATE__[0] == 'O' ? 10                                                  \
    : __DATE__[0] == 'N' ? 11                                                  \
    : 12)

#define TODO_CURRENT_DAY \
    ((__DATE__[4] == ' ' ? 0 : (__DATE__[4] - '0') * 10) + (__DATE__[5] - '0'))

// Days since epoch (March based year, so leap days fall at the end of the year)
#define TODO_DAYS_FROM_DATE_YEAR(y, m) ((y) - ((m) <= 2))
#define TODO_DAYS_FROM_DATE(y, m, d)                                           \
    (TODO_DAYS_FROM_DATE_YEAR(y, m) * 365                                      \
     + TODO_DAYS_FROM_DATE_YEAR(y, m) / 4                                      \
     - TODO_DAYS_FROM_DATE_YEAR(y, m) / 100                                    \
     + TODO_DAYS_FROM_DATE_YEAR(y, m) / 400                                    \
     + ((((m) + 9) % 12) * 306 + 5) / 10                                       \
     + (d))

enum TodoType {
    TODO_TYPE_TODO,
    TODO_TYPE_ERROR,
    TODO_TYPE_WARNING,
    TODO_TYPE_QUESTION,
    TODO_TYPE_SECURITY
};

// Date string "yyyy-mm-dd" (string literal)
#define TODO_DATE_IS_VALID(date) \
    (sizeof(date) == 11 && (date)[4] == '-' && (date)[7] == '-')

#define TODO_DATE_YEAR(date)             \
    (((date)[0] - '0') * 1000            \
     + ((date)[1] - '0') * 100           \
     + ((date)[2] - '0') * 10            \
     + ((date)[3] - '0'))

#define TODO_DATE_MONTH(date) (((date)[5] - '0') * 10 + ((date)[6] - '0'))
#define TODO_DATE_DAY(date) (((date)[8] - '0') * 10 + ((date)[9] - '0'))

// Compiler output of every TODO during compilation (once per translation unit that includes it)
// Only if compiled with TODO_PRINT_ENABLED=1
// Two levels, so that macro arguments (e.g. __LINE__) are expanded before the stringification
#define TODO_STRINGIFY_IMPL(x) #x
#define TODO_STRINGIFY(x) TODO_STRINGIFY_IMPL(x)

#if !defined(TODO_PRINT_ENABLED) || !TODO_PRINT_ENABLED
    #define TODO_PRINT(type, msg, date)
#elif defined(_MSC_VER)
    // "file(line): " makes the output clickable in IDEs
    #define TODO_PRINT(type, msg, date) \
        __pragma(message(__FILE__ "(" TODO_STRINGIFY(__LINE__) "): " #type " " date ": " msg))
#elif defined(__GNUC__)
    // GCC/Clang report the location of the _Pragma in this file -> location of the TODO in the message
    #define TODO_PRINT(type, msg, date) \
        _Pragma(TODO_STRINGIFY(message(__FILE__ "(" TODO_STRINGIFY(__LINE__) "): " #type " " date ": " msg)))
#else
    #define TODO_PRINT(type, msg, date)
#endif

#if defined(TODO_PRINT_ENABLED) && TODO_PRINT_ENABLED
    // Example use case:
    //      TODO(TODO_TYPE_TODO, "check alternative flags", "2026-11-01");
    #define TODO_TYPE(type, msg, date) \
        TODO_PRINT(type, msg, date) \
        static_assert(TODO_DATE_IS_VALID(date), "TODO date must be \"yyyy-mm-dd\": " msg); \
        static_assert( \
            TODO_DAYS_FROM_DATE(TODO_DATE_YEAR(date), TODO_DATE_MONTH(date), TODO_DATE_DAY(date)) + TODO_DEADLINE >= \
            TODO_DAYS_FROM_DATE(TODO_CURRENT_YEAR, TODO_CURRENT_MONTH, TODO_CURRENT_DAY), \
            "TODO deadline exceeded: " msg \
        )

    #define TODO(msg, date) TODO_TYPE(TODO_TYPE_TODO, msg, date)
    #define TODO_QUESTION(msg, date) TODO_TYPE(TODO_TYPE_QUESTION, msg, date)
    #define TODO_WARNING(msg, date) TODO_TYPE(TODO_TYPE_WARNING, msg, date)
    #define TODO_SECURITY(msg, date) TODO_TYPE(TODO_TYPE_SECURITY, msg, date)
    #define TODO_ERROR(msg, date) TODO_TYPE(TODO_TYPE_ERROR, msg, date)
#else
    #define TODO_TYPE(type, msg, date)
    #define TODO(msg, date)
    #define TODO_QUESTION(msg, date)
    #define TODO_WARNING(msg, date)
    #define TODO_SECURITY(msg, date)
    #define TODO_ERROR(msg, date)
#endif

#endif
