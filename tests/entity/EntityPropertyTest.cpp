#include "../TestFramework.h"
#include "../../entity/EntityProperty.h"

/**
 * Tests for the custom state of entities: defaults, range of the values, visible properties
 */

struct EntityPropertyTestState {
    byte kind;
    byte is_on;
    byte count;
    byte reserved;
    f32 speed;
    f32 size;
    char text[8];
};

static const char* const ENTITY_PROPERTY_TEST_NAMES[] = { "A", "B" };
static const EntityOptions ENTITY_PROPERTY_TEST_OPTIONS = { ENTITY_PROPERTY_TEST_NAMES, 2 };

static const EntityProperty ENTITY_PROPERTY_TEST_PROPERTIES[] = {
    {"Kind", ENTITY_PROPERTY_ENUM, offsetof(EntityPropertyTestState, kind), 0.0f, 0.0f, 0, &ENTITY_PROPERTY_TEST_OPTIONS},
    {"On", ENTITY_PROPERTY_BOOL, offsetof(EntityPropertyTestState, is_on), 0.0f, 1.0f},
    {"Speed", ENTITY_PROPERTY_F32, offsetof(EntityPropertyTestState, speed), 1.0f, 5.0f, 1U << 1},
    {"Size", ENTITY_PROPERTY_F32_FINE, offsetof(EntityPropertyTestState, size), 0.0f, 40.0f, 0, NULL, 0, offsetof(EntityPropertyTestState, is_on)},
    {"Text", ENTITY_PROPERTY_TEXT, offsetof(EntityPropertyTestState, text), 0.0f, 8.0f},
    {"Count", ENTITY_PROPERTY_BYTE, offsetof(EntityPropertyTestState, count), 0.0f, 12.0f},
};

static void entity_property_test_init(byte* state) {
    EntityPropertyTestState result = {};
    result.speed = 2.0f;
    result.size = 3.0f;
    memcpy(state, &result, sizeof(result));
}

static const EntityClass ENTITY_PROPERTY_TEST_CLASS = {
    "Test", (uint16) sizeof(EntityPropertyTestState),
    ENTITY_PROPERTY_TEST_PROPERTIES, (int32) ARRAY_COUNT(ENTITY_PROPERTY_TEST_PROPERTIES),
    entity_property_test_init, NULL,
    offsetof(EntityPropertyTestState, kind)
};

static void test_entity_state_get() {
    // Only the first bytes are stored (older file), the others get the default values
    const byte stored[2] = { 1, 1 };
    byte bytes[ENTITY_STATE_MAX];
    entity_state_get(&ENTITY_PROPERTY_TEST_CLASS, stored, sizeof(stored), bytes);

    EntityPropertyTestState state;
    memcpy(&state, bytes, sizeof(state));
    TEST_EQUALS((int32) state.kind, 1);
    TEST_EQUALS((int32) state.is_on, 1);
    TEST_EQUALS(state.speed, 2.0f);
    TEST_EQUALS(state.size, 3.0f);
}

static void test_entity_state_clamp() {
    EntityPropertyTestState state = {};
    state.kind = 7;
    state.speed = NAN;
    state.size = 1000.0f;
    state.count = 200;
    memset(state.text, 'x', sizeof(state.text));
    entity_state_clamp(&ENTITY_PROPERTY_TEST_CLASS, (byte *) &state);

    TEST_EQUALS((int32) state.kind, 0);
    TEST_EQUALS(state.speed, 1.0f);
    TEST_EQUALS(state.size, 40.0f);
    TEST_EQUALS((int32) state.count, 12);
    TEST_EQUALS((int32) state.text[7], 0);

    // Damaged stored bytes are already valid in the struct
    EntityPropertyTestState stored = {};
    stored.kind = 7;
    stored.speed = NAN;
    stored.size = 1000.0f;
    stored.count = 200;
    entity_state_get_clamped(
        &ENTITY_PROPERTY_TEST_CLASS,
        (const byte *) &stored,
        sizeof(stored),
        &state,
        sizeof(state)
    );
    TEST_EQUALS((int32) state.kind, 0);
    TEST_EQUALS(state.speed, 1.0f);
    TEST_EQUALS(state.size, 40.0f);
    TEST_EQUALS((int32) state.count, 12);
}

static void test_entity_property_rows() {
    int32 rows[ENTITY_ROWS_MAX];
    EntityPropertyTestState state = {};
    TEST_EQUALS(entity_property_rows(&ENTITY_PROPERTY_TEST_CLASS, (const byte *) &state, rows), 4);

    // The speed needs the second kind, the size needs the checkbox
    state.kind = 1;
    TEST_EQUALS(entity_property_rows(&ENTITY_PROPERTY_TEST_CLASS, (const byte *) &state, rows), 5);
    TEST_EQUALS(rows[2], 2);
    state.is_on = 1;
    TEST_EQUALS(entity_property_rows(&ENTITY_PROPERTY_TEST_CLASS, (const byte *) &state, rows), 6);
}

static void test_entity_property_slider() {
    for (int32 i = 2; i < 4; ++i) {
        const EntityProperty* const property = &ENTITY_PROPERTY_TEST_PROPERTIES[i];
        TEST_EQUALS(entity_property_from_slider(property, 0.0f), property->min);
        TEST_EQUALS(entity_property_from_slider(property, 1.0f), property->max);
        TEST_EQUALS_WITH_DELTA(entity_property_from_slider(property, entity_property_to_slider(property, 3.0f)), 3.0f, 0.001f);
    }

    // The fine slider has more room for small values
    TEST_EQUALS_WITH_DELTA(entity_property_from_slider(&ENTITY_PROPERTY_TEST_PROPERTIES[3], 0.5f), 5.0f, 0.001f);

    // Only whole numbers
    const EntityProperty* const count = &ENTITY_PROPERTY_TEST_PROPERTIES[5];
    TEST_EQUALS(entity_property_from_slider(count, 0.26f), 3.0f);
    TEST_EQUALS(entity_property_from_slider(count, 1.0f), 12.0f);
    EntityPropertyTestState state = {};
    state.count = 7;
    TEST_EQUALS(entity_property_f32(count, (const byte *) &state), 7.0f);
}

// Two settings share a byte, a condition only depends on its own bit + can be at the start of the state
static void test_entity_property_flags() {
    static const EntityProperty properties[] = {
        {"First", ENTITY_PROPERTY_BOOL, 0, 0.0f, 1 << 0},
        {"Last", ENTITY_PROPERTY_BOOL, 0, 0.0f, 1 << 7},
        {"With last", ENTITY_PROPERTY_BYTE, 1, 0.0f, 9.0f, 0, NULL, 0, 0, 1 << 7},
        {"Without first", ENTITY_PROPERTY_BYTE, 2, 0.0f, 9.0f, 0, NULL, 0, 0, 1 << 0, true},
    };
    static const EntityClass entity_class = { "Flags", 4, properties, (int32) ARRAY_COUNT(properties), NULL, NULL, 3, 3 };

    byte state[ENTITY_STATE_MAX] = {};
    int32 rows[ENTITY_ROWS_MAX];
    TEST_EQUALS(entity_property_rows(&entity_class, state, rows), 3);
    TEST_EQUALS(rows[2], 3);

    entity_property_on_set(&properties[1], state, true);
    TEST_EQUALS((int32) state[0], 0x80);
    TEST_FALSE(entity_property_is_on(&properties[0], state));
    TEST_TRUE(entity_property_is_on(&properties[1], state));
    TEST_EQUALS(entity_property_f32(&properties[1], state), 1.0f);
    TEST_EQUALS(entity_property_rows(&entity_class, state, rows), 4);

    entity_property_on_set(&properties[0], state, true);
    TEST_EQUALS((int32) state[0], 0x81);
    TEST_EQUALS(entity_property_rows(&entity_class, state, rows), 3);
    TEST_EQUALS(rows[2], 2);

    entity_property_on_set(&properties[1], state, false);
    TEST_EQUALS((int32) state[0], 0x01);
    TEST_EQUALS(entity_property_rows(&entity_class, state, rows), 2);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main EntityPropertyTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_entity_state_get);
    TEST_RUN(test_entity_state_clamp);
    TEST_RUN(test_entity_property_rows);
    TEST_RUN(test_entity_property_slider);
    TEST_RUN(test_entity_property_flags);

    TEST_FINALIZE();

    return 0;
}
