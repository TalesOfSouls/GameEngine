/**
 * Custom state of an entity (plain bytes) + the description of its values
 *
 * The state is stored with the entity, the class of the entity (EntityClass) knows its layout: default values, properties
 * that can be changed by the user (name, type, range) and how the state changes the look of the object.
 * A properties window can show + change every class without knowing its struct.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_PROPERTY_H
#define COMS_ENTITY_PROPERTY_H

#include "../stdlib/Stdlib.h"
#include "../object/ObjectVisual.h"
#include <math.h>

// Max. bytes of the custom state of an entity
#define ENTITY_STATE_MAX 224

// Max. properties that are visible at the same time (rows of the properties window)
// A class can have more if they depend on its kind (EntityProperty::kinds)
#define ENTITY_ROWS_MAX 72

// Max. number of names in the list of a property
#define ENTITY_OPTIONS_MAX 104

enum EntityPropertyType : byte {
    // Bit of a byte, max = the bit: 1 for a byte that is only 0 / 1, otherwise a value of the flag enum (checkbox)
    ENTITY_PROPERTY_BOOL,

    // f32 in [min, max] (slider)
    ENTITY_PROPERTY_F32,

    // uint32 sRGB 0xRRGGBB (color picker)
    ENTITY_PROPERTY_COLOR,

    // uint16 id of a sound (drop down list of all sounds of the app)
    ENTITY_PROPERTY_SOUND,

    // byte, index in the options (drop down list)
    ENTITY_PROPERTY_ENUM,

    // Same as F32, but the slider is more precise for small values
    ENTITY_PROPERTY_F32_FINE,

    // char[max] utf8, null terminated (input field)
    ENTITY_PROPERTY_TEXT,

    // byte in [min, max], a whole number (slider)
    ENTITY_PROPERTY_BYTE,
};

// Texts of an ENTITY_PROPERTY_ENUM
struct EntityOptions {
    const char* const* names;
    int32 count;
};

// Editable value inside of the state bytes
struct EntityProperty {
    const char* name;
    EntityPropertyType type;

    // Byte offset in the state
    uint16 offset;

    // Range of f32 + byte properties
    f32 min;
    f32 max;

    // Kinds of the entity that have this property (1 << kind), 0 = all (EntityClass::kind_offset)
    // The properties window only shows the properties of the selected kind
    uint64 kinds = 0;

    // Texts of ENTITY_PROPERTY_ENUM
    const EntityOptions* options = NULL;

    // Modes of the entity that have this property (1 << mode), 0 = all (EntityClass::mode_offset)
    uint32 modes = 0;

    // Offset of a bool property that has to be on (or off with is_inverted), 0 = always available
    uint16 condition = 0;

    // Bit of the condition byte, 0 = the whole byte
    byte condition_flag = 0;
    bool is_inverted = false;

    // Text of a f32 or byte property that is 0, NULL = the number
    const char* zero_text = NULL;

    // Values of the condition byte (1 << value) that make the property available, 0 = every value except 0
    uint32 condition_values = 0;
};

typedef void (*EntityInitFunc)(byte* state);
typedef void (*EntityVisualFunc)(const byte* state, ObjectVisual* visual);

struct EntityClass {
    const char* name;

    // Bytes the class reads/writes (the model file must declare at least this much memory)
    uint16 state_size;

    const EntityProperty* properties;
    int32 property_count;

    // Default state of a new entity
    EntityInitFunc init;

    // State -> look of the object
    EntityVisualFunc visual;

    // Byte of the state that contains the kind (< 64), only used by properties that aren't available for all kinds
    uint16 kind_offset = 0;

    // Same for a second setting that decides which properties are available
    uint16 mode_offset = 0;
};

/**
 * Complete state of an entity: the stored bytes, missing bytes (older maps, smaller state) get the defaults
 *
 * @param const EntityClass*    entity_class    Class
 * @param const byte*           stored          Stored bytes
 * @param uint32                stored_size     Stored size
 * @param byte*                 out             State (ENTITY_STATE_MAX bytes)
 *
 * @return void
 */
static inline
void entity_state_get(
    const EntityClass* const __restrict entity_class,
    const byte* const __restrict stored, uint32 stored_size,
    byte out[ENTITY_STATE_MAX]
) NO_EXCEPT
{
    memset(out, 0, ENTITY_STATE_MAX);
    if (entity_class->init) {
        entity_class->init(out);
    }

    memcpy(out, stored, oms_min(stored_size, (uint32) ENTITY_STATE_MAX));
}

/**
 * Checks if a bool property is on
 *
 * @param const EntityProperty* property    Property (ENTITY_PROPERTY_BOOL)
 * @param const byte*           state       State
 *
 * @return bool
 */
FORCE_INLINE
bool entity_property_is_on(
    const EntityProperty* const __restrict property,
    const byte* const __restrict state
) NO_EXCEPT
{
    return (state[property->offset] & (byte) property->max) != 0;
}

/**
 * Changes a bool property, the other flags of the same byte stay the same
 *
 * @param const EntityProperty* property    Property (ENTITY_PROPERTY_BOOL)
 * @param byte*                 state       State
 * @param bool                  is_on       New value
 *
 * @return void
 */
FORCE_INLINE
void entity_property_on_set(
    const EntityProperty* const __restrict property,
    byte* const __restrict state,
    bool is_on
) NO_EXCEPT
{
    if (is_on) {
        state[property->offset] |= (byte) property->max;
    } else {
        state[property->offset] &= ~(byte) property->max;
    }
}

/**
 * Reads a property as f32 (bool = 0/1, color = the packed value)
 *
 * @param const EntityProperty* property    Property
 * @param const byte*           state       State
 *
 * @return f32
 */
static inline
f32 entity_property_f32(const EntityProperty* const __restrict property, const byte* const __restrict state) NO_EXCEPT
{
    switch (property->type) {
        case ENTITY_PROPERTY_BOOL:
            return entity_property_is_on(property, state) ? 1.0f : 0.0f;
        case ENTITY_PROPERTY_ENUM:
        case ENTITY_PROPERTY_BYTE:
            return (f32) state[property->offset];
        case ENTITY_PROPERTY_F32:
        case ENTITY_PROPERTY_F32_FINE: {
                f32 value;
                memcpy(&value, state + property->offset, sizeof(value));

                return value;
            }
        default: {
                uint32 value;
                memcpy(&value, state + property->offset, sizeof(value));

                return (f32) value;
            }
    }
}

/**
 * Position of a f32 or byte property on its slider
 *
 * @param const EntityProperty* property    Property
 * @param f32                   value       Value
 *
 * @return f32 0.0 - 1.0
 */
inline
f32 entity_property_to_slider(const EntityProperty* const property, f32 value) NO_EXCEPT
{
    const f32 range = property->max - property->min;
    const f32 slider = range > 0.0f ? oms_clamp((value - property->min) / range, 0.0f, 1.0f) : 0.0f;

    return property->type == ENTITY_PROPERTY_F32_FINE ? cbrtf(slider) : slider;
}

/**
 * Value of a f32 or byte property for a slider position
 *
 * @param const EntityProperty* property    Property
 * @param f32                   slider      0.0 - 1.0
 *
 * @return f32
 */
inline
f32 entity_property_from_slider(const EntityProperty* const property, f32 slider) NO_EXCEPT
{
    const f32 position = property->type == ENTITY_PROPERTY_F32_FINE ? slider * slider * slider : slider;

    const f32 value = property->min + position * (property->max - property->min);

    return property->type == ENTITY_PROPERTY_BYTE ? floorf(value + 0.5f) : value;
}

FORCE_INLINE
bool entity_property_condition_is_met(
    const EntityProperty* const __restrict property,
    const byte* const __restrict state
) NO_EXCEPT
{
    const byte value = property->condition_flag
        ? (byte) (state[property->condition] & property->condition_flag)
        : state[property->condition];

    return property->condition_values ? value < 32 && ((property->condition_values >> value) & 1U) : value != 0;
}

/**
 * Finds the properties that are available for the kind, mode + switches of an entity (rows of the properties window)
 *
 * @param const EntityClass*    entity_class    Class
 * @param const byte*           state           State
 * @param int32*                rows            Output: property index per row
 *
 * @return int32 Number of rows
 */
inline
int32 entity_property_rows(
    const EntityClass* const __restrict entity_class,
    const byte* const __restrict state,
    int32 rows[ENTITY_ROWS_MAX]
) NO_EXCEPT
{
    const uint64 kind = 1ULL << (state[entity_class->kind_offset] & 63);
    const uint32 mode = 1U << (state[entity_class->mode_offset] & 31);

    int32 count = 0;
    for (int32 i = 0; i < entity_class->property_count && count < ENTITY_ROWS_MAX; ++i) {
        const EntityProperty* const property = &entity_class->properties[i];
        if ((!property->kinds || (property->kinds & kind)) && (!property->modes || (property->modes & mode))
            && ((!property->condition && !property->condition_flag)
                || entity_property_condition_is_met(property, state) != property->is_inverted
            )) {
            rows[count++] = i;
        }
    }

    return count;
}

/**
 * Moves all values of a state into the range of their properties (e.g. a damaged or manually changed map file)
 *
 * @param const EntityClass*    entity_class    Class
 * @param byte*                 state           State
 *
 * @return void
 */
inline
void entity_state_clamp(const EntityClass* const __restrict entity_class, byte* const __restrict state) NO_EXCEPT
{
    for (int32 i = 0; i < entity_class->property_count; ++i) {
        const EntityProperty* const property = &entity_class->properties[i];
        if (property->type == ENTITY_PROPERTY_ENUM) {
            // Different kinds can use the same byte for their own list
            const uint64 kind = 1ULL << (state[entity_class->kind_offset] & 63);
            if ((!property->kinds || (property->kinds & kind)) && state[property->offset] >= property->options->count) {
                state[property->offset] = 0;
            }
        } else if (property->type == ENTITY_PROPERTY_F32 || property->type == ENTITY_PROPERTY_F32_FINE) {
            f32 value = entity_property_f32(property, state);

            // NaN isn't >= min
            value = value >= property->min ? oms_min(value, property->max) : property->min;
            memcpy(state + property->offset, &value, sizeof(value));
        } else if (property->type == ENTITY_PROPERTY_BYTE) {
            state[property->offset] = (byte) oms_clamp(
                (int32) state[property->offset],
                (int32) property->min,
                (int32) property->max
            );
        } else if (property->type == ENTITY_PROPERTY_TEXT) {
            state[property->offset + (int32) property->max - 1] = '\0';
        }
    }
}

/**
 * Complete state of an entity as its struct, all values are in the range of their properties
 *
 * @param const EntityClass*    entity_class    Class
 * @param const byte*           stored          Stored bytes
 * @param uint32                stored_size     Stored size
 * @param void*                 state           Output, struct of the class
 * @param size_t                state_size      Size of the struct (<= ENTITY_STATE_MAX)
 *
 * @return void
 */
inline
void entity_state_get_clamped(
    const EntityClass* const __restrict entity_class,
    const byte* const __restrict stored, uint32 stored_size,
    void* const __restrict state, size_t state_size
) NO_EXCEPT
{
    ASSERT_TRUE(state_size <= ENTITY_STATE_MAX);

    byte bytes[ENTITY_STATE_MAX];
    entity_state_get(entity_class, stored, stored_size, bytes);
    entity_state_clamp(entity_class, bytes);
    memcpy(state, bytes, state_size);
}

#endif
