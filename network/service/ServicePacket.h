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
#include "../packet/NetPayload.h"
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

// Packet specific bit packing, used by net_payload_write() / net_payload_read() (cOMS/network/packet/NetPayload.h)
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

#endif
