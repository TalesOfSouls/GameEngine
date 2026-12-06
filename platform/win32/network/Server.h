/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_NETWORK_SERVER_H
#define COMS_PLATFORM_WIN32_NETWORK_SERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include "../../../network/SocketConnection.h"

#pragma comment(lib, "Ws2_32.lib")

void socket_non_blocking(SocketConnection* con)
{
    u_long mode = 1;
    if (ioctlsocket(con->sd, FIONBIO, &mode) != NO_ERROR) {
        closesocket(con->sd);
    }
}

/**
 * Creates a blocking UDP server socket on con->port (IPv6, dual stack: IPv4 clients are accepted as mapped addresses)
 * Same api as platform/linux/network/Server.h
 *
 * @param SocketConnection* con  Connection, con->port must be set
 * @param const char*       host Bind address: NULL, "", "::" or "0.0.0.0" = all interfaces, otherwise an ipv6 or
 *                               ipv4 address (e.g. "127.0.0.1" = only local clients). No host names.
 *
 * @return bool True on success, con->sd is SOCKET_INVALID otherwise
 */
bool socket_server_udp_create(SocketConnection* con, const char* host = NULL) {
    con->sd = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (con->sd == INVALID_SOCKET) {
        LOG_1("[ERROR] Socket creation failed");

        return false;
    }

    // Windows creates IPv6 only sockets by default
    int32 v6_only = 0;
    setsockopt(con->sd, IPPROTO_IPV6, IPV6_V6ONLY, (const char *) &v6_only, sizeof(v6_only));

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (host && host[0] && inet_pton(AF_INET6, host, &con->addr.sin6_addr) != 1) {
        in_addr ipv4;
        if (inet_pton(AF_INET, host, &ipv4) != 1) {
            LOG_1("[ERROR] Invalid bind address %s", {DATA_TYPE_CHAR_STR, (void *) host});

            closesocket(con->sd);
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

    if (bind(con->sd, (struct sockaddr *) &con->addr, sizeof(con->addr)) == SOCKET_ERROR) {
        LOG_1("[ERROR] Binding failed");

        closesocket(con->sd);
        con->sd = INVALID_SOCKET;

        return false;
    }

    return true;
}

bool socket_server_websocket_create(SocketConnection* con) {
    con->sd = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
    if (con->sd == INVALID_SOCKET) {
        con->sd = 0;
        return false;
    }

    // Set non-blocking mode (Windows version)
    unsigned long mode = 1; // 1 = non-blocking, 0 = blocking
    if (ioctlsocket(con->sd, FIONBIO, &mode) != 0) {
        closesocket(con->sd);
        con->sd = 0;
        return false;
    }

    // Set SO_REUSEADDR
    int opt = 1;
    if (setsockopt(con->sd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)) == SOCKET_ERROR) {
        closesocket(con->sd);
        con->sd = 0;
        return false;
    }

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (SOCKADDR*)&con->addr, sizeof(con->addr)) == SOCKET_ERROR) {
        closesocket(con->sd);
        con->sd = 0;
        return false;
    }

    if (listen(con->sd, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(con->sd);
        con->sd = 0;
        return false;
    }

    return true;
}

bool socket_server_http_create(SocketConnection* con)
{
    con->sd = socket(AF_INET6, SOCK_STREAM, 0);
    if (con->sd == INVALID_SOCKET) {
        return false;
    }

    memset(&con->addr, 0, sizeof(con->addr));
    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = htons(con->port);

    if (bind(con->sd, (struct sockaddr *) &con->addr, sizeof(con->addr)) == SOCKET_ERROR) {
        closesocket(con->sd);
        return false;
    }

    if (listen(con->sd, 5) < 0) {
        closesocket(con->sd);
        return false;
    }

    return true;
}

#endif