/**
 * Server side connection table of the network envelope
 *
 * Thread safe: all functions lock the shard of the connection for the duration of one packet
 * (lookup + crypto + bookkeeping). The application logic runs outside of the lock
 * and addresses connections by their id, a connection that was closed in the
 * meantime is simply not found anymore.
 *
 * Connection id = generation (bits above the slot, never 0) | slot (low NET_SERVER_SLOT_BITS bits)
 * -> O(1) lookup without a hash map, a stale id of a reused slot doesn't match.
 *
 * Shards (one per network worker):
 *      The table is split into shard_count shards. A shard owns the slots [index * shard_capacity, +shard_capacity)
 *      and has its own lock, free list, list of used slots, pending handshakes, resend buffers and statistics.
 *      The shard of a connection follows from its slot (net_server_shard_index()), the slot stays globally unique
 *      (< capacity) -> applications can keep using it as index of their per connection data.
 *
 *      - A worker that only handles the connections of its own shard never waits for another worker. On Linux the
 *        kernel delivers the datagrams of a connection to the socket of its shard (SO_REUSEPORT +
 *        net_server_steering_program()), on other platforms the workers share one socket and a packet locks the
 *        shard of its connection (n locks instead of one).
 *      - Every function works with every connection id, independent of the calling thread (e.g. a chat broadcast to
 *        the connections of other shards or a job thread that answers a request): it locks the other shard.
 *      - A HELLO has no connection id yet: the shard is picked from the hash of the client key, so a repeated HELLO
 *        finds its pending connection independent of the worker that receives it. A full shard passes the new
 *        connection to the next shard with a free slot.
 *      - net_server_update_shard() checks one shard (every worker its own one), net_server_update() all of them.
 *
 *      The caller always provides the shards (NetServerMemory::shards/shard_count), also a table with a single worker
 *      has its one shard in the memory of the caller.
 *
 * Usage (per received datagram):
 *
 *      NetReceiveInfo info;
 *      const NetReceiveStatus status = net_server_receive(server, data, length, &from, now_us, payload, &info);
 *      if (status == NET_RECEIVE_HANDSHAKE) {
 *          net_server_send_handshake(server, data, length, &from, now_us, sd);    // COOKIE / WELCOME
 *      } else if (status == NET_RECEIVE_DUPLICATE) {
 *          net_server_send_duplicate_ack(server, info.connection_id, now_us, sd); // our ack got lost
 *      } else if (status == NET_RECEIVE_MESSAGE) {
 *          ... handle payload (info.payload_size), respond with net_server_send(server, info.connection_id, ...)
 *          net_server_flush_ack(server, info.connection_id, now_us, sd);
 *      }
 *
 * net_server_receive() never sends anything itself.
 *
 * Periodically: net_server_update_shard()/net_server_update() re-send reliable packets and close timed out
 * connections.
 *
 * Nothing walks the whole table: the update only visits the used slots (active_slots) and a repeated HELLO
 * is found through a hash index of the pending handshakes (pending_buckets). The cost of a table with a million
 * slots is its memory, not its size.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_NET_SERVER_H
#define COMS_NETWORK_NET_SERVER_H

#include "../stdlib/Stdlib.h"
// Before anything that includes windows.h (winsock2.h must come first)
#include "Socket.h"
#include "../thread/Spinlock.h"
#include "NetConnection.h"

#define NET_SERVER_SLOT_BITS 20
#define NET_SERVER_MAX_CONNECTIONS (1 << NET_SERVER_SLOT_BITS)

// Max. shards of a table (the shard index of the kernel steering is a socket index of a SO_REUSEPORT group)
#define NET_SERVER_MAX_SHARDS 64

// A cookie is valid for the current and the previous slot
#define NET_COOKIE_SLOT_SECONDS 10

#define NET_PENDING_TIMEOUT_US (5 * SEC_MICRO)
#define NET_IDLE_TIMEOUT_US (60 * SEC_MICRO)

// Max. entries of a pending bucket that are compared for a repeated HELLO (bounds the work of a HELLO)
#define NET_SERVER_PENDING_PROBES 8

static_assert(sizeof(sockaddr_in6) == 28, "NetConnection.addr expects a 28 byte sockaddr_in6");

/**
 * Part of the connection table that is owned by one worker
 *
 * Own cache lines: the workers lock and change their shards in parallel.
 */
struct alignas(ASSUMED_CACHE_LINE_SIZE) NetServerShard {
    spinlock32 lock;

    // Slots [first_slot, first_slot + capacity) of NetServer::connections
    uint32 first_slot;
    uint32 capacity;
    uint32 count;

    int32 free_head;

    // Global slots of the used connections (count entries)
    uint32* active_slots;

    // Hash index of the pending handshakes (global slot of the first entry of a bucket, -1 = empty)
    int32* pending_buckets;
    uint32 pending_mask;

    NetResendPool pool;

    // Statistics
    uint32 handshakes;
    uint32 cookies_sent;
    uint32 invalid_packets;
};

struct NetServer {
    // All shards: shard i owns [i * shard_capacity, (i + 1) * shard_capacity)
    NetConnection* connections;
    uint32 capacity;

    NetServerShard* shards;
    uint32 shard_count;
    uint32 shard_capacity;

    // Seed of the pending hash and of the shard of a HELLO
    uint64 pending_seed;

    NetSecurity security;
    byte static_public[X25519_KEY_SIZE];

    // Shared by all shards: the HELLO with the cookie may be received by another worker than the first HELLO
    byte cookie_secret[32];

    // Single aligned 32 bit values, net_server_timeouts_set() changes them while the workers run
    uint32 pending_timeout_us;
    uint32 idle_timeout_us;
};

/**
 * Result of net_server_receive()
 *
 * A status, never a size: the size of a message is NetReceiveInfo::payload_size.
 */
enum NetReceiveStatus : uint8 {
    // New message in the payload buffer (NetReceiveInfo::payload_size bytes, can be 0)
    NET_RECEIVE_MESSAGE,

    // Nothing to do (ack, unreliable repetition, replay with a spoofed sender, packet outside of the replay window)
    NET_RECEIVE_NONE,

    // Not authentic/invalid, the datagram is ignored
    NET_RECEIVE_INVALID,

    // The connection was closed by the other side (NetReceiveInfo::connection_id, already removed)
    NET_RECEIVE_DISCONNECT,

    // Handshake packet (HELLO), answer it with net_server_send_handshake()
    NET_RECEIVE_HANDSHAKE,

    // Repeated reliable packet (the sender missed our ack), answer it with net_server_send_duplicate_ack()
    NET_RECEIVE_DUPLICATE,
};

struct NetReceiveInfo {
    uint32 connection_id;

    // Size of the message (NET_RECEIVE_MESSAGE, 0 otherwise)
    int32 payload_size;

    uint8 channel;

    // The connection was created by this packet (first packet after the WELCOME)
    bool connected;
};

/**
 * Sum of the shards (net_server_stats())
 */
struct NetServerStats {
    uint32 connections;
    uint32 handshakes;
    uint32 cookies_sent;
    uint32 invalid_packets;
    uint32 resend_used;
};

/**
 * Slot of a connection id (< capacity for every existing connection, e.g. as index of per connection data)
 */
FORCE_INLINE
uint32 net_server_connection_slot(uint32 connection_id) NO_EXCEPT
{
    return connection_id & (NET_SERVER_MAX_CONNECTIONS - 1);
}

/**
 * Shard of a connection id
 *
 * Slots outside of every shard (invalid ids) belong to the last shard, where the lookup fails.
 */
FORCE_INLINE
uint32 net_server_shard_index(const NetServer* const server, uint32 connection_id) NO_EXCEPT
{
    const uint32 shard = net_server_connection_slot(connection_id) / server->shard_capacity;

    return shard < server->shard_count ? shard : server->shard_count - 1;
}

/**
 * Amount of pending buckets of a table (power of two >= capacity)
 */
CONSTEXPR FORCE_INLINE
uint32 net_server_bucket_count(uint32 capacity) NO_EXCEPT
{
    uint32 count = 1;
    while (count < capacity) {
        count <<= 1;
    }

    return count;
}

/**
 * Pending buckets of one shard
 *
 * The shards split the buckets of the table (net_server_bucket_count(capacity)) -> the memory doesn't depend on the
 * amount of shards.
 */
CONSTEXPR FORCE_INLINE
uint32 net_server_shard_bucket_count(uint32 capacity, uint32 shard_count) NO_EXCEPT
{
    const uint32 buckets = net_server_bucket_count(capacity) / net_server_bucket_count(shard_count);

    return buckets ? buckets : 1;
}

/**
 * Memory of the indexes of a table (active_slots + pending_buckets) incl. alignment
 */
CONSTEXPR FORCE_INLINE
size_t net_server_index_memory_size(uint32 capacity) NO_EXCEPT
{
    return sizeof(uint32) * capacity + alignof(uint32)
        + sizeof(int32) * net_server_bucket_count(capacity) + alignof(int32);
}

/**
 * Memory of the shards of a table incl. alignment (every table has at least one shard)
 */
CONSTEXPR FORCE_INLINE
size_t net_server_shard_memory_size(uint32 shard_count) NO_EXCEPT
{
    return sizeof(NetServerShard) * shard_count + alignof(NetServerShard);
}

/**
 * Memory of the connection table
 */
struct NetServerMemory {
    NetConnection* connections;
    uint32 capacity;

    // capacity entries
    uint32* active_slots;

    // net_server_bucket_count(capacity) entries
    int32* pending_buckets;

    // Split between the shards
    NetResendBuffer* resend_buffers;
    int32* resend_next;
    uint32 resend_count;

    // shard_count entries (net_server_shard_memory_size()), min. 1 (e.g. one per worker of the socket)
    NetServerShard* shards;
    uint32 shard_count;
};

/**
 * Berkeley Packet Filter (BPF) instruction
 *
 * The steering program is created platform independent so it can be tested
 * everywhere, Linux attaches it to the SO_REUSEPORT group of the worker sockets.
 */
struct NetBpfInstruction {
    // Instruction class
    uint16 code;

    // Instructions to skip if the condition is true (jt of struct sock_filter)
    uint8 jump_if_true;

    // Instructions to skip if the condition is false (jf of struct sock_filter)
    uint8 jump_if_false;

    // Constant of the instruction, depends on code (k of struct sock_filter)
    uint32 value;
};

// Max. instructions of net_server_steering_program()
#define NET_STEERING_PROGRAM_LENGTH 16

#endif
