/**
 * Anti-cheat checks of linux + android
 *
 * Same api as platform/win32/DRM.h, as far as the checks are possible without root rights
 * (android apps are sandboxed -> other processes aren't visible at all)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_DRM_H
#define COMS_PLATFORM_LINUX_DRM_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"

#include <fcntl.h>
#include <unistd.h>

struct DRMProcessInfo {
    uint32 pid;
    bool scanned;
    bool code_detected;
    bool is_active;
};

/**
 * A debugger (ptrace) is attached to this process (TracerPid of /proc/self/status)
 *
 * @return bool
 */
static inline
bool drm_is_being_debugged() NO_EXCEPT
{
    const int32 fd = open("/proc/self/status", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }

    char buffer[2048];
    const ssize_t length = read(fd, buffer, sizeof(buffer) - 1);
    close(fd);

    if (length <= 0) {
        return false;
    }

    buffer[length] = '\0';

    const char* const tracer = str_find(buffer, "TracerPid:");
    if (!tracer) {
        return false;
    }

    const char* pos = tracer + sizeof("TracerPid:") - 1;
    while (*pos == ' ' || *pos == '\t') {
        ++pos;
    }

    // TracerPid: 0 = no tracer
    return *pos >= '1' && *pos <= '9';
}

#endif
