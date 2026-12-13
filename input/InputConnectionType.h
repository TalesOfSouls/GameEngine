/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_INPUT_CONNECTION_TYPE_H
#define COMS_INPUT_CONNECTION_TYPE_H

#include "../stdlib/Stdlib.h"

// Important, since some connection protocols differ between for example USB and Bluetooth (see Playstation DualSense)
enum InputConnectionType : byte {
    INPUT_CONNECTION_TYPE_NONE,
    INPUT_CONNECTION_TYPE_USB,
    INPUT_CONNECTION_TYPE_BLUETOOTH,
    INPUT_CONNECTION_TYPE_WIRELESS,

    // No physical device, e.g. the on screen controls of touch screens (input/TouchControls.h)
    INPUT_CONNECTION_TYPE_VIRTUAL,
};

#endif