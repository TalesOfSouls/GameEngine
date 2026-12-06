/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_PACKET_MOB_PLAYER_INFO_H
#define COMS_NETWORK_PACKET_MOB_PLAYER_INFO_H

#include "../../../../stdlib/Stdlib.h"
#include "../../../../utils/BitUtils.h"
#include "../MobInfoPacket.h"

/**
 * Player looks (name, title, customization, equipment), sent when a player
 * becomes visible or changes its looks (PACKET_TYPE_MOB_LOOKS)
 *
 * Strings are only sent with their used length, empty equipment slots cost 1 bit.
 *
 *      field               bits                    unpacked
 *      mob_id, chunk       64                      64
 *      name                5 + 8 * length          256
 *      title               4 + 8 * length          128
 *      xp, scale, weight   8 + 4 + 4               24
 *      level/health/res.   3 x 7                   24
 *      body                2 + 5                   16
 *      race                4                       8
 *      face/hair/beard     5 + 6 + 5 + 5           32
 *      eye                 5 + 5                   16
 *      scars               5 + 5                   16
 *      tattoo              6 + 5                   16
 *      transmog            14 x 29                 14 x 64
 *      equipment           14 x (1 [+ 32])         14 x 32
 *      ----------------------------------------------------
 *      fully equipped, 6 character name, no title: 1096 bits (137 bytes) instead of 244 bytes
 */

#define PLAYER_NAME_LENGTH 32
#define PLAYER_TITLE_LENGTH 16
#define PLAYER_EQUIPMENT_SLOTS 14

struct PlayerTransmog {
    // 32 colors each
    uint8 primary_color;
    uint8 secondary_color;
    uint8 tertiary_color;

    // 512 effects
    uint16 effect;
    uint8 effect_color;
};

inline
bool net_packet_write(BitWriter* const __restrict writer, const PlayerTransmog* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->primary_color, 5);
    bit_write_uint(writer, msg->secondary_color, 5);
    bit_write_uint(writer, msg->tertiary_color, 5);
    bit_write_uint(writer, msg->effect, 9);
    bit_write_uint(writer, msg->effect_color, 5);

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, PlayerTransmog* const __restrict msg) NO_EXCEPT
{
    msg->primary_color = (uint8) bit_read(reader, 5);
    msg->secondary_color = (uint8) bit_read(reader, 5);
    msg->tertiary_color = (uint8) bit_read(reader, 5);
    msg->effect = (uint16) bit_read(reader, 9);
    msg->effect_color = (uint8) bit_read(reader, 5);

    return !reader->overflow;
}

struct PlayerInfo {
    uint32 mob_id;
    uint32 chunk;

    char name[PLAYER_NAME_LENGTH];
    char title[PLAYER_TITLE_LENGTH];

    uint8 xp;
    int8 scale;
    int8 weight;

    uint8 level;
    uint8 health;
    uint8 resource;

    uint8 body_type;
    uint8 body_color;

    uint8 race;         // 16
    uint8 face_type;    // 32
    uint8 hair_style;   // 64
    uint8 hair_color;   // 32
    uint8 beard_style;  // 32
    uint8 eye_style;    // 32
    uint8 eye_color;    // 32
    uint8 face_scar;    // 32
    uint8 body_scar;    // 32
    uint8 tattoo;       // 64
    uint8 tattoo_color; // 32

    PlayerTransmog transmog[PLAYER_EQUIPMENT_SLOTS];

    // Item ids, 0 = empty slot
    uint32 equipment[PLAYER_EQUIPMENT_SLOTS];
};

inline
bool net_packet_write(BitWriter* const __restrict writer, const PlayerInfo* const __restrict msg) NO_EXCEPT
{
    bit_write_uint(writer, msg->mob_id, 32);
    bit_write_uint(writer, msg->chunk, 32);
    bit_write_string(writer, msg->name, PLAYER_NAME_LENGTH);
    bit_write_string(writer, msg->title, PLAYER_TITLE_LENGTH);

    bit_write_uint(writer, msg->xp, 8);
    bit_write_int_range(writer, msg->scale, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    bit_write_int_range(writer, msg->weight, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);

    bit_write_uint(writer, msg->level, MOB_STAT_BITS);
    bit_write_uint(writer, msg->health, MOB_STAT_BITS);
    bit_write_uint(writer, msg->resource, MOB_STAT_BITS);

    bit_write_uint(writer, msg->body_type, MOB_BODY_TYPE_BITS);
    bit_write_uint(writer, msg->body_color, MOB_COLOR_BITS);

    bit_write_uint(writer, msg->race, 4);
    bit_write_uint(writer, msg->face_type, 5);
    bit_write_uint(writer, msg->hair_style, 6);
    bit_write_uint(writer, msg->hair_color, 5);
    bit_write_uint(writer, msg->beard_style, 5);
    bit_write_uint(writer, msg->eye_style, 5);
    bit_write_uint(writer, msg->eye_color, 5);
    bit_write_uint(writer, msg->face_scar, 5);
    bit_write_uint(writer, msg->body_scar, 5);
    bit_write_uint(writer, msg->tattoo, 6);
    bit_write_uint(writer, msg->tattoo_color, 5);

    for (int32 i = 0; i < PLAYER_EQUIPMENT_SLOTS; ++i) {
        net_packet_write(writer, &msg->transmog[i]);
    }

    // Empty slots only send the equipped bit
    for (int32 i = 0; i < PLAYER_EQUIPMENT_SLOTS; ++i) {
        // writing a bool as a bit
        bit_write(writer, (int32) (msg->equipment[i] != 0), 1);

        if (msg->equipment[i]) {
            bit_write_uint(writer, msg->equipment[i], 32);
        }
    }

    return !writer->overflow;
}

inline
bool net_packet_read(BitReader* const __restrict reader, PlayerInfo* const __restrict msg) NO_EXCEPT
{
    msg->mob_id = bit_read(reader, 32);
    msg->chunk = bit_read(reader, 32);
    bit_read_string(reader, msg->name, PLAYER_NAME_LENGTH);
    bit_read_string(reader, msg->title, PLAYER_TITLE_LENGTH);

    msg->xp = (uint8) bit_read(reader, 8);
    msg->scale = (int8) bit_read_int_range(reader, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);
    msg->weight = (int8) bit_read_int_range(reader, -MOB_SIZE_FACTOR_MAX, MOB_SIZE_FACTOR_MAX);

    msg->level = (uint8) bit_read(reader, MOB_STAT_BITS);
    msg->health = (uint8) bit_read(reader, MOB_STAT_BITS);
    msg->resource = (uint8) bit_read(reader, MOB_STAT_BITS);

    msg->body_type = (uint8) bit_read(reader, MOB_BODY_TYPE_BITS);
    msg->body_color = (uint8) bit_read(reader, MOB_COLOR_BITS);

    msg->race = (uint8) bit_read(reader, 4);
    msg->face_type = (uint8) bit_read(reader, 5);
    msg->hair_style = (uint8) bit_read(reader, 6);
    msg->hair_color = (uint8) bit_read(reader, 5);
    msg->beard_style = (uint8) bit_read(reader, 5);
    msg->eye_style = (uint8) bit_read(reader, 5);
    msg->eye_color = (uint8) bit_read(reader, 5);
    msg->face_scar = (uint8) bit_read(reader, 5);
    msg->body_scar = (uint8) bit_read(reader, 5);
    msg->tattoo = (uint8) bit_read(reader, 6);
    msg->tattoo_color = (uint8) bit_read(reader, 5);

    for (int32 i = 0; i < PLAYER_EQUIPMENT_SLOTS; ++i) {
        net_packet_read(reader, &msg->transmog[i]);
    }

    for (int32 i = 0; i < PLAYER_EQUIPMENT_SLOTS; ++i) {
        msg->equipment[i] = bit_read(reader, 1) != 0 ? bit_read(reader, 32) : 0;
    }

    return !reader->overflow;
}

#endif
