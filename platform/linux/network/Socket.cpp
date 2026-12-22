/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_NETWORK_SOCKET_C
#define COMS_PLATFORM_LINUX_NETWORK_SOCKET_C

#include "../../../stdlib/Stdlib.h"
#include "../../../log/Log.h"
#include "Socket.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/sendfile.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

// Linux doesn't need a socket library initialization
FORCE_INLINE
bool socket_init() NO_EXCEPT
{
    return true;
}

FORCE_INLINE
void socket_cleanup() NO_EXCEPT
{
}

// Closes the socket (if valid) and invalidates the handle
inline
void socket_close(socketid* const sd) NO_EXCEPT
{
    if (*sd == SOCKET_INVALID) {
        return;
    }

    shutdown(*sd, SHUT_RDWR);
    close(*sd);
    *sd = SOCKET_INVALID;
}

/**
 * Sends a datagram on a connected socket (connect() fixed the receiver)
 *
 * @param socketid    sd   Socket
 * @param const byte* data Datagram
 * @param int32       size Datagram size
 *
 * @return bool True if the datagram was handed to the network stack
 */
inline
bool socket_send(socketid sd, const byte* const data, int32 size) NO_EXCEPT
{
    return send(sd, data, (size_t) size, 0) == (ssize_t) size;
}

/**
 * Receives a datagram on a connected socket (connect() fixed the sender)
 *
 * @param socketid  sd      Socket
 * @param byte*     data    Output buffer
 * @param int32     size    Buffer size
 *
 * @return int32 Datagram size, <= 0 = nothing received (timeout, error)
 */
inline
int32 socket_receive(socketid sd, byte* const data, int32 size) NO_EXCEPT
{
    return (int32) recv(sd, data, (size_t) size, 0);
}

/**
 * Sends a datagram to an address (UDP)
 *
 * @param socketid              sd      Socket
 * @param const sockaddr_in6*   addr    Receiver
 * @param const byte*           data    Datagram
 * @param int32                 size    Datagram size
 *
 * @return bool True if the datagram was handed to the network stack
 */
inline
bool socket_send_to(socketid sd, const sockaddr_in6* const __restrict addr, const byte* const __restrict data, int32 size) NO_EXCEPT
{
    return sendto(sd, data, (size_t) size, 0, (const sockaddr *) addr, sizeof(*addr)) == (ssize_t) size;
}

/**
 * Max. time a blocking receive waits for data
 *
 * @param socketid  sd          Socket
 * @param uint32    timeout_ms  Timeout in milliseconds
 *
 * @return bool True on success
 */
inline
bool socket_receive_timeout_set(socketid sd, uint32 timeout_ms) NO_EXCEPT
{
    timeval timeout;
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;

    return setsockopt(sd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0;
}

/**
 * Puts a socket into non-blocking mode: a receive without data returns right away (instead of waiting)
 *
 * @param socketid sd Socket
 *
 * @return bool True on success
 */
inline
bool socket_nonblocking_set(socketid sd) NO_EXCEPT
{
    const int flags = fcntl(sd, F_GETFL, 0);

    return flags >= 0 && fcntl(sd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

// Only needed on Windows, empty so the callers don't need a platform check
FORCE_INLINE
void socket_udp_connreset_ignore(socketid) NO_EXCEPT
{
}

/**
 * IPv6 globally disabled by the kernel (net.ipv6.conf.all.disable_ipv6)
 * A missing/unreadable file (no IPv6 module, sandboxed /proc) counts as enabled
 *
 * @return bool True if the OS doesn't disable IPv6
 */
static inline
bool network_is_ipv6_enabled_in_os() NO_EXCEPT
{
    const int32 fd = open("/proc/sys/net/ipv6/conf/all/disable_ipv6", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return true;
    }

    char value = '0';
    const ssize_t length = read(fd, &value, 1);
    close(fd);

    return length != 1 || value != '1';
}

/**
 * At least one IPv6 address that can reach other hosts (no loopback, no link local fe80::/10)
 *
 * @return bool True if an interface has such an address
 */
static inline
bool network_has_ipv6_address() NO_EXCEPT
{
    ifaddrs* interfaces = NULL;
    if (getifaddrs(&interfaces) != 0) {
        return false;
    }

    bool found = false;
    for (const ifaddrs* it = interfaces; it && !found; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET6 || (it->ifa_flags & IFF_LOOPBACK)) {
            continue;
        }

        const in6_addr* const addr = &((const sockaddr_in6 *) it->ifa_addr)->sin6_addr;
        found = !IN6_IS_ADDR_LINKLOCAL(addr) && !IN6_IS_ADDR_LOOPBACK(addr);
    }

    freeifaddrs(interfaces);

    return found;
}

/**
 * IPv6 default route (::/0) in the routing table
 * Android/sandboxes may hide /proc/net/ipv6_route -> a usable IPv6 address is the best guess
 *
 * @return bool True if a default route exists
 */
static inline
bool network_has_ipv6_default_route() NO_EXCEPT
{
    const int32 fd = open("/proc/net/ipv6_route", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return network_has_ipv6_address();
    }

    // Line: <destination 32 hex> <prefix length 2 hex> ...
    // The default route has the destination :: with the prefix length 0
    char buffer[4096];
    char line[64];
    int32 line_length = 0;
    bool found = false;

    ssize_t length;
    while (!found && (length = read(fd, buffer, sizeof(buffer))) > 0) {
        for (ssize_t i = 0; i < length && !found; ++i) {
            if (buffer[i] != '\n') {
                if (line_length < (int32) sizeof(line)) {
                    line[line_length++] = buffer[i];
                }

                continue;
            }

            if (line_length >= 35) {
                found = true;
                for (int32 j = 0; j < 32 && found; ++j) {
                    found = line[j] == '0';
                }

                found = found && line[33] == '0' && line[34] == '0';
            }

            line_length = 0;
        }
    }

    close(fd);

    return found;
}

#define SOCKET_FILE_CHUNK_SIZE 4096

// @todo implement a version that supports compression (gz)
int32 socket_http_file_send(int32 client_sock, const char* __restrict file_path, const char* __restrict content_type = NULL) {
    int32 file_fd;
    struct stat file_stat;
    int32 rc;
    char header[SOCKET_FILE_CHUNK_SIZE];
    int32 header_len;

    file_fd = open(file_path, O_RDONLY);
    if (file_fd == -1) {
        LOG_1("[ERROR] Opening file");

        return -1;
    }

    if (fstat(file_fd, &file_stat) < 0) {
        LOG_1("[ERROR] Getting file stats");
        close(file_fd);

        return -1;
    }

    // Prepare HTTP headers
    if (content_type == NULL) {
        content_type = "application/octet-stream";
    }

    header_len = sprintf_fast(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %l\r\n"
        "Connection: close\r\n" // @todo recosnider better handling
        "\r\n",
        content_type, (int64) file_stat.st_size);

    // Send HTTP headers
    rc = send(client_sock, header, header_len, 0);
    if (rc != header_len) {
        LOG_1("[ERROR] Sending HTTP headers");
        close(file_fd);

        return -1;
    }

    off_t offset = 0;
    ssize_t sent_bytes = sendfile(client_sock, file_fd, &offset, file_stat.st_size);
    if (sent_bytes != file_stat.st_size) {
        LOG_1("[ERROR] Sending file content");
        close(file_fd);

        return -1;
    }

    close(file_fd);

    LOG_4("[INFO] sending file");

    return 0;
}

#endif
