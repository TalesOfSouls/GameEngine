/**
 * Service protocol packets (handshake, heartbeat)
 *
 * The first request on a new internal connection is SERVICE_OP_HANDSHAKE, it binds the connection to the service
 * (ServiceRegistry.h). All other operations are only accepted on a connection with a registered service.
 *
 * Message = NetMessageHeader + bit packed struct
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_SERVICE_SERVICE_PACKET_H
#define COMS_NETWORK_SERVICE_SERVICE_PACKET_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/BitUtils.h"
#include "ServiceTypes.h"

/**
 * Handshake request
 *
 * A server announces itself with this packet. The registry host assigns an
 * internal service id and binds it to the connection of this handshake.
 */
struct ServiceHandshakeRequest {
    uint8 service_type; // Defined by the application, 0 = unknown

    // Defined by the application (e.g. a region), 0 = none
    uint8 group;
    uint16 capacity;
    uint32 server_id; // database server id
    uint16 port;
    char name[SERVICE_NAME_LENGTH];
    char host[SERVICE_HOST_LENGTH];
};

struct ServiceHandshakeResponse {
    uint32 service_id;
    uint32 server_id;
    uint32 server_time;
    uint32 heartbeat_interval; // seconds

    uint8 accepted;

    // Host specific data (e.g. keys the services need), packed/unpacked by the application
    uint8 extension_size;
    byte extension[SERVICE_HANDSHAKE_EXTENSION_SIZE];
};

/**
 * Heartbeat
 *
 * Sent periodically so the registry host knows the server is still alive (e.g. to show live player counts).
 */
struct ServiceHeartbeatRequest {
    uint32 active_players;
    uint8 state; // ServiceState
};

struct ServiceHeartbeatResponse {
    uint32 server_time;
    uint32 total_players;
    uint32 total_services;
};

// Packet specific bit packing (the <packet>_write() / <packet>_read() functions below)
inline
bool net_packet_write(BitWriter* const __restrict writer, const ServiceHandshakeRequest* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->service_type, 8);
    bit_write_uint(writer, msg->group, 8);
    bit_write_uint(writer, msg->capacity, 16);
    bit_write_uint(writer, msg->server_id, 32);
    bit_write_uint(writer, msg->port, 16);
    bit_write_string_fixed(writer, msg->name, SERVICE_NAME_LENGTH);
    bit_write_string_fixed(writer, msg->host, SERVICE_HOST_LENGTH);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, ServiceHandshakeRequest* const __restrict msg) NO_EXCEPT
{
    msg->service_type = (uint8) bit_read(reader, 8);
    msg->group = (uint8) bit_read(reader, 8);
    msg->capacity = (uint16) bit_read(reader, 16);
    msg->server_id = bit_read(reader, 32);
    msg->port = (uint16) bit_read(reader, 16);
    bit_read_string_fixed(reader, msg->name, SERVICE_NAME_LENGTH);
    bit_read_string_fixed(reader, msg->host, SERVICE_HOST_LENGTH);

    return !reader->overflow;
}

inline
bool net_packet_write(BitWriter* const __restrict writer, const ServiceHandshakeResponse* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->service_id, 32);
    bit_write_uint(writer, msg->server_id, 32);
    bit_write_uint(writer, msg->server_time, 32);
    bit_write_uint(writer, msg->heartbeat_interval, 32);
    bit_write_uint(writer, msg->accepted, 8);
    bit_write_int_range(writer, msg->extension_size, 0, SERVICE_HANDSHAKE_EXTENSION_SIZE);
    bit_write_bytes(writer, msg->extension, msg->extension_size);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, ServiceHandshakeResponse* const __restrict msg) NO_EXCEPT
{
    msg->service_id = bit_read(reader, 32);
    msg->server_id = bit_read(reader, 32);
    msg->server_time = bit_read(reader, 32);
    msg->heartbeat_interval = bit_read(reader, 32);
    msg->accepted = (uint8) bit_read(reader, 8);
    msg->extension_size = (uint8) bit_read_int_range(reader, 0, SERVICE_HANDSHAKE_EXTENSION_SIZE);
    bit_read_bytes(reader, msg->extension, msg->extension_size);

    return !reader->overflow;
}

inline
bool net_packet_write(BitWriter* const __restrict writer, const ServiceHeartbeatRequest* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->active_players, 32);
    bit_write_uint(writer, msg->state, 8);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, ServiceHeartbeatRequest* const __restrict msg) NO_EXCEPT
{
    msg->active_players = bit_read(reader, 32);
    msg->state = (uint8) bit_read(reader, 8);

    return !reader->overflow;
}

inline
bool net_packet_write(BitWriter* const __restrict writer, const ServiceHeartbeatResponse* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->server_time, 32);
    bit_write_uint(writer, msg->total_players, 32);
    bit_write_uint(writer, msg->total_services, 32);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, ServiceHeartbeatResponse* const __restrict msg) NO_EXCEPT
{
    msg->server_time = bit_read(reader, 32);
    msg->total_players = bit_read(reader, 32);
    msg->total_services = bit_read(reader, 32);

    return !reader->overflow;
}

// Packet functions (binary payload of a message <-> packet)
/**
 * Bit packs a ServiceHandshakeRequest (packet specific step, net_packet_write())
 *
 * @return uint16 Packed size (SERVICE_MAX_PAYLOAD_SIZE bytes max.), 0 if it doesn't fit or has invalid values
 */
inline
uint16 service_handshake_request_write(byte* const __restrict out, const ServiceHandshakeRequest* const __restrict packet) NO_EXCEPT
{
    BitWriter writer;
    bit_writer_init(&writer, out, SERVICE_MAX_PAYLOAD_SIZE);

    return net_packet_write(&writer, packet) ? (uint16) bit_writer_flush(&writer) : 0;
}

/**
 * Unpacks a ServiceHandshakeRequest from the binary payload of a message
 *
 * @return bool False if the payload is truncated, has invalid values or more data than the packet (packet zero filled)
 */
inline
bool service_handshake_request_read(const byte* const __restrict in, int32 size, ServiceHandshakeRequest* const __restrict packet) NO_EXCEPT
{
    memset(packet, 0, sizeof(*packet));

    if (size < 0) {
        return false;
    }

    BitReader reader;
    bit_reader_init(&reader, in, (uint32) size);

    // Only the padding of the last byte may remain
    if (net_packet_read(&reader, packet) && bit_reader_remaining(&reader) < 8) {
        return true;
    }

    memset(packet, 0, sizeof(*packet));

    return false;
}

/**
 * Bit packs a ServiceHandshakeResponse (packet specific step, net_packet_write())
 *
 * @return uint16 Packed size (SERVICE_MAX_PAYLOAD_SIZE bytes max.), 0 if it doesn't fit or has invalid values
 */
inline
uint16 service_handshake_response_write(byte* const __restrict out, const ServiceHandshakeResponse* const __restrict packet) NO_EXCEPT
{
    BitWriter writer;
    bit_writer_init(&writer, out, SERVICE_MAX_PAYLOAD_SIZE);

    return net_packet_write(&writer, packet) ? (uint16) bit_writer_flush(&writer) : 0;
}

/**
 * Unpacks a ServiceHandshakeResponse from the binary payload of a message
 *
 * @return bool False if the payload is truncated, has invalid values or more data than the packet (packet zero filled)
 */
inline
bool service_handshake_response_read(const byte* const __restrict in, int32 size, ServiceHandshakeResponse* const __restrict packet) NO_EXCEPT
{
    memset(packet, 0, sizeof(*packet));

    if (size < 0) {
        return false;
    }

    BitReader reader;
    bit_reader_init(&reader, in, (uint32) size);

    // Only the padding of the last byte may remain
    if (net_packet_read(&reader, packet) && bit_reader_remaining(&reader) < 8) {
        return true;
    }

    memset(packet, 0, sizeof(*packet));

    return false;
}

/**
 * Bit packs a ServiceHeartbeatRequest (packet specific step, net_packet_write())
 *
 * @return uint16 Packed size (SERVICE_MAX_PAYLOAD_SIZE bytes max.), 0 if it doesn't fit or has invalid values
 */
inline
uint16 service_heartbeat_request_write(byte* const __restrict out, const ServiceHeartbeatRequest* const __restrict packet) NO_EXCEPT
{
    BitWriter writer;
    bit_writer_init(&writer, out, SERVICE_MAX_PAYLOAD_SIZE);

    return net_packet_write(&writer, packet) ? (uint16) bit_writer_flush(&writer) : 0;
}

/**
 * Unpacks a ServiceHeartbeatRequest from the binary payload of a message
 *
 * @return bool False if the payload is truncated, has invalid values or more data than the packet (packet zero filled)
 */
inline
bool service_heartbeat_request_read(const byte* const __restrict in, int32 size, ServiceHeartbeatRequest* const __restrict packet) NO_EXCEPT
{
    memset(packet, 0, sizeof(*packet));

    if (size < 0) {
        return false;
    }

    BitReader reader;
    bit_reader_init(&reader, in, (uint32) size);

    // Only the padding of the last byte may remain
    if (net_packet_read(&reader, packet) && bit_reader_remaining(&reader) < 8) {
        return true;
    }

    memset(packet, 0, sizeof(*packet));

    return false;
}

/**
 * Bit packs a ServiceHeartbeatResponse (packet specific step, net_packet_write())
 *
 * @return uint16 Packed size (SERVICE_MAX_PAYLOAD_SIZE bytes max.), 0 if it doesn't fit or has invalid values
 */
inline
uint16 service_heartbeat_response_write(byte* const __restrict out, const ServiceHeartbeatResponse* const __restrict packet) NO_EXCEPT
{
    BitWriter writer;
    bit_writer_init(&writer, out, SERVICE_MAX_PAYLOAD_SIZE);

    return net_packet_write(&writer, packet) ? (uint16) bit_writer_flush(&writer) : 0;
}

/**
 * Unpacks a ServiceHeartbeatResponse from the binary payload of a message
 *
 * @return bool False if the payload is truncated, has invalid values or more data than the packet (packet zero filled)
 */
inline
bool service_heartbeat_response_read(const byte* const __restrict in, int32 size, ServiceHeartbeatResponse* const __restrict packet) NO_EXCEPT
{
    memset(packet, 0, sizeof(*packet));

    if (size < 0) {
        return false;
    }

    BitReader reader;
    bit_reader_init(&reader, in, (uint32) size);

    // Only the padding of the last byte may remain
    if (net_packet_read(&reader, packet) && bit_reader_remaining(&reader) < 8) {
        return true;
    }

    memset(packet, 0, sizeof(*packet));

    return false;
}

#endif
