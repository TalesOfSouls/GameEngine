/**
 * Windows part of the server side of the network envelope (the public sockets of the shard workers)
 *
 * Included at the end of network/NetServer.cpp. Windows has no kernel steering of a socket group like the
 * SO_REUSEPORT group on Linux -> all shard workers share one socket.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_NETWORK_NET_SERVER_C
#define COMS_PLATFORM_WIN32_NETWORK_NET_SERVER_C

#include "../../../stdlib/Stdlib.h"
#include "../../../network/NetServer.cpp"
#include "Server.h"

/**
 * Creates the public socket of a shard worker, call it in shard order (0 .. shard_count - 1)
 *
 * Windows: shard 0 creates the socket, all other shards share it (recvfrom/sendto are thread safe), a packet locks
 * the shard of its connection.
 * Same api as platform/linux/network/NetServer.cpp
 *
 * @param const NetServer*        server Connection table
 * @param SocketConnection*       con    Socket of the shard, con->port must be set
 * @param const SocketConnection* first  Socket of shard 0 (already created for shard > 0)
 * @param uint32                  shard  Shard index
 *
 * @return bool True on success, con->sd is SOCKET_INVALID otherwise
 */
inline
bool net_server_shard_socket_create(
    MAYBE_UNUSED const NetServer* const server,
    SocketConnection* const con,
    const SocketConnection* const first,
    uint32 shard
) NO_EXCEPT
{
    ASSERT_TRUE(shard < server->shard_count);

    if (shard == 0) {
        return socket_server_udp_create(con);
    }

    *con = *first;

    return true;
}

/**
 * Closes the public socket of a shard worker (also after a failed setup, unused sockets are SOCKET_INVALID)
 *
 * The shared socket is closed exactly once (by shard 0), the other shards only forget it.
 *
 * @param SocketConnection* con   Socket of the shard
 * @param uint32            shard Shard index
 */
inline
void net_server_shard_socket_close(SocketConnection* const con, uint32 shard) NO_EXCEPT
{
    if (shard == 0) {
        socket_close(&con->sd);
    } else {
        con->sd = SOCKET_INVALID;
    }
}

#endif
