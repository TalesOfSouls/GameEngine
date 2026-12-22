/**
 * Client side of the service protocol (a server registering with a registry host)
 *
 * The server handshakes once, then sends heartbeats (ServiceRegistry.h of the host). All calls are serialized by
 * the spinlock because there is only one internal connection, the *_locked() functions expect the lock to be held.
 * The application specific part (handshake request, handshake extension of the host, logging) stays in the
 * application.
 *
 * Transport: network envelope with the internal secret as pre shared key
 * (cOMS/network/NetClient.h). The connection is created on demand and
 * re-created after a failure (e.g. restarted registry host).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_SERVICE_SERVICE_CLIENT_H
#define COMS_NETWORK_SERVICE_SERVICE_CLIENT_H

#include "../../stdlib/Stdlib.h"
#include "../NetClient.cpp"
#include "../../thread/Spinlock.h"
#include "../../utils/StringUtils.h"
#include "../../utils/TimeUtils.h"
#include "ServicePacket.h"

#define SERVICE_CLIENT_CONNECT_TIMEOUT_US (2 * SEC_MICRO)
#define SERVICE_CLIENT_REQUEST_TIMEOUT_US (2 * SEC_MICRO)

struct ServiceClient {
    // Initialized once by the application with its resend buffers from the fixed memory (net_client_init())
    NetClient net;

    uint32 service_id;

    // Heartbeat interval the registry host wants (seconds, handshake response)
    uint32 heartbeat_interval;

    // The handshake operation was accepted on the current connection
    bool ready;

    spinlock32 lock;

    NetSecurity security;

    char host[64];
    uint16 port;
};

/**
 * Prepare the client (the connection is created by the first request)
 *
 * The net client must already be initialized (net_client_init())
 *
 * @param ServiceClient* client Client
 * @param const char*    host   Host of the registry host's internal socket
 * @param uint16         port   Port of the registry host's internal socket
 * @param const byte*    psk    Internal secret (NET_KEY_SIZE bytes)
 *
 * @return byte 0 on success, 1 = invalid host/port
 */
inline
byte service_client_init(
    ServiceClient* const __restrict client,
    const char* const __restrict host,
    uint16 port,
    const byte* const __restrict psk
) NO_EXCEPT
{
    client->service_id = 0;
    client->heartbeat_interval = 0;
    client->ready = false;
    spinlock_init(&client->lock);

    str_copy(client->host, host, (int32) str_length(host, sizeof(client->host) - 1));
    client->port = port;

    memcpy(client->security.psk, psk, sizeof(client->security.psk));
    client->security.has_psk = true;

    if (!client->host[0] || !client->port) {
        return 1;
    }

    return 0;
}

/**
 * Drop the connection, the next request reconnects and handshakes again
 *
 * @param ServiceClient* client Client
 *
 * @return void
 */
inline
void service_client_close(ServiceClient* const __restrict client) NO_EXCEPT
{
    net_client_close(&client->net);
    client->ready = false;
}

/**
 * Send one request and wait for the response (lock must be held)
 *
 * Works on binary payloads: the caller packs the request (<packet>_write()) and unpacks the response
 * (<packet>_read()).
 *
 * @param ServiceClient*    client          Client
 * @param uint8             operation       Operation of the host's internal socket (e.g. ServiceOperation)
 * @param const byte*       payload         Binary request payload
 * @param uint16            payload_size    Payload size
 * @param byte*             response        Output: binary response payload (SERVICE_MAX_PAYLOAD_SIZE bytes)
 * @param int32*            response_size   Output: response payload size
 * @param int16*            status          Output: status of the response (SERVICE_STATUS_OK or a host status)
 *
 * @return bool False on a transport failure (no response), the status is only valid on true
 */
inline
bool service_client_request_locked(
    ServiceClient* const __restrict client,
    uint8 operation,
    const byte* const __restrict payload,
    uint16 payload_size,
    byte* const __restrict response,
    int32* const __restrict response_size,
    int16* const __restrict status
) NO_EXCEPT
{
    *response_size = 0;

    if (!net_client_is_connected(&client->net)) {
        service_client_close(client);

        if (!net_client_open(&client->net, client->host, client->port, &client->security, SERVICE_CLIENT_CONNECT_TIMEOUT_US)) {
            return false;
        }
    }

    NetRequestPayload message;
    message.request_id = net_client_next_id(&client->net);
    message.size = (uint16) net_message_write(
        message.data, NET_MESSAGE_REQUEST, operation, message.request_id, 0, payload, payload_size
    );

    if (!message.size) {
        return false;
    }

    byte reply[NET_MAX_PAYLOAD_SIZE];
    const int32 reply_size = net_client_request(&client->net, &message, reply, SERVICE_CLIENT_REQUEST_TIMEOUT_US);

    if (reply_size < 0) {
        service_client_close(client);

        return false;
    }

    NetMessageHeader header;
    const int32 available = net_message_read(reply, reply_size, &header);
    if (available < 0 || available > (int32) SERVICE_MAX_PAYLOAD_SIZE) {
        service_client_close(client);

        return false;
    }

    // The response must belong to the request
    if (header.type != NET_MESSAGE_RESPONSE || header.operation != operation) {
        *status = SERVICE_STATUS_PROTOCOL_ERROR;

        return true;
    }

    memcpy(response, reply + NET_MESSAGE_HEADER_SIZE, available);
    *response_size = available;
    *status = header.status;

    return true;
}

/**
 * Perform the handshake (lock must be held)
 *
 * On success the client is registered (ready, service_id, heartbeat_interval). The caller unpacks the host
 * specific data of the response (response->extension).
 *
 * @param ServiceClient*                 client   Client
 * @param const ServiceHandshakeRequest* request  Handshake of the server
 * @param ServiceHandshakeResponse*      response Output: handshake response
 *
 * @return bool True if the host accepted the handshake
 */
inline
bool service_client_handshake_locked(
    ServiceClient* const __restrict client,
    const ServiceHandshakeRequest* const __restrict request,
    ServiceHandshakeResponse* const __restrict response
) NO_EXCEPT
{
    client->ready = false;

    byte packet[SERVICE_MAX_PAYLOAD_SIZE];
    const uint16 packet_size = service_handshake_request_write(packet, request);

    byte reply[SERVICE_MAX_PAYLOAD_SIZE];
    int32 reply_size = 0;
    int16 status;

    if (!packet_size
        || !service_client_request_locked(client, SERVICE_OP_HANDSHAKE, packet, packet_size, reply, &reply_size, &status)
        || status != SERVICE_STATUS_OK
        || !service_handshake_response_read(reply, reply_size, response)
    ) {
        return false;
    }

    client->service_id = response->service_id;
    client->heartbeat_interval = response->heartbeat_interval;
    client->ready = response->accepted != 0;

    return client->ready;
}

/**
 * Send a heartbeat so the host keeps the service registered (lock must be held, client must be ready)
 *
 * A failed heartbeat (e.g. the host expired the service or restarted) clears ready, the caller handshakes again.
 *
 * @param ServiceClient* client         Client
 * @param uint32         active_players Active players of the server
 * @param uint8          state          ServiceState
 *
 * @return bool True if the host accepted the heartbeat
 */
inline
bool service_client_heartbeat_locked(
    ServiceClient* const __restrict client,
    uint32 active_players,
    uint8 state
) NO_EXCEPT
{
    ServiceHeartbeatRequest request = {};
    request.active_players = active_players;
    request.state = state;

    byte packet[SERVICE_MAX_PAYLOAD_SIZE];
    const uint16 packet_size = service_heartbeat_request_write(packet, &request);

    byte reply[SERVICE_MAX_PAYLOAD_SIZE];
    int32 reply_size = 0;
    int16 status;

    ServiceHeartbeatResponse response;
    if (!packet_size
        || !service_client_request_locked(client, SERVICE_OP_HEARTBEAT, packet, packet_size, reply, &reply_size, &status)
        || status != SERVICE_STATUS_OK
        || !service_heartbeat_response_read(reply, reply_size, &response)
    ) {
        client->ready = false;

        return false;
    }

    return true;
}

#endif
