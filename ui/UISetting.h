/**
 * Binding of ui controls (slider, checkbox, select, color picker) to the members of a settings struct
 *
 * A table of UISetting entries (UI_SETTING_* macros) describes which control writes which member of the
 * settings struct of the application (e.g. EditorSettings). ui_setting_number_get/set read/write a member by its type,
 * members with an application specific conversion (convert != 0) are handled by the application.
 *
 * Naming convention of the layout: the value label of a slider has the name of the slider + "_v"
 * (e.g. slider "gfx_fov" -> label "gfx_fov_v"), ui_setting_slider_label_update() finds the label that way
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_SETTING_H
#define COMS_UI_SETTING_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/Types.h"
#include "../utils/SimpleStringUtils.h"

// Control of a setting
enum UISettingControl : byte {
    // Value 0..1 = shown value min..max
    UI_SETTING_CONTROL_SLIDER,

    // Member != 0, or the bit of the member is set
    UI_SETTING_CONTROL_CHECKBOX,

    // Selected option, the option index or values[option] is written into the member
    UI_SETTING_CONTROL_SELECT,

    // Color picker, the member is a byte[3] (red, green, blue), handled by ui_setting_color_get/set
    UI_SETTING_CONTROL_COLOR,
};

// Binding of a ui control to a member of a settings struct
struct UISetting {
    // Name of the control in the layout
    SimpleString<const char> element;

    UISettingControl control;

    // Type of the member
    DataType type;

    // Offset of the member in the settings struct
    int32 field;

    // Checkbox: bit of the member (0 = the whole member is 0/1)
    uint64 bit;

    // Slider: shown value = min + (max - min) * slider value, member = shown value * scale
    f32 min;
    f32 max;
    f32 scale;

    // Application specific: format of the slider value
    byte format;

    // Application specific: conversion of the member (0 = none, the member is read/written as its type)
    byte convert;

    // Application specific flags (e.g. part of a quality preset)
    byte flags;

    // Select: member value of every option (NULL = the option index)
    const int64* values;
    int32 value_count;
};

// T = settings struct (e.g. EditorSettings)
#define UI_SETTING_SLIDER(T, element, type, member, min, max, scale, format, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_SLIDER, type, (int32) offsetof(T, member), 0, min, max, scale, format, 0, flags, NULL, 0 }

// bit = 0: the whole member is 0/1
#define UI_SETTING_CHECKBOX(T, element, type, member, bit, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_CHECKBOX, type, (int32) offsetof(T, member), bit, 0.0f, 1.0f, 1.0f, 0, 0, flags, NULL, 0 }

// The member value is values[option]
#define UI_SETTING_SELECT(T, element, type, member, values, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_SELECT, type, (int32) offsetof(T, member), 0, 0.0f, 1.0f, 1.0f, 0, 0, flags, values, (int32) ARRAY_COUNT(values) }

// The member value is the option index
#define UI_SETTING_SELECT_INDEX(T, element, type, member, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_SELECT, type, (int32) offsetof(T, member), 0, 0.0f, 1.0f, 1.0f, 0, 0, flags, NULL, 0 }

// The member is a byte[3] (red, green, blue)
#define UI_SETTING_COLOR(T, element, member, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_COLOR, DATA_TYPE_UINT8_ARRAY, (int32) offsetof(T, member), 0, 0.0f, 1.0f, 1.0f, 0, 0, flags, NULL, 0 }

// Members with an application specific conversion (convert != 0)
#define UI_SETTING_SLIDER_CONVERT(T, element, type, member, min, max, scale, format, convert, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_SLIDER, type, (int32) offsetof(T, member), 0, min, max, scale, format, convert, flags, NULL, 0 }

#define UI_SETTING_SELECT_INDEX_CONVERT(T, element, type, member, convert, flags) \
    { simple_string_literal<const char>(element), UI_SETTING_CONTROL_SELECT, type, (int32) offsetof(T, member), 0, 0.0f, 1.0f, 1.0f, 0, convert, flags, NULL, 0 }

/**
 * Numeric value of a member (bool, int8, uint8, uint16, uint32, uint64, f32)
 */
static inline
f64 ui_setting_number_get(const void* const settings, const UISetting* const setting) NO_EXCEPT
{
    const byte* const member = (const byte *) settings + setting->field;

    switch (setting->type) {
        case DATA_TYPE_BOOL: return *((const bool *) member) ? 1.0 : 0.0;
        case DATA_TYPE_INT8: return (f64) *((const int8 *) member);
        case DATA_TYPE_UINT8: return (f64) *((const uint8 *) member);
        case DATA_TYPE_UINT16: return (f64) *((const uint16 *) member);
        case DATA_TYPE_UINT32: return (f64) *((const uint32 *) member);
        case DATA_TYPE_UINT64: return (f64) *((const uint64 *) member);
        case DATA_TYPE_F32: return (f64) *((const f32 *) member);
        default: return 0.0;
    }
}

/**
 * Writes a numeric value into a member (bool, int8, uint8, uint16, uint32, uint64, f32)
 */
static inline
void ui_setting_number_set(void* const settings, const UISetting* const setting, f64 value) NO_EXCEPT
{
    byte* const member = (byte *) settings + setting->field;

    // Integer members are rounded
    const f64 rounded = value < 0.0 ? value - 0.5 : value + 0.5;

    switch (setting->type) {
        case DATA_TYPE_BOOL: *((bool *) member) = value != 0.0; break;
        case DATA_TYPE_INT8: *((int8 *) member) = (int8) oms_clamp((int32) rounded, -128, 127); break;
        case DATA_TYPE_UINT8: *((uint8 *) member) = (uint8) oms_clamp((int32) rounded, 0, 255); break;
        case DATA_TYPE_UINT16: *((uint16 *) member) = (uint16) oms_clamp((int32) rounded, 0, 65535); break;
        case DATA_TYPE_UINT32: *((uint32 *) member) = rounded > 0.0 ? (uint32) rounded : 0; break;
        case DATA_TYPE_UINT64: *((uint64 *) member) = rounded > 0.0 ? (uint64) rounded : 0; break;
        case DATA_TYPE_F32: *((f32 *) member) = (f32) value; break;
        default: break;
    }
}

/**
 * Option of a select that represents a member value (the option with the closest value)
 */
static inline
int32 ui_setting_option_of_value(const UISetting* const setting, f64 value) NO_EXCEPT
{
    if (!setting->values) {
        return (int32) (value + 0.5);
    }

    int32 best = 0;
    f64 best_distance = -1.0;
    for (int32 i = 0; i < setting->value_count; ++i) {
        const f64 distance = fabs((f64) setting->values[i] - value);
        if (best_distance < 0.0 || distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }

    return best;
}

/**
 * Slider state (0..1) of a shown value (e.g. 75 for 75%)
 */
static inline
f32 ui_setting_slider_state(const UISetting* const setting, f32 shown) NO_EXCEPT
{
    return oms_clamp((shown - setting->min) / (setting->max - setting->min), 0.0f, 1.0f);
}

/**
 * Shown value of a slider state (0..1)
 * Integer members are stored as whole numbers (e.g. 75%), f32 members keep 2 decimals of the shown value
 */
static inline
f64 ui_setting_slider_value(const UISetting* const setting, f32 state) NO_EXCEPT
{
    const f64 shown = (f64) (setting->min + (setting->max - setting->min) * state);

    return setting->type != DATA_TYPE_F32
        ? (f64) (int64) (shown + 0.5)
        : (f64) (int64) (shown * 100.0 + 0.5) / 100.0;
}

/**
 * Control state that represents the current value of the member
 * Members with an application specific conversion (convert != 0) must be handled by the application
 */
static inline
f32 ui_setting_state_from_field(const void* const settings, const UISetting* const setting) NO_EXCEPT
{
    const byte* const member = (const byte *) settings + setting->field;

    // Checkbox of a bit (uint8 or uint64 member)
    if (setting->bit) {
        const uint64 bits = setting->type == DATA_TYPE_UINT64 ? *((const uint64 *) member) : (uint64) *member;

        return (bits & setting->bit) ? 1.0f : 0.0f;
    }

    const f64 value = ui_setting_number_get(settings, setting);

    switch (setting->control) {
        case UI_SETTING_CONTROL_SLIDER: {
            return ui_setting_slider_state(setting, (f32) (value / setting->scale));
        }
        case UI_SETTING_CONTROL_CHECKBOX: {
            return value != 0.0 ? 1.0f : 0.0f;
        }
        case UI_SETTING_CONTROL_SELECT: {
            return (f32) ui_setting_option_of_value(setting, value);
        }
        case UI_SETTING_CONTROL_COLOR: {
            // A color doesn't fit into the f32 state
            ASSERT_TRUE(false);
        } break;
    }

    return 0.0f;
}

/**
 * Writes a control state into the member
 * Members with an application specific conversion (convert != 0) must be handled by the application
 */
static inline
void ui_setting_state_to_field(void* const settings, const UISetting* const setting, f32 state) NO_EXCEPT
{
    byte* const member = (byte *) settings + setting->field;

    // Checkbox of a bit (uint8 or uint64 member)
    if (setting->bit) {
        if (setting->type == DATA_TYPE_UINT64) {
            if (state > 0.5f) {
                *((uint64 *) member) |= setting->bit;
            } else {
                *((uint64 *) member) &= ~setting->bit;
            }
        } else {
            if (state > 0.5f) {
                *member |= (byte) setting->bit;
            } else {
                *member &= (byte) ~setting->bit;
            }
        }

        return;
    }

    switch (setting->control) {
        case UI_SETTING_CONTROL_SLIDER: {
            ui_setting_number_set(settings, setting, ui_setting_slider_value(setting, state) * setting->scale);
        } break;
        case UI_SETTING_CONTROL_CHECKBOX: {
            ui_setting_number_set(settings, setting, state > 0.5f ? 1.0 : 0.0);
        } break;
        case UI_SETTING_CONTROL_SELECT: {
            const int32 option = (int32) (state + 0.5f);
            if (option < 0) {
                break;
            }

            const f64 value = setting->values
                ? (f64) setting->values[oms_min(option, setting->value_count - 1)]
                : (f64) option;

            ui_setting_number_set(settings, setting, value);
        } break;
        case UI_SETTING_CONTROL_COLOR: {
            // A color doesn't fit into the f32 state
            ASSERT_TRUE(false);
        } break;
    }
}

#endif
