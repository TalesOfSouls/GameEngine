/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_SYSTEM_INFO_C
#define COMS_PLATFORM_LINUX_SYSTEM_INFO_C

#include "../../stdlib/Stdlib.h"
#include "../../system/SystemInfo.h"
#include "../../architecture/CpuInfo.cpp"
#include "../../hash/Sha1.h"
#include "../../utils/Utils.h"
#include "../../system/FileUtils.cpp"
#if __ANDROID__
    // Android: one display (the screen), same api as the X11/Wayland display server
    #include "../android/DisplayServer.cpp"
#else
    #include "DisplayServer.cpp"
#endif

#include <locale.h>
#include <time.h>
#include <pthread.h>
#include <sys/resource.h>
#include <dirent.h>
#include <sys/statvfs.h>

// -lX11 -lXrandr

// @todo Implement own line by line file reading

/**
 * Runs a sha1 hash chain (see win32 version)
 *
 * @param int iterations Hash iterations
 *
 * @return f64 Duration [s] (fast CPU = small value)
 */
f64 system_cpu_benchmark(int iterations)
{
    byte buffer[1024];
    for (size_t i = 0; i < sizeof(buffer); ++i) {
        buffer[i] = (byte) i;
    }

    timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    byte result[20];
    for (int i = 0; i < iterations; ++i) {
        sha1_hash(buffer, ARRAY_COUNT(buffer), result);
        memcpy(buffer, result, sizeof(result));
    }

    timespec end;
    clock_gettime(CLOCK_MONOTONIC, &end);

    // Checking the hash output keeps the whole chain observable, otherwise the loop is dead code
    return !is_empty(result, sizeof(result))
        ? (f64) (end.tv_sec - start.tv_sec) + (f64) (end.tv_nsec - start.tv_nsec) / 1000000000.0
        : 0.0;
}

/**
 * Private memory of the process (/proc/self/statm)
 *
 * committed: data + stack pages (Linux has no commit charge per process, reserved pages are included)
 * resident: resident pages without the shared ones (file mappings, e.g. libraries)
 *
 * @param uint64* committed Committed bytes (output)
 * @param uint64* resident  Resident bytes (output)
 *
 * @return void
 */
void system_memory_usage(uint64* const __restrict committed, uint64* const __restrict resident) NO_EXCEPT
{
    *committed = 0;
    *resident = 0;

    FileHandle fp = file_read_handle("/proc/self/statm");
    char line[256];
    char internal_buffer[512];
    ssize_t internal_buffer_size = 0;
    char* internal_pos = NULL;

    if (file_read_line(fp, line, sizeof(line), internal_buffer, &internal_buffer_size, &internal_pos)) {
        // Pages: size resident shared text lib data dt (separated by single spaces)
        int64 fields[6] = {};
        const char* pos = line;
        for (int32 i = 0; i < ARRAY_COUNT(fields) && *pos; ++i) {
            fields[i] = str_to_int(pos, &pos);
            if (*pos == ' ') {
                ++pos;
            }
        }

        const int64 page_size = (int64) sysconf(_SC_PAGESIZE);
        *resident = (uint64) oms_max(fields[1] - fields[2], (int64) 0) * page_size;
        *committed = (uint64) fields[5] * page_size;
    }

    file_close_handle(fp);
}

/**
 * Dedicated gpu memory of the process
 *
 * Linux has no driver independent way to query this
 *
 * @return uint64 Bytes, 0 = unknown
 */
FORCE_INLINE
uint64 system_vram_usage() NO_EXCEPT
{
    return 0;
}

inline
uint32 system_stack_usage()
{
    // Highest address of the stack of this thread (the stack grows down)
    static thread_local char* stack_base = NULL;

    if (!stack_base) {
        pthread_attr_t attr;
        if (pthread_getattr_np(pthread_self(), &attr) != 0) {
            return 0;
        }

        void* stack_addr = NULL;
        size_t stack_size = 0;
        pthread_attr_getstack(&attr, &stack_addr, &stack_size);
        pthread_attr_destroy(&attr);

        stack_base = (char *) stack_addr + stack_size;
    }

    volatile char local_var = '0'; // current position on stack
    uint32 used = (uint32) (stack_base - (char *) &local_var);

    return used;
}

uint64 system_app_memory_usage()
{
    uint64 total_size = 0;

    FileHandle fp = file_read_handle("/proc/self/smaps");
    char line[256];
    char internal_buffer[512];
    ssize_t internal_buffer_size = 0;
    char* internal_pos = NULL;

    while (file_read_line(fp, line, sizeof(line), internal_buffer, &internal_buffer_size, &internal_pos)) {
        if (str_compare(line, "Private_Dirty:", sizeof("Private_Dirty:") - 1) == 0) {
            uint64 private_dirty;
            if (sscanf(line, "Private_Dirty: %lu kB", &private_dirty) == 1) {
                total_size += private_dirty * 1024;  // Convert from kB to bytes
            }
        }
    }

    file_close_handle(fp);

    return total_size;
}

uint16 system_language_code()
{
    const char* localeName = setlocale(LC_ALL, "");

    return (localeName[0] << 8) | localeName[1];
}

uint16 system_country_code()
{
    const char* localeName = setlocale(LC_ALL, "");

    return (localeName[3] << 8) | localeName[4];
}

void mainboard_info_get(MainboardInfo* info) {
    FileBody file;

    file.content = (byte *) info->name;
    file.size = sizeof(info->name) - 1;
    file_read("/sys/class/dmi/id/board_name", &file);
    info->name[sizeof(info->name) - 1] = '\0';

    file.content = (byte *) info->serial_number;
    file.size = sizeof(info->serial_number) - 1;
    file_read("/sys/class/dmi/id/board_serial", &file);
    info->name[sizeof(info->serial_number) - 1] = '\0';
}

int32 network_info_get(NetworkInfo* const info, int32 limit = 4) {
    char path[64] = "/sys/class/net/eth";

    struct stat st;
    int32 i = 0;

    FileBody file = {};

    for (i = 0; i < limit; ++i) {
        int_to_str(i, path + sizeof("/sys/class/net/eth") - 1);

        if (stat(path, &st) != 0) {
            break;
        }

        // Read MAC address
        memcpy(path + sizeof("/sys/class/net/eth"), "/address", sizeof("/address"));

        file.content = info[i].mac;
        file.size = sizeof(info[i].mac) - 1;
        file_read(path, &file);

        // Read interface name
        memcpy(path + sizeof("/sys/class/net/eth"), "/ifindex", sizeof("/ifindex"));

        file.content = (byte *) info[i].slot;
        file.size = sizeof(info[i].slot) - 1;
        file_read(path, &file);
    }

    return i;
}

void cpu_info_get(CpuInfo* info) {
    info->features = cpu_info_features();

    cpu_info_cache(1, &info->cache[0]);
    cpu_info_cache(2, &info->cache[1]);
    cpu_info_cache(3, &info->cache[2]);
    cpu_info_cache(4, &info->cache[3]);

    FileHandle fp = file_read_handle("/proc/cpuinfo");
    char line[256];
    char internal_buffer[512];
    ssize_t internal_buffer_size = 0;
    char* internal_pos = NULL;

    while (file_read_line(fp, line, sizeof(line), internal_buffer, &internal_buffer_size, &internal_pos)) {
        if (str_compare(line, "vendor_id", sizeof("vendor_id") - 1) == 0) {
            sscanf(line, "vendor_id : %s", info->vendor);
        } else if (str_compare(line, "model", sizeof("model") - 1) == 0) {
            sscanf(line, "model : %hhd", &info->model);
        } else if (str_compare(line, "cpu MHz", sizeof("cpu MHz") - 1) == 0) {
            sscanf(line, "cpu MHz : %d", &info->mhz);
        } else if (str_compare(line, "cpu cores", sizeof("cpu cores") - 1) == 0) {
            sscanf(line, "cpu cores : %hd", &info->core_count);
        } else if (str_compare(line, "model name", sizeof("model name") - 1) == 0) {
            sscanf(line, "model name : %63[^\n]", info->brand);
        }
    }

    file_close_handle(fp);

    info->family = 0;
    info->page_size = 4096;  // Assuming standard page size of 4KB in Linux
}

inline
bool system_drive_space(
    const char* __restrict path,
    size_t* __restrict total_bytes,
    size_t* __restrict free_bytes
) NO_EXCEPT
{
    struct statvfs stats;
    if (statvfs(path, &stats) != 0) {
        return false;
    }

    if (total_bytes) {
        *total_bytes = (size_t) stats.f_blocks * stats.f_frsize;
    }

    if (free_bytes) {
        *free_bytes = (size_t) stats.f_bfree * stats.f_frsize;
    }

    return true;
}

// Space of the file system the executable is on
void drive_info_get(DriveInfo* const info) NO_EXCEPT
{
    info->total = 0;
    info->free = 0;

    char path[PATH_MAX_LENGTH];
    self_directory_path(path);
    system_drive_space(path, &info->total, &info->free);
}

void os_info_get(OSInfo* info) {
    memcpy(info->vendor, "Linux", sizeof("Linux"));
    memcpy(info->name, "Linux", sizeof("Linux"));
    info->major = 0;
    info->minor = 0;
}

void ram_info_get(RamInfo* info) {
    uint32 total_memory = 0;

    FileHandle fp = file_read_handle("/proc/meminfo");
    char line[256];
    char internal_buffer[512];
    ssize_t internal_buffer_size = 0;
    char* internal_pos = NULL;

    while (file_read_line(fp, line, sizeof(line), internal_buffer, &internal_buffer_size, &internal_pos)) {
        if (sscanf(line, "MemTotal: %u kB", &total_memory) == 1) {
            break;
        }
    }

    file_close_handle(fp);

    // Convert memory from kB to MB
    info->memory = total_memory / 1024;
}

RamChannelType ram_channel_info() {
    FILE* fp;
    char buffer[128];
    int32 ram_module_count = 0;
    int32 dual_channel_capable = 0;

    fp = popen("dmidecode -t memory | grep 'Channel'", "r");
    if (fp == NULL) {
        return RAM_CHANNEL_TYPE_FAILED;
    }

    while (fgets(buffer, sizeof(buffer), fp) != NULL) {
        if (str_contains(buffer, "ChannelA") || str_contains(buffer, "ChannelB")) {
            ++ram_module_count;
            dual_channel_capable = 1;
        } else if (str_contains(buffer, "Channel")) {
            ++ram_module_count;
        }
    }
    pclose(fp);

    if (ram_module_count == 1) {
        return RAM_CHANNEL_TYPE_SINGLE_CHANNEL;
    } else if (ram_module_count == 2 && dual_channel_capable) {
        return RAM_CHANNEL_TYPE_DUAL_CHANNEL;
    } else if (ram_module_count == 2 && !dual_channel_capable) {
        return RAM_CHANNEL_TYPE_CAN_UPGRADE;
    } else {
        return RAM_CHANNEL_TYPE_FAILED;
    }
}

int32 gpu_info_get(GpuInfo* const info, int32 limit = 3) {
    #if __ANDROID__
        // No pci bus, the gpu name is only available through the gpu api (renderer)
        PSEUDO_USE(info);
        PSEUDO_USE(limit);

        return 0;
    #endif

    FILE* fp = popen("lspci | grep VGA", "r");
    if (fp == NULL) {
        return 0;
    }

    int32 count = 0;
    char line[256];

    while (fgets(line, sizeof(line), fp)) {
        if (count >= limit) break;

        // Assuming that the first part of the line contains the name of the GPU
        char* gpu_key;
        char* gpu_name = strtok(line, ":", &gpu_key);
        if (gpu_name) {
            sprintf_fast(info[count].name, sizeof(info[count].name), "%s", gpu_name);
        }

        // @todo this is Wrong
        info[count].vram = 2048;

        ++count;
    }

    pclose(fp);

    return count;
}

/**
 * Monitors of the desktop (X11: RandR, Wayland: wl_output)
 *
 * @param DisplayInfo*  info    Monitors (output)
 * @param int32         limit   Max. monitors
 *
 * @return int32 Number of monitors
 */
inline
int32 display_info_get(DisplayInfo* const info, int32 limit = 4) NO_EXCEPT
{
    if (!display_server_connect()) {
        return 0;
    }

    display_server_outputs_update();

    // Not all desktops define a primary monitor -> the first one
    const DisplayServerOutput* const primary = display_server_output_get(-1);

    int32 count = 0;
    const DisplayServerOutput* output;
    while (count < limit && (output = display_server_output_get(count)) != NULL) {
        display_server_name_copy(info[count].name, (int32) sizeof(info[count].name), output->name);
        info[count].width = output->width;
        info[count].height = output->height;
        info[count].hz = output->hz;
        info[count].is_primary = output == primary;
        ++count;
    }

    display_server_disconnect();

    return count;
}

static inline
void display_monitor_from_output(DisplayMonitor* const __restrict monitor, const DisplayServerOutput* const __restrict output) NO_EXCEPT
{
    display_server_name_copy(monitor->name, (int32) sizeof(monitor->name), output->name);
    monitor->x = output->x;
    monitor->y = output->y;
    monitor->width = output->width;
    monitor->height = output->height;
}

/**
 * Name + desktop rectangle of a monitor
 *
 * @param int32             index   Index of the monitor (same order as display_info_get), -1 = primary monitor
 * @param DisplayMonitor*   monitor Monitor (output)
 *
 * @return bool false if the monitor doesn't exist
 */
inline
bool display_monitor_get(int32 index, DisplayMonitor* const monitor) NO_EXCEPT
{
    if (!display_server_connect()) {
        return false;
    }

    display_server_outputs_update();

    const DisplayServerOutput* const output = display_server_output_get(index);
    if (output) {
        display_monitor_from_output(monitor, output);
    }

    display_server_disconnect();

    return output != NULL;
}

/**
 * Current desktop rectangle of a monitor by its name (e.g. after its resolution was changed)
 *
 * @param const char*       name    Monitor name (name)
 * @param DisplayMonitor*   monitor Monitor (output)
 *
 * @return bool false if the monitor doesn't exist
 */
inline
bool display_monitor_by_name(const char* const __restrict name, DisplayMonitor* const __restrict monitor) NO_EXCEPT
{
    if (!display_server_connect()) {
        return false;
    }

    display_server_outputs_update();

    const DisplayServerOutput* const output = display_server_output_by_name(name);
    if (output) {
        display_monitor_from_output(monitor, output);
    }

    display_server_disconnect();

    return output != NULL;
}

/**
 * Changes the resolution of a monitor until display_resolution_restore (fullscreen mode)
 *
 * Only X11 (RandR), Wayland doesn't allow mode changes by clients -> false (the display mode uses windowed fullscreen)
 * WARNING: On X11 the resolution survives the application (unlike windows), it is restored on disconnect
 *
 * @param const char*   name    Monitor name (name)
 * @param int32         width   Width in pixels
 * @param int32         height  Height in pixels
 *
 * @return bool false if the monitor doesn't support the resolution
 */
inline
bool display_resolution_set(const char* const name, int32 width, int32 height) NO_EXCEPT
{
    if (!display_server_connect()) {
        return false;
    }

    const bool success = _display_server->type == DISPLAY_SERVER_TYPE_X11
        && display_server_x11_resolution_set(name, width, height);

    display_server_disconnect();

    return success;
}

/**
 * Restores the desktop resolution of a monitor
 *
 * @param const char* name Monitor name (name)
 *
 * @return void
 */
inline
void display_resolution_restore(const char* const name) NO_EXCEPT
{
    if (!display_server_connect()) {
        return;
    }

    if (_display_server->type == DISPLAY_SERVER_TYPE_X11) {
        display_server_x11_resolution_restore(name);
    }

    display_server_disconnect();
}

/**
 * Checks if the primary monitor supports a higher refresh rate than the current one at the current resolution
 */
inline
bool monitor_supports_higher_hz() NO_EXCEPT
{
    if (!display_server_connect()) {
        return false;
    }

    const bool higher = display_server_has_higher_hz();

    display_server_disconnect();

    return higher;
}

static inline char hardware_id_lower(char value) NO_EXCEPT
{
    return (value >= 'A' && value <= 'Z')
        ? (char) (value + ('a' - 'A'))
        : value;
}

static inline bool hardware_id_equal_ci(const char* __restrict lhs, const char* __restrict rhs) NO_EXCEPT
{
    if (!lhs || !rhs) {
        return false;
    }

    while (*lhs && *rhs) {
        if (hardware_id_lower(*lhs) != hardware_id_lower(*rhs)) {
            return false;
        }

        ++lhs;
        ++rhs;
    }

    return *lhs == *rhs;
}

static inline bool hardware_id_contains_ci(const char* __restrict value, const char* __restrict needle) NO_EXCEPT
{
    if (!value || !needle || !*needle) {
        return false;
    }

    const size_t needle_length = str_length(needle);
    for (const char* cursor = value; *cursor; ++cursor) {
        size_t i = 0;
        while (i < needle_length && cursor[i]
            && hardware_id_lower(cursor[i]) == hardware_id_lower(needle[i])
        ) {
            ++i;
        }

        if (i == needle_length) {
            return true;
        }
    }

    return false;
}

static inline void hardware_id_trim(char* const value) NO_EXCEPT
{
    if (!value) {
        return;
    }

    char* start = value;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
        ++start;
    }

    if (start != value) {
        char* dst = value;
        while (*start) {
            *dst++ = *start++;
        }

        *dst = '\0';
    }

    size_t length = str_length(value);
    while (length && (value[length - 1] == ' ' || value[length - 1] == '\t'
        || value[length - 1] == '\r' || value[length - 1] == '\n')
    ) {
        value[--length] = '\0';
    }
}

static inline void hardware_id_upper(char* value) NO_EXCEPT
{
    if (!value) {
        return;
    }

    for (; *value; ++value) {
        if (*value >= 'a' && *value <= 'z') {
            *value = (char) (*value - ('a' - 'A'));
        }
    }
}

static inline bool hardware_id_is_ignored(const char* const value) NO_EXCEPT
{
    static const char* const ignored[] = {
        "none",
        "n/a",
        "na",
        "unknown",
        "default string",
        "to be filled by o.e.m.",
        "to be filled by oem",
        "system serial number",
        "system manufacturer",
        "system product name",
        "not specified",
        "not available",
        "0",
        "00000000",
        "ffffffff",
        "ffffffffffffffff",
        "00000000-0000-0000-0000-000000000000",
        "ffffffff-ffff-ffff-ffff-ffffffffffff",
        "03000200-0400-0500-0006-000700080009",
    };

    for (size_t i = 0; i < ARRAY_COUNT(ignored); ++i) {
        if (hardware_id_equal_ci(value, ignored[i])) {
            return true;
        }
    }

    return false;
}

static inline bool hardware_id_read_file(
    const char* const __restrict path,
    char* const __restrict out,
    size_t out_size
) NO_EXCEPT
{
    if (!path || !out || !out_size) {
        return false;
    }

    memset(out, 0, out_size);

    FileBody file = {};
    file.content = (byte *) out;
    file.size = out_size - 1;

    file_read(path, &file);
    out[out_size - 1] = '\0';
    hardware_id_trim(out);

    return out[0] != '\0';
}

static inline void hardware_id_read_dmi(
    const char* const __restrict name,
    char* const __restrict out,
    size_t out_size,
    bool uppercase
) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    sprintf_fast(path, (int32) sizeof(path), "/sys/class/dmi/id/%s", name);

    if (!hardware_id_read_file(path, out, out_size)) {
        return;
    }

    if (uppercase) {
        hardware_id_upper(out);
    }

    if (hardware_id_is_ignored(out)) {
        out[0] = '\0';
    }
}

static inline void hardware_id_hex4(char* const out, uint32 value) NO_EXCEPT
{
    static const char HEX[] = "0123456789ABCDEF";

    for (int32 i = 3; i >= 0; --i) {
        out[i] = HEX[value & 0xF];
        value >>= 4;
    }

    out[4] = '\0';
}

static inline void hardware_id_gpu_collect(HardwareId* const id) NO_EXCEPT
{
    DIR* const directory = opendir("/sys/bus/pci/devices");
    if (!directory) {
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(directory))) {
        if (entry->d_name[0] == '.') {
            continue;
        }

        char path[PATH_MAX_LENGTH];
        sprintf_fast(
            path,
            (int32) sizeof(path),
            "/sys/bus/pci/devices/%s/class",
            entry->d_name
        );

        char pci_class[32];
        if (!hardware_id_read_file(path, pci_class, sizeof(pci_class))
            // 0x03xxxx = display controller (VGA, XGA, 3D, other)
            || str_compare(pci_class, "0x03", 4) != 0
        ) {
            continue;
        }

        sprintf_fast(
            path,
            (int32) sizeof(path),
            "/sys/bus/pci/devices/%s/uevent",
            entry->d_name
        );

        char uevent[2048];
        if (!hardware_id_read_file(path, uevent, sizeof(uevent))) {
            continue;
        }

        const char* const pci_id = str_find(uevent, "PCI_ID=");
        const char* const subsystem_id = str_find(uevent, "PCI_SUBSYS_ID=");
        if (!pci_id || !subsystem_id) {
            continue;
        }

        uint32 vendor = 0;
        uint32 device = 0;
        uint32 subsystem_vendor = 0;
        uint32 subsystem_device = 0;

        if (sscanf(pci_id, "PCI_ID=%4x:%4x", &vendor, &device) != 2
            || sscanf(subsystem_id, "PCI_SUBSYS_ID=%4x:%4x", &subsystem_vendor, &subsystem_device) != 2
        ) {
            continue;
        }

        char vendor_hex[5];
        char device_hex[5];
        char subsystem_vendor_hex[5];
        char subsystem_device_hex[5];

        hardware_id_hex4(vendor_hex, vendor);
        hardware_id_hex4(device_hex, device);
        hardware_id_hex4(subsystem_vendor_hex, subsystem_vendor);
        hardware_id_hex4(subsystem_device_hex, subsystem_device);

        char gpu_id[128];
        sprintf_fast(
            gpu_id,
            (int32) sizeof(gpu_id),
            "VEN_%s&DEV_%s&SUBSYS_%s%s",
            vendor_hex,
            device_hex,
            subsystem_device_hex,
            subsystem_vendor_hex
        );

        hardware_id_gpu_add(id, gpu_id);
    }

    closedir(directory);

    hardware_id_gpu_sort(id);
}

void hardware_id_get(HardwareId* const __restrict id, const SystemInfo* const __restrict info) NO_EXCEPT
{
    (void) info;

    if (!id) {
        return;
    }

    ZERO_PTR(id);

    hardware_id_read_dmi("product_uuid", id->system_uuid, sizeof(id->system_uuid), true);
    hardware_id_read_dmi("product_serial", id->system_serial, sizeof(id->system_serial), true);
    hardware_id_read_dmi("sys_vendor", id->system_vendor, sizeof(id->system_vendor), false);
    hardware_id_read_dmi("product_name", id->system_product, sizeof(id->system_product), false);
    hardware_id_read_dmi("board_serial", id->board_serial, sizeof(id->board_serial), true);

    hardware_id_cpu_fill(id);
    hardware_id_gpu_collect(id);
}

static inline bool hardware_id_is_known_vm_string(const char* const value) NO_EXCEPT
{
    static const char* const markers[] = {
        "vmware",
        "virtualbox",
        "vbox",
        "qemu",
        "xen",
        "parallels",
        "bhyve",
        "bochs",
        "innotek",
        "microsoft hv",
        "hyper-v",
        "virtual machine",
        "kvm",
        "openstack",
        "amazon ec2",
        "google compute",
        "digitalocean",
        "alibaba",
    };

    for (size_t i = 0; i < ARRAY_COUNT(markers); ++i) {
        if (hardware_id_contains_ci(value, markers[i])) {
            return true;
        }
    }

    return false;
}

bool system_is_virtual_machine(const SystemInfo* const info) NO_EXCEPT
{
    // Xen, Hyper-V and some KVM setups expose the hypervisor type here
    if (file_exists("/sys/hypervisor/type")) {
        return true;
    }

    char cpuinfo[16384] = {};
    FileBody file = {};
    file.content = (byte *) cpuinfo;
    file.size = sizeof(cpuinfo) - 1;

    file_read("/proc/cpuinfo", &file);
    cpuinfo[sizeof(cpuinfo) - 1] = '\0';

    if (hardware_id_contains_ci(cpuinfo, "hypervisor")) {
        return true;
    }

    if (info) {
        if (hardware_id_is_known_vm_string(info->hardware.system_vendor)
            || hardware_id_is_known_vm_string(info->hardware.system_product)
        ) {
            return true;
        }
    }

    return false;
}

#endif