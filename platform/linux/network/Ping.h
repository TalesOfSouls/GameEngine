/**
 * ICMP echo (ping) without root rights
 *
 * Uses unprivileged ICMP datagram sockets (SOCK_DGRAM + IPPROTO_ICMP/IPPROTO_ICMPV6), the kernel fills in
 * the identifier + checksum. Linux allows them for the groups of net.ipv4.ping_group_range, Android allows
 * them for apps. If the socket can't be created the ping fails with -1 (same as a missing icmp api on windows).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_NETWORK_PING_H
#define COMS_PLATFORM_LINUX_NETWORK_PING_H

#include "../../../stdlib/Stdlib.h"
#include "../../../utils/TimeUtils.h"

#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <poll.h>
#include <unistd.h>

// Echo request/reply header (identical for ICMP + ICMPv6, only the types differ)
struct PingIcmpHeader {
    uint8 type;
    uint8 code;
    uint16 checksum;
    uint16 id;
    uint16 sequence;
};

#define PING_ICMP_ECHO_REQUEST 8
#define PING_ICMP_ECHO_REPLY 0
#define PING_ICMPV6_ECHO_REQUEST 128
#define PING_ICMPV6_ECHO_REPLY 129

/**
 * Calculates the memory required for a ping (IPv4 and IPv6)
 *
 * The request and the reply use the same memory.
 *
 * @param int32 payload_size Echo payload size in bytes
 *
 * @return uint32 Size in bytes
 */
static CONSTEXPR inline
uint32 ping_memory_size(int32 payload_size) NO_EXCEPT
{
    return (uint32) (sizeof(PingIcmpHeader) + payload_size);
}

/**
 * Sends one ICMP/ICMPv6 echo request and waits for the reply
 *
 * @param const sockaddr*   address         Destination address
 * @param socklen_t         address_length  Size of the address
 * @param int32             payload_size    Echo payload size in bytes
 * @param byte*             memory          At least ping_memory_size(payload_size) bytes, 8 byte aligned
 * @param int32             timeout         Timeout in milliseconds
 *
 * @return int32 -1 on error, 0 on timeout, round trip time in ms on success
 */
static inline
int32 ping_address(const sockaddr* const address, socklen_t address_length, int32 payload_size, byte* const memory, int32 timeout) NO_EXCEPT
{
    const bool ipv6 = address->sa_family == AF_INET6;
    const int32 sd = socket(address->sa_family, SOCK_DGRAM | SOCK_CLOEXEC, ipv6 ? IPPROTO_ICMPV6 : IPPROTO_ICMP);
    if (sd < 0) {
        return -1;
    }

    PingIcmpHeader* const header = (PingIcmpHeader *) memory;
    header->type = ipv6 ? PING_ICMPV6_ECHO_REQUEST : PING_ICMP_ECHO_REQUEST;
    header->code = 0;
    header->checksum = 0;
    header->id = 0;
    header->sequence = SWAP_ENDIAN_BIG((uint16) 1);
    memset(memory + sizeof(PingIcmpHeader), 'A', (size_t) payload_size);

    const uint64 start = time_mu();
    const ssize_t packet_size = (ssize_t) ping_memory_size(payload_size);
    if (sendto(sd, memory, (size_t) packet_size, 0, address, address_length) != packet_size) {
        close(sd);

        return -1;
    }

    int32 result = 0;
    int32 remaining = timeout;
    while (remaining > 0) {
        pollfd pfd = { sd, POLLIN, 0 };
        if (poll(&pfd, 1, remaining) <= 0) {
            break;
        }

        const ssize_t received = recv(sd, memory, (size_t) packet_size, 0);
        const int32 elapsed = (int32) ((time_mu() - start) / 1000);

        if (received >= (ssize_t) sizeof(PingIcmpHeader)
            && header->type == (ipv6 ? PING_ICMPV6_ECHO_REPLY : PING_ICMP_ECHO_REPLY)
        ) {
            // A loopback reply can really take 0 ms but we use 0 for timeouts, so report at least 1
            result = oms_max(elapsed, 1);
            break;
        }

        remaining = timeout - elapsed;
    }

    close(sd);

    return result;
}

/**
 * Pings a hostname, IPv4 address or IPv6 address
 *
 * IPv4 is tried first to avoid waiting for an IPv6 timeout on dual-stack hosts with no working IPv6.
 *
 * @param const char*   host            Hostname or IP address
 * @param int32         payload_size    Echo payload size in bytes
 * @param byte*         memory          At least ping_memory_size(payload_size) bytes, 8 byte aligned
 * @param int32         timeout         Timeout in milliseconds
 *
 * @return int32 -1 on error, 0 on timeout, round trip time in ms on success
 */
static inline
int32 ping_host(const char* const host, int32 payload_size, byte* const memory, int32 timeout = 2000) NO_EXCEPT
{
    if (!host || !*host || !memory || payload_size <= 0 || payload_size > 65500) {
        return -1;
    }

    addrinfo hints = {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;

    addrinfo* addresses = NULL;
    if (getaddrinfo(host, NULL, &hints, &addresses) != 0) {
        return -1;
    }

    int32 result = -1;

    for (int32 pass = 0; pass < 2; ++pass) {
        const int32 family = pass == 0 ? AF_INET : AF_INET6;

        for (const addrinfo* address = addresses; address; address = address->ai_next) {
            if (address->ai_family != family || !address->ai_addr) {
                continue;
            }

            result = ping_address(address->ai_addr, address->ai_addrlen, payload_size, memory, timeout);
            if (result > 0) {
                freeaddrinfo(addresses);

                return result;
            }
        }
    }

    freeaddrinfo(addresses);

    return result;
}

#endif
