/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_NETWORK_CLIENT_H
#define COMS_PLATFORM_LINUX_NETWORK_CLIENT_H

#include <fcntl.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../network/SocketConnection.h"

// Same api as platform/win32/network/Client.h
// Non-blocking UDP socket (IPv6, dual stack), port 0 = the OS decides the port
void socket_client_udp_create(SocketConnection* con, uint16 port = 0) {
    con->sd = socket(AF_INET6, SOCK_DGRAM | SOCK_CLOEXEC, IPPROTO_UDP);
    if (con->sd < 0) {
        con->sd = SOCKET_INVALID;

        return;
    }

    const int32 flags = fcntl(con->sd, F_GETFL, 0);
    if (flags < 0 || fcntl(con->sd, F_SETFL, flags | O_NONBLOCK) < 0) {
        close(con->sd);
        con->sd = SOCKET_INVALID;

        return;
    }

    con->addr.sin6_family = AF_INET6;
    con->addr.sin6_addr = in6addr_any;
    con->addr.sin6_port = SWAP_ENDIAN_BIG(port);

    if (bind(con->sd, (struct sockaddr *) &con->addr, sizeof(con->addr)) < 0) {
        close(con->sd);
        con->sd = SOCKET_INVALID;

        return;
    }
}

#endif
