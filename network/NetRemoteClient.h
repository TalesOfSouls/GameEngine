/**
 * Address information of a client that sent a message to a server
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_NET_REMOTE_CLIENT_H
#define COMS_NETWORK_NET_REMOTE_CLIENT_H

#include "../stdlib/Stdlib.h"
#include "Socket.h"
#include "../hash/GeneralHash.h"

// Longest printable IPv6 address (IPv4 mapped) incl. the null terminator
#define NET_IP_TEXT_LENGTH 46

struct NetRemoteClient {
    // Envelope connection of the request
    uint32 connection_id;

    // Hash of the ip address, used as rate limit key
    uint64 ip_hash;

    byte ip[16];

    // Printable ip, used for logs
    char ip_text[NET_IP_TEXT_LENGTH];

    uint16 port;
};

/**
 * Client information of a socket address, the caller sets the connection id
 *
 * @param NetRemoteClient*    client  Output: client
 * @param const sockaddr_in6* address Socket address
 *
 * @return void
 */
inline
void net_remote_client_from_address(
    NetRemoteClient* const __restrict client,
    const sockaddr_in6* const __restrict address
) NO_EXCEPT
{
    ZERO_PTR(client);

    memcpy(client->ip, &address->sin6_addr, sizeof(client->ip));
    client->port = ntohs(address->sin6_port);

    inet_ntop(AF_INET6, (void *) &address->sin6_addr, client->ip_text, sizeof(client->ip_text));

    uint64 high;
    uint64 low;

    memcpy(&high, client->ip, sizeof(high));
    memcpy(&low, client->ip + sizeof(high), sizeof(low));

    client->ip_hash = hash_downscale_64(high ^ low) ^ hash_djb2(client->ip_text);
}

#endif
