/**
 * On screen controls of touch screens (virtual sticks + buttons)
 *
 * Phones have no mouse/keyboard/controller -> the controls create a virtual controller (ControllerInput)
 * and the controller hotkeys + the controller camera of the application work unchanged.
 *
 *      sticks:     the pointer that starts inside the radius moves the stick, the deflection is the distance
 *                  to the center (radius = 100%), the stick follows the pointer outside of the radius too
 *      buttons:    down while the pointer that started on the button is down (also if it leaves the button)
 *
 * The controls own the pointers that start on them (multi touch: e.g. left thumb = movement stick,
 * right thumb = camera stick) -> the platform only emulates the mouse with the other pointers (ui, camera drag)
 *
 * The controls belong to the input of the touch screen (Input::touch_controls, memory of the application),
 * the application sets their position/size (e.g. from ui elements) in window pixels (y down),
 * disabled controls ignore new pointers.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_INPUT_TOUCH_CONTROLS_H
#define COMS_INPUT_TOUCH_CONTROLS_H

#include "../stdlib/Stdlib.h"
#include "../architecture/Intrinsics.h"
#include "ControllerInput.h"

enum TouchControlInvert : byte {
    TOUCH_CONTROL_INVERT_X = 1 << 0,
    TOUCH_CONTROL_INVERT_Y = 1 << 1,
};

enum TouchControlType : byte {
    TOUCH_CONTROL_NONE,

    // 2 axes (ControllerButton of the horizontal axis, the vertical axis is the next button)
    // e.g. CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL + CONTROLLER_BUTTON_STICK_LEFT_VERTICAL
    TOUCH_CONTROL_STICK,

    // On/off (ControllerButton)
    TOUCH_CONTROL_BUTTON,
};

struct TouchControl {
    // TouchControlType
    byte type;

    // ControllerButton, see TouchControlType
    byte button;

    // Sticks: TouchControlInvert flags, inverts the controller value (the knob still follows the pointer)
    byte invert;

    // Ignores new pointers (e.g. hidden), a pointer that already owns the control keeps it until it is released
    bool enabled;

    // Pointer id of the platform + 1 that owns the control (0 = not touched -> zero initialized controls are free)
    int32 pointer;

    // Center + radius in window pixels (y down)
    // Hit area: circle (sticks) or the square around the circle (buttons)
    f32 x;
    f32 y;
    f32 radius;

    // Stick deflection (-1.0 - 1.0, up = negative like the window coordinates), buttons: value_x = 1.0 while down
    f32 value_x;
    f32 value_y;
};

/**
 * Updates the value of a control from the position of its pointer
 */
static inline
void touch_control_value(TouchControl* const control, f32 x, f32 y) NO_EXCEPT
{
    if (control->type == TOUCH_CONTROL_BUTTON) {
        control->value_x = 1.0f;
        control->value_y = 0.0f;

        return;
    }

    f32 dx = (x - control->x) / control->radius;
    f32 dy = (y - control->y) / control->radius;

    // Max. deflection = radius (also diagonally)
    const f32 length = intrin_sqrt_f32(dx * dx + dy * dy);
    if (length > 1.0f) {
        dx /= length;
        dy /= length;
    }

    control->value_x = dx;
    control->value_y = dy;
}

/**
 * Releases a control (its pointer becomes a normal pointer again only with the next pointer down)
 */
FORCE_INLINE
void touch_control_release(TouchControl* const control) NO_EXCEPT
{
    control->pointer = 0;
    control->value_x = 0.0f;
    control->value_y = 0.0f;
}

/**
 * A pointer went down, the first enabled control at the position takes it
 *
 * @param TouchControl* controls    Controls
 * @param int32         count       Amount of controls
 * @param int32         pointer_id  Pointer id of the platform (unique while the pointer is down)
 * @param f32           x           Position in window pixels
 * @param f32           y           Position in window pixels
 *
 * @return bool The pointer belongs to a control (= not a mouse/ui pointer)
 */
static inline
bool touch_controls_pointer_down(
    TouchControl* const controls, int32 count,
    int32 pointer_id, f32 x, f32 y
) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        TouchControl* const control = &controls[i];
        if (!control->enabled
            || control->type == TOUCH_CONTROL_NONE
            || control->pointer
            || control->radius <= 0.0f
        ) {
            continue;
        }

        const f32 dx = x - control->x;
        const f32 dy = y - control->y;
        const bool hit = control->type == TOUCH_CONTROL_STICK
            ? dx * dx + dy * dy <= control->radius * control->radius
            : dx * dx <= control->radius * control->radius && dy * dy <= control->radius * control->radius;

        if (!hit) {
            continue;
        }

        control->pointer = pointer_id + 1;
        touch_control_value(control, x, y);

        return true;
    }

    return false;
}

/**
 * A pointer moved
 *
 * @return bool The pointer belongs to a control
 */
static inline
bool touch_controls_pointer_move(
    TouchControl* const controls, int32 count,
    int32 pointer_id, f32 x, f32 y
) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (controls[i].pointer == pointer_id + 1) {
            touch_control_value(&controls[i], x, y);

            return true;
        }
    }

    return false;
}

/**
 * A pointer went up (or was cancelled)
 *
 * @return bool The pointer belonged to a control
 */
static inline
bool touch_controls_pointer_up(TouchControl* const controls, int32 count, int32 pointer_id) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        TouchControl* const control = &controls[i];
        if (control->pointer == pointer_id + 1) {
            touch_control_release(control);

            return true;
        }
    }

    return false;
}

/**
 * Releases all controls (e.g. all pointers were cancelled, the app went into the background)
 */
static inline
void touch_controls_release(TouchControl* const controls, int32 count) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        touch_control_release(&controls[i]);
    }
}

/**
 * Is any control touched?
 */
static inline
bool touch_controls_are_active(const TouchControl* const controls, int32 count) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (controls[i].pointer) {
            return true;
        }
    }

    return false;
}

/**
 * Creates the virtual controller state (for input_set_controller_state())
 *
 * @param const TouchControl*   controls    Controls
 * @param int32                 count       Amount of controls
 * @param ControllerInput*      controller  Controller (completely overwritten)
 *
 * @return void
 */
static inline
void touch_controls_controller(
    const TouchControl* const __restrict controls, int32 count,
    ControllerInput* const __restrict controller
) NO_EXCEPT
{
    memset(controller, 0, sizeof(*controller));

    for (int32 i = 0; i < count; ++i) {
        const TouchControl* const control = &controls[i];
        if (control->type == TOUCH_CONTROL_STICK) {
            if (control->button + 1 >= CONTROLLER_BUTTON_SIZE) {
                continue;
            }

            const f32 x = (control->invert & TOUCH_CONTROL_INVERT_X) ? -control->value_x : control->value_x;
            const f32 y = (control->invert & TOUCH_CONTROL_INVERT_Y) ? -control->value_y : control->value_y;
            controller->button[control->button] = (int8) (x * 127.0f);
            controller->button[control->button + 1] = (int8) (y * 127.0f);
            controller->is_analog[control->button] = true;
            controller->is_analog[control->button + 1] = true;
        } else if (control->type == TOUCH_CONTROL_BUTTON) {
            if (control->button >= CONTROLLER_BUTTON_SIZE) {
                continue;
            }

            controller->button[control->button] = control->value_x > 0.0f ? 1 : 0;
        }
    }
}

#endif
