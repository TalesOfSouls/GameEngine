/**
 * Packet struct <-> binary payload of a message
 *
 * Every packet struct has its own net_packet_write()/net_packet_read() overloads for the bit packing of its members,
 * the functions of this file are the same for all packets.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_PACKET_NET_PAYLOAD_H
#define COMS_NETWORK_PACKET_NET_PAYLOAD_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/BitUtils.h"
#include "NetMessage.h"

/**
 * Bit packs a packet struct
 *
 * @param byte*    out      Output (capacity bytes)
 * @param const T* packet   Packet
 * @param uint32   capacity Size of the output
 *
 * @return uint16 Packed size, 0 if the packet doesn't fit or has invalid values
 */
template <typename T>
inline
uint16 net_payload_write(
    byte* const __restrict out,
    const T* const __restrict packet,
    uint32 capacity = NET_MAX_MESSAGE_SIZE
) NO_EXCEPT
{
    BitWriter writer;
    bit_writer_init(&writer, out, capacity);

    return net_packet_write(&writer, packet) ? (uint16) bit_writer_flush(&writer) : 0;
}

/**
 * Unpacks a packet struct
 *
 * @param const byte* in     Packed data
 * @param int32       size   Size of the packed data (< 0 = invalid message)
 * @param T*          packet Output: packet (zero filled if the function fails)
 *
 * @return bool False if the data is truncated, has invalid values or more data than the packet
 */
template <typename T>
inline
bool net_payload_read(const byte* const __restrict in, int32 size, T* const __restrict packet) NO_EXCEPT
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
