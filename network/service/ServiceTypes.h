/**
 * Shared definitions of the service protocol (server to server)
 *
 * A server announces itself to a registry host on the internal socket of the host: one handshake, then
 * heartbeats (see ServicePacket.h, ServiceRegistry.h, ServiceClient.h).
 * The internal socket uses the network envelope with a pre shared key (NetConnection.h): only servers that know
 * the key can connect, every packet is encrypted and authenticated and replayed packets are dropped by the envelope.
 *
 * Application specific parts are defined by the application:
 *      - the service types (handshake service_type, ServiceEntry.type), 0 = unknown
 *      - the meaning of the group (handshake group, ServiceEntry.group), e.g. a region
 *      - the handshake extension (host specific data of the handshake response)
 *
 * The operations of this protocol share the operation range of the host's internal socket,
 * the host must not use SERVICE_OP_* values for its own operations.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_SERVICE_SERVICE_TYPES_H
#define COMS_NETWORK_SERVICE_SERVICE_TYPES_H

#include "../../stdlib/Stdlib.h"
#include "../packet/NetMessage.h"

// Fixed field sizes of the wire format
#define SERVICE_NAME_LENGTH 32
#define SERVICE_HOST_LENGTH 46

// Max. size of the host specific data of the handshake response (ServiceHandshakeResponse.extension)
#define SERVICE_HANDSHAKE_EXTENSION_SIZE 64

// Max. size of a request/response struct (one datagram, see NetMessage.h)
#define SERVICE_MAX_PAYLOAD_SIZE NET_MAX_MESSAGE_SIZE

/**
 * Operations (NetMessageHeader.operation on the internal socket of the registry host)
 */
enum ServiceOperation : uint8 {
    SERVICE_OP_HANDSHAKE = 128,
    SERVICE_OP_HEARTBEAT = 129,
};

/**
 * Status codes of the service operations (NetMessageHeader.status)
 *
 * The host may answer with its own codes, the values below must have the same meaning there.
 * A service only distinguishes SERVICE_STATUS_OK from everything else: any other status ends the registration and
 * the next heartbeat handshakes again.
 */
enum ServiceStatus : int16 {
    SERVICE_STATUS_OK = 0,
    SERVICE_STATUS_FAILURE = -1,
    SERVICE_STATUS_PROTOCOL_ERROR = -21,
};

/**
 * Server states (heartbeat state, ServiceEntry.state)
 */
enum ServiceState : uint8 {
    SERVICE_STATE_OFFLINE = 1,
    SERVICE_STATE_ONLINE = 2,
    SERVICE_STATE_MAINTENANCE = 3,
    SERVICE_STATE_SHUTDOWN = 4,
    SERVICE_STATE_HIDDEN = 5,
};

#endif
