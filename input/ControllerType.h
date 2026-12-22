/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_INPUT_CONTROLLER_TYPE_H
#define COMS_PLATFORM_WIN32_INPUT_CONTROLLER_TYPE_H

#include "../stdlib/Stdlib.h"

enum ControllerType {
    CONTROLLER_TYPE_NONE,
    CONTROLLER_TYPE_DUALSHOCK4,
    CONTROLLER_TYPE_DUALSENSE,
    CONTROLLER_TYPE_XBOX_360,
    CONTROLLER_TYPE_XBOX_ONE,
    CONTROLLER_TYPE_XBOX_S,
    CONTROLLER_TYPE_XBOX_GENERIC, // Used for xinput
    CONTROLLER_TYPE_OTHER,
};

// Api used to read the controllers
enum ControllerInputType : byte {
    // Async HID reads, polled once per tick (default)
    // Supports controllers with a mapping (e.g. DualShock4, DualSense)
    CONTROLLER_INPUT_TYPE_HID,

    // Supports all XInput compatible controllers (e.g. Xbox controllers), max 4 controllers
    CONTROLLER_INPUT_TYPE_XINPUT,

    // Raw input (WM_INPUT), only the latest report per controller and tick is mapped
    // WARNING: Many controllers constantly send reports (gyro, timestamps) -> floods the raw input buffer
    CONTROLLER_INPUT_TYPE_RAWINPUT,

    CONTROLLER_INPUT_TYPE_SIZE,
};

/**
 * Controller type of the usb vendor + product id
 *
 * @param uint32 vendor_id  Vendor id
 * @param uint32 product_id Product id
 *
 * @return ControllerType
 */
CONSTEXPR inline
ControllerType input_controller_type_get(uint32 vendor_id, uint32 product_id) NO_EXCEPT
{
    if (vendor_id == 0x054C) {
        // Sony
        switch (product_id) {
            case 0x05C4: // DualShock 4 (v1)
            case 0x09CC: // DualShock 4 (v2)
            case 0x0BA0: // DualShock 4 wireless adapter
                return CONTROLLER_TYPE_DUALSHOCK4;
            case 0x0CE6: // DualSense
            case 0x0DF2: // DualSense Edge
                return CONTROLLER_TYPE_DUALSENSE;
            default:
                return CONTROLLER_TYPE_OTHER;
        }
    } else if (vendor_id == 0x045E) {
        // Microsoft
        switch (product_id) {
            case 0x02E0: return CONTROLLER_TYPE_XBOX_360;
            case 0x02FF: return CONTROLLER_TYPE_XBOX_ONE;
            case 0x028E: // @question Isn't this the xbox 360 controller?
            case 0x0B12:
            case 0x0B13:
                return CONTROLLER_TYPE_XBOX_S;
            default:
                return CONTROLLER_TYPE_OTHER;
        }
    }

    return CONTROLLER_TYPE_OTHER;
}

#endif
