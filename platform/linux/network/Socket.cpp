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

// Only needed on Windows (@see platform/win32/network/Socket.cpp)
FORCE_INLINE
void socket_udp_connreset_ignore(socketid) NO_EXCEPT
{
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
