/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_PACKET_MOB_INFO_H
#define COMS_NETWORK_PACKET_MOB_INFO_H

#include "../../../stdlib/Stdlib.h"
#include "../../../utils/BitUtils.h"

/**
 * Mob info (level, health, size, body), sent when it changes
 *
 *      field       bits    unpacked
 *      mob_id      32      32
 *      mob_type    8       8
 *      chunk       32      32
 *      level       7       8
 *      health      7       8
 *      resource    7       8
 *      xp          8       8
 *      scale       4       8       [-7, 7]
 *      weight      4       8       [-7, 7]
 *      body_type   2       8       4 types
 *      skin_color  5       8       32 colors
 *      ------------------------------
 *      total       116 bits (15 bytes) instead of 20 bytes
 */

#define MOB_STAT_BITS 7
#define MOB_SIZE_FACTOR_MAX 7
#define MOB_BODY_TYPE_BITS 2
#define MOB_COLOR_BITS 5

struct MobInfo {
    uint32 mob_id;
    uint8 mob_type;
    uint32 chunk;

    // 0 - 127
    uint8 level;
    uint8 health;
    uint8 resource;
    uint8 xp;

    // [-MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX]
    int8 scale;
    int8 weight;

    uint8 body_type;
    uint8 skin_color;
};

inline
bool net_packet_write(BitWriter* const __restrict writer, const MobInfo* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->mob_id, 32);
    bit_write_uint(writer, msg->mob_type, 8);
    bit_write_uint(writer, msg->chunk, 32);
    bit_write_uint(writer, msg->level, MOB_STAT_BITS);
    bit_write_uint(writer, msg->health, MOB_STAT_BITS);
    bit_write_uint(writer, msg->resource, MOB_STAT_BITS);
    bit_write_uint(writer, msg->xp, 8);
    bit_write_int_range(writer, msg->scale, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    bit_write_int_range(writer, msg->weight, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    bit_write_uint(writer, msg->body_type, MOB_BODY_TYPE_BITS);
    bit_write_uint(writer, msg->skin_color, MOB_COLOR_BITS);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, MobInfo* const __restrict msg) NO_EXCEPT
{
    msg->mob_id = bit_read(reader, 32);
    msg->mob_type = (uint8) bit_read(reader, 8);
    msg->chunk = bit_read(reader, 32);
    msg->level = (uint8) bit_read(reader, MOB_STAT_BITS);
    msg->health = (uint8) bit_read(reader, MOB_STAT_BITS);
    msg->resource = (uint8) bit_read(reader, MOB_STAT_BITS);
    msg->xp = (uint8) bit_read(reader, 8);
    msg->scale = (int8) bit_read_int_range(reader, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    msg->weight = (int8) bit_read_int_range(reader, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    msg->body_type = (uint8) bit_read(reader, MOB_BODY_TYPE_BITS);
    msg->skin_color = (uint8) bit_read(reader, MOB_COLOR_BITS);

    return !reader->overflow;
}

#endif
