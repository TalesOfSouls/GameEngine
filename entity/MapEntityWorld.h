/**
 * Living entities of a map (monsters, NPCs, ...)
 *
 * A placed object (MapObject) is only the spawn definition: type, spawn transform + custom state (parameters).
 * Objects whose type has a brain get a runtime entity:
 *
 *      MapEntityWorld      runtime entities, synchronized with the objects (spawn, respawn, despawn)
 *      MapEntity           generic runtime part of every living entity: transform, animator + the position of its brain memory
 *      brain memory        runtime data of the brain (its own struct, e.g. state machine state, timers, targets, paths)
 *                          The brain declares the size (EntityBrain::memory_size) -> complex brains don't enlarge simple
 *                          entities and the generic struct never needs brain specific fields
 *      EntityBrain         behavior, runs every update tick. It moves the entity + requests animation slots
 *
 * The app defines the brains, which object type has which brain and gives the brains access to its own data
 * (EntityBrainContext::app). The runtime state is not saved, the entities start again at their spawn point.
 *
 * There is no fixed number of entities, only the size of the memory of the world limits them:
 *
 *      [entities -->        free        <-- brain memory]      2 buffers, the synchronization writes into the other one
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_MAP_ENTITY_WORLD_H
#define COMS_ENTITY_MAP_ENTITY_WORLD_H

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../object/MapObject.h"
#include "../animation/SlotAnimator.h"
#include "EntityProperty.h"
#include <math.h>

#define MAP_ENTITY_MEMORY_ALIGNMENT 16

// MapEntity::memory_offset of a brain without memory
#define MAP_ENTITY_MEMORY_NONE UINT32_MAX

// Max. time step of the brains [s] (hitches, debugger breaks)
#define MAP_ENTITY_DT_MAX 0.1f

struct MapEntity {
    // Object this entity was spawned from
    uint64 object_id;
    int32 object_slot;

    // MapObject::type
    uint32 type;

    // Runtime data of the brain: offset into the active buffer of the world, EntityBrain::memory_size bytes
    uint32 memory_offset;

    // Spawn transform (= transform of the object)
    f32 home[3];
    f32 home_rotation[4];

    // Current transform (rotation = yaw around y)
    f32 position[3];
    f32 yaw;

    // Movement by the player since the spawn (x, z), for brains that calculate their positions from the spawn point
    f32 push[2];

    // Pushed since the last path search, the entity can be next to its path
    bool is_pushed;

    SlotAnimator animator;

    // Sound that starts in this tick (id defined by the app, 0 = none), played by the caller of the update
    uint16 sound;
    f32 sound_volume;
    f32 sound_distance;
};

struct EntityBrainContext {
    // Object of the entity
    const MapObject* object;

    // Complete custom state of the object
    const byte* state;

    // Position of the player (feet)
    f32 player[3];

    // Time step [s], 0 while an entity is spawned
    f32 dt;

    // Data of the app, e.g. its map (MapEntitySource::app)
    void* app;
};

// memory = runtime data of the brain (zeroed before spawn)
typedef void (*EntityBrainSpawnFunc)(MapEntity* entity, void* memory, const EntityBrainContext* ctx);
typedef void (*EntityBrainUpdateFunc)(MapEntity* entity, void* memory, const EntityBrainContext* ctx);

struct EntityBrain {
    const char* name;

    // Entity class the brain reads its parameters from
    const EntityClass* entity_class;

    // Bytes of the runtime data per entity (sizeof of the brain struct)
    uint32 memory_size;

    EntityBrainSpawnFunc spawn;
    EntityBrainUpdateFunc update;
};

// Brain of an object type, NULL = static object
typedef const EntityBrain* (*EntityBrainGetFunc)(const void* app, uint32 type);

// Objects the entities are spawned from
// Created for every call, the world never stores it (the function can move if a library is reloaded)
struct MapEntitySource {
    // Object slots, id 0 = free slot. An object never changes its slot while it exists
    const MapObject* objects;
    int32 count;

    // Has to change with every change of the objects
    uint32 version;

    EntityBrainGetFunc brain_get;
    void* app;
};

struct MapEntityWorld {
    int32 count;

    // Start of the active buffer, changes with every synchronization
    MapEntity* entities;

    // Entity index per object slot, -1 = the object is not a living entity
    int32* of_slot;
    int32 slot_count;

    // Object version of the last synchronization
    uint32 objects_version;
    bool is_synced;

    // Entities from the start, brain memory from the end
    int32 buffer_active;
    uint32 buffer_size;
    byte* buffers[2];
};

/**
 * Initializes an empty entity world
 *
 * @param MapEntityWorld*   world       World
 * @param byte*             memory      Memory (64 byte aligned)
 * @param size_t            size        Size of the memory, limits the number of entities
 * @param int32             slot_count  Max. number of object slots
 *
 * @return void
 */
inline
void map_entity_world_init(
    MapEntityWorld* const __restrict world,
    byte* const __restrict memory,
    size_t size,
    int32 slot_count
) NO_EXCEPT
{
    const size_t slot_size = ALIGN_UP(sizeof(int32) * slot_count, 64);
    ASSERT_TRUE(size > slot_size && ((size - slot_size) >> div_pow2(2)) < UINT32_MAX);

    *world = {};
    world->of_slot = (int32 *) memory;
    world->slot_count = slot_count;
    for (int32 i = 0; i < slot_count; ++i) {
        world->of_slot[i] = -1;
    }

    world->buffer_size = (uint32) ((size - slot_size) >> div_pow2(2)) & ~63U;
    world->buffers[0] = memory + slot_size;
    world->buffers[1] = world->buffers[0] + world->buffer_size;
    world->entities = (MapEntity *) world->buffers[0];
}

/**
 * Brain memory of an entity
 *
 * @param MapEntityWorld*   world   World
 * @param const MapEntity*  entity  Entity
 *
 * @return void* NULL if the brain doesn't need memory
 */
FORCE_INLINE
void* map_entity_memory(MapEntityWorld* const world, const MapEntity* const entity) NO_EXCEPT
{
    return entity->memory_offset != MAP_ENTITY_MEMORY_NONE
        ? world->buffers[world->buffer_active] + entity->memory_offset
        : NULL;
}

/**
 * Living entity of an object slot
 *
 * @param const MapEntityWorld* world   World
 * @param int32                 slot    Object slot
 *
 * @return const MapEntity* NULL = static object
 */
FORCE_INLINE
const MapEntity* map_entity_of_slot(const MapEntityWorld* const world, int32 slot) NO_EXCEPT
{
    return slot >= 0 && slot < world->slot_count && world->of_slot[slot] >= 0
        ? &world->entities[world->of_slot[slot]]
        : NULL;
}

/**
 * (Re-)spawns an entity at the transform of its object
 *
 * @param MapEntity*                entity  Entity
 * @param void*                     memory  Brain memory of the entity, NULL if the brain needs none
 * @param const EntityBrain*        brain   Brain
 * @param const MapObject*          object  Object
 * @param void*                     app     Data of the app
 *
 * @return void
 */
inline
void map_entity_spawn(
    MapEntity* const entity, void* const memory,
    const EntityBrain* const brain, const MapObject* const object, void* const app
) NO_EXCEPT
{
    memset(&entity->animator, 0, sizeof(entity->animator));

    memcpy(entity->home, object->position, sizeof(entity->home));
    memcpy(entity->home_rotation, object->rotation, sizeof(entity->home_rotation));
    memcpy(entity->position, object->position, sizeof(entity->position));
    entity->yaw = object_yaw_from_rotation(object->rotation);
    entity->push[0] = 0.0f;
    entity->push[1] = 0.0f;
    entity->is_pushed = false;

    if (memory) {
        memset(memory, 0, brain->memory_size);
    }

    if (brain->spawn) {
        byte state[ENTITY_STATE_MAX];
        entity_state_get(brain->entity_class, object->properties, object->property_size, state);

        EntityBrainContext ctx = {};
        ctx.object = object;
        ctx.state = state;
        ctx.app = app;
        brain->spawn(entity, memory, &ctx);
    }

    // Spawned during a running crossfade -> no fade
    entity->animator.prev_slot = 0;
    entity->animator.blend = 1.0f;
}

/**
 * Synchronizes the entities with the objects (only if the objects changed)
 *      new object with a brain     -> spawn
 *      moved/rotated object        -> respawn at the new transform
 *      removed object              -> despawn
 *      changed parameters          -> the brain reads them every tick (no respawn)
 *
 * @param MapEntityWorld*           world   World
 * @param const MapEntitySource*    source  Objects
 *
 * @return void
 */
inline
void map_entity_world_sync(
    MapEntityWorld* const __restrict world,
    const MapEntitySource* const __restrict source
) NO_EXCEPT
{
    if (world->is_synced && world->objects_version == source->version) {
        return;
    }

    ASSERT_TRUE(source->count <= world->slot_count);
    world->is_synced = true;
    world->objects_version = source->version;

    // Everything is written into the other buffer -> removed entities leave no holes
    const byte* const previous_buffer = world->buffers[world->buffer_active];
    const MapEntity* const previous = (const MapEntity *) previous_buffer;
    const int32 previous_count = world->count;

    world->buffer_active ^= 1;
    byte* const buffer = world->buffers[world->buffer_active];
    world->entities = (MapEntity *) buffer;
    world->count = 0;

    uint32 memory_start = world->buffer_size;
    int32 missing = 0;

    for (int32 i = 0; i < world->slot_count; ++i) {
        const int32 old = world->of_slot[i];
        world->of_slot[i] = -1;

        if (i >= source->count || !source->objects[i].id) {
            continue;
        }

        const MapObject* const object = &source->objects[i];
        const EntityBrain* const brain = source->brain_get(source->app, object->type);
        if (!brain) {
            continue;
        }

        // Free space between the entities and the brain memory
        const size_t entities_end = sizeof(MapEntity) * (size_t) (world->count + 1);
        if (entities_end + ALIGN_UP((size_t) brain->memory_size, MAP_ENTITY_MEMORY_ALIGNMENT) > memory_start) {
            ++missing;
            continue;
        }

        uint32 offset = MAP_ENTITY_MEMORY_NONE;
        if (brain->memory_size) {
            memory_start -= (uint32) ALIGN_UP((size_t) brain->memory_size, MAP_ENTITY_MEMORY_ALIGNMENT);
            offset = memory_start;
        }
        byte* const entity_memory = offset != MAP_ENTITY_MEMORY_NONE ? buffer + offset : NULL;

        MapEntity* const entity = &world->entities[world->count];
        world->of_slot[i] = world->count;
        ++world->count;

        if (old >= 0 && old < previous_count
            && previous[old].object_id == object->id
            && previous[old].type == object->type
        ) {
            *entity = previous[old];
            entity->memory_offset = offset;

            // Keep the runtime data of the brain
            if (entity_memory && previous[old].memory_offset != MAP_ENTITY_MEMORY_NONE) {
                memcpy(entity_memory, previous_buffer + previous[old].memory_offset, brain->memory_size);
            }

            // Moved/rotated (e.g. undo) -> respawn
            if (memcmp(entity->home, object->position, sizeof(entity->home)) != 0
                || memcmp(entity->home_rotation, object->rotation, sizeof(entity->home_rotation)) != 0
            ) {
                map_entity_spawn(entity, entity_memory, brain, object, source->app);
            }

            continue;
        }

        ZERO_PTR(entity);
        entity->object_id = object->id;
        entity->object_slot = i;
        entity->type = object->type;
        entity->memory_offset = offset;

        map_entity_spawn(entity, entity_memory, brain, object, source->app);
    }

    if (missing) {
        LOG_1("[ERROR] Entities: the memory is full, %d objects are not spawned", missing);
    }
}

/**
 * Runs the brains + animators of all entities (every tick)
 *
 * @param MapEntityWorld*           world   World
 * @param const MapEntitySource*    source  Objects
 * @param const f32*                player  Position of the player (feet)
 * @param f32                       dt      Time step [s]
 *
 * @return void
 */
inline
void map_entity_world_update(
    MapEntityWorld* const __restrict world,
    const MapEntitySource* const __restrict source,
    const f32* const __restrict player,
    f32 dt
) NO_EXCEPT
{
    map_entity_world_sync(world, source);

    dt = oms_clamp(dt, 0.0f, MAP_ENTITY_DT_MAX);
    if (dt <= 0.0f) {
        return;
    }

    for (int32 i = 0; i < world->count; ++i) {
        MapEntity* const entity = &world->entities[i];
        const MapObject* const object = &source->objects[entity->object_slot];

        const EntityBrain* const brain = source->brain_get(source->app, object->type);
        if (!brain) {
            continue;
        }

        // Parameters of the entity, they can change at any time
        byte state[ENTITY_STATE_MAX];
        entity_state_get(brain->entity_class, object->properties, object->property_size, state);

        EntityBrainContext ctx;
        ctx.object = object;
        ctx.state = state;
        memcpy(ctx.player, player, sizeof(ctx.player));
        ctx.dt = dt;
        ctx.app = source->app;

        entity->sound = 0;
        if (brain->update) {
            brain->update(entity, map_entity_memory(world, entity), &ctx);
        }

        slot_animator_tick(&entity->animator, dt);
    }
}

/**
 * Starts the behavior of an object from the beginning
 *
 * @param MapEntityWorld*           world   World
 * @param const MapEntitySource*    source  Objects
 * @param int32                     slot    Object slot
 *
 * @return void
 */
inline
void map_entity_restart(
    MapEntityWorld* const __restrict world,
    const MapEntitySource* const __restrict source,
    int32 slot
) NO_EXCEPT
{
    if (slot < 0 || slot >= source->count || world->of_slot[slot] < 0) {
        return;
    }

    MapEntity* const entity = &world->entities[world->of_slot[slot]];
    const MapObject* const object = &source->objects[slot];
    const EntityBrain* const brain = source->brain_get(source->app, object->type);
    if (brain && entity->object_id == object->id) {
        map_entity_spawn(entity, map_entity_memory(world, entity), brain, object, source->app);
    }
}

/**
 * Moves the origin of the coordinates (the objects are moved by their owner)
 *
 * @param MapEntityWorld*   world   World
 * @param f32               dx      New origin (x)
 * @param f32               dz      New origin (z)
 *
 * @return void
 */
inline
void map_entity_world_shift(MapEntityWorld* const world, f32 dx, f32 dz) NO_EXCEPT
{
    for (int32 i = 0; i < world->count; ++i) {
        MapEntity* const entity = &world->entities[i];
        entity->home[0] -= dx;
        entity->home[2] -= dz;
        entity->position[0] -= dx;
        entity->position[2] -= dz;
    }
}

/**
 * Moves an entity that was pushed by the player
 *
 * @param MapEntity*    entity  Entity
 * @param const f32*    pushed  Movement (x, y, z)
 *
 * @return void
 */
inline
void map_entity_push(MapEntity* const __restrict entity, const f32* const __restrict pushed) NO_EXCEPT
{
    entity->position[0] += pushed[0];
    entity->position[1] += pushed[1];
    entity->position[2] += pushed[2];
    entity->push[0] += pushed[0];
    entity->push[1] += pushed[2];
    entity->is_pushed = true;
}

/**
 * Turns an entity towards a direction
 *
 * @param MapEntity*    entity  Entity
 * @param f32           yaw     Direction [rad]
 * @param f32           max     Max. rotation in this step [rad]
 *
 * @return bool true = the entity looks into the direction
 */
inline
bool map_entity_turn(MapEntity* const entity, f32 yaw, f32 max) NO_EXCEPT
{
    // Shorter way
    f32 difference = fmodf(yaw - entity->yaw, OMS_TWO_PI_F32);
    if (difference > OMS_PI_F32) {
        difference -= OMS_TWO_PI_F32;
    } else if (difference < -OMS_PI_F32) {
        difference += OMS_TWO_PI_F32;
    }

    if (fabsf(difference) <= max) {
        entity->yaw = yaw;

        return true;
    }

    entity->yaw += difference > 0.0f ? max : -max;

    return false;
}

/**
 * Turns an entity towards a position
 *
 * @param MapEntity*    entity      Entity
 * @param const f32*    position    Position
 * @param f32           max         Max. rotation in this step [rad]
 *
 * @return bool true = the entity looks at the position
 */
inline
bool map_entity_look_at(MapEntity* const __restrict entity, const f32* const __restrict position, f32 max) NO_EXCEPT
{
    const f32 x = position[0] - entity->position[0];
    const f32 z = position[2] - entity->position[2];

    // The direction to a position directly above or below isn't defined
    return x * x + z * z < 0.0001f || map_entity_turn(entity, atan2f(x, z), max);
}

/**
 * Render animation state of an entity
 *
 * @param const MapEntity*      entity  Entity
 * @param SlotAnimationState*   out     Output
 *
 * @return void
 */
FORCE_INLINE
void map_entity_animation(const MapEntity* const __restrict entity, SlotAnimationState* const __restrict out) NO_EXCEPT
{
    out->slot = entity->animator.slot;
    out->time = entity->animator.time;
    out->prev_slot = entity->animator.prev_slot;
    out->prev_time = entity->animator.prev_time;
    out->blend = entity->animator.blend;
}

#endif
