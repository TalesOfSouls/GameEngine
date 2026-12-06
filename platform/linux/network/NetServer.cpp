/**
 * Linux part of the server side of the network envelope
 * (one socket per shard worker in a SO_REUSEPORT group + the kernel steering of the group)
 *
 * Included at the end of network/NetServer.cpp, the steering program itself is platform independent
 * (net_server_steering_program()) so it can be tested everywhere.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_NETWORK_NET_SERVER_C
#define COMS_PLATFORM_LINUX_NETWORK_NET_SERVER_C

#include "../../../stdlib/Stdlib.h"
#include "../../../network/NetServer.cpp"
#include "Server.h"

static_assert(sizeof(NetBpfInstruction) == sizeof(sock_filter), "NetBpfInstruction must have the layout of struct sock_filter");

/**
 * Steers the datagrams of the SO_REUSEPORT group of sd to the sockets of the shards
 *
 * The group must contain one socket per shard, created in shard order (socket i = shard i).
 *
 * @param const NetServer* server Connection table (shard_count/shard_capacity of the program)
 * @param socketid         sd     Any socket of the group
 *
 * @return bool False if the kernel rejected the program (the group keeps the hash distribution, still correct)
 */
inline
bool net_server_steering_attach(const NetServer* const server, socketid sd) NO_EXCEPT
{
    NetBpfInstruction program[NET_STEERING_PROGRAM_LENGTH];
    const uint16 count = net_server_steering_program(server, program);

    return socket_reuseport_steering_attach(sd, program, count);
}

/**
 * Creates the public socket of a shard worker, call it in shard order (0 .. shard_count - 1)
 *
 * Linux: every shard has its own socket (SO_REUSEPORT group, created in shard order = socket i is shard i). After the
 * socket of the last shard the kernel steering is attached, it steers the datagrams of a connection to the socket of
 * its shard -> the workers don't wait for each other.
 * Same api as platform/win32/network/NetServer.cpp
 *
 * @param const NetServer*        server Connection table
 * @param SocketConnection*       con    Socket of the shard, con->port must be set
 * @param const SocketConnection* first  Socket of shard 0 (only used by platforms with a shared socket)
 * @param uint32                  shard  Shard index
 *
 * @return bool True on success, con->sd is SOCKET_INVALID otherwise
 */
inline
bool net_server_shard_socket_create(
    const NetServer* const server,
    SocketConnection* const con,
    MAYBE_UNUSED const SocketConnection* const first,
    uint32 shard
) NO_EXCEPT
{
    ASSERT_TRUE(shard < server->shard_count);

    if (!socket_server_udp_create(con, NULL, true)) {
        return false;
    }

    // Only a performance decision: without it the kernel distributes by address (still correct)
    if (shard + 1 == server->shard_count && server->shard_count > 1) {
        net_server_steering_attach(server, con->sd);
    }

    return true;
}

/**
 * Closes the public socket of a shard worker (also after a failed setup, unused sockets are SOCKET_INVALID)
 *
 * @param SocketConnection* con   Socket of the shard
 * @param uint32            shard Shard index
 */
inline
void net_server_shard_socket_close(SocketConnection* const con, MAYBE_UNUSED uint32 shard) NO_EXCEPT
{
    socket_close(&con->sd);
}

#endif
