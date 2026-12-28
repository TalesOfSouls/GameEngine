/**
 * Ui elements of the settings (UISetting): control element, value label of a slider, color of a color picker
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_SETTING_C
#define COMS_UI_SETTING_C

#include "../stdlib/Stdlib.h"
#include "../utils/StringUtils.h"
#include "UICore.cpp"
#include "UILabel.cpp"
#include "UIColorPicker.cpp"
#include "UISetting.h"

/**
 * Control element of a setting, NULL if it has the wrong element type
 */
static inline
UICore* ui_setting_element(UILayout* const layout, const UISetting* const setting) NO_EXCEPT
{
    UICore* const element = ui_element_get(layout, setting->element.str, setting->element.length);
    ASSERT_TRUE(element);

    switch (setting->control) {
        case UI_SETTING_CONTROL_SLIDER: {
            return element->type == UI_ELEMENT_TYPE_SLIDER ? element : NULL;
        }
        case UI_SETTING_CONTROL_CHECKBOX: {
            return element->type == UI_ELEMENT_TYPE_CHECKBOX ? element : NULL;
        }
        case UI_SETTING_CONTROL_SELECT: {
            return element->type == UI_ELEMENT_TYPE_SELECT ? element : NULL;
        }
        case UI_SETTING_CONTROL_COLOR: {
            return element->type == UI_ELEMENT_TYPE_COLOR_PICKER ? element : NULL;
        }
    }

    return NULL;
}

/**
 * Setting of a control element, NULL if the element isn't a control of the settings
 */
static inline
const UISetting* ui_setting_of_element(
    UILayout* const layout,
    const UISetting* const settings, int32 count,
    const UICore* const element
) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (ui_setting_element(layout, &settings[i]) == element) {
            return &settings[i];
        }
    }

    return NULL;
}

/**
 * Opaque rgba color of a color member (UI_SETTING_CONTROL_COLOR)
 */
static inline
uint32 ui_setting_color_get(const void* const settings, const UISetting* const setting) NO_EXCEPT
{
    return ui_color_from_rgb((const byte *) settings + setting->field);
}

/**
 * Writes a rgba color into a color member (UI_SETTING_CONTROL_COLOR), alpha is ignored
 */
static inline
void ui_setting_color_set(void* const settings, const UISetting* const setting, uint32 color) NO_EXCEPT
{
    byte* const member = (byte *) settings + setting->field;
    for (int32 i = 0; i < 3; ++i) {
        member[i] = (byte) ui_color_channel(color, i);
    }
}

/**
 * Value label of a slider setting = label with the name of the slider + "_v" (e.g. "gfx_fov" -> "gfx_fov_v")
 *
 * @return UILabel* NULL = the slider has no value label
 */
static inline
UILabel* ui_setting_value_label(UILayout* const layout, const UISetting* const setting) NO_EXCEPT
{
    char name[64];
    if (setting->element.length + 2 > (int32) sizeof(name)) {
        return NULL;
    }

    memcpy(name, setting->element.str, setting->element.length);
    name[setting->element.length] = '_';
    name[setting->element.length + 1] = 'v';

    UICore* const label = ui_element_get(layout, name, setting->element.length + 2);

    return label && label->type == UI_ELEMENT_TYPE_LABEL ? (UILabel *) label : NULL;
}

/**
 * Shows the value of a slider in its value label (the label is only changed if the text changed)
 *
 * @param f32           slider_value    Slider value 0..1
 * @param const char*   format          Format of the shown value, gets a f64 (e.g. "%f0%%", "%f2x")
 *
 * @return void
 */
static inline
void ui_setting_slider_label_update(
    UILayout* const layout,
    const UISetting* const setting,
    f32 slider_value,
    const char* const format
) NO_EXCEPT
{
    UILabel* const label = ui_setting_value_label(layout, setting);
    if (!label) {
        return;
    }

    char text[64];
    const int32 length = sprintf_fast(
        text, (int32) sizeof(text), format,
        (f64) (setting->min + (setting->max - setting->min) * slider_value)
    );

    ui_label_set_text(layout, label, text, length);
}

#endif
