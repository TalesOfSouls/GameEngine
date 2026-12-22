/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 *
 * Helpers to identify input devices (shared by raw input, hid and xinput)
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_INPUT_DEVICE_H
#define COMS_PLATFORM_WIN32_INPUT_DEVICE_H

#include <windows.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../input/ControllerType.h"
#include "../../../input/InputConnectionType.h"

CONSTEXPR FORCE_INLINE
wchar_t input_device_char_lower(wchar_t c) NO_EXCEPT
{
    return (c >= L'A' && c <= L'Z') ? (wchar_t) (c - L'A' + L'a') : c;
}

/**
 * Case insensitive hash of a device path
 *
 * The same device interface may be reported with different casing
 * (e.g. SetupDi = lower case, WM_DEVICECHANGE = upper case)
 *
 * @return uint64 0 = invalid path
 */
CONSTEXPR inline
uint64 input_device_path_hash(const wchar_t* path) NO_EXCEPT
{
    if (!path || !*path) {
        return 0;
    }

    // FNV-1a
    uint64 hash = 0xCBF29CE484222325ULL;
    while (*path) {
        hash ^= (uint64) input_device_char_lower(*path++);
        hash *= 0x100000001B3ULL;
    }

    return hash ? hash : 1;
}

// Case insensitive sub string search (needle MUST be lower case)
CONSTEXPR inline
bool input_device_path_contains(const wchar_t* __restrict path, const wchar_t* __restrict needle) NO_EXCEPT
{
    if (!path || !needle) {
        return false;
    }

    for (; *path; ++path) {
        const wchar_t* p = path;
        const wchar_t* n = needle;
        while (*p && *n && input_device_char_lower(*p) == *n) {
            ++p;
            ++n;
        }

        if (!*n) {
            return true;
        }
    }

    return false;
}

// Bluetooth devices have the bluetooth hid service guid or the bluetooth enumerator in their path
CONSTEXPR inline
InputConnectionType input_device_path_connection(const wchar_t* path) NO_EXCEPT
{
    if (input_device_path_contains(path, L"00001124-0000-1000-8000-00805f9b34fb")
        || input_device_path_contains(path, L"bthenum")
        || input_device_path_contains(path, L"bthledevice")
    ) {
        return INPUT_CONNECTION_TYPE_BLUETOOTH;
    }

    return INPUT_CONNECTION_TYPE_USB;
}

#define INPUT_CONTROLLER_TYPE_DUALSHOCK4

#endif
