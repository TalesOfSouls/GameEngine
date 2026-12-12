#pragma once
#ifndef COMS_MODULE_MANAGER_H
#define COMS_MODULE_MANAGER_H

#include "Module.h"
#include "../memory/RingMemory.cpp"
#include "../system/FileUtils.cpp"

#if _WIN32
    #include "../platform/win32/UtilsWin32.h"
#elif __linux__
#endif

struct ModuleManager {
    int module_count;
    Module* modules;
};

void module_file_parse(const char* path, Module* module, RingMemory* const ring)
{
    FileBody file = {};
    file.content = memory_get(ring, MEGABYTE * 1);
    file_read(path, &file);

    char* line = file.content;

    const int32 MAX_LENGTH = 128;
    char name[MAX_LENGTH];
    char value[MAX_LENGTH];

    while (line != NULL) {
        // The lines aren't null terminated, name and value end at the end of the current line
        const char* line_end = str_find(line, '\n');
        if (!line_end) {
            line_end = line + str_length(line);
        }

        const char* space = str_find(line, ' ');
        if (space && space < line_end) {
            const int32 name_length = oms_min((int32) (space - line), (int32) sizeof(name) - 1);
            str_copy(name, line, name_length);

            int32 value_length = (int32) (line_end - (space + 1));
            if (value_length > 0 && space[value_length] == '\r') {
                --value_length;
            }

            value_length = oms_min(value_length, (int32) sizeof(value) - 1);
            str_copy(value, space + 1, value_length);

            if (str_compare(name, "name") == 0) {
                str_copy(module->name, value, oms_min(value_length, (int32) sizeof(module->name) - 1));
            } else if (str_compare(name, "version") == 0) {
                module->version = (byte) str_to_int(value);
            } else if (str_compare(name, "type") == 0) {
                module->type = (ModuleType) str_to_int(value);
            }
        }

        line = str_move_past(line, '\n');
    }
}

#endif