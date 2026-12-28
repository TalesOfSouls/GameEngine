/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LOG_H
#define COMS_LOG_H

// Keep includes to a minimum to avoid circular dependencies
// Log is used in many other header files
#include "../stdlib/Stdlib.h"
#include "../utils/StringUtils.h"
#include "../utils/SimpleStringUtils.h"
#include "../thread/SpinlockStandalone.h"
#include "DebugMemory.h"

/**
 * The logging is both using file logging and in-memory logging.
 * Debug builds also log to the debug console, or alternative standard output if no dedicated debug console is available
 */

#ifndef LOG_LEVEL
    // 0 = no logging at all
    // 1 = release logging
    // 2 = internal logging
    // 3 = debug logging
    // 4 = most verbose (probably has significant performance impacts)
    #if defined(DEBUG)
        #if defined(DEBUG_STRICT) && DEBUG_STRICT
            #define LOG_LEVEL 4
        #else
            #define LOG_LEVEL 3
        #endif
    #elif defined(INTERNAL) && INTERNAL
        #define LOG_LEVEL 2
    #elif defined(RELEASE) && RELEASE
        #define LOG_LEVEL 1
    #else
        #define LOG_LEVEL 0
    #endif
#endif

#ifndef MAX_LOG_LENGTH
    // WARNING: Must be multiple of 8
    #define MAX_LOG_LENGTH 256
#endif

#ifndef MAX_LOG_MESSAGES
    #define MAX_LOG_MESSAGES 256
#endif

// We need to make some platform specific defines here to avoid including other header files
// Other header files most likely would also use the log header creating circular dependencies
// As a result we are kinda implementing some things twice
#if _WIN32
    #include <windows.h>

    // Units of LogMessage::time per second (_WINXP: local time in seconds, otherwise UTC in milliseconds)
    #if defined(_WINXP)
        #define LOG_TIME_PER_SECOND 1ULL
        #define LOG_TIME_LOCAL 1
    #else
        #define LOG_TIME_PER_SECOND 1000ULL
        #define LOG_TIME_LOCAL 0
    #endif

    /**
     * Get the system time
     *
     * @return uint64
     */
    static inline HOT_CODE
    uint64 log_sys_time() NO_EXCEPT
    {
        #if defined(_WINXP)
            FILETIME file_time;
            FILETIME local_time;
            ULARGE_INTEGER large_int;

            GetSystemTimeAsFileTime(&file_time);
            FileTimeToLocalFileTime(&file_time, &local_time);

            // Convert FILETIME to a 64-bit integer
            large_int.LowPart = local_time.dwLowDateTime;
            large_int.HighPart = local_time.dwHighDateTime;

            return ((uint64) (large_int.QuadPart / 10000000ULL)) - ((uint64) 11644473600ULL);
        #else
            FILETIME file_time;
            GetSystemTimePreciseAsFileTime(&file_time);

            ULARGE_INTEGER li;
            li.LowPart  = file_time.dwLowDateTime;
            li.HighPart = file_time.dwHighDateTime;

            return (li.QuadPart - 116444736000000000ULL) / 10000ULL;
        #endif
    }
#elif __linux__
    #include <time.h>
    #include <sys/time.h>
    #include <unistd.h>

    // Units of LogMessage::time per second (UTC in microseconds)
    #define LOG_TIME_PER_SECOND 1000000ULL
    #define LOG_TIME_LOCAL 0

    /**
     * Get the system time
     *
     * @return uint64
     */
    static inline HOT_CODE
    uint64 log_sys_time() NO_EXCEPT
    {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);

        return (uint64) ts.tv_sec * 1000000ULL + (uint64) ts.tv_nsec / 1000ULL;
    }
#endif

struct LogMemory {
    byte* memory;

    #if _WIN32
        HANDLE log_fp;
    #elif __linux__
        int32 log_fp;
    #endif

    uint64 size;
    uint64 pos;

    alignas(ASSUMED_CACHE_LINE_SIZE) standalone_spinlock32 lock;
    char _pad[ASSUMED_CACHE_LINE_SIZE - sizeof(standalone_spinlock32)];
};
static LogMemory* _log_memory = NULL;

struct LogMessage {
    const char* file;
    const char* function;
    uint64 time;
    char* message;
    int32 line;

    // We use this element to force a new line when saving the log to the file
    // This is MUCH faster compared to iteratively export every log message with a new line
    // The new line makes it much easier to manually read the log file (especially during development)
    char newline;
};

struct LogData {
    DataType type;
    union {
        int64 i;
        uint64 u;
        f64 f;
        const void* ptr;
    };

    LogData() NO_EXCEPT : type(DATA_TYPE_VOID), u(0) {}
    explicit LogData(DataType data_type) NO_EXCEPT : type(data_type), u(0) {}

    LogData(int32 value) NO_EXCEPT : type(DATA_TYPE_INT32), i(value) {}
    LogData(uint32 value) NO_EXCEPT : type(DATA_TYPE_UINT32), u(value) {}
    LogData(int64 value) NO_EXCEPT : type(DATA_TYPE_INT64), i(value) {}
    LogData(uint64 value) NO_EXCEPT : type(DATA_TYPE_UINT64), u(value) {}
    LogData(f32 value) NO_EXCEPT : type(DATA_TYPE_F32), f(value) {}
    LogData(f64 value) NO_EXCEPT : type(DATA_TYPE_F64), f(value) {}
    LogData(const char* value) NO_EXCEPT : type(DATA_TYPE_CHAR_STR), ptr(value) {}
    LogData(const wchar_t* value) NO_EXCEPT : type(DATA_TYPE_WCHAR_STR), ptr(value) {}
};

#define LOG_DATA_ARRAY 5
struct LogDataArray{
    LogData data[LOG_DATA_ARRAY];
};

void log_to_file(const void* const data, size_t size) NO_EXCEPT;

/**
 * Find memory buffer to write log to
 *
 * If the log memory is full it is written to the log file and cleared.
 *
 * WARNING: The caller must lock _log_memory->lock
 *
 * @return byte*
 */
static inline HOT_CODE
byte* log_memory_get() NO_EXCEPT
{
    if (_log_memory->pos + MAX_LOG_LENGTH > _log_memory->size) {
        log_to_file(_log_memory->memory, _log_memory->pos);
        _log_memory->pos = 0;
        memset((void *) _log_memory->memory, 0, _log_memory->size);
    }

    byte* const offset = (byte *) (_log_memory->memory + _log_memory->pos);
    _log_memory->pos += MAX_LOG_LENGTH;

    return offset;
}

/**
 * Log data to file
 *
 * WARNING: This is not thread safe by itself
 * WARNING: This doesn't log file names and function names since these are only pointers
 *
 * @param const void*   data    Data to log
 * @param size_t        size    Data size to log
 *
 * @return void
 */
void log_to_file(const void* const data, size_t size) NO_EXCEPT
{
    if (!_log_memory || !size || !_log_memory->log_fp) {
        return;
    }

    #if _WIN32
        DWORD written;
        WriteFile(
            _log_memory->log_fp,
            (char *) data,
            (uint32) size,
            &written,
            NULL
        );
    #else
        if (_log_memory->log_fp < 0) {
            return;
        }

        write(
            _log_memory->log_fp,
            (char *) data,
            (uint32) size
        );
    #endif
}

/**
 * Log data to file and reset log position
 *
 * @return void
 */
inline
void log_flush() NO_EXCEPT
{
    if (!_log_memory || _log_memory->pos == 0 || !_log_memory->log_fp) {
        return;
    }

    StandaloneSpinlockGuard _guard(&_log_memory->lock, 0);
    log_to_file(_log_memory->memory, _log_memory->pos);
    _log_memory->pos = 0;
    memset((void *) _log_memory->memory, 0, _log_memory->size);
}

/**
 * Log message to (debug-)terminal
 *
 * @param uint64        time    Timestamp of the log message
 * @param const char*   msg     Message to log
 *
 * @return void
 */
static inline HOT_CODE
void log_to_terminal(uint64 time, const char* const msg) NO_EXCEPT
{
    char time_str[13];
    // LOG_TIME_PER_SECOND units per second (platform dependent) -> milliseconds
    format_time_hh_mm_ss_ms(time_str, time * 1000ULL / LOG_TIME_PER_SECOND);

    // One output per message: lines of parallel threads don't mix, logcat creates one entry per output
    char line[sizeof(time_str) + MAX_LOG_LENGTH + 2];
    sprintf_fast(line, (int32) sizeof(line), "%s %s\n", time_str, msg);

    compiler_debug_print(line);
}

/**
 * Log message
 *
 * @param const char*   str         String to log
 * @param const char*   file        Origin file where the log message comes from
 * @param const char*   function    Origin function of the log message
 * @param int32         line        Origin line
 *
 * @return void
 */
HOT_CODE
void log(
    SimpleString<char> format,
    const char* const __restrict file,
    const char* const __restrict function,
    int32 line
) NO_EXCEPT
{
    if (!_log_memory) {
        return;
    }

    int32 len = format.length;
    StandaloneSpinlockGuard _guard(&_log_memory->lock, 0);

    // Long messages are split into multiple log slots
    // log_memory_get() writes the log memory to the file if it is full
    const char* str = format.str;

    while (len > 0) {
        LogMessage* const msg = (LogMessage *) log_memory_get();
        if (!msg) {
            // The log memory isn't set up yet (another thread is still in the setup of the log)
            return;
        }

        // Dump to file
        msg->file = file;
        msg->function = function;
        msg->line = line;
        msg->message = (char *) (msg + 1);
        msg->time = log_sys_time();
        msg->newline = '\n';

        const int32 message_length = (int32) oms_min(
            (int32) (MAX_LOG_LENGTH - sizeof(LogMessage) - 1),
            len
        );

        memcpy(msg->message, str, message_length);
        msg->message[message_length] = '\0';
        str += message_length;
        len -= message_length;

        #if defined(DEBUG) && DEBUG || VERBOSE
            // In debug mode we always output the log message to the debug console
            log_to_terminal(msg->time, msg->message);
        #endif

        DEBUG_MEMORY_WRITE((uintptr_t) msg, sizeof(*msg) + message_length);
    }
}

HOT_CODE
void log(
    SimpleString<wchar_t> str,
    const char* const __restrict file,
    const char* const __restrict function,
    int32 line
) NO_EXCEPT
{
    if (!_log_memory) {
        return;
    }

    char temp[MAX_LOG_LENGTH];
    const int32 length = wchar_to_char(temp, str.str, (int32) sizeof(temp) - 1);

    log(simple_string_init(temp, length), file, function, line);
}

/**
 * Log message
 *
 * @param const char*   format      String format to log
 * @param LogDataArray  data        Data to put into the format string
 * @param const char*   file        Origin file where the log message comes from
 * @param const char*   function    Origin function of the log message
 * @param int32         line        Origin line
 *
 * @return void
 */
HOT_CODE
void log(
    SimpleString<char> format,
    LogDataArray data,
    const char* const __restrict file,
    const char* const __restrict function,
    int32 line
) NO_EXCEPT
{
    if (!_log_memory) {
        return;
    }

    if (data.data[0].type == DATA_TYPE_VOID) {
        log(format, file, function, line);
        return;
    }

    StandaloneSpinlockGuard _guard(&_log_memory->lock, 0);

    // Is data raw output?
    // Raw output is not stored in memory and immediately logged to file
    if (data.data[0].type == DATA_TYPE_BYTE_ARRAY) {
        // If length is larger than buffer directly log to file
        const int32 total_len = (int32) format.length;

        #if (defined(DEBUG) && DEBUG) || (defined(VERBOSE) && VERBOSE)
            // In debug mode we always output the log message to the debug console
            log_to_terminal(log_sys_time(), format.str);
        #endif

        // NOTE: We are not storing raw data in memory
        //      This is because we need \0 terminated text in memory and only allow MAX_LOG_LENGTH
        //      The raw data doesn't fulfill \0 and probably also doesn't fulfill MAX_LOG_LENGTH

        log_to_file(format.str, total_len);

        return;
    }

    // file + function are only stored as pointers -> only the message has to fit into the log slot
    ASSERT_TRUE(format.length < (int32) (MAX_LOG_LENGTH - sizeof(LogMessage)));

    LogMessage* const msg = (LogMessage *) log_memory_get();
    if (!msg) {
        // The log memory isn't set up yet (another thread is still in the setup of the log)
        return;
    }
    msg->file = file;
    msg->function = function;
    msg->line = line;
    msg->message = (char *) (msg + 1);
    msg->time = log_sys_time();
    msg->newline = '\n';

    // Space of the message in the log incl. \0
    const int32 message_size = (int32) (MAX_LOG_LENGTH - sizeof(LogMessage));

    char temp_format[MAX_LOG_LENGTH];
    const int32 format_length = oms_min(format.length, message_size - 1);
    memcpy(msg->message, format.str, format_length);
    msg->message[format_length] = '\0';

    for (int32 i = 0; i < LOG_DATA_ARRAY; ++i) {
        if (data.data[i].type == DATA_TYPE_VOID) {
            break;
        }

        // msg->message is always < message_size <= sizeof(temp_format)
        str_copy(temp_format, msg->message);

        const LogData& value = data.data[i];
        switch (value.type) {
            case DATA_TYPE_INT32: {
                sprintf_fast_iter(msg->message, message_size, temp_format, (int32) value.i);
            } break;
            case DATA_TYPE_UINT32: {
                sprintf_fast_iter(msg->message, message_size, temp_format, (uint32) value.u);
            } break;
            case DATA_TYPE_INT64: {
                sprintf_fast_iter(msg->message, message_size, temp_format, value.i);
            } break;
            case DATA_TYPE_UINT64: {
                sprintf_fast_iter(msg->message, message_size, temp_format, value.u);
            } break;
            case DATA_TYPE_CHAR_STR: {
                sprintf_fast_iter(msg->message, message_size, temp_format, (const char *) value.ptr);
            } break;
            case DATA_TYPE_WCHAR_STR: {
                sprintf_fast_iter(msg->message, message_size, temp_format, (const wchar_t *) value.ptr);
            } break;
            case DATA_TYPE_F32:
            case DATA_TYPE_F64: {
                sprintf_fast_iter(msg->message, message_size, temp_format, value.f);
            } break;
            default: {
                UNREACHABLE();
            }
        }
    }

    #if defined(DEBUG) && DEBUG || VERBOSE
        // In debug mode we always output the log message to the debug console
        log_to_terminal(msg->time, msg->message);
    #endif

    DEBUG_MEMORY_WRITE((uintptr_t) msg, MAX_LOG_LENGTH);

    if (_log_memory->size - _log_memory->pos < MAX_LOG_LENGTH) {
        log_to_file(_log_memory->memory, _log_memory->pos);
        _log_memory->pos = 0;
        memset((void *) _log_memory->memory, 0, _log_memory->size);
    }
}

HOT_CODE
void log(
    SimpleString<wchar_t> format,
    LogDataArray data,
    const char* const __restrict file,
    const char* const __restrict function,
    int32 line
) NO_EXCEPT
{
    if (!_log_memory) {
        return;
    }

    char temp[MAX_LOG_LENGTH];
    const int32 length = wchar_to_char(temp, format.str, (int32) sizeof(temp) - 1);

    log(simple_string_init(temp, length), data, file, function, line);
}

#define LOG_TO_FILE() log_to_file(_log_memory->memory, _log_memory->pos)
#define LOG_FLUSH() log_flush()

// WARNING: Unfortunately this helper function is required
//          since post c++20 nested-brace initialize no longer support array initialization
#include <initializer_list>
inline HOT_CODE
LogDataArray log_data_array(std::initializer_list<LogData> list) NO_EXCEPT
{
    LogDataArray arr = {};
    int32 i = 0;

    for (std::initializer_list<LogData>::const_iterator it = list.begin(); it != list.end(); ++it) {
        if (i >= LOG_DATA_ARRAY) {
            break;
        }

        const LogData& item = *it;
        arr.data[i++] = item;
    }

    return arr;
}

/**
 * LOG_1 = Release build (optimized)
 * LOG_2 = Internal build (optimized)
 * LOG_3 = Debug Build (unoptimized = slow)
 * LOG_4 = Strict/Intensive logging (very slow)
 *
 * This results in ZERO costs for LOG_4 messages when in release builds
 */

#if LOG_LEVEL == 4
    #define LOG_1(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_2(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_3(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_4(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)

    #define LOG_TRUE_1(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_2(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_3(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_4(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)

    #define LOG_FALSE_1(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_2(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_3(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_4(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)

    #define LOG_IF_1(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_2(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_3(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_4(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }

    #define LOG_CYCLE_START(var_name) uint64 var_name##_start_time = intrin_timestamp_counter()
    #define LOG_CYCLE_END(var_name, format) \
        uint64 var_name##_duration = (uint64) (intrin_timestamp_counter() - var_name##_start_time); \
        LOG_1((format), var_name##_duration)

    // Only intended for manual debugging
    // Of course a developer could always use printf but by providing this option,
    // we hope to avoid the situation where someone forgets to remove the printf
    // By using this macro we at least ensure it gets removed from the release build
    #define DEBUG_VERBOSE(str) compiler_debug_print((str))
    #define DEBUG_FORMAT_VERBOSE(format, ...) \
    do { \
        char _debug_str[1024]; \
        sprintf_fast(_debug_str, 1024, (format), __VA_ARGS__); \
        compiler_debug_print((_debug_str)); \
    } while(0)
#elif LOG_LEVEL == 3
    #define LOG_1(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_2(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_3(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_4(format, ...) ((void) 0)

    #define LOG_TRUE_1(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_2(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_3(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_4(should_log, format, ...) ((void) 0)

    #define LOG_FALSE_1(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_2(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_3(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_4(should_log, format, ...) ((void) 0)

    #define LOG_IF_1(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_2(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_3(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    // Only logs on failure
    #define LOG_IF_4(expr, str_succeeded, str_failed) if (!(expr)) log((str_succeeded), __FILE__, __func__, __LINE__)

    #define LOG_CYCLE_START(var_name) uint64 var_name##_start_time = intrin_timestamp_counter()
    #define LOG_CYCLE_END(var_name, format) \
        uint64 var_name##_duration = (uint64) (intrin_timestamp_counter() - var_name##_start_time); \
        LOG_1((format), var_name##_duration)

    #define DEBUG_VERBOSE(str) compiler_debug_print((str))
    #define DEBUG_FORMAT_VERBOSE(format, ...) \
    do { \
        char _debug_str[1024]; \
        sprintf_fast(_debug_str, 1024, (format), __VA_ARGS__); \
        compiler_debug_print((_debug_str)); \
    } while(0)
#elif LOG_LEVEL == 2
    #define LOG_1(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_2(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_3(format, ...) ((void) 0)
    #define LOG_4(format, ...) ((void) 0)

    #define LOG_TRUE_1(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_2(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_3(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_4(should_log, format, ...) ((void) 0)

    #define LOG_FALSE_1(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_2(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_3(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_4(should_log, format, ...) ((void) 0)

    #define LOG_IF_1(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    #define LOG_IF_2(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    // Only logs on failure
    #define LOG_IF_3(expr, str_succeeded, str_failed) if (!(expr)) log((str_succeeded), __FILE__, __func__, __LINE__)
    #define LOG_IF_4(expr, str_succeeded, str_failed) ((void) 0)

    #define LOG_CYCLE_START(var_name) uint64 var_name##_start_time = intrin_timestamp_counter()
    #define LOG_CYCLE_END(var_name, format) \
        uint64 var_name##_duration = (uint64) (intrin_timestamp_counter() - var_name##_start_time); \
        LOG_1((format), var_name##_duration)

    #define DEBUG_VERBOSE(str) ((void) 0)
    #define DEBUG_FORMAT_VERBOSE(str, ...) ((void) 0)
#elif LOG_LEVEL == 1
    #define LOG_1(format, ...) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_2(format, ...) ((void) 0)
    #define LOG_3(format, ...) ((void) 0)
    #define LOG_4(format, ...) ((void) 0)

    #define LOG_TRUE_1(should_log, format, ...) if ((should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_TRUE_2(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_3(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_4(should_log, format, ...) ((void) 0)

    #define LOG_FALSE_1(should_log, format, ...) if (!(should_log)) log(simple_string_literal(format), log_data_array({__VA_ARGS__}), __FILE__, __func__, __LINE__)
    #define LOG_FALSE_2(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_3(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_4(should_log, format, ...) ((void) 0)

    #define LOG_IF_1(expr, str_succeeded, str_failed) if ((expr)) { log((str_succeeded), __FILE__, __func__, __LINE__); } else { log((str_succeeded), __FILE__, __func__, __LINE__); }
    // Only logs on failure
    #define LOG_IF_2(expr, str_succeeded, str_failed) if (!(expr)) log((str_succeeded), __FILE__, __func__, __LINE__)
    #define LOG_IF_3(expr, str_succeeded, str_failed) ((void) 0)
    #define LOG_IF_4(expr, str_succeeded, str_failed) ((void) 0)

    #define LOG_CYCLE_START(var_name) ((void) 0)
    #define LOG_CYCLE_END(var_name, format) ((void) 0)

    #define DEBUG_VERBOSE(str) ((void) 0)
    #define DEBUG_FORMAT_VERBOSE(str, ...) ((void) 0)
#elif LOG_LEVEL == 0
    #define LOG_1(format, ...) ((void) 0)
    #define LOG_2(format, ...) ((void) 0)
    #define LOG_3(format, ...) ((void) 0)
    #define LOG_4(format, ...) ((void) 0)

    #define LOG_TRUE_1(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_2(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_3(should_log, format, ...) ((void) 0)
    #define LOG_TRUE_4(should_log, format, ...) ((void) 0)

    #define LOG_FALSE_1(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_2(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_3(should_log, format, ...) ((void) 0)
    #define LOG_FALSE_4(should_log, format, ...) ((void) 0)

    #define LOG_IF_1(expr, str_succeeded, str_failed) ((void) 0)
    #define LOG_IF_2(expr, str_succeeded, str_failed) ((void) 0)
    #define LOG_IF_3(expr, str_succeeded, str_failed) ((void) 0)
    #define LOG_IF_4(expr, str_succeeded, str_failed) ((void) 0)

    #define LOG_CYCLE_START(var_name) ((void) 0)
    #define LOG_CYCLE_END(var_name, format) ((void) 0)

    #define DEBUG_VERBOSE(str) ((void) 0)
    #define DEBUG_FORMAT_VERBOSE(str, ...) ((void) 0)
#endif

#endif