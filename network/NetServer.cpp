/**
 * Server side of the network envelope (types: NetServer.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_NET_SERVER_C
#define COMS_NETWORK_NET_SERVER_C

#include "../stdlib/Stdlib.h"
// Before anything that includes windows.h (winsock2.h must come first)
#include "Socket.h"
#include "../thread/Spinlock.h"
#include "../hash/Hmac.h"
#include "../hash/GeneralHash.h"
#include "NetConnection.cpp"
#include "NetServer.h"
#include "Socket.cpp"
#include "../memory/BufferMemory.cpp"

/**
 * @param NetServer*            server      Server
 * @param const NetServerMemory* memory     Connection and resend buffers and the shards (owned by the caller)
 * @param const NetSecurity*    security    Own static private key and/or pre shared key
 *
 * Invalid parameters (no key material, memory that doesn't fit the shards) are programming errors -> assert
 *
 * @return bool False if no random numbers are available
 */
inline
bool net_server_init(
    NetServer* const __restrict server,
    const NetServerMemory* const __restrict memory,
    const NetSecurity* const __restrict security
) NO_EXCEPT
{
    memset(server, 0, sizeof(*server));

    const uint32 shard_count = memory->shard_count;

    ASSERT_TRUE(security
        && (security->has_static_key || security->has_psk)
        && memory->capacity && memory->capacity <= NET_SERVER_MAX_CONNECTIONS
        && memory->active_slots && memory->pending_buckets
        && memory->shards && shard_count && shard_count <= NET_SERVER_MAX_SHARDS
        && memory->capacity >= shard_count
        && memory->resend_count >= shard_count
    );

    // Runtime failure, must not be part of the assert (removed in release builds -> cookie secret + seed would stay 0)
    if (!secure_random_bytes(server->cookie_secret, sizeof(server->cookie_secret))
        || !secure_random_bytes(&server->pending_seed, sizeof(server->pending_seed))
    ) {
        return false;
    }

    server->connections = memory->connections;
    server->capacity = memory->capacity;
    server->shards = memory->shards;
    server->shard_count = shard_count;

    // The slots of capacity % shard_count at the end are never used
    server->shard_capacity = memory->capacity / shard_count;
    server->security = *security;

    if (security->has_static_key) {
        x25519_public_key(server->static_public, security->static_key);
    }

    for (uint32 i = 0; i < server->capacity; ++i) {
        NetConnection* const conn = &server->connections[i];
        memset(conn, 0, sizeof(*conn));
        conn->next_free = -1;
        conn->generation = 1;
    }

    const uint32 shard_buckets = net_server_shard_bucket_count(memory->capacity, shard_count);

    // @todo The resend buffers are split evenly: a shard with many unacknowledged responses runs out of buffers while
    //      another shard still has free ones. net_connection_write() then returns 0, net_server_send() returns false
    //      and the response is dropped without an answer (the request was already acked, so the client only notices
    //      by its request timeout). Options: let a shard borrow buffers from a shared reserve (a small global pool
    //      next to the per shard pools, locked separately), and/or answer right away with an unreliable "busy"
    //      response (needs no resend buffer, like AUTH_STATUS_SERVER_UNAVAILABLE of the full job queue) instead of
    //      dropping it.
    const uint32 shard_resend = memory->resend_count / shard_count;

    for (uint32 s = 0; s < shard_count; ++s) {
        NetServerShard* const shard = &server->shards[s];
        memset(shard, 0, sizeof(*shard));

        shard->first_slot = s * server->shard_capacity;
        shard->capacity = server->shard_capacity;

        // Free list in slot order (global slots)
        for (uint32 i = 0; i < shard->capacity; ++i) {
            server->connections[shard->first_slot + i].next_free = i + 1 < shard->capacity
                ? (int32) (shard->first_slot + i + 1)
                : -1;
        }

        shard->free_head = (int32) shard->first_slot;
        shard->active_slots = memory->active_slots + shard->first_slot;

        shard->pending_buckets = memory->pending_buckets + s * shard_buckets;
        shard->pending_mask = shard_buckets - 1;

        for (uint32 i = 0; i < shard_buckets; ++i) {
            shard->pending_buckets[i] = -1;
        }

        net_resend_pool_init(
            &shard->pool,
            memory->resend_buffers + s * shard_resend,
            memory->resend_next + s * shard_resend,
            shard_resend
        );

        spinlock_init(&shard->lock);
    }

    server->pending_timeout_us = NET_PENDING_TIMEOUT_US;
    server->idle_timeout_us = NET_IDLE_TIMEOUT_US;

    return true;
}

/**
 * Memory net_server_create() takes from its buffer (e.g. for the size of a fixed memory block)
 *
 * @param uint32 connections    Max. amount of connections
 * @param uint32 resend_buffers Amount of resend buffers
 * @param uint32 shard_count    Amount of shards
 *
 * @return size_t Size in bytes, incl. the alignment of all elements
 */
static CONSTEXPR
size_t net_server_memory_size(uint32 connections, uint32 resend_buffers, uint32 shard_count) NO_EXCEPT
{
    // Every memory_get() of net_server_create() can need the padding of a cache line
    return sizeof(NetConnection) * connections
        + net_server_index_memory_size(connections)
        + net_resend_memory_size(resend_buffers)
        + net_server_shard_memory_size(shard_count)
        + 6 * ASSUMED_CACHE_LINE_SIZE;
}

/**
 * Creates the connection table of a socket
 *
 * @param NetServer*         server         Server
 * @param BufferMemory*      memory         Memory of the table, net_server_memory_size() returns the size
 * @param uint32             connections    Max. amount of connections
 * @param uint32             resend_buffers Amount of resend buffers
 * @param uint32             shard_count    Amount of shards, one per worker of the socket
 * @param const NetSecurity* security       Own static private key and/or pre shared key
 *
 * @todo Pay per use: net_server_init() writes every slot (free list), so the whole table is resident right after the
 *      start (~343 MB for MAX_AUTH_CONNECTIONS of the AuthServer incl. the login challenges, ~500 MB for the idle
 *      server). Initialize the slots lazily instead (index of the next never used slot + free list of the released
 *      ones), then the OS only maps the pages of the slots that were used and the memory grows with the peak of the
 *      connections. Same for the login challenges and the rate limit buckets if they are written at the start.
 *      Afterwards MAX_AUTH_CONNECTIONS can be a generous upper limit, a runtime setting (e.g. max_connections <=
 *      MAX_AUTH_CONNECTIONS, a limit for new handshakes) decides how many connections are accepted.
 *
 * @return bool False if the memory is too small or no random numbers are available
 */
inline
bool net_server_create(
    NetServer* const __restrict server,
    BufferMemory* const __restrict memory,
    uint32 connections,
    uint32 resend_buffers,
    uint32 shard_count,
    const NetSecurity* const __restrict security
) NO_EXCEPT
{
    NetServerMemory table = {};
    table.capacity = connections;
    table.resend_count = resend_buffers;
    table.shard_count = shard_count;

    table.connections = (NetConnection *) memory_get(
        memory, sizeof(NetConnection) * connections, (int32) alignof(NetConnection)
    );

    table.active_slots = (uint32 *) memory_get(
        memory, sizeof(uint32) * connections, (int32) alignof(uint32)
    );

    table.pending_buckets = (int32 *) memory_get(
        memory, sizeof(int32) * net_server_bucket_count(connections), (int32) alignof(int32)
    );

    table.resend_buffers = (NetResendBuffer *) memory_get(
        memory, sizeof(NetResendBuffer) * resend_buffers, (int32) alignof(NetResendBuffer)
    );

    table.resend_next = (int32 *) memory_get(
        memory, sizeof(int32) * resend_buffers, (int32) alignof(int32)
    );

    table.shards = (NetServerShard *) memory_get(
        memory, sizeof(NetServerShard) * shard_count, (int32) alignof(NetServerShard)
    );

    if (!table.connections || !table.active_slots || !table.pending_buckets
        || !table.resend_buffers || !table.resend_next || !table.shards
    ) {
        LOG_1("[ERROR] The memory is too small for the connection table");

        return false;
    }

    // @todo Check if security is available or the following call fails
    if (!net_server_init(server, &table, security)) {
        LOG_1("[ERROR] Could not initialize the connection table");

        return false;
    }

    return true;
}

FORCE_INLINE
uint32 net_server_connection_id(uint32 slot, uint32 generation) NO_EXCEPT
{
    // The generation uses the bits of the connection id above the slot
    const uint32 generation_mask = (1U << (8 * MEMBER_SIZEOF(NetConnection, connection_id) - NET_SERVER_SLOT_BITS)) - 1;

    return ((generation & generation_mask) << NET_SERVER_SLOT_BITS) | slot;
}

/**
 * Shard of a HELLO (the ephemeral key of the client is random, the seed prevents chosen collisions)
 *
 * Uses other key bytes than net_server_pending_bucket() -> shard and bucket are independent.
 */
static inline
uint32 net_server_hello_shard(const NetServer* const server, const byte client_public[X25519_KEY_SIZE]) NO_EXCEPT
{
    uint64 key;
    memcpy(&key, client_public + sizeof(key), sizeof(key));

    return hash_downscale_64(key ^ server->pending_seed) % server->shard_count;
}

/**
 * Hash bucket of a pending handshake within its shard
 */
static inline
uint32 net_server_pending_bucket(
    const NetServer* const __restrict server,
    const NetServerShard* const __restrict shard,
    const byte client_public[X25519_KEY_SIZE]
) NO_EXCEPT
{
    uint64 key;
    memcpy(&key, client_public, sizeof(key));

    return hash_downscale_64(key ^ server->pending_seed) & shard->pending_mask;
}

static inline
void net_server_pending_insert_locked(NetServer* const server, NetServerShard* const shard, uint32 slot) NO_EXCEPT
{
    NetConnection* const conn = &server->connections[slot];
    const uint32 bucket = net_server_pending_bucket(server, shard, conn->peer_public);

    conn->pending_indexed = true;
    conn->pending_prev = -1;
    conn->pending_next = shard->pending_buckets[bucket];

    if (conn->pending_next >= 0) {
        server->connections[conn->pending_next].pending_prev = (int32) slot;
    }

    shard->pending_buckets[bucket] = (int32) slot;
}

static inline
void net_server_pending_remove_locked(NetServer* const server, NetServerShard* const shard, NetConnection* const conn) NO_EXCEPT
{
    if (!conn->pending_indexed) {
        return;
    }

    if (conn->pending_prev >= 0) {
        server->connections[conn->pending_prev].pending_next = conn->pending_next;
    } else {
        shard->pending_buckets[net_server_pending_bucket(server, shard, conn->peer_public)] = conn->pending_next;
    }

    if (conn->pending_next >= 0) {
        server->connections[conn->pending_next].pending_prev = conn->pending_prev;
    }

    conn->pending_indexed = false;
    conn->pending_prev = -1;
    conn->pending_next = -1;
}

/**
 * Finds a connection (lock of the shard must be held)
 */
static inline
NetConnection* net_server_find_locked(
    NetServer* const __restrict server,
    const NetServerShard* const __restrict shard,
    uint32 connection_id
) NO_EXCEPT
{
    const uint32 slot = net_server_connection_slot(connection_id);

    // Unsigned: a slot below first_slot wraps around
    if (slot - shard->first_slot >= shard->capacity) {
        return NULL;
    }

    NetConnection* const conn = &server->connections[slot];
    if (conn->state == NET_STATE_CLOSED || conn->connection_id != connection_id) {
        return NULL;
    }

    return conn;
}

static inline
void net_server_remove_locked(NetServer* const server, NetServerShard* const shard, NetConnection* const conn) NO_EXCEPT
{
    const uint32 slot = (uint32) (conn - server->connections);

    net_server_pending_remove_locked(server, shard, conn);

    // The last used slot takes the place in the list
    const uint32 last = shard->active_slots[shard->count - 1];
    shard->active_slots[conn->active_index] = last;
    server->connections[last].active_index = conn->active_index;

    net_connection_release(conn, &shard->pool);
    conn->connection_id = 0;

    // A new generation for the next connection in this slot (never 0 -> id never 0)
    const uint32 generation_mask = (1U << (8 * MEMBER_SIZEOF(NetConnection, connection_id) - NET_SERVER_SLOT_BITS)) - 1;
    conn->generation = (conn->generation + 1) & generation_mask;
    if (!conn->generation) {
        conn->generation = 1;
    }

    conn->next_free = shard->free_head;
    shard->free_head = (int32) slot;

    --shard->count;
}

/**
 * Cookie = HMAC(secret, address || time slot || client key)
 */
static inline
void net_server_cookie(
    const NetServer* const __restrict server,
    const sockaddr_in6* const __restrict from,
    uint32 time_slot,
    const byte client_public[X25519_KEY_SIZE],
    byte cookie[NET_COOKIE_SIZE]
) NO_EXCEPT
{
    byte slot[4];
    write_le(slot, time_slot);

    HmacSha256Context ctx;
    hmac_sha256_init(&ctx, server->cookie_secret, sizeof(server->cookie_secret));
    hmac_sha256_update(&ctx, &from->sin6_addr, sizeof(from->sin6_addr));
    hmac_sha256_update(&ctx, &from->sin6_port, sizeof(from->sin6_port));
    hmac_sha256_update(&ctx, slot, sizeof(slot));
    hmac_sha256_update(&ctx, client_public, X25519_KEY_SIZE);

    byte digest[HMAC_SHA256_DIGEST_SIZE];
    hmac_sha256_final(&ctx, digest);

    memcpy(cookie, digest, NET_COOKIE_SIZE);
    ct_memzero(digest, sizeof(digest));
}

/**
 * Handles a HELLO
 *
 * @return int32 Size of the reply (COOKIE or WELCOME), 0 = no reply
 */
static inline
int32 net_server_handle_hello(
    NetServer* const __restrict server,
    const byte* const __restrict in,
    const NetHeader* const __restrict header,
    const sockaddr_in6* const __restrict from,
    uint64 now_us,
    byte reply[NET_MAX_PACKET_SIZE]
) NO_EXCEPT
{
    if (header->payload_size != NET_HELLO_PAYLOAD_SIZE
        || (header->flags & NET_FLAG_ENCRYPTED)
        || header->connection_id != 0
    ) {
        return 0;
    }

    const byte* const client_public = in + NET_HEADER_SIZE;
    const byte* const cookie = client_public + X25519_KEY_SIZE;

    const uint32 hello_shard = net_server_hello_shard(server, client_public);

    const uint32 time_slot = (uint32) (now_us / SEC_MICRO / NET_COOKIE_SLOT_SECONDS);

    byte expected[NET_COOKIE_SIZE];
    net_server_cookie(server, from, time_slot, client_public, expected);

    bool valid = ct_memcmp(expected, cookie, NET_COOKIE_SIZE);
    if (!valid && time_slot) {
        net_server_cookie(server, from, time_slot - 1, client_public, expected);
        valid = ct_memcmp(expected, cookie, NET_COOKIE_SIZE);
    }

    if (!valid) {
        // Stateless: just tell the client the cookie for its address
        net_server_cookie(server, from, time_slot, client_public, expected);

        {
            NetServerShard* const shard = &server->shards[hello_shard];
            SpinlockGuard guard(&shard->lock);
            ++shard->cookies_sent;
        }

        return net_handshake_write_plain(reply, NET_HANDSHAKE_COOKIE, 0, expected, NET_COOKIE_SIZE);
    }

    // A repeated HELLO (the WELCOME got lost) gets the same WELCOME again
    {
        NetServerShard* const shard = &server->shards[hello_shard];
        SpinlockGuard guard(&shard->lock);

        int32 slot = shard->pending_buckets[net_server_pending_bucket(server, shard, client_public)];
        for (int32 probe = 0; slot >= 0 && probe < NET_SERVER_PENDING_PROBES; ++probe) {
            const NetConnection* const conn = &server->connections[slot];
            if (memcmp(conn->peer_public, client_public, sizeof(conn->peer_public)) == 0) {
                return net_handshake_write_welcome(reply, conn->connection_id, conn->handshake_public, conn->tx_key);
            }

            slot = conn->pending_next;
        }
    }

    // The expensive part runs outside of the lock
    byte server_private[X25519_KEY_SIZE];
    byte server_public[X25519_KEY_SIZE];
    if (!secure_random_bytes(server_private, sizeof(server_private))) {
        return 0;
    }

    x25519_public_key(server_public, server_private);

    byte dh_ephemeral[X25519_KEY_SIZE];
    byte dh_static[X25519_KEY_SIZE];

    bool dh_valid = x25519_shared(dh_ephemeral, server_private, client_public);
    if (dh_valid && server->security.has_static_key) {
        dh_valid = x25519_shared(dh_static, server->security.static_key, client_public);
    }

    ct_memzero(server_private, sizeof(server_private));

    int32 reply_size = 0;

    // The shard of the HELLO, a full shard passes the connection to the next one.
    // A repeated HELLO of a passed connection isn't found anymore (it creates a second pending connection, the first
    // one times out after pending_timeout_us). That only happens if a shard is full.
    for (uint32 i = 0; dh_valid && i < server->shard_count; ++i) {
        NetServerShard* const shard = &server->shards[(hello_shard + i) % server->shard_count];
        SpinlockGuard guard(&shard->lock);

        if (shard->free_head < 0) {
            continue;
        }

        const uint32 slot = (uint32) shard->free_head;
        NetConnection* const conn = &server->connections[slot];
        shard->free_head = conn->next_free;

        net_connection_init(conn, true, now_us);
        conn->connection_id = net_server_connection_id(slot, conn->generation);
        conn->state = NET_STATE_PENDING;
        memcpy(conn->addr, from, sizeof(*from));
        memcpy(conn->peer_public, client_public, sizeof(conn->peer_public));
        memcpy(conn->handshake_public, server_public, sizeof(conn->handshake_public));

        net_derive_keys(
            dh_ephemeral,
            server->security.has_static_key ? dh_static : NULL,
            server->security.has_psk ? server->security.psk : NULL,
            client_public,
            server_public,
            conn->connection_id,
            conn->rx_key,
            conn->tx_key
        );

        conn->active_index = shard->count;
        shard->active_slots[shard->count] = slot;
        ++shard->count;
        ++shard->handshakes;

        net_server_pending_insert_locked(server, shard, slot);

        reply_size = net_handshake_write_welcome(reply, conn->connection_id, server_public, conn->tx_key);

        break;
    }

    ct_memzero(dh_ephemeral, sizeof(dh_ephemeral));
    ct_memzero(dh_static, sizeof(dh_static));

    return reply_size;
}

/**
 * Same sender as the known address of a connection (address + port, not the flow info)
 */
static FORCE_INLINE
bool net_server_address_equals(const byte* const __restrict addr, const sockaddr_in6* const __restrict from) NO_EXCEPT
{
    sockaddr_in6 known;
    memcpy(&known, addr, sizeof(known));

    return known.sin6_family == from->sin6_family
        && known.sin6_port == from->sin6_port
        && known.sin6_scope_id == from->sin6_scope_id
        && memcmp(&known.sin6_addr, &from->sin6_addr, sizeof(known.sin6_addr)) == 0;
}

/**
 * Creates the answer to a handshake packet (net_server_receive() returned NET_RECEIVE_HANDSHAKE)
 *
 *      HELLO without valid cookie  -> COOKIE (stateless, smaller than the HELLO)
 *      HELLO with valid cookie     -> WELCOME (creates the pending connection, a repeated HELLO gets the same WELCOME)
 *
 * Use net_server_send_handshake(), this function is the socket free part (e.g. for tests).
 *
 * @param byte* reply Output: datagram for the sender (NET_MAX_PACKET_SIZE bytes)
 *
 * @return int32 Size of the reply, 0 = no reply (invalid handshake packet)
 */
inline
int32 net_server_write_handshake(
    NetServer* const __restrict server,
    const byte* const __restrict in,
    int32 size,
    const sockaddr_in6* const __restrict from,
    uint64 now_us,
    byte reply[NET_MAX_PACKET_SIZE]
) NO_EXCEPT
{
    NetHeader header;
    if (!net_packet_peek(in, size, &header)
        || !(header.flags & NET_FLAG_HANDSHAKE)
        || header.channel != NET_HANDSHAKE_HELLO
    ) {
        return 0;
    }

    return net_server_handle_hello(server, in, &header, from, now_us, reply);
}

/**
 * Handles a received datagram
 *
 * Only reads the datagram, it never sends anything. Two results need an answer of the caller:
 *      NET_RECEIVE_HANDSHAKE -> net_server_send_handshake()
 *      NET_RECEIVE_DUPLICATE -> net_server_send_duplicate_ack()
 *
 * Address of a connection:
 *      Only a new authentic packet moves a connection to a new sender address (NAT rebinding).
 *      A duplicate may be a recorded packet that is replayed with a spoofed sender: it is only answered if it comes
 *      from the known address, otherwise it is ignored (no reply to a spoofed address, the connection stays).
 *
 * @param NetServer*            server      Server
 * @param const byte*           in          Datagram
 * @param int32                 size        Datagram size
 * @param const sockaddr_in6*   from        Sender
 * @param uint64                now_us      Monotonic time in us
 * @param byte*                 payload     Output payload (NET_MAX_PAYLOAD_SIZE bytes)
 * @param NetReceiveInfo*       info        Output: connection, size + channel of the payload
 *
 * @return NetReceiveStatus What the datagram was (the size of a message is info->payload_size)
 */
inline
NetReceiveStatus net_server_receive(
    NetServer* const __restrict server,
    const byte* const __restrict in,
    int32 size,
    const sockaddr_in6* const __restrict from,
    uint64 now_us,
    byte payload[NET_MAX_PAYLOAD_SIZE],
    NetReceiveInfo* const __restrict info
) NO_EXCEPT
{
    memset(info, 0, sizeof(*info));

    NetHeader header;
    if (!net_packet_peek(in, size, &header)) {
        return NET_RECEIVE_INVALID;
    }

    if (header.flags & NET_FLAG_HANDSHAKE) {
        return NET_RECEIVE_HANDSHAKE;
    }

    NetServerShard* const shard = &server->shards[net_server_shard_index(server, header.connection_id)];
    SpinlockGuard guard(&shard->lock);

    NetConnection* const conn = net_server_find_locked(server, shard, header.connection_id);
    if (!conn) {
        ++shard->invalid_packets;

        return NET_RECEIVE_INVALID;
    }

    const bool was_pending = conn->state == NET_STATE_PENDING;

    // packets_received only changes for a new authentic packet
    const uint32 received_before = conn->packets_received;
    const uint32 duplicate_before = conn->duplicate_ack;

    uint8 channel = 0;
    const int32 result = net_connection_read(conn, &shard->pool, in, size, now_us, payload, &channel);

    info->connection_id = header.connection_id;

    if (result == NET_READ_INVALID) {
        ++shard->invalid_packets;

        return NET_RECEIVE_INVALID;
    }

    if (result == NET_READ_DISCONNECT) {
        net_server_remove_locked(server, shard, conn);

        return NET_RECEIVE_DISCONNECT;
    }

    if (result == NET_READ_DUPLICATE) {
        if (!net_server_address_equals(conn->addr, from)) {
            // Replay with a spoofed sender: nothing is answered, the connection keeps its address
            conn->duplicate_ack = duplicate_before;
            ++conn->packets_dropped;

            return NET_RECEIVE_NONE;
        }

        return NET_RECEIVE_DUPLICATE;
    }

    // Authentic new packet from a new address (NAT rebinding) -> answer there
    if (conn->packets_received != received_before) {
        memcpy(conn->addr, from, sizeof(*from));
    }

    info->connected = was_pending && conn->state == NET_STATE_CONNECTED;

    if (info->connected) {
        net_server_pending_remove_locked(server, shard, conn);
    }

    if (result < 0) {
        return NET_RECEIVE_NONE;
    }

    info->payload_size = result;
    info->channel = channel;

    return NET_RECEIVE_MESSAGE;
}

/**
 * Sends a payload to a connection
 *
 * Any thread can send to any connection (e.g. a broadcast or a job thread), the shard of the connection is locked.
 *
 * @param socketid sd Socket the packet is sent with
 *
 * @return bool False if the connection doesn't exist or the packet can't be sent
 *              (e.g. too many reliable packets in flight)
 */
inline
bool net_server_send(
    NetServer* const server,
    uint32 connection_id,
    uint8 channel,
    const void* const payload,
    uint16 size,
    uint64 now_us,
    socketid sd
) NO_EXCEPT
{
    byte packet[NET_MAX_PACKET_SIZE];
    sockaddr_in6 addr;
    int32 packet_size;

    NetServerShard* const shard = &server->shards[net_server_shard_index(server, connection_id)];

    {
        SpinlockGuard guard(&shard->lock);

        NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
        if (!conn) {
            return false;
        }

        packet_size = net_connection_write(conn, &shard->pool, packet, channel, payload, size, now_us);
        memcpy(&addr, conn->addr, sizeof(addr));
    }

    if (packet_size <= 0) {
        return false;
    }

    // Sent outside of the lock, the statistics need the lock again (the connection may be gone in the meantime).
    // A reliable packet that doesn't go out now is re-sent by the update.
    if (socket_send_to(sd, &addr, packet, packet_size)) {
        SpinlockGuard guard(&shard->lock);

        NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
        if (conn) {
            conn->last_sent_us = now_us;
            ++conn->packets_sent;
        }
    }

    return true;
}

/**
 * Sends the outstanding ack of a connection (if the response didn't carry it)
 */
inline
void net_server_flush_ack(NetServer* const server, uint32 connection_id, uint64 now_us, socketid sd) NO_EXCEPT
{
    byte packet[NET_MAX_PACKET_SIZE];
    sockaddr_in6 addr;
    int32 packet_size;

    NetServerShard* const shard = &server->shards[net_server_shard_index(server, connection_id)];

    {
        SpinlockGuard guard(&shard->lock);

        NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
        if (!conn) {
            return;
        }

        packet_size = net_connection_write_ack(conn, packet);
        memcpy(&addr, conn->addr, sizeof(addr));
    }

    if (packet_size <= 0 || !socket_send_to(sd, &addr, packet, packet_size)) {
        return;
    }

    SpinlockGuard guard(&shard->lock);

    NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
    if (conn) {
        conn->last_sent_us = now_us;
        ++conn->packets_sent;
    }
}

/**
 * Answers a handshake packet (net_server_receive() returned NET_RECEIVE_HANDSHAKE)
 *
 * The answer goes to the sender of the HELLO (there is no connection yet), see net_server_write_handshake().
 * No amplification: the COOKIE and the WELCOME are smaller than the HELLO, an unverified sender only gets the
 * stateless COOKIE.
 *
 * @param socketid sd Socket the HELLO was received with
 *
 * @return bool False if nothing was sent (invalid handshake packet, socket error)
 */
inline
bool net_server_send_handshake(
    NetServer* const __restrict server,
    const byte* const __restrict in,
    int32 size,
    const sockaddr_in6* const __restrict from,
    uint64 now_us,
    socketid sd
) NO_EXCEPT
{
    byte reply[NET_MAX_PACKET_SIZE];
    const int32 reply_size = net_server_write_handshake(server, in, size, from, now_us, reply);

    return reply_size > 0 && socket_send_to(sd, from, reply, reply_size);
}

/**
 * Acknowledges a repeated reliable packet again (net_server_receive() returned NET_RECEIVE_DUPLICATE)
 *
 * The sender missed our ack and re-sends the packet until it gets one. The ack goes to the known address of the
 * connection, never to the sender of the datagram.
 *
 * @param socketid sd Socket of the connection
 *
 * @return bool False if nothing was sent
 */
inline
bool net_server_send_duplicate_ack(NetServer* const server, uint32 connection_id, uint64 now_us, socketid sd) NO_EXCEPT
{
    byte packet[NET_MAX_PACKET_SIZE];
    sockaddr_in6 addr;
    bool sent = false;

    NetServerShard* const shard = &server->shards[net_server_shard_index(server, connection_id)];

    // Max. 2 packets: an outstanding ack of the latest packet is written first, its ack bits only cover recent
    // duplicates
    for (int32 i = 0; i < 2; ++i) {
        int32 packet_size;

        {
            SpinlockGuard guard(&shard->lock);

            NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
            if (!conn || !conn->duplicate_ack) {
                break;
            }

            packet_size = net_connection_write_ack(conn, packet);
            memcpy(&addr, conn->addr, sizeof(addr));
        }

        if (packet_size <= 0 || !socket_send_to(sd, &addr, packet, packet_size)) {
            break;
        }

        sent = true;

        SpinlockGuard guard(&shard->lock);

        NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
        if (conn) {
            conn->last_sent_us = now_us;
            ++conn->packets_sent;
        }
    }

    return sent;
}

/**
 * Closes a connection from the server side (e.g. kick)
 *
 * The peer gets a disconnect packet (once, it isn't re-sent: a lost packet ends the connection by its timeout).
 * No NetCloseFn is called, the caller already knows the connection.
 *
 * @param socketid sd Socket the peer is connected to (its packets are only accepted from that address)
 *
 * @return bool False if the connection doesn't exist
 */
inline
bool net_server_disconnect(NetServer* const server, uint32 connection_id, uint64 now_us, socketid sd) NO_EXCEPT
{
    byte packet[NET_MAX_PACKET_SIZE];
    sockaddr_in6 addr;
    int32 packet_size;

    NetServerShard* const shard = &server->shards[net_server_shard_index(server, connection_id)];

    {
        SpinlockGuard guard(&shard->lock);

        NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
        if (!conn) {
            return false;
        }

        // 0 for a connection without finished handshake
        packet_size = net_connection_write_disconnect(conn, &shard->pool, packet, now_us);
        memcpy(&addr, conn->addr, sizeof(addr));

        net_server_remove_locked(server, shard, conn);
    }

    if (packet_size > 0) {
        socket_send_to(sd, &addr, packet, packet_size);
    }

    return true;
}

/**
 * Re-sends reliable packets and closes dead/timed out connections of one shard
 *
 * Every worker checks its own shard, the workers don't wait for each other.
 *
 * @param uint32     shard_index Shard (< shard_count)
 * @param socketid   sd          Socket of the re-sends
 * @param NetCloseFn on_close    Called after a connection was removed (NULL = not needed)
 * @param void*      close_data  User data of on_close
 *
 * @return uint32 Amount of closed connections
 */
inline
uint32 net_server_update_shard(
    NetServer* const server,
    uint32 shard_index,
    uint64 now_us,
    socketid sd,
    NetCloseFn on_close,
    void* close_data
) NO_EXCEPT
{
    if (shard_index >= server->shard_count) {
        return 0;
    }

    NetServerShard* const shard = &server->shards[shard_index];

    uint32 closed[64];
    uint32 closed_count = 0;

    // Only the used slots, the lock is released between the connections (sending doesn't block the shard for long).
    // A connection that is added/removed in the meantime is checked by the next update.
    for (uint32 i = 0;;) {
        SpinlockGuard guard(&shard->lock);

        if (i >= shard->count) {
            break;
        }

        NetConnection* const conn = &server->connections[shard->active_slots[i]];

        const bool timed_out = conn->state == NET_STATE_PENDING
            ? now_us > conn->created_us + server->pending_timeout_us
            : now_us > conn->last_received_us + server->idle_timeout_us;

        sockaddr_in6 addr;
        memcpy(&addr, conn->addr, sizeof(addr));

        const bool dead = timed_out
            || net_connection_resend(conn, &shard->pool, now_us, sd, &addr) < 0;

        if (!dead) {
            ++i;

            continue;
        }

        // The last used slot moves to position i, i is checked again
        closed[closed_count++] = conn->connection_id;
        net_server_remove_locked(server, shard, conn);

        // The remaining connections are checked by the next update
        if (closed_count >= ARRAY_COUNT(closed)) {
            break;
        }
    }

    for (uint32 i = 0; on_close && i < closed_count; ++i) {
        on_close(close_data, closed[i]);
    }

    return closed_count;
}

/**
 * Re-sends reliable packets and closes dead/timed out connections of all shards
 *
 * For tables with one worker (e.g. internal/admin socket), sharded tables use net_server_update_shard() per worker.
 *
 * @param socketid   sd          Socket of the re-sends
 * @param NetCloseFn on_close    Called after a connection was removed (NULL = not needed)
 * @param void*      close_data  User data of on_close
 *
 * @return uint32 Amount of closed connections
 */
inline
uint32 net_server_update(
    NetServer* const server,
    uint64 now_us,
    socketid sd,
    NetCloseFn on_close,
    void* close_data
) NO_EXCEPT
{
    uint32 closed = 0;
    for (uint32 i = 0; i < server->shard_count; ++i) {
        closed += net_server_update_shard(server, i, now_us, sd, on_close, close_data);
    }

    return closed;
}

/**
 * Address of a connection (e.g. for logging or rate limiting)
 */
inline
bool net_server_address(NetServer* const __restrict server, uint32 connection_id, sockaddr_in6* const __restrict addr) NO_EXCEPT
{
    NetServerShard* const shard = &server->shards[net_server_shard_index(server, connection_id)];
    SpinlockGuard guard(&shard->lock);

    const NetConnection* const conn = net_server_find_locked(server, shard, connection_id);
    if (!conn) {
        return false;
    }

    memcpy(addr, conn->addr, sizeof(*addr));

    return true;
}

/**
 * Statistics of all shards (e.g. admin status, the log)
 *
 * Locks one shard after the other: a snapshot per shard, not of the whole table.
 */
inline
NetServerStats net_server_stats(NetServer* const server) NO_EXCEPT
{
    NetServerStats stats = {};

    for (uint32 i = 0; i < server->shard_count; ++i) {
        NetServerShard* const shard = &server->shards[i];
        SpinlockGuard guard(&shard->lock);

        stats.connections += shard->count;
        stats.handshakes += shard->handshakes;
        stats.cookies_sent += shard->cookies_sent;
        stats.invalid_packets += shard->invalid_packets;
        stats.resend_used += shard->pool.used;
    }

    return stats;
}

/**
 * Changes the timeouts while the workers run (e.g. settings reload)
 *
 * Single aligned 32 bit values: an update sees either the old or the new value.
 * @check Actually useless
 */
FORCE_INLINE
void net_server_timeouts_set(
    NetServer* const server,
    uint32 idle_timeout_us,
    uint32 pending_timeout_us
) NO_EXCEPT
{
    server->idle_timeout_us = idle_timeout_us;
    server->pending_timeout_us = pending_timeout_us;
}

// BPF opcodes (linux/filter.h, linux/bpf_common.h),
// the values are part of the kernel ABI
#define NET_BPF_LD_W_ABS 0x20
#define NET_BPF_LD_B_ABS 0x30
#define NET_BPF_LD_W_LEN 0x80
#define NET_BPF_ALU_RSH_K 0x74
#define NET_BPF_ALU_AND_K 0x54
#define NET_BPF_ALU_DIV_K 0x34
#define NET_BPF_JMP_JGE_K 0x35
#define NET_BPF_JMP_JSET_K 0x45
#define NET_BPF_RET_K 0x06
#define NET_BPF_RET_A 0x16

// Result of the steering program if the datagram has no shard: larger than every socket index -> the kernel picks
// the socket by the hash of the address
#define NET_STEERING_NO_SHARD 0xFFFFFFFF

/**
 * Kernel steering of the datagrams to the shards (classic BPF program of a SO_REUSEPORT group)
 *
 * The program runs on the UDP payload and returns the index of the socket in the group (= order of bind()):
 *      datagram shorter than the header -> NET_STEERING_NO_SHARD (hash)
 *      handshake (NET_FLAG_HANDSHAKE)   -> NET_STEERING_NO_SHARD (hash, the HELLO picks its shard itself)
 *      otherwise                        -> slot of the connection id / shard_capacity
 *
 * An index >= the amount of sockets (e.g. a slot of the unused rest) also falls back to the hash. Every result is
 * only a performance decision: a datagram on the "wrong" socket still works (it locks the right shard).
 *
 * The header is bit packed most significant bit first (NetPacket.h):
 *      version (4) | flags (5) | channel (2) | payload_size (NET_PAYLOAD_SIZE_BITS) | connection_id (32) | ...
 *
 * @param NetBpfInstruction* program Output (NET_STEERING_PROGRAM_LENGTH instructions)
 *
 * @return uint16 Amount of instructions
 */
inline
uint16 net_server_steering_program(const NetServer* const __restrict server, NetBpfInstruction* const __restrict program) NO_EXCEPT
{
    // Bit of NET_FLAG_HANDSHAKE in the 5 bit flags field, the field starts at bit 4
    uint32 flag_bit = 0;
    while ((1U << flag_bit) != (uint32) NET_FLAG_HANDSHAKE) {
        ++flag_bit;
    }

    const uint32 handshake_stream_bit = 4 + (5 - 1 - flag_bit);

    // Last bit of the connection id = last bit of its slot
    const uint32 id_last_bit = 4 + 5 + 2 + NET_PAYLOAD_SIZE_BITS + 32 - 1;

    // A big endian 32 bit load that ends after the last bit of the connection id
    const uint32 word_byte = (id_last_bit - 31 + 7) / 8;
    const uint32 shift = word_byte * 8 + 31 - id_last_bit;

    static_assert((4 + 5 + 2 + NET_PAYLOAD_SIZE_BITS + 32 - 1 - 31 + 7) / 8 * 8 + 31 - (4 + 5 + 2 + NET_PAYLOAD_SIZE_BITS + 32 - 1) + NET_SERVER_SLOT_BITS <= 32, "The slot doesn't fit into one 32 bit load");

    // Jump offsets are relative to the next instruction (jump_if_true/jump_if_false = 0 -> next instruction)
    const NetBpfInstruction instructions[] = {
        // 0: A = length of the payload
        {NET_BPF_LD_W_LEN, 0, 0, 0},
        // 1: shorter than a header -> 9
        {NET_BPF_JMP_JGE_K, 0, 7, NET_HEADER_SIZE},
        // 2: A = byte with the handshake flag
        {NET_BPF_LD_B_ABS, 0, 0, handshake_stream_bit >> div_pow2(8)},
        // 3: handshake -> 9
        {NET_BPF_JMP_JSET_K, 5, 0, 0x80U >> MODULO_2(handshake_stream_bit, 8)},
        // 4: A = 32 bits that end with the connection id
        {NET_BPF_LD_W_ABS, 0, 0, word_byte},
        // 5-6: A = slot
        {NET_BPF_ALU_RSH_K, 0, 0, shift},
        {NET_BPF_ALU_AND_K, 0, 0, NET_SERVER_MAX_CONNECTIONS - 1},
        // 7: A = shard
        {NET_BPF_ALU_DIV_K, 0, 0, server->shard_capacity},
        // 8: socket index of the shard
        {NET_BPF_RET_A, 0, 0, 0},
        // 9: no shard
        {NET_BPF_RET_K, 0, 0, NET_STEERING_NO_SHARD},
    };

    static_assert(ARRAY_COUNT(instructions) <= NET_STEERING_PROGRAM_LENGTH, "NET_STEERING_PROGRAM_LENGTH is too small");

    memcpy(program, instructions, sizeof(instructions));

    return (uint16) ARRAY_COUNT(instructions);
}

// Platform part: the public sockets of the shard workers
// + Linux: net_server_steering_attach(), the kernel steering of a SO_REUSEPORT group
#if __linux__
    #include "../platform/linux/network/NetServer.cpp"
#elif _WIN32
    #include "../platform/win32/network/NetServer.cpp"
#endif

#endif
