/**
 * Crash reports (Linux counterpart of platform/win32/ExceptionHandler.h)
 *
 * A fatal signal (SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT) writes crash.log (signal, fault address, stack trace)
 * next to the executable, flushes the log and re-raises the signal with the default action (core dump if enabled).
 *
 * WARNING: The handler doesn't use the log functions or malloc (the crashed thread may hold the log lock or the heap
 *          lock), it writes with write() only. backtrace() is called once in exception_handling_init() so libgcc is
 *          already loaded (the first call allocates).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_EXCEPTION_HANDLER_H
#define COMS_PLATFORM_LINUX_EXCEPTION_HANDLER_H

#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"

#if __ANDROID__
    #include "../android/Android.h"

    // backtrace() only exists since android api 33 -> own version with the unwinder
    #include <unwind.h>
    #include <dlfcn.h>

    struct ExceptionUnwindState {
        void** frames;
        int count;
        int max;
    };

    static
    _Unwind_Reason_Code exception_unwind_frame(_Unwind_Context* context, void* arg) NO_EXCEPT
    {
        ExceptionUnwindState* const state = (ExceptionUnwindState *) arg;
        const uintptr_t pc = _Unwind_GetIP(context);
        if (pc) {
            if (state->count >= state->max) {
                return _URC_END_OF_STACK;
            }

            state->frames[state->count++] = (void *) pc;
        }

        return _URC_NO_REASON;
    }

    static
    int exception_backtrace(void** frames, int max) NO_EXCEPT
    {
        ExceptionUnwindState state = { frames, 0, max };
        _Unwind_Backtrace(exception_unwind_frame, &state);

        return state.count;
    }
#else
    #include <execinfo.h>

    #define exception_backtrace(frames, max) backtrace((frames), (max))
#endif

// Max. amount of stack frames in crash.log
#define EXCEPTION_STACK_FRAMES 64

// Only the first crash is handled (e.g. a crash inside of the handler or in a second thread at the same time)
static volatile sig_atomic_t _exception_handling = 0;

// Absolute path of crash.log, built in exception_handling_init() (no allocations/syscalls in the handler)
static char _exception_crash_path[PATH_MAX];

static inline
void exception_file_write(int fd, const char* const text) NO_EXCEPT
{
    int32 length = 0;
    while (text[length]) {
        ++length;
    }

    MAYBE_UNUSED const ssize_t written = write(fd, text, (size_t) length);
}

// Async signal safe number output (decimal or 0x hex)
static inline
void exception_file_write_uint(int fd, uint64 value, bool hex) NO_EXCEPT
{
    char text[24];
    int32 i = (int32) sizeof(text) - 1;
    text[i] = '\0';

    const uint64 base = hex ? 16 : 10;
    do {
        const int32 digit = (int32) (value % base);
        text[--i] = (char) (digit < 10 ? '0' + digit : 'a' + digit - 10);
        value /= base;
    } while (value && i > 2);

    if (hex) {
        text[--i] = 'x';
        text[--i] = '0';
    }

    exception_file_write(fd, text + i);
}

static inline
const char* exception_signal_name(int32 sig) NO_EXCEPT
{
    switch (sig) {
        case SIGSEGV: return "SIGSEGV (segmentation fault)";
        case SIGBUS: return "SIGBUS (bus error)";
        case SIGFPE: return "SIGFPE (arithmetic error)";
        case SIGILL: return "SIGILL (illegal instruction)";
        case SIGABRT: return "SIGABRT (abort)";
        default: return "signal";
    }
}

/**
 * Writes crash.log, flushes the log and re-raises the signal (the process terminates with the default action)
 */
static
void exception_handler_crash_report(int sig, siginfo_t* info, void* context)
{
    (void) context;

    // A second fault while reporting (or a handler that wasn't reset): the default action
    // Android: libsigchain of the runtime ignores SA_RESETHAND -> returning would re-run the faulting instruction forever
    signal(sig, SIG_DFL);

    if (_exception_handling) {
        return;
    }
    _exception_handling = 1;

    const int fd = _exception_crash_path[0]
        ? open(_exception_crash_path, O_WRONLY | O_CREAT | O_TRUNC, 0644)
        : -1;

    if (fd >= 0) {
        exception_file_write(fd, "Crash: ");
        exception_file_write(fd, exception_signal_name(sig));
        exception_file_write(fd, " signal ");
        exception_file_write_uint(fd, (uint64) sig, false);
        exception_file_write(fd, " at address ");
        exception_file_write_uint(fd, info ? (uint64) (uintptr_t) info->si_addr : 0, true);
        exception_file_write(fd, " in process ");
        exception_file_write_uint(fd, (uint64) getpid(), false);
        exception_file_write(fd, "\nStack trace:\n");

        void* frames[EXCEPTION_STACK_FRAMES];
        const int count = exception_backtrace(frames, EXCEPTION_STACK_FRAMES);

        #if __ANDROID__
            // Library + offset per frame (resolve with llvm-addr2line / ndk-stack)
            for (int i = 0; i < count; ++i) {
                Dl_info dl = {};
                dladdr(frames[i], &dl);

                exception_file_write(fd, dl.dli_fname ? dl.dli_fname : "?");
                exception_file_write(fd, " + ");
                exception_file_write_uint(
                    fd, (uint64) ((uintptr_t) frames[i] - (uintptr_t) dl.dli_fbase), true
                );
                if (dl.dli_sname) {
                    exception_file_write(fd, " ");
                    exception_file_write(fd, dl.dli_sname);
                }
                exception_file_write(fd, "\n");
            }
        #else
            // Writes directly to the file (no malloc unlike backtrace_symbols())
            backtrace_symbols_fd(frames, count, fd);
        #endif

        close(fd);
    }

    // The newest log messages are still in memory
    if (_log_memory && _log_memory->memory && _log_memory->pos) {
        log_to_file(_log_memory->memory, _log_memory->pos);
    }

    // Default action (reset above) -> terminate + core dump (android: tombstone of debuggerd)
    // Faults re-run the instruction after the return and end in the default action as well
    raise(sig);
}

/**
 * Installs the crash report handler (crash.log next to the executable)
 *
 * Called once in the setup of an application, as early as possible.
 *
 * @return bool False if the path of the executable couldn't be resolved (no crash.log then, the signals are still
 *              handled)
 */
static inline
bool exception_handling_init() NO_EXCEPT
{
    // Path of crash.log next to the executable
    // Android: the executable is the app_process of the system -> internal storage of the app
    bool has_path = false;
    #if __ANDROID__
        const ssize_t length = _android.files_dir_length > 0
            ? (ssize_t) str_copy(
                _exception_crash_path, _android.files_dir,
                oms_min(_android.files_dir_length, (int32) sizeof(_exception_crash_path) - 1)
            )
            : -1;
    #else
        const ssize_t length = readlink("/proc/self/exe", _exception_crash_path, sizeof(_exception_crash_path) - 1);
    #endif
    if (length > 0) {
        int32 dir_end = 0;
        for (int32 i = 0; i < (int32) length; ++i) {
            if (_exception_crash_path[i] == '/') {
                dir_end = i + 1;
            }
        }

        const char file[] = "crash.log";
        if (dir_end + (int32) sizeof(file) <= (int32) sizeof(_exception_crash_path)) {
            memcpy(_exception_crash_path + dir_end, file, sizeof(file));
            has_path = true;
        }
    }

    if (!has_path) {
        _exception_crash_path[0] = '\0';
    }

    // Loads libgcc now, the first backtrace() call allocates
    void* frames[1];
    exception_backtrace(frames, 1);

    struct sigaction action = {};
    action.sa_sigaction = exception_handler_crash_report;
    sigemptyset(&action.sa_mask);

    // SA_RESETHAND: the re-raise in the handler runs the default action
    action.sa_flags = SA_SIGINFO | SA_RESETHAND;

    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    sigaction(SIGFPE, &action, NULL);
    sigaction(SIGILL, &action, NULL);
    sigaction(SIGABRT, &action, NULL);

    return has_path;
}

#endif
