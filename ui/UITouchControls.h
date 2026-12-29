/**
 * Connects the on screen controls of touch screens (input/TouchControls.h) with their ui elements
 *
 * The position + size of a control come from its element, the knob of a stick follows the deflection.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_TOUCH_CONTROLS_H
#define COMS_UI_TOUCH_CONTROLS_H

#include "../stdlib/Stdlib.h"
#include "../input/TouchControls.h"
#include "../utils/SimpleString.h"
#include "UILayout.cpp"
#include "UICore.cpp"

/**
 * Takes the hit area of a control from its element (window pixels)
 *
 * A hidden element disables the control (new pointers are ignored, a pointer that owns it keeps it),
 * a missing element (e.g. layout of another scene) also releases the pointer of the control
 *
 * @param TouchControl*             control Control
 * @param const UILayout*           layout  UI layout
 * @param TouchControlType          type    Type
 * @param ControllerButton          button  Button of the virtual controller
 * @param byte                      invert  TouchControlInvert
 * @param SimpleString<const char>  name    Name of the element
 *
 * @return void
 */
inline
void ui_touch_control_sync(
    TouchControl* const __restrict control,
    const UILayout* const __restrict layout,
    TouchControlType type, ControllerButton button, byte invert,
    SimpleString<const char> name
) NO_EXCEPT
{
    control->type = (byte) type;
    control->button = (byte) button;
    control->invert = invert;

    const UICore* const element = ui_element_get(layout, name);
    if (!element) {
        control->enabled = false;
        touch_control_release(control);

        return;
    }

    control->enabled = !(element->state & UI_STATE_HIDDEN);
    if (!control->enabled) {
        return;
    }

    // ui: y-up, pos = top left corner, window: y-down, the root covers the window
    const f32 scale = ui_layout_scale(layout);
    const UIAttributeDimension* const dim = &element->dimension;
    control->x = (dim->pos.x + dim->dim.x * 0.5f) * scale;
    control->y = (layout->ui_root->dimension.dim.y - (dim->pos.y - dim->dim.y * 0.5f)) * scale;
    control->radius = oms_min(dim->dim.x, dim->dim.y) * 0.5f * scale;
}

/**
 * Moves the knob of a stick (child of the stick panel, centered) to the deflection of the stick
 *
 * @param UILayout*             layout      UI layout
 * @param const TouchControl*   control     Stick
 * @param const char*           name        Name of the knob
 * @param int32                 name_length Length of the name
 *
 * @return void
 */
inline
void ui_touch_knob_update(
    UILayout* const __restrict layout,
    const TouchControl* const __restrict control,
    const char* const __restrict name, int32 name_length
) NO_EXCEPT
{
    UICore* const knob = ui_element_get(layout, name, name_length);
    if (!knob) {
        return;
    }

    // Center anchor: positive offsets = right + up (the stick values are y-down)
    const f32 radius = control->radius / ui_layout_scale(layout);
    const v2_f32 pos = { control->value_x * radius, -control->value_y * radius };
    if (knob->dimension.pos_raw.x == pos.x && knob->dimension.pos_raw.y == pos.y) {
        return;
    }

    knob->dimension.pos_raw = pos;
    knob->change_type |= UI_ELEMENT_CHANGE_POS;
    layout->dirty |= UI_LAYOUT_DIRTY | UI_LAYOUT_DIRTY_INTERACTION;
}

#endif
