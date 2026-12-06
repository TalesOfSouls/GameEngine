/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_NETWORK_SERVER_H
#define COMS_PLATFORM_LINUX_NETWORK_SERVER_H

#include <netinet/tcp.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <linux/filter.h>

// asm-generic/socket.h (Linux 4.5+), missing in old C library headers
#ifndef SO_ATTACH_REUSEPORT_CBPF
    #define SO_ATTACH_REUSEPORT_CBPF 51
#endif

#include "../../../stdlib/Stdlib.h"
#include "../../../network/SocketConnection.h"
#include "Socket.h"

inline
bool socket_non_blocking(SocketConnection* con)
{
    int32 flags = fcntl(con->sd, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }

    return fcntl(con->sd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

// WARNING: requires `sudo setcap cap_net_raw=eip /path/to/your_program`
int32 socket_server_raw_create(SocketConnection* con) {
    con->sd = socket(AF_INET6, SOCK_RAW, 255);
    if (con->sd < 0) {
        con->sd = 0;
        LOG_1("[ERROR] Socket failed");

        return -1;
    }

    int32 flags;
    if ((flags = fcntl(con->sd, F_GETFL, 0)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl F_GETFL failed");

        return -2;
    }

    if (fcntl(con->sd, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl O_NONBLOCK failed");

        return -3;
    }

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (sockaddr *) &con->addr, sizeof(con->addr)) < 0) {
        close(con->sd);
        con->sd = 0;

        if (errno == EADDRINUSE) {
            LOG_1("[ERROR] Port already in use");
            return -4;
        } else {
            LOG_1("[ERROR] Binding failed");
            return -5;
        }
    }

    return 0;
}

// WARNING: requires `sudo setcap cap_net_raw=eip /path/to/your_program`
int32 socket_server_udp_raw_create(SocketConnection* con) {
    con->sd = socket(AF_INET6, SOCK_RAW, IPPROTO_UDP);
    if (con->sd < 0) {
        con->sd = 0;
        LOG_1("[ERROR] Socket failed");

        return -1;
    }

    int32 flags;
    if ((flags = fcntl(con->sd, F_GETFL, 0)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl F_GETFL failed");

        return -2;
    }

    if (fcntl(con->sd, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl O_NONBLOCK failed");

        return -3;
    }

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (sockaddr *) &con->addr, sizeof(con->addr)) < 0) {
        close(con->sd);
        con->sd = 0;

        if (errno == EADDRINUSE) {
            LOG_1("[ERROR] Port already in use");
            return -4;
        } else {
            LOG_1("[ERROR] Binding failed");
            return -5;
        }
    }

    return 0;
}

/**
 * Creates a blocking UDP server socket on con->port (IPv6, dual stack: IPv4 clients are accepted as mapped addresses)
 * Same api as platform/win32/network/Server.h
 *
 * @param SocketConnection* con  Connection, con->port must be set
 * @param const char*       host Bind address: NULL, "", "::" or "0.0.0.0" = all interfaces, otherwise an ipv6 or
 *                               ipv4 address (e.g. "127.0.0.1" = only local clients). No host names.
 * @param bool              reuse_port SO_REUSEPORT (Linux only): several sockets of this process bind the same
 *                               port, the kernel distributes the datagrams between them (one socket per worker).
 *                               The sockets form a group in the order of their creation, see
 *                               socket_reuseport_steering_attach().
 *
 * @return bool True on success, con->sd is SOCKET_INVALID otherwise
 */
bool socket_server_udp_create(SocketConnection* con, const char* host = NULL, bool reuse_port = false) {
    con->sd = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (con->sd < 0) {
        con->sd = SOCKET_INVALID;
        LOG_1("[ERROR] Socket creation failed");

        return false;
    }

    int32 v6_only = 0;
    setsockopt(con->sd, IPPROTO_IPV6, IPV6_V6ONLY, &v6_only, sizeof(v6_only));

    if (reuse_port) {
        int32 opt = 1;
        if (setsockopt(con->sd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) < 0) {
            LOG_1("[ERROR] Setsockopt SO_REUSEPORT failed");

            close(con->sd);
            con->sd = SOCKET_INVALID;

            return false;
        }
    }

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (host && host[0] && inet_pton(AF_INET6, host, &con->addr.sin6_addr) != 1) {
        in_addr ipv4;
        if (inet_pton(AF_INET, host, &ipv4) != 1) {
            LOG_1("[ERROR] Invalid bind address %s", {DATA_TYPE_CHAR_STR, (void *) host});

            close(con->sd);
            con->sd = SOCKET_INVALID;

            return false;
        }

        // IPv4 clients of the dual stack socket arrive as mapped addresses (::ffff:a.b.c.d), 0.0.0.0 = all interfaces
        if (ipv4.s_addr != INADDR_ANY) {
            byte* const mapped = (byte *) &con->addr.sin6_addr;
            memset(mapped, 0, 10);
            mapped[10] = 0xFF;
            mapped[11] = 0xFF;
            memcpy(mapped + 12, &ipv4, sizeof(ipv4));
        }
    }

    if (bind(con->sd, (sockaddr *) &con->addr, sizeof(con->addr)) < 0) {
        LOG_1(errno == EADDRINUSE ? "[ERROR] Port already in use" : "[ERROR] Binding failed");

        close(con->sd);
        con->sd = SOCKET_INVALID;

        return false;
    }

    return true;
}

/**
 * Attaches a classic BPF program to the SO_REUSEPORT group of a socket
 *
 * The program picks the socket of a datagram: its result is the index of the socket in the group (order of the
 * bind() calls), an index >= the amount of sockets falls back to the hash of the address. Attaching to one socket
 * of the group changes the whole group. Unprivileged (no CAP_BPF needed), Linux 4.5+.
 *
 * @param socketid    sd           Any socket of the group
 * @param const void* instructions struct sock_filter[count] (e.g. NetBpfInstruction, same layout)
 * @param uint16      count        Amount of instructions
 *
 * @return bool False if the kernel rejected the program (e.g. too old kernel), the group keeps the hash distribution
 */
inline
bool socket_reuseport_steering_attach(socketid sd, const void* const instructions, uint16 count) NO_EXCEPT
{
    sock_fprog program;
    program.len = count;
    program.filter = (sock_filter *) instructions;

    if (setsockopt(sd, SOL_SOCKET, SO_ATTACH_REUSEPORT_CBPF, &program, sizeof(program)) < 0) {
        MAYBE_UNUSED int32 error = errno;
        LOG_1("[WARNING] SO_ATTACH_REUSEPORT_CBPF failed (%d), the kernel distributes by address", {DATA_TYPE_INT32, &error});

        return false;
    }

    return true;
}

/**
 * Set the receive timeout of a socket
 *
 * A blocking recvfrom() returns after the timeout with EAGAIN/EWOULDBLOCK.
 * This allows worker threads to check their state without an epoll loop.
 *
 * @param SocketConnection* con        Connection
 * @param uint32            timeout_ms Timeout in milliseconds
 *
 * @return bool True on success
 */
inline
bool socket_receive_timeout(SocketConnection* con, uint32 timeout_ms)
{
    timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    return setsockopt(con->sd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == 0;
}

/**
 * Switch a non blocking socket back to blocking mode
 *
 * @param SocketConnection* con Connection
 *
 * @return bool True on success
 */
inline
bool socket_set_blocking(SocketConnection* con)
{
    const int32 flags = fcntl(con->sd, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }

    return fcntl(con->sd, F_SETFL, flags & ~O_NONBLOCK) >= 0;
}

/**
 * Amount of bytes that are waiting in the socket receive buffer
 *
 * @param SocketConnection* con Connection
 *
 * @return int32 Available bytes or -1 on error
 */
inline
int32 socket_bytes_available(SocketConnection* con)
{
    int32 available = 0;

    if (ioctl(con->sd, FIONREAD, &available) < 0) {
        return -1;
    }

    return available;
}

int32 socket_server_http_create(SocketConnection* con, int32 max_connections = 5)
{
    con->sd = socket(AF_INET6, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (con->sd < 0) {
        con->sd = 0;
        LOG_1("[ERROR] Socket failed");

        return -1;
    }

    int32 opt = 1;
    if (setsockopt(con->sd, SOL_SOCKET, SO_REUSEADDR, (const char*) &opt, sizeof(opt)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Setsockopt SO_REUSEADDR failed");

        return -2;
    }

    // For multi-process servers
    opt = 1;
    if (setsockopt(con->sd, SOL_SOCKET, SO_REUSEPORT, (const char*) &opt, sizeof(opt)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Setsockopt SO_REUSEPORT failed");

        return -1;
    }

    opt = 1;
    if (setsockopt(con->sd, SOL_SOCKET, SO_KEEPALIVE, (const char*) &opt, sizeof(opt)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Setsockopt SO_KEEPALIVE failed");

        return -1;
    }

    opt = 1;
    if (setsockopt(con->sd, IPPROTO_TCP, TCP_NODELAY, (const char*) &opt, sizeof(opt)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Setsockopt TCP_NODELAY failed");

        return -1;
    }

    /*
    // Configure IPv6 to also accept IPv4 connections
    opt = 0;
    setsockopt(con->sd, IPPROTO_IPV6, IPV6_V6ONLY, (const char*) &opt, sizeof(opt));
    */

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (struct sockaddr *) &con->addr, sizeof(con->addr)) < 0) {
        close(con->sd);
        con->sd = 0;

        if (errno == EADDRINUSE) {
            LOG_1("[ERROR] Port already in use");
            return -3;
        } else {
            LOG_1("[ERROR] Binding failed");
            return -4;
        }
    }

    if (listen(con->sd, max_connections) < 0) {
        close(con->sd);
        con->sd = 0;

        LOG_1("[ERROR] Listen failed");

        return -5;
    }

    con->fd = epoll_create1(0);
    if (con->fd < 0) {
        close(con->sd);
        LOG_1("[ERROR] Epoll failed");

        return -6;
    }

    return 0;
}

int32 socket_server_websocket_create(SocketConnection* con) {
    con->sd = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
    if (con->sd < 0) {
        con->sd = 0;
        LOG_1("[ERROR] Socket failed");

        return -1;
    }

    int32 flags;
    if ((flags = fcntl(con->sd, F_GETFL, 0)) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl F_GETFL failed");

        return -2;
    }

    if (fcntl(con->sd, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(con->sd);
        con->sd = 0;
        LOG_1("[ERROR] Fcntl O_NONBLOCK failed");

        return -3;
    }

    int opt = 1;
    setsockopt(con->sd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (sockaddr*)&con->addr, sizeof(con->addr)) < 0) {
        close(con->sd);
        con->sd = 0;

        if (errno == EADDRINUSE) {
            LOG_1("[ERROR] Port already in use");
            return -4;
        } else {
            LOG_1("[ERROR] Binding failed");
            return -5;
        }
    }

    if (listen(con->sd, SOMAXCONN) < 0) {
        close(con->sd);
        con->sd = 0;

        LOG_1("[ERROR] Listen failed");
    }

    return true;
}

void socket_connection_close(SocketConnection* con) {
    socket_close(&con->sd);

    if (con->fd) {
        socket_close(&con->fd);
    }
}

#endif