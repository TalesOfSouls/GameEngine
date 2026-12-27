#include "../TestFramework.h"
#include "../../entity/MapEntityWorld.h"

/**
 * Tests for living entities: spawn, respawn, brain memory, limit of the memory
 */

struct MapEntityTestState {
    f32 speed;
};

struct MapEntityTestData {
    int32 ticks;
    byte filler[60];
};

static const EntityProperty MAP_ENTITY_TEST_PROPERTIES[] = {
    {"Speed", ENTITY_PROPERTY_F32, offsetof(MapEntityTestState, speed), 0.0f, 10.0f},
};

static void map_entity_test_init(byte* state) {
    const MapEntityTestState result = { 2.0f };
    memcpy(state, &result, sizeof(result));
}

static const EntityClass MAP_ENTITY_TEST_CLASS = {
    "Test", (uint16) sizeof(MapEntityTestState), MAP_ENTITY_TEST_PROPERTIES, 1, map_entity_test_init, NULL
};

static void map_entity_test_spawn(MapEntity* entity, void*, const EntityBrainContext*) {
    slot_animator_play(&entity->animator, 7, 1.0f, 0.0f);
}

// Walks along x with the speed of its state
static void map_entity_test_update(MapEntity* entity, void* memory, const EntityBrainContext* ctx) {
    MapEntityTestState state;
    memcpy(&state, ctx->state, sizeof(state));
    entity->position[0] += state.speed * ctx->dt;
    ++((MapEntityTestData *) memory)->ticks;
    ++*(int32 *) ctx->app;
}

static const EntityBrain MAP_ENTITY_TEST_BRAIN = {
    "Test", &MAP_ENTITY_TEST_CLASS, (uint32) sizeof(MapEntityTestData), map_entity_test_spawn, map_entity_test_update
};

// Type 1 = static object, type 2 = living entity
static const EntityBrain* map_entity_test_brain(const void*, uint32 type) {
    return type == 2 ? &MAP_ENTITY_TEST_BRAIN : NULL;
}

static void test_map_entity_world() {
    MapObject objects[4] = {};
    for (int32 i = 0; i < ARRAY_COUNT(objects); ++i) {
        const f32 position[3] = { (f32) i * 10.0f, 0.0f, 0.0f };
        map_object_init(&objects[i], i == 1 ? 1 : 2, position, 0.0f);
        objects[i].id = (uint64) (i + 1);
    }

    CONSTEXPR size_t SIZE = 16 * KILOBYTE;
    alignas(64) static byte memory[SIZE];
    MapEntityWorld world;
    map_entity_world_init(&world, memory, SIZE, ARRAY_COUNT(objects));

    int32 updates = 0;
    MapEntitySource source = { objects, ARRAY_COUNT(objects), 1, map_entity_test_brain, &updates };
    const f32 player[3] = {};
    map_entity_world_update(&world, &source, player, 0.1f);
    TEST_EQUALS(world.count, 3);
    TEST_EQUALS(updates, 3);
    TEST_TRUE(map_entity_of_slot(&world, 1) == NULL);
    TEST_EQUALS_WITH_DELTA(map_entity_of_slot(&world, 2)->position[0], 20.2f, 0.001f);
    TEST_EQUALS(map_entity_of_slot(&world, 2)->animator.slot, (uint32) 7);

    // A removed object: the others keep their position + brain memory
    objects[0] = {};
    source.version = 2;
    map_entity_world_update(&world, &source, player, 0.1f);
    TEST_EQUALS(world.count, 2);
    const MapEntity* entity = map_entity_of_slot(&world, 2);
    TEST_EQUALS_WITH_DELTA(entity->position[0], 20.4f, 0.001f);
    TEST_EQUALS(((MapEntityTestData *) map_entity_memory(&world, entity))->ticks, 2);

    // A moved object starts again at its new position
    objects[2].position[0] = 50.0f;
    source.version = 3;
    map_entity_world_sync(&world, &source);
    entity = map_entity_of_slot(&world, 2);
    TEST_EQUALS(entity->position[0], 50.0f);
    TEST_EQUALS(((MapEntityTestData *) map_entity_memory(&world, entity))->ticks, 0);

    // The spawn point stays where it is if the entity is pushed
    const f32 pushed[3] = { 1.0f, 0.0f, 2.0f };
    map_entity_push(&world.entities[world.of_slot[2]], pushed);
    map_entity_world_shift(&world, 10.0f, 0.0f);
    TEST_EQUALS(entity->position[0], 41.0f);
    TEST_EQUALS(entity->home[0], 40.0f);
    TEST_EQUALS(entity->push[1], 2.0f);

    // No objects (map is loading)
    source.count = 0;
    source.version = 4;
    map_entity_world_sync(&world, &source);
    TEST_EQUALS(world.count, 0);
    TEST_TRUE(map_entity_of_slot(&world, 2) == NULL);
}

// The number of entities only depends on the memory, the entities never overlap the brain memory
static void test_map_entity_world_memory() {
    CONSTEXPR int32 COUNT = 3000;
    MapObject* const objects = (MapObject *) calloc(COUNT, sizeof(MapObject));
    for (int32 i = 0; i < COUNT; ++i) {
        const f32 position[3] = { (f32) i, 0.0f, 0.0f };
        map_object_init(&objects[i], 2, position, 0.0f);
        objects[i].id = (uint64) (i + 1);
    }

    int32 updates = 0;
    MapEntitySource source = { objects, COUNT, 1, map_entity_test_brain, &updates };
    const f32 player[3] = {};
    const size_t sizes[2] = { 2 * MEGABYTE, 64 * KILOBYTE };
    for (int32 i = 0; i < 2; ++i) {
        byte* const memory = (byte *) calloc(1, sizes[i] + 64);
        MapEntityWorld world;
        map_entity_world_init(&world, (byte *) ALIGN_UP((uintptr_t) memory, 64), sizes[i], COUNT);

        source.version = 1;
        for (int32 tick = 0; tick < 3; ++tick) {
            ++source.version;
            map_entity_world_update(&world, &source, player, 0.1f);
        }

        bool ok = true;
        uint32 memory_min = UINT32_MAX;
        for (int32 j = 0; j < world.count; ++j) {
            const MapEntity* const entity = &world.entities[j];
            ok &= entity->object_id == (uint64) (j + 1) && ((MapEntityTestData *) map_entity_memory(&world, entity))->ticks == 3;
            memory_min = oms_min(memory_min, entity->memory_offset);
        }
        TEST_TRUE(ok);
        TEST_TRUE(sizeof(MapEntity) * world.count <= memory_min);
        TEST_TRUE(i == 0 ? world.count == COUNT : world.count > 0 && world.count < COUNT);

        free(memory);
    }
    free(objects);
}

static void test_map_entity_turn() {
    MapEntity entity = {};
    entity.yaw = 3.0f;

    // Shorter way across +-180 degrees
    TEST_FALSE(map_entity_turn(&entity, -3.0f, 0.1f));
    TEST_EQUALS_WITH_DELTA(entity.yaw, 3.1f, 0.001f);
    TEST_TRUE(map_entity_turn(&entity, -3.0f, 0.5f));
    TEST_EQUALS(entity.yaw, -3.0f);

    const f32 position[3] = { 5.0f, 0.0f, 0.0f };
    TEST_TRUE(map_entity_look_at(&entity, position, 10.0f));
    TEST_EQUALS_WITH_DELTA(entity.yaw, OMS_PI_OVER_TWO_F32, 0.001f);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main MapEntityWorldTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_map_entity_world);
    TEST_RUN(test_map_entity_world_memory);
    TEST_RUN(test_map_entity_turn);

    TEST_FINALIZE();

    return 0;
}
