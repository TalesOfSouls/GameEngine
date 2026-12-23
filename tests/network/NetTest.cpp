// winsock2.h must be included before windows.h (TestFramework.h)
#if _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
#endif

#include "../TestFramework.h"
#include "../../network/packet/NetPacket.cpp"
#include "../../network/packet/NetMessage.cpp"
#include "../../network/NetConnection.cpp"
#include "../../network/NetServer.cpp"
#include "../../network/SocketConnection.h"
#include "../../network/Server.h"

/**
 * Network envelope tests
 *
 * Server and client run in memory, datagrams are passed by hand. That allows
 * simulating loss, duplicates, reordering and attacks deterministically.
 * Datagrams the server/connection sends itself go through a loopback socket (NetTestWire).
 */

#define NET_TEST_CAPACITY 8
#define NET_TEST_RESEND 64

// Sharded tables: 4 shards with 2 slots each
#define NET_TEST_SHARDS 4

struct NetTestServer {
    NetServer server;
    NetConnection connections[NET_TEST_CAPACITY];
    uint32 active_slots[NET_TEST_CAPACITY];
    int32 pending_buckets[net_server_bucket_count(NET_TEST_CAPACITY)];
    NetResendBuffer buffers[NET_TEST_RESEND];
    int32 next[NET_TEST_RESEND];
    NetServerShard shards[NET_TEST_SHARDS];
};

struct NetTestClient {
    NetConnection conn;
    NetResendPool pool;
    NetResendBuffer buffers[NET_TEST_RESEND];
    int32 next[NET_TEST_RESEND];
};

// Loopback "wire": the datagrams the code under test sends are received through a real UDP socket
struct NetTestWire {
    // Unconnected socket (server side, sends to the address of a connection)
    socketid send_sd;

    // Connected to recv_sd (client side, net_connection_resend(..., NULL))
    socketid client_sd;

    // Receives the datagrams, its address is the address of the test client
    socketid recv_sd;
    sockaddr_in6 addr;

    // Datagrams of the last net_test_wire_collect()
    byte data[8][NET_MAX_PACKET_SIZE];
    int32 size[8];
    int32 count;
};

static bool net_test_wire_open(NetTestWire* wire) {
    SocketConnection receiver = {};
    if (!socket_server_udp_create(&receiver)) {
        return false;
    }

    // collect() reads until nothing arrives anymore
    socket_receive_timeout_set(receiver.sd, 50);

    sockaddr_in6 bound;
    socklen_t bound_length = sizeof(bound);
    getsockname(receiver.sd, (sockaddr *) &bound, &bound_length);

    memset(&wire->addr, 0, sizeof(wire->addr));
    wire->addr.sin6_family = AF_INET6;
    wire->addr.sin6_port = bound.sin6_port;
    wire->addr.sin6_addr = in6addr_loopback;
    wire->recv_sd = receiver.sd;

    SocketConnection sender = {};
    if (!socket_server_udp_create(&sender)) {
        return false;
    }

    wire->send_sd = sender.sd;
    wire->client_sd = socket_udp_connect("::1", ntohs(bound.sin6_port));
    wire->count = 0;

    return wire->client_sd != SOCKET_INVALID;
}

// Receives the datagrams that were sent since the last call
static int32 net_test_wire_collect(NetTestWire* wire) {
    wire->count = 0;

    while (wire->count < (int32) ARRAY_COUNT(wire->size)) {
        sockaddr_in6 from;
        socklen_t from_length = sizeof(from);

        const int32 size = (int32) recvfrom(
            wire->recv_sd, (char *) wire->data[wire->count], NET_MAX_PACKET_SIZE, 0,
            (sockaddr *) &from, &from_length
        );

        if (size <= 0) {
            break;
        }

        wire->size[wire->count++] = size;
    }

    return wire->count;
}

static void net_test_wire_close(NetTestWire* wire) {
    socket_close(&wire->send_sd);
    socket_close(&wire->client_sd);
    socket_close(&wire->recv_sd);
}

struct NetTestClosed {
    uint32 ids[4];
    int32 count;
};

// NetCloseFn of the tests, data = NetTestClosed*
static void net_test_on_close(void* data, uint32 connection_id) {
    NetTestClosed* const closed = (NetTestClosed *) data;
    closed->ids[closed->count++] = connection_id;
}

static sockaddr_in6 net_test_address(uint16 port) {
    sockaddr_in6 addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin6_family = AF_INET6;
    addr.sin6_port = htons(port);
    ((byte *) &addr.sin6_addr)[15] = 1;

    return addr;
}

static void net_test_server_keys(NetSecurity* server_security, NetSecurity* client_security, bool psk) {
    memset(server_security, 0, sizeof(*server_security));
    memset(client_security, 0, sizeof(*client_security));

    for (int32 i = 0; i < 32; ++i) {
        server_security->static_key[i] = (byte) (i * 3 + 1);
    }

    server_security->has_static_key = true;
    x25519_public_key(client_security->static_key, server_security->static_key);
    client_security->has_static_key = true;

    if (psk) {
        for (int32 i = 0; i < 32; ++i) {
            server_security->psk[i] = (byte) (0xA0 + i);
            client_security->psk[i] = (byte) (0xA0 + i);
        }

        server_security->has_psk = true;
        client_security->has_psk = true;
    }
}

// shard_count 1 = a table with one worker (the shards always come from the caller)
static bool net_test_server_init(NetTestServer* s, const NetSecurity* security, uint32 shard_count = 1) {
    NetServerMemory memory = {};
    memory.connections = s->connections;
    memory.capacity = NET_TEST_CAPACITY;
    memory.active_slots = s->active_slots;
    memory.pending_buckets = s->pending_buckets;
    memory.resend_buffers = s->buffers;
    memory.resend_next = s->next;
    memory.resend_count = NET_TEST_RESEND;

    memory.shards = s->shards;
    memory.shard_count = shard_count;

    return net_server_init(&s->server, &memory, security);
}

// Used connections of all shards
static uint32 net_test_count(NetServer* server) {
    return net_server_stats(server).connections;
}

static void net_test_client_init(NetTestClient* c) {
    net_resend_pool_init(&c->pool, c->buffers, c->next, NET_TEST_RESEND);
}

/**
 * Runs the handshake, returns the connection id (0 on failure)
 */
static uint32 net_test_connect(NetTestServer* s, NetTestClient* c, const NetSecurity* client_security, const sockaddr_in6* from, uint64 now) {
    net_test_client_init(c);
    net_connection_init(&c->conn, false, now);
    if (!net_client_handshake_begin(&c->conn, client_security)) {
        return 0;
    }

    byte packet[NET_MAX_PACKET_SIZE];
    byte reply[NET_MAX_PACKET_SIZE];

    for (int32 attempt = 0; attempt < 3; ++attempt) {
        const int32 hello = net_client_write_hello(&c->conn, packet);
        const int32 reply_size = net_server_write_handshake(&s->server, packet, hello, from, now, reply);

        if (reply_size <= 0) {
            return 0;
        }

        const int32 result = net_client_handshake_read(&c->conn, reply, reply_size, now);
        if (result == NET_HANDSHAKE_CONNECTED) {
            return c->conn.connection_id;
        }

        if (result != NET_HANDSHAKE_COOKIE_RECEIVED) {
            return 0;
        }
    }

    return 0;
}

static void test_net_packet_roundtrip() {
    byte key[NET_KEY_SIZE];
    for (int32 i = 0; i < NET_KEY_SIZE; ++i) {
        key[i] = (byte) i;
    }

    byte payload[NET_MAX_PAYLOAD_SIZE];
    for (int32 i = 0; i < NET_MAX_PAYLOAD_SIZE; ++i) {
        payload[i] = (byte) (i * 31);
    }

    NetHeader header = {};
    header.channel = NET_CHANNEL_RELIABLE;
    header.flags = NET_FLAG_RELIABLE;
    header.connection_id = 0x12345678;
    header.sequence = 42;
    header.ack = 41;
    header.ack_bits = 0xF0F0F0F0;

    byte packet[NET_MAX_PACKET_SIZE];
    const int32 size = net_packet_seal(packet, &header, payload, 100, key, false);
    TEST_EQUALS(size, NET_HEADER_SIZE + 100 + NET_TAG_SIZE);

    // The payload is encrypted
    TEST_TRUE(memcmp(packet + NET_HEADER_SIZE, payload, 100) != 0);

    NetHeader read;
    byte out[NET_MAX_PAYLOAD_SIZE];
    TEST_EQUALS(net_packet_open(packet, size, &read, key, 42, out), 100);
    TEST_MEMORY_EQUALS(out, payload, 100);
    TEST_EQUALS(read.connection_id, 0x12345678);
    TEST_EQUALS(read.sequence, 42);
    TEST_EQUALS(read.ack, 41);
    TEST_EQUALS(read.ack_bits, 0xF0F0F0F0);
    TEST_EQUALS(read.channel, NET_CHANNEL_RELIABLE);

    // Header manipulation (authenticated as associated data)
    packet[12] ^= 1;
    TEST_EQUALS(net_packet_open(packet, size, &read, key, 42, out), -1);
    packet[12] ^= 1;

    // Payload manipulation
    packet[NET_HEADER_SIZE + 3] ^= 1;
    TEST_EQUALS(net_packet_open(packet, size, &read, key, 42, out), -1);
    packet[NET_HEADER_SIZE + 3] ^= 1;

    // Wrong full sequence (same low bits) -> wrong nonce
    TEST_EQUALS(net_packet_open(packet, size, &read, key, 42 + 0x10000, out), -1);

    // Wrong size, wrong key, missing key
    TEST_EQUALS(net_packet_open(packet, size - 1, &read, key, 42, out), -1);
    byte wrong[NET_KEY_SIZE] = {};
    TEST_EQUALS(net_packet_open(packet, size, &read, wrong, 42, out), -1);
    TEST_EQUALS(net_packet_open(packet, size, &read, NULL, 42, out), -1);

    // Max. payload
    const int32 full = net_packet_seal(packet, &header, payload, NET_MAX_PAYLOAD_SIZE, key, false);
    TEST_EQUALS(full, NET_MAX_PACKET_SIZE);
    TEST_EQUALS(net_packet_open(packet, full, &read, key, 42, out), NET_MAX_PAYLOAD_SIZE);

    // Too large
    TEST_EQUALS(net_packet_seal(packet, &header, payload, NET_MAX_PAYLOAD_SIZE + 1, key, false), 0);
}

static void test_net_packet_compression() {
    byte key[NET_KEY_SIZE] = {1};

    // Repetitive data compresses
    byte payload[1000];
    for (int32 i = 0; i < 1000; ++i) {
        payload[i] = (byte) (i % 10);
    }

    NetHeader header = {};
    header.connection_id = 1;
    header.sequence = 1;

    byte packet[NET_MAX_PACKET_SIZE];
    const int32 size = net_packet_seal(packet, &header, payload, sizeof(payload), key, true);
    TEST_TRUE(header.flags & NET_FLAG_COMPRESSED);
    TEST_LESSER_THAN(size, (int32) sizeof(payload));

    NetHeader read;
    byte out[NET_MAX_PAYLOAD_SIZE];
    TEST_EQUALS(net_packet_open(packet, size, &read, key, 1, out), (int32) sizeof(payload));
    TEST_MEMORY_EQUALS(out, payload, sizeof(payload));

    // Random data doesn't -> sent uncompressed
    uint32 x = 12345;
    for (int32 i = 0; i < 1000; ++i) {
        x = x * 1664525 + 1013904223;
        payload[i] = (byte) (x >> 24);
    }

    header.flags = 0;
    const int32 raw = net_packet_seal(packet, &header, payload, sizeof(payload), key, true);
    TEST_FALSE(header.flags & NET_FLAG_COMPRESSED);
    TEST_EQUALS(raw, NET_HEADER_SIZE + 1000 + NET_TAG_SIZE);
    TEST_EQUALS(net_packet_open(packet, raw, &read, key, 1, out), (int32) sizeof(payload));
    TEST_MEMORY_EQUALS(out, payload, sizeof(payload));
}

static void test_net_message_header() {
    const char text[] = "hello";

    byte message[NET_MAX_PAYLOAD_SIZE];
    const int32 size = net_message_write(message, NET_MESSAGE_RESPONSE, 9, 0xAABBCCDD, -17, text, sizeof(text));
    TEST_EQUALS(size, NET_MESSAGE_HEADER_SIZE + (int32) sizeof(text));

    NetMessageHeader header;
    TEST_EQUALS(net_message_read(message, size, &header), (int32) sizeof(text));
    TEST_EQUALS(header.type, NET_MESSAGE_RESPONSE);
    TEST_EQUALS(header.operation, 9);
    TEST_EQUALS(header.request_id, 0xAABBCCDD);
    TEST_EQUALS(header.status, -17);

    // Shorter payload is zero filled, too short for the minimum is rejected
    char out[16];
    TEST_TRUE(net_message_payload(message, sizeof(text), out, sizeof(out), 2));
    TEST_MEMORY_EQUALS(out, text, sizeof(text));
    TEST_EQUALS(out[15], 0);
    TEST_FALSE(net_message_payload(message, sizeof(text), out, sizeof(out), sizeof(out)));

    TEST_EQUALS(net_message_read(message, NET_MESSAGE_HEADER_SIZE - 1, &header), -1);
    TEST_EQUALS(net_message_write(message, 1, 1, 1, 0, text, NET_MAX_MESSAGE_SIZE + 1), 0);
}

static void test_net_handshake() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const sockaddr_in6 from = wire.addr;
    const uint64 now = 100 * SEC_MICRO;

    net_test_client_init(&c);
    net_connection_init(&c.conn, false, now);
    TEST_TRUE(net_client_handshake_begin(&c.conn, &client_security));

    byte packet[NET_MAX_PACKET_SIZE];
    byte reply[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;
    int32 reply_size;

    // A HELLO without cookie only gets a COOKIE back, the server keeps no state
    const int32 hello = net_client_write_hello(&c.conn, packet);
    TEST_EQUALS(hello, NET_HEADER_SIZE + NET_HELLO_PAYLOAD_SIZE);

    TEST_EQUALS(net_server_receive(&s.server, packet, hello, &from, now, payload, &info), NET_RECEIVE_HANDSHAKE);
    TEST_EQUALS(net_test_count(&s.server), 0);

    reply_size = net_server_write_handshake(&s.server, packet, hello, &from, now, reply);
    TEST_GREATER_THAN(reply_size, 0);
    TEST_LESSER_THAN(reply_size, hello);
    TEST_EQUALS(net_test_count(&s.server), 0);

    TEST_EQUALS(net_client_handshake_read(&c.conn, reply, reply_size, now), NET_HANDSHAKE_COOKIE_RECEIVED);

    // The cookie is bound to the address
    const sockaddr_in6 other = net_test_address(5001);
    const int32 hello2 = net_client_write_hello(&c.conn, packet);
    reply_size = net_server_write_handshake(&s.server, packet, hello2, &other, now, reply);
    TEST_EQUALS(net_test_count(&s.server), 0);

    // With the cookie we get the WELCOME, it is smaller than the HELLO (no amplification)
    reply_size = net_server_write_handshake(&s.server, packet, hello2, &from, now, reply);
    TEST_EQUALS(net_test_count(&s.server), 1);
    TEST_GREATER_THAN(reply_size, 0);
    TEST_LESSER_THAN(reply_size, hello2);

    // A repeated HELLO gets the identical WELCOME (no second connection)
    byte reply2[NET_MAX_PACKET_SIZE];
    int32 reply2_size;
    reply2_size = net_server_write_handshake(&s.server, packet, hello2, &from, now, reply2);
    TEST_EQUALS(net_test_count(&s.server), 1);
    TEST_EQUALS(reply2_size, reply_size);
    TEST_MEMORY_EQUALS(reply2, reply, reply_size);

    // A manipulated WELCOME is rejected
    reply2[NET_HEADER_SIZE + 5] ^= 1;
    TEST_EQUALS(net_client_handshake_read(&c.conn, reply2, reply2_size, now), NET_HANDSHAKE_INVALID);
    TEST_EQUALS(c.conn.state, NET_STATE_CONNECTING);

    TEST_EQUALS(net_client_handshake_read(&c.conn, reply, reply_size, now), NET_HANDSHAKE_CONNECTED);
    TEST_EQUALS(c.conn.state, NET_STATE_CONNECTED);
    TEST_NOT_EQUALS(c.conn.connection_id, 0);

    // The first data packet confirms the connection on the server
    const char hi[] = "hi";
    const int32 data = net_connection_write(&c.conn, &c.pool, packet, NET_CHANNEL_RELIABLE, hi, sizeof(hi), now);
    TEST_GREATER_THAN(data, 0);

    TEST_EQUALS(net_server_receive(&s.server, packet, data, &from, now, payload, &info), NET_RECEIVE_MESSAGE);
    TEST_EQUALS(info.payload_size, (int32) sizeof(hi));
    TEST_MEMORY_EQUALS(payload, hi, sizeof(hi));
    TEST_EQUALS(info.connection_id, c.conn.connection_id);
    TEST_EQUALS(info.channel, NET_CHANNEL_RELIABLE);
    TEST_TRUE(info.connected);

    // The server can respond now
    const char ok[] = "ok";
    TEST_TRUE(net_server_send(&s.server, info.connection_id, NET_CHANNEL_RELIABLE, ok, sizeof(ok), now, wire.send_sd));
    TEST_EQUALS(net_test_wire_collect(&wire), 1);

    uint8 channel;
    TEST_EQUALS(net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], now, payload, &channel), (int32) sizeof(ok));
    TEST_MEMORY_EQUALS(payload, ok, sizeof(ok));

    // The response acknowledged the request
    TEST_EQUALS(c.conn.resend_used, 0);
}

static void test_net_handshake_wrong_keys() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    const sockaddr_in6 from = net_test_address(6000);

    // Client expects a different server key (e.g. a man in the middle) -> WELCOME doesn't verify
    NetSecurity wrong = client_security;
    wrong.static_key[0] ^= 0x40;
    TEST_EQUALS(net_test_connect(&s, &c, &wrong, &from, 1000), 0);
    TEST_EQUALS(c.conn.state, NET_STATE_CONNECTING);

    // Pre shared key mismatch
    NetSecurity server_psk;
    NetSecurity client_psk;
    net_test_server_keys(&server_psk, &client_psk, true);
    TEST_TRUE(net_test_server_init(&s, &server_psk));

    client_psk.psk[31] ^= 1;
    TEST_EQUALS(net_test_connect(&s, &c, &client_psk, &from, 1000), 0);

    client_psk.psk[31] ^= 1;
    TEST_NOT_EQUALS(net_test_connect(&s, &c, &client_psk, &from, 1000), 0);

    // PSK only (server to server)
    NetSecurity only_psk = server_psk;
    only_psk.has_static_key = false;
    TEST_TRUE(net_test_server_init(&s, &only_psk));

    NetSecurity client_only_psk = client_psk;
    client_only_psk.has_static_key = false;
    TEST_NOT_EQUALS(net_test_connect(&s, &c, &client_only_psk, &from, 1000), 0);

    // No key material at all is refused by the client
    // (net_server_init() asserts invalid parameters: no key material, no shards)
    NetSecurity none = {};
    net_test_client_init(&c);
    net_connection_init(&c.conn, false, 0);
    TEST_FALSE(net_client_handshake_begin(&c.conn, &none));
}

static void test_net_replay_and_spoofing() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    // The address of the connection is the receiving socket of the wire (receives the acks)
    const sockaddr_in6 from = wire.addr;
    const uint32 id = net_test_connect(&s, &c, &client_security, &from, 1000);
    TEST_NOT_EQUALS(id, 0);

    byte packet[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;

    const char msg[] = "buy item";
    const int32 size = net_connection_write(&c.conn, &c.pool, packet, NET_CHANNEL_RELIABLE, msg, sizeof(msg), 1000);
    TEST_EQUALS(net_server_receive(&s.server, packet, size, &from, 1000, payload, &info), NET_RECEIVE_MESSAGE);
    TEST_EQUALS(info.payload_size, (int32) sizeof(msg));

    // Repetition: not delivered again, but acked again (the sender missed the ack)
    TEST_EQUALS(net_server_receive(&s.server, packet, size, &from, 1000, payload, &info), NET_RECEIVE_DUPLICATE);
    TEST_EQUALS(info.connection_id, id);
    TEST_TRUE(net_server_send_duplicate_ack(&s.server, id, 1000, wire.send_sd));
    TEST_EQUALS(net_test_wire_collect(&wire), 1);

    // The re-ack frees the resend slot of the client
    uint8 channel;
    TEST_EQUALS(c.conn.resend_used, 1);
    TEST_EQUALS(net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], 1000, payload, &channel), NET_READ_NONE);
    TEST_EQUALS(c.conn.resend_used, 0);

    // Recorded packet replayed with a spoofed sender: no answer, the connection keeps its address
    const sockaddr_in6 spoofed = net_test_address(7999);
    TEST_EQUALS(net_server_receive(&s.server, packet, size, &spoofed, 1000, payload, &info), NET_RECEIVE_NONE);
    TEST_FALSE(net_server_send_duplicate_ack(&s.server, id, 1000, wire.send_sd));
    TEST_EQUALS(net_test_wire_collect(&wire), 0);

    sockaddr_in6 current;
    TEST_TRUE(net_server_address(&s.server, id, &current));
    TEST_EQUALS(current.sin6_port, from.sin6_port);

    // Same for a replayed unreliable packet (it isn't acked, but it must not move the connection either)
    const int32 unreliable = net_connection_write(&c.conn, &c.pool, packet, NET_CHANNEL_UNRELIABLE, msg, sizeof(msg), 1000);
    TEST_EQUALS(net_server_receive(&s.server, packet, unreliable, &from, 1000, payload, &info), NET_RECEIVE_MESSAGE);
    TEST_EQUALS(info.payload_size, (int32) sizeof(msg));
    TEST_EQUALS(net_server_receive(&s.server, packet, unreliable, &spoofed, 1000, payload, &info), NET_RECEIVE_NONE);
    TEST_TRUE(net_server_address(&s.server, id, &current));
    TEST_EQUALS(current.sin6_port, from.sin6_port);

    // Unencrypted packet for an existing connection
    NetHeader header = {};
    header.connection_id = id;
    header.sequence = 100;
    const int32 plain = net_packet_seal(packet, &header, (const byte *) msg, sizeof(msg), NULL, false);
    TEST_EQUALS(net_server_receive(&s.server, packet, plain, &from, 1000, payload, &info), NET_RECEIVE_INVALID);

    // Forged packet with a wrong key
    byte forged_key[NET_KEY_SIZE] = {7};
    const int32 forged = net_packet_seal(packet, &header, (const byte *) msg, sizeof(msg), forged_key, false);
    TEST_EQUALS(net_server_receive(&s.server, packet, forged, &from, 1000, payload, &info), NET_RECEIVE_INVALID);

    // Unknown connection
    header.connection_id = id ^ 0x00100000;
    const int32 unknown = net_packet_seal(packet, &header, (const byte *) msg, sizeof(msg), forged_key, false);
    TEST_EQUALS(net_server_receive(&s.server, packet, unknown, &from, 1000, payload, &info), NET_RECEIVE_INVALID);

    // Garbage
    memset(packet, 0x55, 200);
    TEST_EQUALS(net_server_receive(&s.server, packet, 200, &from, 1000, payload, &info), NET_RECEIVE_INVALID);
    TEST_EQUALS(net_server_receive(&s.server, packet, 3, &from, 1000, payload, &info), NET_RECEIVE_INVALID);

    // NAT rebinding: an authentic packet from a new address moves the connection
    const sockaddr_in6 moved = net_test_address(7001);
    const int32 next = net_connection_write(&c.conn, &c.pool, packet, NET_CHANNEL_UNRELIABLE, msg, sizeof(msg), 1000);
    TEST_EQUALS(net_server_receive(&s.server, packet, next, &moved, 1000, payload, &info), NET_RECEIVE_MESSAGE);
    TEST_EQUALS(info.payload_size, (int32) sizeof(msg));

    TEST_TRUE(net_server_address(&s.server, id, &current));
    TEST_EQUALS(ntohs(current.sin6_port), 7001);

    net_test_wire_close(&wire);
}

static void test_net_reliability() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const sockaddr_in6 from = wire.addr;
    uint64 now = 50 * SEC_MICRO;
    const uint32 id = net_test_connect(&s, &c, &client_security, &from, now);
    TEST_NOT_EQUALS(id, 0);

    byte packets[5][NET_MAX_PACKET_SIZE];
    int32 sizes[5];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;

    // 5 reliable messages, #1 and #3 get lost
    int32 wrong = 0;
    for (int32 i = 0; i < 5; ++i) {
        const byte value = (byte) i;
        sizes[i] = net_connection_write(&c.conn, &c.pool, packets[i], NET_CHANNEL_RELIABLE, &value, 1, now);
        wrong += sizes[i] <= 0;
    }

    TEST_EQUALS(wrong, 0);

    TEST_EQUALS(c.conn.resend_used, 5);

    int32 delivered[8];
    int32 delivered_count = 0;

    const int32 order[] = {0, 2, 4};
    for (int32 i = 0; i < 3; ++i) {
        if (net_server_receive(&s.server, packets[order[i]], sizes[order[i]], &from, now, payload, &info) == NET_RECEIVE_MESSAGE && info.payload_size > 0) {
            delivered[delivered_count++] = payload[0];
        }
    }

    // Delivered in the order of arrival, the gaps don't block
    TEST_EQUALS(delivered_count, 3);
    TEST_EQUALS(delivered[0], 0);
    TEST_EQUALS(delivered[1], 2);
    TEST_EQUALS(delivered[2], 4);

    // Ack from the server frees #0, #2 and #4
    net_server_flush_ack(&s.server, id, now, wire.send_sd);
    TEST_EQUALS(net_test_wire_collect(&wire), 1);

    uint8 channel;
    net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], now, payload, &channel);
    TEST_EQUALS(c.conn.resend_used, 2);

    // Nothing is re-sent before the timeout
    TEST_EQUALS(net_connection_resend(&c.conn, &c.pool, now + 10 * MILLI_MICRO, wire.client_sd, NULL), 0);
    TEST_EQUALS(net_test_wire_collect(&wire), 0);

    // After the timeout the 2 unacked packets are re-sent (identical bytes)
    now += 2 * SEC_MICRO;
    TEST_EQUALS(net_connection_resend(&c.conn, &c.pool, now, wire.client_sd, NULL), 2);
    TEST_EQUALS(net_test_wire_collect(&wire), 2);

    for (int32 i = 0; i < wire.count; ++i) {
        if (net_server_receive(&s.server, wire.data[i], wire.size[i], &from, now, payload, &info) == NET_RECEIVE_MESSAGE && info.payload_size > 0) {
            delivered[delivered_count++] = payload[0];
        }
    }

    // Every message is delivered exactly once (#1 and #3 after the re-send)
    TEST_EQUALS(delivered_count, 5);
    TEST_EQUALS(delivered[3], 1);
    TEST_EQUALS(delivered[4], 3);

    net_server_flush_ack(&s.server, id, now, wire.send_sd);
    TEST_EQUALS(net_test_wire_collect(&wire), 1);
    net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], now, payload, &channel);
    TEST_EQUALS(c.conn.resend_used, 0);
    TEST_EQUALS(c.pool.used, 0);

    // Duplicates of delivered packets are never delivered twice
    wrong = 0;
    for (int32 i = 0; i < 5; ++i) {
        wrong += net_server_receive(&s.server, packets[i], sizes[i], &from, now, payload, &info) != NET_RECEIVE_DUPLICATE;
    }

    TEST_EQUALS(wrong, 0);

    // Unreliable packets are not kept for re-sends
    const byte value = 9;
    TEST_GREATER_THAN(net_connection_write(&c.conn, &c.pool, packets[0], NET_CHANNEL_UNRELIABLE, &value, 1, now), 0);
    TEST_EQUALS(c.conn.resend_used, 0);

    // Back pressure: max. ARRAY_COUNT(resend) reliable packets in flight
    int32 written = 0;
    for (uint32 i = 0; i < ARRAY_COUNT(c.conn.resend) + 5; ++i) {
        if (net_connection_write(&c.conn, &c.pool, packets[0], NET_CHANNEL_RELIABLE, &value, 1, now) > 0) {
            ++written;
        }
    }

    TEST_EQUALS(written, (int32) ARRAY_COUNT(c.conn.resend));

    // A packet that is never acknowledged kills the connection
    int32 result = 0;
    for (int32 i = 0; i < NET_RESEND_MAX_ATTEMPTS + 2 && result >= 0; ++i) {
        now += 10 * SEC_MICRO;
        result = net_connection_resend(&c.conn, &c.pool, now, wire.client_sd, NULL);
        net_test_wire_collect(&wire);
    }

    TEST_EQUALS(result, -1);

    net_test_wire_close(&wire);
}

static void test_net_server_timeouts() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const sockaddr_in6 from = net_test_address(9000);
    uint64 now = SEC_MICRO;

    // Pending connection (no data after the WELCOME) times out quickly
    const uint32 pending = net_test_connect(&s, &c, &client_security, &from, now);
    TEST_NOT_EQUALS(pending, 0);
    TEST_EQUALS(net_test_count(&s.server), 1);

    NetTestClosed closed = {};

    net_server_update(&s.server, now + SEC_MICRO, wire.send_sd, net_test_on_close, &closed);
    TEST_EQUALS(closed.count, 0);

    net_server_update(&s.server, now + NET_PENDING_TIMEOUT_US + 1, wire.send_sd, net_test_on_close, &closed);
    TEST_EQUALS(closed.count, 1);
    TEST_EQUALS(closed.ids[0], pending);
    TEST_EQUALS(net_test_count(&s.server), 0);

    // The slot is reused with a new id, the old id is not valid anymore
    now = 100 * SEC_MICRO;
    static NetTestClient c2;
    const uint32 second = net_test_connect(&s, &c2, &client_security, &from, now);
    TEST_NOT_EQUALS(second, 0);
    TEST_NOT_EQUALS(second, pending);

    sockaddr_in6 addr;
    TEST_FALSE(net_server_address(&s.server, pending, &addr));
    TEST_TRUE(net_server_address(&s.server, second, &addr));

    // Connected + idle -> idle timeout
    byte packet[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;

    const byte value = 1;
    const int32 size = net_connection_write(&c2.conn, &c2.pool, packet, NET_CHANNEL_UNRELIABLE, &value, 1, now);
    TEST_EQUALS(net_server_receive(&s.server, packet, size, &from, now, payload, &info), NET_RECEIVE_MESSAGE);
    TEST_EQUALS(info.payload_size, 1);

    closed.count = 0;
    net_server_update(&s.server, now + NET_PENDING_TIMEOUT_US + 1, wire.send_sd, net_test_on_close, &closed);
    TEST_EQUALS(closed.count, 0);

    net_server_update(&s.server, now + NET_IDLE_TIMEOUT_US + 1, wire.send_sd, net_test_on_close, &closed);
    TEST_EQUALS(closed.count, 1);

    // Disconnect from the client removes the connection
    now = 300 * SEC_MICRO;
    static NetTestClient c3;
    const uint32 third = net_test_connect(&s, &c3, &client_security, &from, now);
    TEST_NOT_EQUALS(third, 0);
    TEST_EQUALS(net_test_count(&s.server), 1);

    const int32 bye = net_connection_write_disconnect(&c3.conn, &c3.pool, packet, now);
    TEST_GREATER_THAN(bye, 0);
    net_connection_release(&c3.conn, &c3.pool);
    TEST_EQUALS(c3.conn.state, NET_STATE_CLOSED);
    TEST_EQUALS(c3.pool.used, 0);
    TEST_EQUALS(net_server_receive(&s.server, packet, bye, &from, now, payload, &info), NET_RECEIVE_DISCONNECT);
    TEST_EQUALS(info.connection_id, third);
    TEST_EQUALS(net_test_count(&s.server), 0);

    // Table full -> no WELCOME
    static NetTestClient many[NET_TEST_CAPACITY + 1];
    int32 connected = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY + 1; ++i) {
        const sockaddr_in6 addr_i = net_test_address((uint16) (10000 + i));
        if (net_test_connect(&s, &many[i], &client_security, &addr_i, now)) {
            ++connected;
        }
    }

    TEST_EQUALS(connected, NET_TEST_CAPACITY);
}

/**
 * The indexes of the connection table (active_slots, pending_buckets) describe exactly the used/pending slots
 */
static bool net_test_server_indexes_are_valid(const NetServer* server) {
    for (uint32 s = 0; s < server->shard_count; ++s) {
        const NetServerShard* const shard = &server->shards[s];

        uint32 used = 0;
        uint32 pending = 0;

        for (uint32 i = shard->first_slot; i < shard->first_slot + shard->capacity; ++i) {
            const NetConnection* const conn = &server->connections[i];
            if (conn->state == NET_STATE_CLOSED) {
                if (conn->pending_indexed) {
                    return false;
                }

                continue;
            }

            ++used;

            // The connection id belongs to the shard of its slot
            if (net_server_shard_index(server, conn->connection_id) != s
                || conn->active_index >= shard->count || shard->active_slots[conn->active_index] != i
            ) {
                return false;
            }

            if (conn->state == NET_STATE_PENDING) {
                ++pending;

                if (!conn->pending_indexed) {
                    return false;
                }
            } else if (conn->pending_indexed) {
                return false;
            }
        }

        uint32 indexed = 0;
        for (uint32 bucket = 0; bucket <= shard->pending_mask; ++bucket) {
            int32 previous = -1;
            for (int32 slot = shard->pending_buckets[bucket]; slot >= 0; slot = server->connections[slot].pending_next) {
                // A pending connection is indexed in the shard that owns its slot
                if (server->connections[slot].pending_prev != previous
                    || (uint32) slot - shard->first_slot >= shard->capacity
                ) {
                    return false;
                }

                previous = slot;
                ++indexed;
            }
        }

        if (used != shard->count || indexed != pending) {
            return false;
        }
    }

    return true;
}

static void test_net_server_indexes() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const uint64 now = 50 * SEC_MICRO;

    // A full table of pending connections (WELCOME sent, no data yet)
    static NetTestClient clients[NET_TEST_CAPACITY];
    uint32 ids[NET_TEST_CAPACITY];
    sockaddr_in6 addresses[NET_TEST_CAPACITY];

    int32 wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        addresses[i] = net_test_address((uint16) (20000 + i));
        ids[i] = net_test_connect(&s, &clients[i], &client_security, &addresses[i], now);
        wrong += ids[i] == 0;
    }

    TEST_EQUALS(wrong, 0);
    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    byte packet[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;

    // Every second client sends data -> connected, out of the pending index
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; i += 2) {
        const byte value = (byte) i;
        const int32 size = net_connection_write(&clients[i].conn, &clients[i].pool, packet, NET_CHANNEL_UNRELIABLE, &value, 1, now);
        wrong += net_server_receive(&s.server, packet, size, &addresses[i], now, payload, &info) != NET_RECEIVE_MESSAGE
            || info.payload_size != 1
            || !info.connected;
    }

    TEST_EQUALS(wrong, 0);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    // A connection in the middle of the list disconnects, the last one takes its place
    const int32 bye = net_connection_write_disconnect(&clients[2].conn, &clients[2].pool, packet, now);
    TEST_EQUALS(net_server_receive(&s.server, packet, bye, &addresses[2], now, payload, &info), NET_RECEIVE_DISCONNECT);
    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY - 1);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    sockaddr_in6 addr;
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        wrong += net_server_address(&s.server, ids[i], &addr) != (i != 2);
    }

    TEST_EQUALS(wrong, 0);

    // The update only visits the used slots: the pending ones time out, the connected ones stay
    NetTestClosed closed = {};
    net_server_update(&s.server, now + NET_PENDING_TIMEOUT_US + 1, wire.send_sd, net_test_on_close, &closed);
    TEST_EQUALS(closed.count, NET_TEST_CAPACITY / 2);
    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY / 2 - 1);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    wrong = 0;
    for (uint32 bucket = 0; bucket <= s.server.shards[0].pending_mask; ++bucket) {
        wrong += s.server.shards[0].pending_buckets[bucket] != -1;
    }

    TEST_EQUALS(wrong, 0);

    // Freed slots are reused, the indexes stay consistent
    static NetTestClient again;
    const sockaddr_in6 again_addr = net_test_address(21000);
    TEST_NOT_EQUALS(net_test_connect(&s, &again, &client_security, &again_addr, now + NET_PENDING_TIMEOUT_US + 2), 0);
    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY / 2);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    net_test_wire_close(&wire);
}

static void test_net_header_packing() {
    NetHeader header = {};
    header.flags = NET_FLAG_COMPRESSED | NET_FLAG_ENCRYPTED | NET_FLAG_ACK_ONLY;
    header.channel = NET_CHANNEL_RELIABLE;
    header.connection_id = 0xFEDCBA98;
    header.sequence = 0x0001ABCD;
    header.ack = 0x0002BEEF;
    header.ack_bits = 0x80000001;
    header.payload_size = NET_MAX_PAYLOAD_SIZE;
    header.protocol_version = NET_PROTOCOL_VERSION;

    byte packed[NET_HEADER_SIZE];
    TEST_EQUALS(net_header_write(packed, &header), NET_HEADER_SIZE);

    NetHeader read = {};
    TEST_EQUALS(net_header_read(packed, sizeof(packed), &read), NET_HEADER_SIZE);

    TEST_EQUALS(read.protocol_version, NET_PROTOCOL_VERSION);
    TEST_EQUALS(read.channel, NET_CHANNEL_RELIABLE);
    TEST_EQUALS(read.connection_id, 0xFEDCBA98);
    TEST_EQUALS(read.ack_bits, 0x80000001);
    TEST_EQUALS(read.payload_size, NET_MAX_PAYLOAD_SIZE);

    // Only the low 16 bits are on the wire
    TEST_EQUALS(read.sequence, 0xABCD);
    TEST_EQUALS(read.ack, 0xBEEF);

    // Reliable is derived from the channel
    TEST_EQUALS(read.flags, NET_FLAG_COMPRESSED | NET_FLAG_ENCRYPTED | NET_FLAG_ACK_ONLY | NET_FLAG_RELIABLE);

    // Truncated header
    TEST_EQUALS(net_header_read(packed, NET_HEADER_SIZE - 1, &read), 0);

    // 24 bytes before packing
    TEST_LESSER_THAN(NET_HEADER_SIZE, 24);
}

static void test_net_sequence_expand() {
    TEST_EQUALS(net_sequence_expand(1, 0), 1);
    TEST_EQUALS(net_sequence_expand(100, 90), 100);
    TEST_EQUALS(net_sequence_expand(80, 90), 80);

    // Across the 16 bit boundary in both directions
    TEST_EQUALS(net_sequence_expand(0x0002, 0xFFFE), 0x10002);
    TEST_EQUALS(net_sequence_expand(0xFFFE, 0x10002), 0xFFFE);
    TEST_EQUALS(net_sequence_expand(0x0005, 0x3FFF0), 0x40005);
    TEST_EQUALS(net_sequence_expand(0xFFF0, 0x40005), 0x3FFF0);

    // No underflow below 0
    TEST_EQUALS(net_sequence_expand(0xFFFF, 1), 0xFFFF);
}

static void test_net_server_disconnect() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const uint64 now = 70 * SEC_MICRO;

    // The address of the connection is the receiving socket of the wire
    static NetTestClient c;
    const uint32 id = net_test_connect(&s, &c, &client_security, &wire.addr, now);
    TEST_NOT_EQUALS(id, 0);
    TEST_EQUALS(net_test_count(&s.server), 1);

    // Kick: the connection is removed right away, the peer gets one disconnect packet
    TEST_TRUE(net_server_disconnect(&s.server, id, now, wire.send_sd));
    TEST_EQUALS(net_test_count(&s.server), 0);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));
    TEST_FALSE(net_server_disconnect(&s.server, id, now, wire.send_sd));

    TEST_EQUALS(net_test_wire_collect(&wire), 1);

    byte payload[NET_MAX_PAYLOAD_SIZE];
    uint8 channel;
    TEST_EQUALS(net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], now, payload, &channel), NET_READ_DISCONNECT);

    // The slot is free again, a new connection gets a new id
    static NetTestClient again;
    const uint32 new_id = net_test_connect(&s, &again, &client_security, &wire.addr, now);
    TEST_NOT_EQUALS(new_id, 0);
    TEST_NOT_EQUALS(new_id, id);
    TEST_EQUALS(net_test_count(&s.server), 1);

    net_test_wire_close(&wire);
}

static void test_net_sequence_wrap() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    static NetTestClient c;
    TEST_TRUE(net_test_server_init(&s, &server_security));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const sockaddr_in6 from = wire.addr;
    const uint32 id = net_test_connect(&s, &c, &client_security, &from, 1000);
    TEST_NOT_EQUALS(id, 0);

    // Jump close to the 16 bit boundary of the header sequence
    c.conn.next_sequence = 0xFFF0;

    byte packet[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;

    int32 delivered = 0;
    for (int32 i = 0; i < 40; ++i) {
        const byte value = (byte) i;
        const int32 size = net_connection_write(&c.conn, &c.pool, packet, NET_CHANNEL_RELIABLE, &value, 1, 1000);

        if (net_server_receive(&s.server, packet, size, &from, 1000, payload, &info) == NET_RECEIVE_MESSAGE
            && info.payload_size == 1
            && payload[0] == value
        ) {
            ++delivered;
        }

        // The ack of the server (low 16 bits) frees the reliable packet on the client
        net_server_flush_ack(&s.server, id, 1000, wire.send_sd);
        net_test_wire_collect(&wire);

        uint8 channel;
        if (wire.count) {
            net_connection_read(&c.conn, &c.pool, wire.data[0], wire.size[0], 1000, payload, &channel);
        }
    }

    TEST_EQUALS(delivered, 40);
    TEST_GREATER_THAN(c.conn.next_sequence, (uint32) 0x10000);
    TEST_EQUALS(c.conn.resend_used, 0);

    // A packet with a sequence far behind the window is not accepted
    sockaddr_in6 addr;
    TEST_TRUE(net_server_address(&s.server, id, &addr));
}

/**
 * Sharded table: every shard owns its slots, a full shard passes new connections on, every function works with the
 * connections of every shard, the update of a shard only checks that shard
 */
static void test_net_server_shards() {
    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    TEST_TRUE(net_test_server_init(&s, &server_security, NET_TEST_SHARDS));
    TEST_EQUALS(s.server.shard_count, NET_TEST_SHARDS);
    TEST_EQUALS(s.server.shard_capacity, NET_TEST_CAPACITY / NET_TEST_SHARDS);

    // Not enough memory for the shards (capacity < shard_count) is asserted by net_server_init()

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    const uint64 now = 40 * SEC_MICRO;

    byte packet[NET_MAX_PACKET_SIZE];
    byte reply[NET_MAX_PACKET_SIZE];
    byte payload[NET_MAX_PAYLOAD_SIZE];
    NetReceiveInfo info;
    int32 reply_size;

    // A repeated HELLO finds its pending connection (the shard follows from the client key, not from the worker)
    {
        static NetTestClient c;
        net_test_client_init(&c);
        net_connection_init(&c.conn, false, now);
        TEST_TRUE(net_client_handshake_begin(&c.conn, &client_security));

        const sockaddr_in6 from = net_test_address(31000);

        const int32 hello = net_client_write_hello(&c.conn, packet);
        reply_size = net_server_write_handshake(&s.server, packet, hello, &from, now, reply);
        TEST_EQUALS(net_client_handshake_read(&c.conn, reply, reply_size, now), NET_HANDSHAKE_COOKIE_RECEIVED);

        const int32 hello2 = net_client_write_hello(&c.conn, packet);
        reply_size = net_server_write_handshake(&s.server, packet, hello2, &from, now, reply);
        TEST_EQUALS(net_test_count(&s.server), 1);

        byte reply2[NET_MAX_PACKET_SIZE];
        int32 reply2_size;
        reply2_size = net_server_write_handshake(&s.server, packet, hello2, &from, now, reply2);
        TEST_EQUALS(net_test_count(&s.server), 1);
        TEST_EQUALS(reply2_size, reply_size);
        TEST_MEMORY_EQUALS(reply2, reply, reply_size);

        TEST_EQUALS(net_client_handshake_read(&c.conn, reply, reply_size, now), NET_HANDSHAKE_CONNECTED);
        TEST_TRUE(net_server_disconnect(&s.server, c.conn.connection_id, now, wire.send_sd));
        TEST_EQUALS(net_test_count(&s.server), 0);
        net_test_wire_collect(&wire);
    }

    // Every slot of every shard: the hash picks the shard, full shards pass the HELLO on
    static NetTestClient clients[NET_TEST_CAPACITY + 1];
    uint32 ids[NET_TEST_CAPACITY];
    sockaddr_in6 addresses[NET_TEST_CAPACITY + 1];

    int32 wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        addresses[i] = net_test_address((uint16) (32000 + i));
        ids[i] = net_test_connect(&s, &clients[i], &client_security, &addresses[i], now);
        wrong += ids[i] == 0;
    }

    TEST_EQUALS(wrong, 0);

    // The whole table is full
    addresses[NET_TEST_CAPACITY] = net_test_address(32999);
    TEST_EQUALS(net_test_connect(&s, &clients[NET_TEST_CAPACITY], &client_security, &addresses[NET_TEST_CAPACITY], now), 0);

    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY);

    wrong = 0;
    for (uint32 i = 0; i < NET_TEST_SHARDS; ++i) {
        wrong += s.server.shards[i].count != NET_TEST_CAPACITY / NET_TEST_SHARDS;
    }

    TEST_EQUALS(wrong, 0);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    // The data of every client reaches its connection, independent of the shard
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        const byte value = (byte) (i + 1);
        const int32 size = net_connection_write(&clients[i].conn, &clients[i].pool, packet, NET_CHANNEL_UNRELIABLE, &value, 1, now);
        wrong += net_server_receive(&s.server, packet, size, &addresses[i], now, payload, &info) != NET_RECEIVE_MESSAGE
            || info.payload_size != 1
            || info.connection_id != ids[i]
            || payload[0] != value
            || !info.connected;
    }

    TEST_EQUALS(wrong, 0);

    // Any thread sends to every connection (e.g. a broadcast), the reliable packets use the pool of the shard
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        const byte value = (byte) i;
        wrong += !net_server_send(&s.server, ids[i], NET_CHANNEL_RELIABLE, &value, 1, now, wire.send_sd);
    }

    TEST_EQUALS(wrong, 0);
    TEST_EQUALS(net_server_stats(&s.server).resend_used, NET_TEST_CAPACITY);

    wrong = 0;
    for (uint32 i = 0; i < NET_TEST_SHARDS; ++i) {
        wrong += s.server.shards[i].pool.used != NET_TEST_CAPACITY / NET_TEST_SHARDS;
    }

    TEST_EQUALS(wrong, 0);

    net_test_wire_collect(&wire);

    // The update of shard 1 only closes the connections of shard 1
    NetTestClosed closed = {};
    TEST_EQUALS(net_server_update_shard(&s.server, 1, now + NET_IDLE_TIMEOUT_US + 1, wire.send_sd, net_test_on_close, &closed), NET_TEST_CAPACITY / NET_TEST_SHARDS);
    TEST_EQUALS(closed.count, NET_TEST_CAPACITY / NET_TEST_SHARDS);

    wrong = 0;
    for (int32 i = 0; i < closed.count; ++i) {
        wrong += net_server_shard_index(&s.server, closed.ids[i]) != 1;
    }

    TEST_EQUALS(wrong, 0);

    TEST_EQUALS(s.server.shards[1].count, 0);
    TEST_EQUALS(s.server.shards[1].pool.used, 0);
    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY - NET_TEST_CAPACITY / NET_TEST_SHARDS);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    // An invalid shard does nothing
    TEST_EQUALS(net_server_update_shard(&s.server, NET_TEST_SHARDS, now + NET_IDLE_TIMEOUT_US + 1, wire.send_sd, NULL, NULL), 0);

    // A closed id isn't valid anymore, the others still are
    sockaddr_in6 addr;
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        const bool in_shard_1 = net_server_shard_index(&s.server, ids[i]) == 1;
        wrong += net_server_address(&s.server, ids[i], &addr) != !in_shard_1;

        if (in_shard_1) {
            const byte value = 0;
            wrong += net_server_send(&s.server, ids[i], NET_CHANNEL_RELIABLE, &value, 1, now, wire.send_sd);
        }
    }

    TEST_EQUALS(wrong, 0);

    // Only shard 1 has free slots: the new connections end up there
    static NetTestClient again[NET_TEST_CAPACITY / NET_TEST_SHARDS];
    wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY / NET_TEST_SHARDS; ++i) {
        const sockaddr_in6 again_addr = net_test_address((uint16) (33000 + i));
        const uint32 id = net_test_connect(&s, &again[i], &client_security, &again_addr, now);
        wrong += id == 0 || net_server_shard_index(&s.server, id) != 1;
    }

    TEST_EQUALS(wrong, 0);

    TEST_EQUALS(net_test_count(&s.server), NET_TEST_CAPACITY);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    // 1 (repeated HELLO) + the table + shard 1 again
    TEST_EQUALS(net_server_stats(&s.server).handshakes, 1 + NET_TEST_CAPACITY + NET_TEST_CAPACITY / NET_TEST_SHARDS);

    // The update of all shards closes everything
    closed.count = 0;
    TEST_EQUALS(net_server_update(&s.server, now + 10 * NET_IDLE_TIMEOUT_US, wire.send_sd, NULL, NULL), NET_TEST_CAPACITY);
    TEST_EQUALS(net_test_count(&s.server), 0);
    TEST_EQUALS(net_server_stats(&s.server).resend_used, 0);
    TEST_TRUE(net_test_server_indexes_are_valid(&s.server));

    net_test_wire_close(&wire);
}

/**
 * Classic BPF interpreter for the instructions of net_server_steering_program() (same semantics as the kernel:
 * a load outside of the datagram ends the program with 0)
 *
 * @param bool* valid False if the program uses an unknown instruction or doesn't end with a return
 */
static uint32 net_test_bpf_run(const NetBpfInstruction* program, uint16 length, const byte* data, uint32 size, bool* valid) {
    *valid = true;
    uint32 a = 0;

    for (uint32 pc = 0; pc < length; ++pc) {
        const NetBpfInstruction* const ins = &program[pc];

        switch (ins->code) {
            case NET_BPF_LD_W_LEN: {
                a = size;
            } break;
            case NET_BPF_LD_B_ABS: {
                if (ins->value >= size) {
                    return 0;
                }

                a = data[ins->value];
            } break;
            case NET_BPF_LD_W_ABS: {
                if (ins->value + 4 > size) {
                    return 0;
                }

                a = ((uint32) data[ins->value] << 24) | ((uint32) data[ins->value + 1] << 16)
                    | ((uint32) data[ins->value + 2] << 8) | (uint32) data[ins->value + 3];
            } break;
            case NET_BPF_ALU_RSH_K: {
                a >>= ins->value;
            } break;
            case NET_BPF_ALU_AND_K: {
                a &= ins->value;
            } break;
            case NET_BPF_ALU_DIV_K: {
                if (!ins->value) {
                    *valid = false;

                    return 0;
                }

                a /= ins->value;
            } break;
            case NET_BPF_JMP_JGE_K: {
                pc += a >= ins->value ? ins->jump_if_true : ins->jump_if_false;
            } break;
            case NET_BPF_JMP_JSET_K: {
                pc += (a & ins->value) ? ins->jump_if_true : ins->jump_if_false;
            } break;
            case NET_BPF_RET_K: {
                return ins->value;
            }
            case NET_BPF_RET_A: {
                return a;
            }
            default: {
                *valid = false;

                return 0;
            }
        }
    }

    // A program must end with a return
    *valid = false;

    return 0;
}

/**
 * The kernel steering program sends every datagram of a connection to the socket of its shard
 */
static void test_net_server_steering() {
    // Same layout as struct sock_filter
    TEST_EQUALS(sizeof(NetBpfInstruction), 8);

    NetSecurity server_security;
    NetSecurity client_security;
    net_test_server_keys(&server_security, &client_security, false);

    static NetTestServer s;
    TEST_TRUE(net_test_server_init(&s, &server_security, NET_TEST_SHARDS));

    static NetTestWire wire;
    TEST_TRUE(net_test_wire_open(&wire));

    NetBpfInstruction program[NET_STEERING_PROGRAM_LENGTH];
    const uint16 length = net_server_steering_program(&s.server, program);
    TEST_GREATER_THAN(length, 0);
    TEST_LESSER_THAN(length, NET_STEERING_PROGRAM_LENGTH + 1);

    const uint64 now = 60 * SEC_MICRO;
    bool valid;

    byte packet[NET_MAX_PACKET_SIZE];

    // Data, reliable data and the disconnect of connections of every shard
    static NetTestClient clients[NET_TEST_CAPACITY];
    int32 wrong = 0;
    for (int32 i = 0; i < NET_TEST_CAPACITY; ++i) {
        const sockaddr_in6 from = net_test_address((uint16) (34000 + i));
        const uint32 id = net_test_connect(&s, &clients[i], &client_security, &from, now);
        if (!id) {
            ++wrong;
            continue;
        }

        const uint32 shard = net_server_shard_index(&s.server, id);

        const byte value = (byte) i;
        int32 size = net_connection_write(&clients[i].conn, &clients[i].pool, packet, NET_CHANNEL_UNRELIABLE, &value, 1, now);
        wrong += net_test_bpf_run(program, length, packet, (uint32) size, &valid) != shard || !valid;

        size = net_connection_write(&clients[i].conn, &clients[i].pool, packet, NET_CHANNEL_RELIABLE, &value, 1, now);
        wrong += net_test_bpf_run(program, length, packet, (uint32) size, &valid) != shard || !valid;

        size = net_connection_write_disconnect(&clients[i].conn, &clients[i].pool, packet, now);
        wrong += net_test_bpf_run(program, length, packet, (uint32) size, &valid) != shard || !valid;
    }

    TEST_EQUALS(wrong, 0);

    // HELLO -> no shard (the kernel hashes the address, the server picks the shard from the client key)
    static NetTestClient h;
    net_test_client_init(&h);
    net_connection_init(&h.conn, false, now);
    TEST_TRUE(net_client_handshake_begin(&h.conn, &client_security));
    const int32 hello = net_client_write_hello(&h.conn, packet);
    TEST_EQUALS(net_test_bpf_run(program, length, packet, (uint32) hello, &valid), NET_STEERING_NO_SHARD);
    TEST_TRUE(valid);

    // Shorter than a header -> no shard
    TEST_EQUALS(net_test_bpf_run(program, length, packet, NET_HEADER_SIZE - 1, &valid), NET_STEERING_NO_SHARD);
    TEST_EQUALS(net_test_bpf_run(program, length, packet, 0, &valid), NET_STEERING_NO_SHARD);
    TEST_TRUE(valid);

    // A large table with a capacity that isn't a multiple of the shards: every slot and generation bit pattern
    NetServer large = {};
    large.shard_count = 3;
    large.shard_capacity = 262144 / 3;

    NetBpfInstruction large_program[NET_STEERING_PROGRAM_LENGTH];
    const uint16 large_length = net_server_steering_program(&large, large_program);

    const uint32 slots[] = {
        0, 1, large.shard_capacity - 1, large.shard_capacity, 2 * large.shard_capacity - 1, 2 * large.shard_capacity,
        3 * large.shard_capacity - 1, 3 * large.shard_capacity, 262143, NET_SERVER_MAX_CONNECTIONS - 1, 0x5A5A5
    };
    const uint32 generations[] = {1, 0x555, 0xAAA, 0xFFF};

    wrong = 0;
    for (int32 g = 0; g < (int32) ARRAY_COUNT(generations); ++g) {
        for (int32 i = 0; i < (int32) ARRAY_COUNT(slots); ++i) {
            NetHeader header = {};
            header.protocol_version = NET_PROTOCOL_VERSION;
            header.flags = NET_FLAG_ENCRYPTED | NET_FLAG_COMPRESSED | NET_FLAG_ACK_ONLY;
            header.channel = NET_CHANNEL_RELIABLE;
            header.payload_size = NET_MAX_PAYLOAD_SIZE;
            header.connection_id = (generations[g] << NET_SERVER_SLOT_BITS) | slots[i];
            header.sequence = 0xFFFF;
            header.ack = 0xFFFF;
            header.ack_bits = 0xFFFFFFFF;

            byte header_packet[NET_HEADER_SIZE + NET_TAG_SIZE];
            wrong += net_header_write(header_packet, &header) != NET_HEADER_SIZE;
            memset(header_packet + NET_HEADER_SIZE, 0xFF, NET_TAG_SIZE);

            // An index >= the sockets of the group (slots of the unused rest) makes the kernel fall back to the hash
            wrong += net_test_bpf_run(large_program, large_length, header_packet, sizeof(header_packet), &valid)
                    != slots[i] / large.shard_capacity
                || !valid;
        }
    }

    TEST_EQUALS(wrong, 0);

    net_test_wire_close(&wire);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main NetworkNetTest
#endif

int main() {
    TEST_INIT(768);

    socket_init();

    TEST_RUN(test_net_header_packing);
    TEST_RUN(test_net_sequence_expand);
    TEST_RUN(test_net_packet_roundtrip);
    TEST_RUN(test_net_packet_compression);
    TEST_RUN(test_net_message_header);
    TEST_RUN(test_net_handshake);
    TEST_RUN(test_net_handshake_wrong_keys);
    TEST_RUN(test_net_replay_and_spoofing);
    TEST_RUN(test_net_reliability);
    TEST_RUN(test_net_server_timeouts);
    TEST_RUN(test_net_server_indexes);
    TEST_RUN(test_net_server_disconnect);
    TEST_RUN(test_net_sequence_wrap);
    TEST_RUN(test_net_server_shards);
    TEST_RUN(test_net_server_steering);

    socket_cleanup();

    TEST_FINALIZE();

    return 0;
}
