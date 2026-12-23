/**
 * Registry of the servers that announced themselves to a registry host
 *
 * Servers perform the service handshake and send heartbeats (ServicePacket.h, ServiceClient.h).
 * The host uses this registry to e.g.
 *      - build a server list (live player counts) instead of relying on static values
 *      - reject requests for servers that are not running
 *      - know which internal service id belongs to which server
 *
 * A service is bound to the internal connection of its handshake (network
 * envelope). The connection authenticates every packet (pre shared internal
 * secret) and rejects replays, so the registry only maps connection -> service.
 *
 * The registry is not thread safe, the host serializes the access (e.g. a spinlock).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_SERVICE_SERVICE_REGISTRY_H
#define COMS_NETWORK_SERVICE_SERVICE_REGISTRY_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/StringUtils.h"
#include "ServicePacket.h"

// A server that is registered with the registry host
struct ServiceEntry {
    uint32 service_id;
    uint32 server_id;

    // Time of the handshake/last heartbeat
    uint64 last_heartbeat_us;
    uint32 active_players;

    // Internal connection of the last handshake (see NetServer.h)
    uint32 connection_id;

    uint16 capacity;
    uint16 port;

    uint8 type;  // Defined by the application, 0 = unknown
    uint8 group; // Defined by the application (e.g. a region), 0 = none
    uint8 state; // ServiceState
    bool active;

    byte ip[16];

    char name[SERVICE_NAME_LENGTH];
    char host[SERVICE_HOST_LENGTH];
};

struct ServiceRegistry {
    ServiceEntry* services;

    uint32 capacity;
    uint32 count;

    uint32 next_id;
};

/**
 * Initialize the registry
 *
 * @param ServiceRegistry* registry Registry
 * @param ServiceEntry*    services Service memory
 * @param uint32           capacity Amount of services
 *
 * @return void
 */
inline
void service_registry_init(
    ServiceRegistry* const __restrict registry,
    ServiceEntry* const __restrict services,
    uint32 capacity
) NO_EXCEPT
{
    ASSERT_TRUE(capacity > 0);

    registry->services = services;
    registry->capacity = capacity;
    registry->count = 0;
    registry->next_id = 1;

    memset(services, 0, sizeof(ServiceEntry) * capacity);
}

/**
 * Find a service by its internal service id
 *
 * @param ServiceRegistry* registry   Registry
 * @param uint32           service_id Service id
 *
 * @return ServiceEntry* Service or NULL
 */
inline
ServiceEntry* service_registry_find(
    const ServiceRegistry* const __restrict registry,
    uint32 service_id
) NO_EXCEPT
{
    ASSERT_TRUE(service_id);

    for (uint32 i = 0; i < registry->capacity; ++i) {
        ServiceEntry* const service = &registry->services[i];

        if (service->active && service->service_id == service_id) {
            return service;
        }
    }

    return NULL;
}

/**
 * Find a service by its internal connection
 *
 * @param ServiceRegistry* registry      Registry
 * @param uint32           connection_id Connection id
 *
 * @return ServiceEntry* Service or NULL
 */
inline
ServiceEntry* service_registry_find_by_connection(
    const ServiceRegistry* const __restrict registry,
    uint32 connection_id
) NO_EXCEPT
{
    ASSERT_TRUE(connection_id);

    for (uint32 i = 0; i < registry->capacity; ++i) {
        ServiceEntry* const service = &registry->services[i];

        if (service->active && service->connection_id == connection_id) {
            return service;
        }
    }

    return NULL;
}

/**
 * Find a service by the database server id
 *
 * @param ServiceRegistry* registry  Registry
 * @param uint32           server_id Database server id
 *
 * @return ServiceEntry* Service or NULL
 */
inline
ServiceEntry* service_registry_find_by_server(
    const ServiceRegistry* const __restrict registry,
    uint32 server_id
) NO_EXCEPT
{
    // 0 = the service has no database server id (e.g. the ChatServer) -> never matches
    if (!server_id) {
        return NULL;
    }

    for (uint32 i = 0; i < registry->capacity; ++i) {
        ServiceEntry* const service = &registry->services[i];

        if (service->active && service->server_id == server_id) {
            return service;
        }
    }

    return NULL;
}

/**
 * Register or refresh a service
 *
 * If a service with the same database server id is already active (e.g. after
 * a restart) the existing entry is reused so the internal service id stays
 * stable.
 *
 * @param ServiceRegistry*               registry      Registry
 * @param const ServiceHandshakeRequest* request       Handshake
 * @param const byte*                    ip            Service ip (16 bytes), optional
 * @param uint32                         connection_id Internal connection of the handshake
 * @param uint64                         now_us        Monotonic time from time_mu()
 *
 * @return ServiceEntry* Registered service or NULL if the registry is full
 */
inline
ServiceEntry* service_registry_register(
    ServiceRegistry* const __restrict registry,
    const ServiceHandshakeRequest* const __restrict request,
    const byte* const __restrict ip,
    uint32 connection_id,
    uint64 now_us
) NO_EXCEPT
{
    // Services without a database server id (0) always get a new entry
    ServiceEntry* service = request->server_id
        ? service_registry_find_by_server(registry, request->server_id)
        : NULL;

    if (!service) {
        for (uint32 i = 0; i < registry->capacity; ++i) {
            if (!registry->services[i].active) {
                service = &registry->services[i];
                break;
            }
        }
    }

    if (!service) {
        return NULL;
    }

    if (!service->active) {
        ZERO_PTR(service);
        service->active = true;
        service->service_id = registry->next_id;

        ++registry->next_id;
        if (!registry->next_id) {
            registry->next_id = 1;
        }

        ++registry->count;
    }

    service->server_id = request->server_id;
    service->type = request->service_type;
    service->group = request->group;
    service->capacity = request->capacity;
    service->port = request->port;
    service->state = SERVICE_STATE_ONLINE;
    service->last_heartbeat_us = now_us;

    // A restarted server has a new connection, the old one is not accepted anymore
    service->connection_id = connection_id;

    if (ip) {
        memcpy(service->ip, ip, 16);
    }

    str_copy(service->name, request->name);
    str_copy(service->host, request->host);

    return service;
}

/**
 * Update the heartbeat of a service
 *
 * @param ServiceRegistry* registry   Registry
 * @param uint32           service_id Service id
 * @param uint32           players    Active players
 * @param uint8            state      ServiceState
 * @param uint64           now_us     Monotonic time from time_mu()
 *
 * @return bool True if the service exists
 */
inline
bool service_registry_heartbeat(
    ServiceRegistry* const __restrict registry,
    uint32 service_id,
    uint32 players,
    uint8 state,
    uint64 now_us
) NO_EXCEPT
{
    ServiceEntry* const service = service_registry_find(registry, service_id);
    if (!service) {
        return false;
    }

    service->active_players = players;
    service->state = state;
    service->last_heartbeat_us = now_us;

    return true;
}

/**
 * Remove services that did not heartbeat in time
 *
 * @param ServiceRegistry* registry   Registry
 * @param uint64           now_us     Monotonic time from time_mu()
 * @param uint64           timeout_us Time without heartbeat before removal (microseconds)
 *
 * @return uint32 Amount of removed services
 */
inline
uint32 service_registry_expire(
    ServiceRegistry* const __restrict registry,
    uint64 now_us,
    uint64 timeout_us
) NO_EXCEPT
{
    uint32 expired = 0;

    for (uint32 i = 0; i < registry->capacity; ++i) {
        ServiceEntry* const service = &registry->services[i];

        if (service->active && now_us - service->last_heartbeat_us >= timeout_us) {
            service->active = false;
            ++expired;

            if (registry->count) {
                --registry->count;
            }
        }
    }

    return expired;
}

/**
 * Sum of all active players
 *
 * @param ServiceRegistry* registry Registry
 *
 * @return uint32 Active players
 */
inline
uint32 service_registry_player_count(const ServiceRegistry* const __restrict registry) NO_EXCEPT
{
    uint32 players = 0;

    for (uint32 i = 0; i < registry->capacity; ++i) {
        if (registry->services[i].active) {
            players += registry->services[i].active_players;
        }
    }

    return players;
}

#endif
