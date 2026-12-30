/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_FILE_UTILS_C
#define COMS_PLATFORM_WIN32_FILE_UTILS_C

#include <windows.h>

#ifdef _MSC_VER
    #include  <io.h>
#endif

#include "../../stdlib/Stdlib.h"
#include "../../memory/RingMemory.cpp"
#include "../../memory/ChunkMemory.cpp"
#include "../../memory/BufferMemory.cpp"
#include "../../memory/PointerMemory.h"
#include "../../log/Stats.h"
#include "../../utils/StringUtils.h"
#include "../../log/PerformanceProfiler.h"
#include "FileUtils.h"

// @todo create some simple wrapper functions that create file pointers for:
//  1. game data location
//  2. save data location
//  3. download location

/**
 * All paths are utf8, the win32 api is called with utf16 (W functions)
 * The A functions would interpret the path in the ANSI code page and not in utf8
 *
 * @param wchar_t*      buffer  Output (PATH_MAX_LENGTH)
 * @param const char*   path    Utf8 path
 *
 * @return const wchar_t* buffer
 */
CONSTEXPR FORCE_INLINE
const wchar_t* file_path_wide(wchar_t* __restrict buffer, const char* __restrict path) NO_EXCEPT
{
    char_to_wchar(buffer, path, PATH_MAX_LENGTH);

    return buffer;
}

static inline HANDLE CreateFileWrapper(
    const char* path,
    DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile
) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return CreateFileW(
        file_path_wide(wide, path),
        dwDesiredAccess,
        dwShareMode,
        lpSecurityAttributes,
        dwCreationDisposition,
        dwFlagsAndAttributes,
        hTemplateFile
    );
}

static inline DWORD GetFileAttributesWrapper(const char* path) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return GetFileAttributesW(file_path_wide(wide, path));
}

static inline bool SetCurrentDirectoryWrapper(const char* path) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return SetCurrentDirectoryW(file_path_wide(wide, path));
}

static inline bool CreateDirectoryWrapper(const char* path, LPSECURITY_ATTRIBUTES lpSecurityAttributes) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return CreateDirectoryW(file_path_wide(wide, path), lpSecurityAttributes);
}

static inline bool MoveFileWrapper(const char* __restrict lpExistingFileName, const char* __restrict lpNewFileName) NO_EXCEPT
{
    wchar_t src[PATH_MAX_LENGTH];
    wchar_t dst[PATH_MAX_LENGTH];

    return MoveFileW(file_path_wide(src, lpExistingFileName), file_path_wide(dst, lpNewFileName));
}

static inline bool MoveFileExWrapper(const char* __restrict lpExistingFileName, const char* __restrict lpNewFileName, DWORD dwFlags) NO_EXCEPT
{
    wchar_t src[PATH_MAX_LENGTH];
    wchar_t dst[PATH_MAX_LENGTH];

    return MoveFileExW(file_path_wide(src, lpExistingFileName), file_path_wide(dst, lpNewFileName), dwFlags);
}

static inline bool CopyFileWrapper(const char* __restrict lpExistingFileName, const char* __restrict lpNewFileName, BOOL bFailIfExists) NO_EXCEPT
{
    wchar_t src[PATH_MAX_LENGTH];
    wchar_t dst[PATH_MAX_LENGTH];

    return CopyFileW(file_path_wide(src, lpExistingFileName), file_path_wide(dst, lpNewFileName), bFailIfExists);
}

static inline bool DeleteFileWrapper(const char* lpFileName) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return DeleteFileW(file_path_wide(wide, lpFileName));
}

/**
 * FindFirstFileW() with a utf8 search pattern
 */
static inline HANDLE FindFirstFileWrapper(const char* __restrict pattern, WIN32_FIND_DATAW* __restrict find_data) NO_EXCEPT
{
    wchar_t wide[PATH_MAX_LENGTH];

    return FindFirstFileW(file_path_wide(wide, pattern), find_data);
}

FORCE_INLINE
MMFHandle file_mmf_handle(FileHandle fp) NO_EXCEPT
{
    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);
    return CreateFileMappingW(fp, NULL, PAGE_READONLY, 0, 0, NULL);
}

FORCE_INLINE
void* mmf_region_init(MMFHandle fh, size_t offset, size_t length = 0) NO_EXCEPT
{
    const DWORD high = (DWORD) ((offset >> 32) & 0xFFFFFFFF);
    const DWORD low = (DWORD) (offset & 0xFFFFFFFF);

    return MapViewOfFile(fh, FILE_MAP_READ, high, low, length);
}

FORCE_INLINE
void mmf_region_release(void* fh) NO_EXCEPT
{
    UnmapViewOfFile(fh);
}

FORCE_INLINE
void file_mmf_close(MMFHandle fh) NO_EXCEPT
{
    CloseHandle(fh);
    STATS_DECREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);
}

/**
 * Path of the executable (utf8)
 *
 * @return int32 Length in bytes, 0 on failure
 */
inline
int32 self_file_path(const char** path) NO_EXCEPT
{
    static char spath[PATH_MAX_LENGTH];
    static int32 spath_length = 0;

    if (!spath_length) {
        wchar_t wide[PATH_MAX_LENGTH];
        const DWORD wide_length = GetModuleFileNameW(NULL, wide, PATH_MAX_LENGTH);

        // 0 = failure, PATH_MAX_LENGTH = truncated
        if (!wide_length || wide_length >= PATH_MAX_LENGTH) {
            *path = spath;
            return 0;
        }

        spath_length = wchar_to_char(spath, wide, (int32) sizeof(spath) - 1);
    }

    *path = spath;

    return spath_length;
}

inline
int32 self_file_path(char* path) NO_EXCEPT
{
    const char* spath;
    const int32 spath_length = self_file_path(&spath);

    // +1 for '\0'
    memcpy(path, spath, spath_length + 1);

    return spath_length;
}

// Own directory path incl. the trailing slash (utf8)
inline
int32 self_directory_path(const char** path) NO_EXCEPT
{
    static char sdir[PATH_MAX_LENGTH];
    static int32 sdir_length = 0;

    if (!sdir_length) {
        int32 length = self_file_path(sdir);
        if (!length) {
            *path = sdir;
            return 0;
        }

        char* last = sdir + length;
        while (*last != '\\' && *last != '/' && length > 0) {
            --last;
            --length;
        }
        ++length;

        sdir[length] = '\0';
        sdir_length = length;
    }

    *path = sdir;
    return sdir_length;
}

FORCE_INLINE
int32 self_directory_path(char* path) NO_EXCEPT
{
    const char* sdir;
    const int32 sdir_length = self_directory_path(&sdir);

    // +1 for '\0'
    memcpy(path, sdir, sdir_length + 1);

    return sdir_length;
}

// @performance Consider to return the new path length, we often need it afterwards
static inline
void relative_to_absolute(const char* __restrict rel, char* __restrict path) NO_EXCEPT
{
    if (rel[0] != '.') {
        str_copy(path, rel);
        return;
    }

    const char* spath;
    const int32 spath_length = self_directory_path(&spath);
    if (spath_length == 0) {
        return;
    }

    const char* temp = rel;
    if (rel[1] == '/') {
        temp += 2;
    }

    memcpy(path, spath, spath_length);
    str_copy(path + spath_length, temp);
}

// Overwrites existing path
inline
void relative_to_absolute(char* path) NO_EXCEPT
{
    if (path[0] != '.') {
        return;
    }

    const char* spath;
    const int32 spath_length = self_directory_path(&spath);
    if (spath_length == 0) {
        return;
    }

    const char* temp = path;
    if (path[1] == '/') {
        temp += 2;
    }

    char rel_copy[PATH_MAX_LENGTH];
    str_copy(rel_copy, temp);

    memcpy(path, spath, spath_length);
    str_copy(path + spath_length, rel_copy);
}

inline
bool directory_tree_create(const char* path) NO_EXCEPT
{
    // If it already exists and is a directory = success
    DWORD attr = GetFileAttributesWrapper(path);
    if (attr != INVALID_FILE_ATTRIBUTES) {
        return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    char buffer[PATH_MAX_LENGTH];
    str_copy(buffer, path);

    char* p = buffer;

    // Skip drive letter (e.g. "C:\")
    if (p[0] && p[1] == ':') {
        p += 2;
    }

    // Skip UNC prefix (\\server\share\)
    if (p[0] == '\\' && p[1] == '\\') {
        p += 2;
        while (*p && *p != '\\') {
            ++p; // server
        }

        if (*p) {
            ++p;
        }

        while (*p && *p != '\\') {
            ++p; // share
        }
    }

    for (; *p; ++p) {
        if (*p == '\\' || *p == '/') {
            char old = *p;
            *p = 0;

            if (*buffer) {
                DWORD a = GetFileAttributesWrapper(buffer);
                if (a == INVALID_FILE_ATTRIBUTES) {
                    if (!CreateDirectoryWrapper(buffer, nullptr)
                        && GetLastError() != ERROR_ALREADY_EXISTS
                    ) {
                        return false;
                    }
                } else if (!(a & FILE_ATTRIBUTE_DIRECTORY)) {
                    // exists but not a directory
                    return false;
                }
            }

            *p = old;
        }
    }

    // Create final directory
    DWORD a = GetFileAttributesWrapper(buffer);
    if (a == INVALID_FILE_ATTRIBUTES) {
        if (!CreateDirectoryWrapper(buffer, nullptr)
            && GetLastError() != ERROR_ALREADY_EXISTS
        ) {
            return false;
        }
    } else if (!(a & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }

    return true;
}

FORCE_INLINE
void file_seek(FileHandle fh, uint64 pos) NO_EXCEPT
{
    LARGE_INTEGER li;
    li.QuadPart = pos;

    SetFilePointer(fh, li.LowPart, &li.HighPart, FILE_BEGIN);
}

inline size_t
file_size(const char* path) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    // @performance Profile against fseek strategy
    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        return 0;
    }

    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        size.QuadPart = 0;
    }

    CloseHandle(fp);

    return size.QuadPart;
}

inline
bool file_exists(const char* path) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    return GetFileAttributesWrapper(path) != INVALID_FILE_ATTRIBUTES;
}

template <typename T>
inline void
file_read(
    const char* __restrict path,
    FileBody* __restrict file,
    T* const __restrict mem
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    ASSERT_TRUE(file_exists(path));

    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        file->size = 0;
        ASSERT_THROW();
        return;
    }

    if (file->size == 0) {
        LARGE_INTEGER size;
        if (!GetFileSizeEx(fp, &size)) {
            CloseHandle(fp);
            file->content = NULL;
            ASSERT_THROW();

            return;
        }

        file->size = size.QuadPart;
    }

    file->content = memory_get((T*) mem, file->size + 1);

    LARGE_INTEGER li;
    li.QuadPart = 0;

    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        ASSERT_THROW();
        return;
    }

    DWORD bytes_read;
    if (!ReadFile(fp, file->content, (uint32) file->size, &bytes_read, NULL)) {
        CloseHandle(fp);
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    CloseHandle(fp);

    ASSERT_TRUE(bytes_read <= 2147483648);

    file->content[bytes_read] = '\0';
    file->size = bytes_read;

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, bytes_read);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, bytes_read);
}

inline void
file_read(
    const char* __restrict path,
    FileBody* __restrict file
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    ASSERT_TRUE(file_exists(path));

    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        file->size = 0;
        ASSERT_THROW();
        return;
    }

    if (file->size == 0) {
        LARGE_INTEGER size;
        if (!GetFileSizeEx(fp, &size)) {
            CloseHandle(fp);
            file->content = NULL;
            ASSERT_THROW();

            return;
        }

        file->size = size.QuadPart;
    }

    LARGE_INTEGER li;
    li.QuadPart = 0;

    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        ASSERT_THROW();
        return;
    }

    DWORD bytes_read;
    if (!ReadFile(fp, file->content, (uint32) file->size, &bytes_read, NULL)) {
        CloseHandle(fp);
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    CloseHandle(fp);

    ASSERT_TRUE(bytes_read <= 2147483648);

    file->content[bytes_read] = '\0';
    file->size = bytes_read;

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, bytes_read);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, bytes_read);
}

template <typename T>
inline
void file_read(
    const char* __restrict path,
    FileBody* __restrict file,
    uint64 offset,
    T* const __restrict mem = NULL
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    ASSERT_TRUE(file_exists(path));

    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        file->size = 0;
        ASSERT_THROW();

        return;
    }

    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        CloseHandle(fp);
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    // Ensure the offset and length do not exceed the file size
    const uint64 fsize = size.QuadPart;
    if (offset >= fsize) {
        file->size = 0;
        file->content = NULL;
        CloseHandle(fp);
        ASSERT_THROW();

        return;
    }

    // Adjust the length to read so that it does not exceed the file size
    uint64 read_length = file->size;
    if (!read_length) {
        read_length = fsize - offset;
    }

    if (mem != NULL) {
        file->content = memory_get((T*) mem, read_length + 1);
    }

    // Move the file pointer to the offset position
    LARGE_INTEGER li;
    li.QuadPart = offset;
    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        CloseHandle(fp);
        file->content = NULL;

        ASSERT_THROW();

        return;
    }

    DWORD bytes_read;
    if (!ReadFile(fp, file->content, (uint32) read_length, &bytes_read, NULL)) {
        CloseHandle(fp);
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    CloseHandle(fp);

    ASSERT_TRUE(bytes_read <= 2147483648);

    file->content[bytes_read] = '\0';
    file->size = bytes_read;

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, bytes_read);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, bytes_read);
}

template <typename T>
inline
void file_read(
    FileHandle fp,
    FileBody* __restrict file,
    T* const __restrict mem,
    uint64 offset = 0,
    uint64 length = MAX_UINT64
) NO_EXCEPT
{
    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    // Ensure the offset and length do not exceed the file size
    const uint64 fsize = size.QuadPart;
    if (offset >= fsize) {
        file->size = 0;
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    // Adjust the length to read so that it does not exceed the file size
    const uint64 read_length = oms_min(length, fsize - offset);

    file->content = memory_get((T*) mem, read_length + 1);

    // Move the file pointer to the offset position
    LARGE_INTEGER li;
    li.QuadPart = offset;
    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    DWORD bytes_read;
    if (!ReadFile(fp, file->content, (uint32) read_length, &bytes_read, NULL)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    ASSERT_TRUE(bytes_read <= 2147483648);

    file->content[bytes_read] = '\0';
    file->size = bytes_read;

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, bytes_read);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, bytes_read);
}

inline
void file_read(
    FileHandle fp,
    FileBody* __restrict file,
    uint64 offset = 0,
    uint64 length = MAX_UINT64
) NO_EXCEPT
{
    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    // Ensure the offset and length do not exceed the file size
    const uint64 fsize = size.QuadPart;
    if (offset >= fsize) {
        file->size = 0;
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    // Adjust the length to read so that it does not exceed the file size
    const uint64 read_length = oms_min(length, fsize - offset);

    // Move the file pointer to the offset position
    LARGE_INTEGER li;
    li.QuadPart = offset;
    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    DWORD bytes_read;
    if (!ReadFile(fp, file->content, (uint32) read_length, &bytes_read, NULL)) {
        file->content = NULL;
        ASSERT_THROW();

        return;
    }

    ASSERT_TRUE(bytes_read <= 2147483648);

    file->content[bytes_read] = '\0';
    file->size = bytes_read;

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, bytes_read);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, bytes_read);
}

uint64 file_count_lines(FileHandle fp, uint64 offset = 0, uint64 length = MAX_UINT64) NO_EXCEPT
{
    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        return 0;
    }

    const uint64 fsize = size.QuadPart;
    if (offset >= fsize) {
        return 0;
    }

    // Adjust the length to read so that it does not exceed the file size
    const uint64 read_length = oms_min(length, fsize - offset);

    // Move file pointer
    LARGE_INTEGER li;
    li.QuadPart = offset;
    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        ASSERT_THROW();

        return 0;
    }

    const DWORD size_chunk = 64 * 1024;
    BYTE buffer[size_chunk];
    DWORD bytes_read = 0;
    uint64 total_read = 0;
    uint64 line_count = 0;

    while (total_read < read_length) {
        DWORD to_read = (DWORD)((read_length - total_read) > size_chunk
            ? size_chunk
            : (read_length - total_read)
        );

        if (!ReadFile(fp, buffer, to_read, &bytes_read, NULL) || bytes_read == 0) {
            break;
        }

        for (DWORD i = 0; i < bytes_read; ++i) {
            if (buffer[i] == '\n') {
                ++line_count;
            }
        }

        total_read += bytes_read;
    }

    return line_count;
}

inline
bool file_read_line(
    FileHandle fp,
    char* __restrict line_buffer, size_t buffer_size,
    char internal_buffer[512], ssize_t* __restrict internal_buffer_size, char** __restrict internal_pos
) NO_EXCEPT
{
    if (!(*internal_pos)) {
        *internal_pos = internal_buffer;
    }

    LARGE_INTEGER li;
    li.QuadPart = 0;

    if (!SetFilePointerEx(fp, li, NULL, FILE_BEGIN)) {
        ASSERT_THROW();
        return false;
    }

    size_t line_filled = 0;
    while (line_filled < buffer_size - 1) {
        // Refill the internal buffer if empty
        if (*internal_pos == internal_buffer + *internal_buffer_size) {
            if (!ReadFile(fp, internal_buffer, 512, (DWORD *) internal_buffer_size, NULL)
                || *internal_buffer_size == 0
            ) {
                line_buffer[line_filled] = '\0';

                return line_filled > 0;
            }

            *internal_pos = internal_buffer;
        }

        char current_char = **internal_pos;
        ++(*internal_pos);

        // Handle line endings (\n, \r, \r\n, \n\r)
        if (current_char == '\n' || current_char == '\r') {
            if ((*internal_pos < internal_buffer + *internal_buffer_size)
                && (**internal_pos == '\n' || **internal_pos == '\r')
                && **internal_pos != current_char
            ) {
                ++(*internal_pos);
            }

            line_buffer[line_filled] = '\0';

            // Successfully read a line
            return true;
        }

        line_buffer[line_filled++] = current_char;
    }

    line_buffer[line_filled] = '\0';

    return true;
}

inline bool
file_write(const char* __restrict path, const FileBody* __restrict file) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    FileHandle fp = CreateFileWrapper(path,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return false;
    }

    DWORD written;
    DWORD length = (DWORD) file->size;
    if (!WriteFile(fp, file->content, length, &written, NULL)) {
        CloseHandle(fp);
        return false;
    }

    CloseHandle(fp);

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_WRITE, length);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, length);

    return true;
}

inline bool
file_copy(const char* __restrict src, const char* __restrict dst) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, src, PROFILE_FLAG_SHOULD_LOG);

    // Find last slash and check if the last path element is a file
    // We don't want to create the file name as a directory by accident
    char buffer[PATH_MAX_LENGTH];
    str_copy(buffer, dst);

    char* last_slash = NULL;
    for (char* pos = buffer; *pos; ++pos) {
        if (*pos == '\\' || *pos == '/') {
            last_slash = pos;
        }
    }

    // Remove . from path since the directory tree creation will otherwise create the file name as directory
    for (char* pos = last_slash; *pos; ++pos) {
        if (*pos == '.') {
            *last_slash = '\0';
            break;
        }
    }
    directory_tree_create(buffer);

    // We re-add the previously removed /
    *last_slash = '\\';

    return (bool) CopyFileWrapper(src, dst, false);
}

inline bool directory_copy(
    const char* __restrict src,
    const char* __restrict dst
) NO_EXCEPT
{
    if (!directory_tree_create(dst)) {
        return false;
    }

    char search_path[PATH_MAX_LENGTH];
    sprintf_fast(search_path, (int32) sizeof(search_path), "%s\\*", src);

    WIN32_FIND_DATAW ffd;
    HANDLE hFind = FindFirstFileWrapper(search_path, &ffd);
    if (hFind == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return false;
    }

    do {
        if (str_compare(ffd.cFileName, L".") == 0
            || str_compare(ffd.cFileName, L"..") == 0
        ) {
            continue;
        }

        char name[PATH_MAX_LENGTH];
        wchar_to_char(name, ffd.cFileName, (int32) sizeof(name) - 1);

        char src_item[PATH_MAX_LENGTH];
        char dst_item[PATH_MAX_LENGTH];

        sprintf_fast(src_item, (int32) sizeof(src_item), "%s/%s", src, name);
        sprintf_fast(dst_item, (int32) sizeof(dst_item), "%s/%s", dst, name);

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!directory_copy(src_item, dst_item)) {
                FindClose(hFind);
                return false;
            }
        } else {
            if (!file_copy(src_item, dst_item)) {
                FindClose(hFind);
                return false;
            }
        }

    } while (FindNextFileW(hFind, &ffd));

    FindClose(hFind);

    return true;
}

/**
 * This doesn't overwrite an existing file and fails
 */
inline bool
file_move(const char* __restrict src, const char* __restrict dst) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, src, PROFILE_FLAG_SHOULD_LOG);

    // Find last slash and check if the last path element is a file
    // We don't want to create the file name as a directory by accident
    char buffer[PATH_MAX_LENGTH];
    str_copy(buffer, dst);

    char* last_slash = NULL;
    for (char* pos = buffer; *pos; ++pos) {
        if (*pos == '\\' || *pos == '/') {
            last_slash = pos;
        }
    }

    // Remove . from path since the directory tree creation will otherwise create the file name as directory
    for (char* pos = last_slash; *pos; ++pos) {
        if (*pos == '.') {
            *last_slash = '\0';
            break;
        }
    }
    directory_tree_create(buffer);

    // We re-add the previously removed /
    *last_slash = '\\';

    return (bool) MoveFileWrapper(src, dst);
}

FORCE_INLINE
void file_close_handle(FileHandle fp) NO_EXCEPT
{
    CloseHandle(fp);
    STATS_DECREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);
}

inline
FileHandle file_append_handle(const char* path) NO_EXCEPT
{
    // Other processes may read the file while it is written (e.g. watching a log)
    FileHandle fp = CreateFileWrapper(path,
        FILE_APPEND_DATA,
        FILE_SHARE_READ,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

/**
 * Starts an overlapped read, file->content must be at least length + 1 bytes (null termination)
 *
 * WARNING: file->size and the null termination are only valid after file_async_wait() returned true
 *          (the read may still be in flight when this function returns and may also read less than requested)
 */
static inline
bool file_read_async_start(FileHandle fp, FileBodyAsync* __restrict file, uint64 offset, uint64 read_length) NO_EXCEPT
{
    // ReadFile can only read up to 4 GB at once
    if (read_length > (uint64) MAXDWORD) {
        ASSERT_THROW();
        return false;
    }

    // All unused members must be 0 (the structure may be reused)
    memset(&file->ov, 0, sizeof(file->ov));
    file->ov.Offset = (DWORD) (offset & 0xFFFFFFFF);
    file->ov.OffsetHigh = (DWORD) (offset >> 32);

    // Manual reset event, closed in file_async_wait()
    // Every read needs its own event since the file handle may be used by multiple reads at the same time
    file->ov.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (!file->ov.hEvent) {
        ASSERT_THROW();
        return false;
    }

    // Not valid until the read completed
    file->size = 0;

    DWORD bytes_read = 0;
    if (!ReadFile(fp, file->content, (DWORD) read_length, &bytes_read, &file->ov)) {
        const DWORD error = GetLastError();
        if (error != ERROR_IO_PENDING) {
            // The memory belongs to the caller/memory pool -> no free() here
            CloseHandle(file->ov.hEvent);
            file->ov.hEvent = NULL;
            ASSERT_THROW();

            return false;
        }
    }

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, read_length);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, read_length);

    return true;
}

// @return Bytes to read or 0 on failure (offset outside of the file)
static inline
uint64 file_read_async_length(FileHandle fp, uint64 offset, uint64 length) NO_EXCEPT
{
    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        ASSERT_THROW();
        return 0;
    }

    // Ensure the offset and length do not exceed the file size
    const uint64 fsize = size.QuadPart;
    if (offset >= fsize) {
        ASSERT_THROW();
        return 0;
    }

    return oms_min(length, fsize - offset);
}

/**
 * Starts an overlapped read into memory from mem (read_length + 1 bytes)
 */
template <typename T>
inline
bool file_read_async(
    FileHandle fp,
    FileBodyAsync* __restrict file,
    uint64 offset = 0,
    uint64 length = MAX_UINT64,
    T* const __restrict mem = NULL
) NO_EXCEPT
{
    file->size = 0;

    const uint64 read_length = file_read_async_length(fp, offset, length);
    if (!read_length) {
        file->content = NULL;
        return false;
    }

    // Allocate memory for the content
    if (mem != NULL) {
        file->content = memory_get((T*) mem, read_length + 1);
    }

    if (!file->content) {
        ASSERT_THROW();
        return false;
    }

    return file_read_async_start(fp, file, offset, read_length);
}

/**
 * Starts an overlapped read into file->content (must be at least length + 1 bytes)
 */
inline
bool file_read_async(
    FileHandle fp,
    FileBodyAsync* __restrict file,
    uint64 offset = 0,
    uint64 length = MAX_UINT64
) NO_EXCEPT
{
    file->size = 0;

    if (!file->content) {
        ASSERT_THROW();
        return false;
    }

    const uint64 read_length = file_read_async_length(fp, offset, length);
    if (!read_length) {
        return false;
    }

    return file_read_async_start(fp, file, offset, read_length);
}

/**
 * Waits for/checks an overlapped read started by file_read_async()
 * Sets file->size to the bytes actually read and null terminates the content
 *
 * @param bool wait false = only check if the read is completed
 *
 * @return bool true if the read completed successfully (false if it is still pending or failed, file->size = 0)
 */
inline
bool file_async_wait(FileHandle fp, FileBodyAsync* const file, bool wait = true) NO_EXCEPT
{
    if (!file->ov.hEvent) {
        // Never started or already completed
        return file->size > 0;
    }

    DWORD bytes_transferred = 0;
    if (!GetOverlappedResult(fp, &file->ov, &bytes_transferred, wait)) {
        const DWORD error = GetLastError();
        if (error == ERROR_IO_INCOMPLETE) {
            // Still pending (only possible with wait = false)
            return false;
        }

        bytes_transferred = 0;
        ASSERT_THROW();
    }

    CloseHandle(file->ov.hEvent);
    file->ov.hEvent = NULL;

    // Only now the size is known and the content isn't written anymore by the system
    file->size = bytes_transferred;
    if (file->content) {
        file->content[bytes_transferred] = '\0';
    }

    return bytes_transferred > 0;
}

// @deprecated Use file_async_wait(FileHandle, FileBodyAsync*, bool), this version can't update the size
inline
void file_async_wait(FileHandle fp, file_overlapped* overlapped, bool wait) NO_EXCEPT
{
    DWORD bytes_transferred;
    if (!GetOverlappedResult(fp, overlapped, &bytes_transferred, wait) && GetLastError() == ERROR_IO_INCOMPLETE) {
        return;
    }

    // The event is created by file_read_async() and must be closed (otherwise every read leaks a handle)
    if (overlapped->hEvent) {
        CloseHandle(overlapped->hEvent);
        overlapped->hEvent = NULL;
    }
}

inline
FileHandle file_read_handle(const char* path) NO_EXCEPT
{
    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

inline
FileHandle file_read_async_handle(const char* path) NO_EXCEPT
{
    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

/**
 * Same as file_read_handle() but other processes may still write, replace or delete the file
 * while the handle is open (e.g. a tool rebuilds the file while the program runs -> hot reload)
 *
 * The handle keeps reading the file it opened. If the file is replaced (delete + create or rename)
 * the handle must be opened again to read the new file.
 *
 * WARNING: The other process must allow reading as well (FILE_SHARE_READ), otherwise its open fails
 *
 * @param const char* path File path
 *
 * @return FileHandle NULL on failure
 */
inline
FileHandle file_read_handle_shared(const char* path) NO_EXCEPT
{
    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

/**
 * Same as file_read_async_handle() but other processes may still write, replace or delete the file
 * while the handle is open
 *
 * @param const char* path File path
 *
 * @return FileHandle NULL on failure
 */
inline
FileHandle file_read_async_handle_shared(const char* path) NO_EXCEPT
{
    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

inline bool
file_append(FileHandle fp, const char* file) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, file, PROFILE_FLAG_SHOULD_LOG);

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return false;
    }

    DWORD written;
    const DWORD length = (DWORD) str_length(file);
    if (!WriteFile(fp, file, length, &written, NULL)) {
        ASSERT_THROW();
        return false;
    }

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_WRITE, written);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, written);

    return true;
}

inline bool
file_append(FileHandle fp, const char* file, size_t length) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, file, PROFILE_FLAG_SHOULD_LOG);

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return false;
    }

    DWORD written;
    if (!WriteFile(fp, file, (uint32) length, &written, NULL)) {
        ASSERT_THROW();
        return false;
    }

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_WRITE, written);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, written);

    return true;
}

bool file_append(const char* __restrict path, const char* __restrict file) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_FILE_UTILS, path, PROFILE_FLAG_SHOULD_LOG);

    FileHandle fp = CreateFileWrapper(path,
        FILE_APPEND_DATA,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        ASSERT_THROW();
        return false;
    }

    DWORD written;
    DWORD length = (DWORD) str_length(file);
    if (!WriteFile(fp, file, length, &written, NULL)) {
        CloseHandle(fp);
        return false;
    }

    CloseHandle(fp);

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_WRITE, written);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, written);

    return true;
}

inline
uint64 file_last_modified(const char* path) NO_EXCEPT
{
    WIN32_FIND_DATAW find_data;
    HANDLE fp = FindFirstFileWrapper(path, &find_data);

    FILETIME modified = {};
    if (fp != INVALID_HANDLE_VALUE) {
        modified = find_data.ftLastWriteTime;
        FindClose(fp);
    }

    ULARGE_INTEGER ull;
    ull.LowPart  = modified.dwLowDateTime;
    ull.HighPart = modified.dwHighDateTime;

    return ull.QuadPart;
}

/**
 * Newest modification time of all files in a directory incl. its sub directories
 * Same time format as file_last_modified()
 *
 * @param const char*   path        Directory path (without trailing slash)
 * @param int32         max_depth   Max. depth of the sub directories (0 = only the directory itself)
 *
 * @return uint64 0 if the directory doesn't exist or is empty
 */
static
uint64 directory_last_modified(const char* path, int32 max_depth = 8) NO_EXCEPT
{
    const int32 path_length = (int32) str_length(path);

    // path + "\" + file name + \0
    if (path_length + 2 >= PATH_MAX_LENGTH) {
        return 0;
    }

    char pattern[PATH_MAX_LENGTH];
    str_concat_new(pattern, path, path_length, "\\*", 2);

    WIN32_FIND_DATAW find_data;
    HANDLE find = FindFirstFileWrapper(pattern, &find_data);
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }

    uint64 newest = 0;
    do {
        const wchar_t* const name = find_data.cFileName;
        if (name[0] == L'.' && (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'))) {
            continue;
        }

        if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (max_depth <= 0) {
                continue;
            }

            // Re-use pattern for the sub directory path ("<path>\\" is already in there)
            const int32 name_length = wchar_to_char(
                pattern + path_length + 1, name, PATH_MAX_LENGTH - path_length - 2
            );

            // Truncated -> not a valid path
            if (name_length <= 0 || path_length + 1 + name_length >= PATH_MAX_LENGTH - 1) {
                continue;
            }

            const uint64 sub = directory_last_modified(pattern, max_depth - 1);
            newest = oms_max(newest, sub);

            continue;
        }

        ULARGE_INTEGER ull;
        ull.LowPart = find_data.ftLastWriteTime.dwLowDateTime;
        ull.HighPart = find_data.ftLastWriteTime.dwHighDateTime;

        newest = oms_max(newest, (uint64) ull.QuadPart);
    } while (FindNextFileW(find, &find_data));

    FindClose(find);

    return newest;
}

// Recursive part of iterate_directory(), args is never read directly -> it can be copied for every file
static
void iterate_directory_args(
    const char* __restrict base_path, const char* __restrict file_ending,
    void (*handler)(const char *, va_list), va_list args
) NO_EXCEPT
{
    WIN32_FIND_DATAW find_file_data;
    char search_path[PATH_MAX_LENGTH];
    sprintf_fast(search_path, (int32) sizeof(search_path), "%s/*", base_path);

    HANDLE hFind = FindFirstFileWrapper(search_path, &find_file_data);
    if (hFind == INVALID_HANDLE_VALUE) {

        return;
    }

    do {
        if (find_file_data.cFileName[0] == '.'
            && (find_file_data.cFileName[1] == '\0'
                || (find_file_data.cFileName[1] == '.' && find_file_data.cFileName[2] == '\0')
            )
        ) {
            continue;
        }

        char full_path[PATH_MAX_LENGTH];
        int32 full_length = (int32) str_length(base_path);
        str_copy(full_path, base_path, full_length);
        if (!full_length || full_path[full_length - 1] != '/') {
            full_path[full_length++] = '/';
        }
        wchar_to_char(full_path + full_length, find_file_data.cFileName, PATH_MAX_LENGTH - full_length - 1);

        if (find_file_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            iterate_directory_args(full_path, file_ending, handler, args);
        } else if (str_ends_with(full_path, file_ending)) {
            // The handler consumes the arguments
            va_list handler_args;
            va_copy(handler_args, args);
            handler(full_path, handler_args);
            va_end(handler_args);
        }
    } while (FindNextFileW(hFind, &find_file_data) != 0);

    FindClose(hFind);
}

/**
 * Calls a handler for every file of a directory incl. its sub directories (same as platform/linux/FileUtils.cpp)
 *
 * @param const char*   base_path   Directory
 * @param const char*   file_ending Ending of the files
 * @param void*         handler     Called with the path + the additional arguments (every call gets all of them)
 * @param ...                       Additional arguments of the handler
 *
 * @return void
 */
void iterate_directory(
    const char* __restrict base_path,
    const char* __restrict file_ending,
    void (*handler)(const char *, va_list),
    ...
) NO_EXCEPT
{
    va_list args;
    va_start(args, handler);
    iterate_directory_args(base_path, file_ending, handler, args);
    va_end(args);
}

FORCE_INLINE
bool file_delete(const char* path) NO_EXCEPT
{
    return DeleteFileWrapper(path);
}

/**
 * Opens a file for reading and writing (e.g. random access with file_read_at() / file_write_at())
 * Other handles may still read the file, writing is exclusive
 *
 * @param const char*      path    File path
 * @param FileOpenMode  mode    Open mode
 *
 * @return FileHandle NULL on failure
 */
inline
FileHandle file_read_write_handle(const char* path, FileOpenMode mode) NO_EXCEPT
{
    DWORD disposition = OPEN_EXISTING;
    if (mode == FILE_OPEN_MODE_ALWAYS) {
        disposition = OPEN_ALWAYS;
    } else if (mode == FILE_OPEN_MODE_TRUNCATE) {
        disposition = CREATE_ALWAYS;
    }

    FileHandle fp = CreateFileWrapper(path,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        disposition,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (fp == INVALID_HANDLE_VALUE) {
        return NULL;
    }

    STATS_INCREMENT_PERSISTENT_DEBUG(DEBUG_COUNTER_FILE_HANDLE_COUNT);

    return fp;
}

FORCE_INLINE
uint64 file_size(FileHandle fp) NO_EXCEPT
{
    LARGE_INTEGER size;
    if (!GetFileSizeEx(fp, &size)) {
        return 0;
    }

    return (uint64) size.QuadPart;
}

/**
 * Reads at a file position without using/changing a shared file position
 * (unlike file_read() with an offset, no seek and no null termination)
 *
 * @param FileHandle    fp      File handle
 * @param uint64        offset  File position
 * @param void*         buffer  Destination
 * @param uint32        length  Bytes to read
 *
 * @return uint32 Bytes read (less than length at the end of the file or on failure)
 */
inline
uint32 file_read_at(FileHandle fp, uint64 offset, void* buffer, uint32 length) NO_EXCEPT
{
    uint32 total = 0;

    while (total < length) {
        OVERLAPPED ov = {};
        ov.Offset = (DWORD) ((offset + total) & 0xFFFFFFFF);
        ov.OffsetHigh = (DWORD) ((offset + total) >> 32);

        DWORD bytes_read = 0;
        if (!ReadFile(fp, (byte *) buffer + total, length - total, &bytes_read, &ov) || bytes_read == 0) {
            break;
        }

        total += bytes_read;
    }

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_READ, total);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, total);

    return total;
}

/**
 * Writes at a file position, the file grows if necessary
 *
 * @param FileHandle    fp      File handle from file_read_write_handle()
 * @param uint64        offset  File position
 * @param const void*   buffer  Source
 * @param uint32        length  Bytes to write
 *
 * @return bool
 */
inline
bool file_write_at(FileHandle fp, uint64 offset, const void* buffer, uint32 length) NO_EXCEPT
{
    uint32 total = 0;

    while (total < length) {
        OVERLAPPED ov = {};
        ov.Offset = (DWORD) ((offset + total) & 0xFFFFFFFF);
        ov.OffsetHigh = (DWORD) ((offset + total) >> 32);

        DWORD written = 0;
        if (!WriteFile(fp, (const byte *) buffer + total, length - total, &written, &ov) || written == 0) {
            return false;
        }

        total += written;
    }

    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_WRITE, total);
    STATS_INCREMENT_BY(DEBUG_COUNTER_DRIVE_IO, total);

    return true;
}

// Flushes the written data to the drive
FORCE_INLINE
void file_flush(FileHandle fp) NO_EXCEPT
{
    FlushFileBuffers(fp);
}

/**
 * Replaces dst with src (atomic on the same volume)
 * Unlike file_move() an existing dst is overwritten and no directories are created
 */
FORCE_INLINE
bool file_replace(const char* __restrict src, const char* __restrict dst) NO_EXCEPT
{
    return MoveFileExWrapper(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

FORCE_INLINE
bool directory_exists(const char* path) NO_EXCEPT
{
    const DWORD attr = GetFileAttributesWrapper(path);

    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

/**
 * Sets the working directory of the process
 *
 * The file functions resolve "./" paths relative to the executable, the working directory
 * is for code that opens relative paths without them (e.g. external libraries)
 *
 * @return bool
 */
FORCE_INLINE
bool directory_current_set(const char* path) NO_EXCEPT
{
    return SetCurrentDirectoryWrapper(path);
}

/**
 * Lists the direct sub directories of a directory (not recursive, hidden "." directories are skipped)
 *
 * @param const char*   path        Directory path
 * @param char*         names       Output names (count * name_size chars)
 * @param int32         name_size   Max. size of a name incl. the null terminator (longer names are skipped)
 * @param int32         count       Max. number of names that are written (0 = only count, names may be NULL)
 * @param int32         offset      Sub directories that are skipped before the first written name (paging, the order
 *                                  is the order of the file system and stays the same as long as the directory
 *                                  doesn't change)
 *
 * @return int32 Number of sub directories (incl. the skipped ones, can be larger than offset + count)
 */
inline
int32 directory_list_subdirectories(const char* path, char* names, int32 name_size, int32 count, int32 offset = 0) NO_EXCEPT
{
    char search_path[PATH_MAX_LENGTH];
    sprintf_fast(search_path, (int32) sizeof(search_path), "%s/*", path);

    WIN32_FIND_DATAW find_data;
    HANDLE find = FindFirstFileWrapper(search_path, &find_data);
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }

    int32 found = 0;
    do {
        if (!(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || find_data.cFileName[0] == L'.') {
            continue;
        }

        char name[PATH_MAX_LENGTH];
        const int32 name_length = wchar_to_char(name, find_data.cFileName, (int32) sizeof(name) - 1);
        if (name_length >= name_size) {
            continue;
        }

        if (found >= offset && found - offset < count) {
            memcpy(names + (found - offset) * name_size, name, name_length + 1);
        }

        ++found;
    } while (FindNextFileW(find, &find_data));

    FindClose(find);

    return found;
}

/**
 * Index of a sub directory in the order of directory_list_subdirectories() (same skipped directories)
 * -> the index can be used as offset of directory_list_subdirectories()
 *
 * @param const char*   path        Directory path
 * @param const char*   name        Name of the sub directory
 * @param int32         name_size   Same as in directory_list_subdirectories()
 *
 * @return int32 Index or -1 if the sub directory doesn't exist
 */
inline
int32 directory_subdirectory_index(const char* path, const char* name, int32 name_size) NO_EXCEPT
{
    char search_path[PATH_MAX_LENGTH];
    sprintf_fast(search_path, (int32) sizeof(search_path), "%s/*", path);

    WIN32_FIND_DATAW find_data;
    HANDLE find = FindFirstFileWrapper(search_path, &find_data);
    if (find == INVALID_HANDLE_VALUE) {
        return -1;
    }

    int32 index = -1;
    int32 found = 0;
    do {
        if (!(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || find_data.cFileName[0] == L'.') {
            continue;
        }

        char entry[PATH_MAX_LENGTH];
        const int32 entry_length = wchar_to_char(entry, find_data.cFileName, (int32) sizeof(entry) - 1);
        if (entry_length >= name_size) {
            continue;
        }

        if (str_compare(entry, name) == 0) {
            index = found;
            break;
        }

        ++found;
    } while (FindNextFileW(find, &find_data));

    FindClose(find);

    return index;
}

#endif