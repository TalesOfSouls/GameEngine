/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_COMPONENT_SYSTEM_C
#define COMS_ENTITY_COMPONENT_SYSTEM_C

#include "../stdlib/Stdlib.h"
#include "../memory/ChunkMemory.cpp"
#include "../utils/BitUtils.h"
#include "../stdlib/HashMapT.h"
#include "../log/DebugMemory.h"

#include "EntityComponentSystem.h"
#include "Entity.h"

inline
void ecs_create(
    EntityComponentSystem* ecs,
    BufferMemory* const buf,
    int32 entity_type_count,
    int32 component_type_count
)
{
    ecs->entity_type_count = entity_type_count;
    ecs->entities = (ChunkMemory *) memory_get(buf, sizeof(ChunkMemory) * entity_type_count, ASSUMED_CACHE_LINE_SIZE);

    ecs->component_type_count = component_type_count;
    ecs->components = (ChunkMemory *) memory_get(
        buf,
        sizeof(ChunkMemory) * component_type_count,
        ASSUMED_CACHE_LINE_SIZE
    );
}

inline
void ecs_entity_type_create(ChunkMemory* ec, BufferMemory* const buf, int32 chunk_size, int32 count)
{
    ASSERT_TRUE(chunk_size);

    chunk_init(ec, buf, count, chunk_size, ASSUMED_CACHE_LINE_SIZE);
    //mutex_init(&ec->mtx, NULL);
}

inline
void ecs_component_type_create(ChunkMemory* ec, BufferMemory* const buf, int32 chunk_size, int32 count)
{
    ASSERT_TRUE(chunk_size);

    chunk_init(ec, buf, count, chunk_size, ASSUMED_CACHE_LINE_SIZE);
    //mutex_init(&ec->mtx, NULL);
}

// @bug using 64 as fixed value might be wrong
Entity* ecs_get_entity(EntityComponentSystem* ecs, int32 entity_id)
{
    int32 ecs_type = (entity_id >> 24) & 0xFF;
    int32 raw_id = entity_id & 0x00FFFFFF;

    int32 byte_index = raw_id / 64;
    int32 bit_index = MODULO_2(raw_id, 64);

    return IS_BIT_SET_64_R2L(ecs->entities[ecs_type].free[byte_index], bit_index) ?
        (Entity *) chunk_element_get(&ecs->entities[ecs_type], raw_id)
        : NULL;
}

Entity* ecs_reserve_entity(EntityComponentSystem* ecs, uint32 entity_type)
{
    ChunkMemory* mem = &ecs->entities[entity_type];
    int32 free_entity = chunk_reserve_one(mem);
    if (free_entity < 0) {
        ASSERT_TRUE(free_entity >= 0);
        return NULL;
    }

    Entity* entity = (Entity *) chunk_element_get(mem, free_entity);

    // @todo log entity stats (count, ram, vram)

    return entity;
}

Entity* ecs_insert_entity(
    EntityComponentSystem* __restrict ecs,
    const Entity* __restrict entity_temp,
    int32 entity_type
)
{
    ChunkMemory* mem = &ecs->entities[entity_type];
    int32 free_entity = chunk_reserve_one(mem);
    if (free_entity < 0) {
        ASSERT_TRUE(free_entity >= 0);
        return NULL;
    }

    Entity* entity = (Entity *) chunk_element_get(mem, free_entity);
    memcpy(entity, entity_temp, mem->chunk_size);

    // @todo log entity stats (count, ram, vram)
    //DEBUG_MEMORY_RESERVE((uintptr_t) entity, entity->ram_size);

    return entity;
}

CONSTEXPR void ecs_insert_component()
{

}

#endif