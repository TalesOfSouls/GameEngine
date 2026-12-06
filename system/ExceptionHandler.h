/**
 * Crash reports of an application
 *
 * exception_handling_init() installs a handler for crashes (unhandled exceptions on Windows, fatal signals on Linux)
 * that writes crash.log (exception/signal + stack trace) next to the executable and flushes the log. On Windows it
 * also writes crash_dump.dmp. Call it once in the setup of the application, as early as possible.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_SYSTEM_EXCEPTION_HANDLER_H
#define COMS_SYSTEM_EXCEPTION_HANDLER_H

#if _WIN32
    #include "../platform/win32/ExceptionHandler.h"
#elif __linux__
    #include "../platform/linux/ExceptionHandler.h"
#endif

#endif
