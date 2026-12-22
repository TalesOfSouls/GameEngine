/**
 * Controllers of the linux platform layer (evdev, /dev/input/event*), same api as platform/win32/input/InputWrapper.h
 *
 * The kernel drivers (e.g. xpad, hid-playstation, hid-nintendo) map all controllers to the same buttons + axes
 * (Documentation/input/gamepad.rst) -> no controller specific reports are needed.
 *
 * The state is polled once per tick (EVIOCGKEY/EVIOCGABS), the events of the device aren't needed.
 * The user gets the access rights to controllers from the desktop session (udev "uaccess"), no root required.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_INPUT_CONTROLLER_H
#define COMS_PLATFORM_LINUX_INPUT_CONTROLLER_H

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "../../../stdlib/Stdlib.h"
#include "../../../log/Log.h"
#include "../../../hash/GeneralHash.h"
#include "../../../input/Input.cpp"
#include "../../../utils/StringUtils.h"

#define LINUX_INPUT_DIR "/dev/input/"

#define LINUX_INPUT_BITS_SIZE(count) (((count) + 7) / 8)

FORCE_INLINE
bool input_evdev_bit_is_set(const byte* const bits, int32 bit) NO_EXCEPT
{
    return (bits[bit / 8] & (1U << (bit % 8))) != 0;
}

/**
 * Stick axis -> -127 - 127 (up/left = negative)
 */
static inline
int8 input_evdev_stick_value(const ControllerDevice* const controller, int32 axis) NO_EXCEPT
{
    input_absinfo info = {};
    if (!(controller->axes & (1U << axis))
        || ioctl(controller->fd, EVIOCGABS(axis), &info) < 0
        || info.maximum <= info.minimum
    ) {
        return 0;
    }

    const int64 range = (int64) info.maximum - info.minimum;
    const int64 value = (((int64) info.value - info.minimum) * 254 + range / 2) / range - 127;

    return (int8) oms_clamp(value, (int64) -127, (int64) 127);
}

/**
 * Trigger axis -> 0 - 127
 */
static inline
int8 input_evdev_trigger_value(const ControllerDevice* const controller, int32 axis) NO_EXCEPT
{
    input_absinfo info = {};
    if (ioctl(controller->fd, EVIOCGABS(axis), &info) < 0 || info.maximum <= info.minimum) {
        return 0;
    }

    const int64 range = (int64) info.maximum - info.minimum;
    const int64 value = ((int64) info.value - info.minimum) * 127 / range;

    return (int8) oms_clamp(value, (int64) 0, (int64) 127);
}

static inline
bool input_controller_type_is_xbox(ControllerType type) NO_EXCEPT
{
    return type == CONTROLLER_TYPE_XBOX_360
        || type == CONTROLLER_TYPE_XBOX_ONE
        || type == CONTROLLER_TYPE_XBOX_S
        || type == CONTROLLER_TYPE_XBOX_GENERIC;
}

/**
 * Maps the buttons + axes to the controller buttons of the engine
 *
 * @param ControllerInput*          controller  Controller state (out)
 * @param const ControllerDevice*   device      Device
 * @param const byte*               keys        Bit per key code (EVIOCGKEY)
 *
 * @return void
 */
static inline
void input_map_evdev(
    ControllerInput* const __restrict controller,
    const ControllerDevice* const __restrict device,
    const byte* const __restrict keys
) NO_EXCEPT
{
    // Hat (most controllers) or buttons
    const int8 hat_x = input_evdev_stick_value(device, ABS_HAT0X);
    const int8 hat_y = input_evdev_stick_value(device, ABS_HAT0Y);
    controller->button[CONTROLLER_BUTTON_DPAD_LEFT] = hat_x < 0 || input_evdev_bit_is_set(keys, BTN_DPAD_LEFT) ? 127 : 0;
    controller->button[CONTROLLER_BUTTON_DPAD_RIGHT] = hat_x > 0 || input_evdev_bit_is_set(keys, BTN_DPAD_RIGHT) ? 127 : 0;
    controller->button[CONTROLLER_BUTTON_DPAD_UP] = hat_y < 0 || input_evdev_bit_is_set(keys, BTN_DPAD_UP) ? 127 : 0;
    controller->button[CONTROLLER_BUTTON_DPAD_DOWN] = hat_y > 0 || input_evdev_bit_is_set(keys, BTN_DPAD_DOWN) ? 127 : 0;

    controller->button[CONTROLLER_BUTTON_OTHER_0] = input_evdev_bit_is_set(keys, BTN_START);
    controller->button[CONTROLLER_BUTTON_OTHER_1] = input_evdev_bit_is_set(keys, BTN_SELECT);

    controller->button[CONTROLLER_BUTTON_SHOULDER_RIGHT_BUTTON] = input_evdev_bit_is_set(keys, BTN_TR);
    controller->button[CONTROLLER_BUTTON_SHOULDER_LEFT_BUTTON] = input_evdev_bit_is_set(keys, BTN_TL);

    // The xbox driver reports the names of the buttons (X = left, Y = top) instead of the positions
    const bool is_xbox = input_controller_type_is_xbox(device->controller_type);
    controller->button[CONTROLLER_BUTTON_T] = input_evdev_bit_is_set(keys, is_xbox ? BTN_Y : BTN_NORTH);
    controller->button[CONTROLLER_BUTTON_S] = input_evdev_bit_is_set(keys, is_xbox ? BTN_X : BTN_WEST);
    controller->button[CONTROLLER_BUTTON_C] = input_evdev_bit_is_set(keys, BTN_EAST);
    controller->button[CONTROLLER_BUTTON_X] = input_evdev_bit_is_set(keys, BTN_SOUTH);

    // Default: right stick = rx/ry, triggers = z/rz
    // Generic hid controllers (no driver): right stick = z/rz, triggers = brake/gas
    const bool is_default = (device->axes & (1U << ABS_RX)) != 0;
    const int32 right_x = is_default ? ABS_RX : ABS_Z;
    const int32 right_y = is_default ? ABS_RY : ABS_RZ;
    const int32 left_trigger = is_default ? ABS_Z : ABS_BRAKE;
    const int32 right_trigger = is_default ? ABS_RZ : ABS_GAS;

    // Some controllers only have trigger buttons
    controller->button[CONTROLLER_BUTTON_SHOULDER_LEFT_TRIGGER] = (device->axes & (1U << left_trigger))
        ? input_evdev_trigger_value(device, left_trigger)
        : (input_evdev_bit_is_set(keys, BTN_TL2) ? 127 : 0);
    controller->is_analog[CONTROLLER_BUTTON_SHOULDER_LEFT_TRIGGER] = true;

    controller->button[CONTROLLER_BUTTON_SHOULDER_RIGHT_TRIGGER] = (device->axes & (1U << right_trigger))
        ? input_evdev_trigger_value(device, right_trigger)
        : (input_evdev_bit_is_set(keys, BTN_TR2) ? 127 : 0);
    controller->is_analog[CONTROLLER_BUTTON_SHOULDER_RIGHT_TRIGGER] = true;

    controller->button[CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL] = input_evdev_stick_value(device, ABS_X);
    controller->is_analog[CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL] = true;
    controller->button[CONTROLLER_BUTTON_STICK_LEFT_VERTICAL] = input_evdev_stick_value(device, ABS_Y);
    controller->is_analog[CONTROLLER_BUTTON_STICK_LEFT_VERTICAL] = true;
    controller->button[CONTROLLER_BUTTON_STICK_LEFT_BUTTON] = input_evdev_bit_is_set(keys, BTN_THUMBL);

    controller->button[CONTROLLER_BUTTON_STICK_RIGHT_HORIZONTAL] = input_evdev_stick_value(device, right_x);
    controller->is_analog[CONTROLLER_BUTTON_STICK_RIGHT_HORIZONTAL] = true;
    controller->button[CONTROLLER_BUTTON_STICK_RIGHT_VERTICAL] = input_evdev_stick_value(device, right_y);
    controller->is_analog[CONTROLLER_BUTTON_STICK_RIGHT_VERTICAL] = true;
    controller->button[CONTROLLER_BUTTON_STICK_RIGHT_BUTTON] = input_evdev_bit_is_set(keys, BTN_THUMBR);
}

/**
 * Opens an input device if it is a controller
 *
 * @param ControllerDevice* controller  Device information (fd, axes, controller_type, connection_type, device_id)
 * @param const char*       path        Device path
 *
 * @return bool false if it isn't a controller (or no access rights)
 */
static inline
bool input_evdev_open(ControllerDevice* const __restrict controller, const char* const __restrict path) NO_EXCEPT
{
    const int32 fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }

    byte keys[LINUX_INPUT_BITS_SIZE(KEY_CNT)] = {};
    byte axes[LINUX_INPUT_BITS_SIZE(ABS_CNT)] = {};
    input_id id = {};

    // The motion sensors + touchpads of the controllers are separate devices without BTN_GAMEPAD
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0
        || ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(axes)), axes) < 0
        || ioctl(fd, EVIOCGID, &id) < 0
        || !input_evdev_bit_is_set(keys, BTN_GAMEPAD)
        || !input_evdev_bit_is_set(axes, ABS_X)
    ) {
        close(fd);

        return false;
    }

    // Unique id of the controller (e.g. bluetooth address) or the usb port
    char unique[128] = {};
    if (ioctl(fd, EVIOCGUNIQ(sizeof(unique) - 1), unique) <= 0 || !unique[0]) {
        ioctl(fd, EVIOCGPHYS(sizeof(unique) - 1), unique);
    }

    char name[128] = {};
    ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);

    controller->fd = fd;
    memcpy(&controller->axes, axes, sizeof(controller->axes));
    controller->device_id = hash_fnv1a(unique) ^ (((uint64) id.vendor << 16) | id.product);
    controller->connection_type = id.bustype == BUS_BLUETOOTH ? INPUT_CONNECTION_TYPE_BLUETOOTH : INPUT_CONNECTION_TYPE_USB;

    // Many controllers of other vendors use the xbox driver ("... X-Box ... pad")
    controller->controller_type = input_controller_type_get(id.vendor, id.product);
    if (controller->controller_type == CONTROLLER_TYPE_OTHER
        && (id.vendor == 0x045E || str_find(name, "X-Box") || str_find(name, "Xbox"))
    ) {
        controller->controller_type = CONTROLLER_TYPE_XBOX_GENERIC;
    }

    return true;
}

/**
 * Checks all input devices and assigns new controllers to an input
 *
 * @param Input*        states          Input states
 * @param int32         count           Amount of input states
 * @param const byte*   preferred_types Which InputType is preferred for which state
 *
 * @return uint32 Bit field of the inputs that got a new controller
 */
static inline
uint32 input_controllers_rescan(
    Input* const __restrict states, int32 count,
    const byte* const __restrict preferred_types = NULL
) NO_EXCEPT
{
    DIR* const dir = opendir(LINUX_INPUT_DIR);
    if (!dir) {
        return 0;
    }

    uint32 changed = 0;
    while (const dirent* const entry = readdir(dir)) {
        if (str_compare(entry->d_name, "event", sizeof("event") - 1) != 0) {
            continue;
        }

        char path[sizeof(LINUX_INPUT_DIR) + sizeof(entry->d_name)];
        str_concat_new(
            path,
            LINUX_INPUT_DIR, (int32) (sizeof(LINUX_INPUT_DIR) - 1),
            entry->d_name, (int32) str_length(entry->d_name)
        );

        ControllerDevice device = {};
        if (!input_evdev_open(&device, path)) {
            continue;
        }

        // Same controller as before -> same input
        int32 index = input_controller_find_by_device_id(states, count, device.device_id);
        if (index >= 0 && states[index].controller.connection_type) {
            // Already connected
            close(device.fd);

            continue;
        }

        if (index < 0) {
            index = input_state_assign(states, count, INPUT_DEVICE_KIND_CONTROLLER, preferred_types);
        }

        if (index < 0) {
            close(device.fd);

            continue;
        }

        Input* const input = &states[index];
        input->controller.connection_type = device.connection_type;
        input->controller.controller_type = device.controller_type;
        input->controller.device_id = device.device_id;
        input->controller.fd = device.fd;
        input->controller.axes = device.axes;
        input->device_types |= INPUT_TYPE_CONTROLLER;
        input_state_connection_update(input);

        LOG_1("[INFO] Controller connected to input %d", index);

        changed |= 1U << index;
    }

    closedir(dir);

    return changed;
}

/**
 * Disconnects the controller of an input
 *
 * The keys of the controller are released, keyboard/mouse of the same input are not affected
 * The device id is kept -> the same controller reconnects to the same input
 */
static inline
void input_controller_disconnect(Input* const input) NO_EXCEPT
{
    close(input->controller.fd);
    input->controller.fd = -1;
    input->controller.connection_type = INPUT_CONNECTION_TYPE_NONE;

    input_release_keys(input, INPUT_DEVICE_KIND_CONTROLLER);
    input_state_connection_update(input);

    LOG_1("[INFO] Controller disconnected");
}

/**
 * Polls all connected controllers (once per tick, after input_frame_begin)
 *
 * @param Input*    states  Input states
 * @param int32     count   Amount of input states
 * @param uint64    time    Time
 *
 * @return uint32 Bit field of the inputs whose controller disconnected
 */
static inline
uint32 input_controllers_poll(Input* const states, int32 count, uint64 time) NO_EXCEPT
{
    uint32 disconnected = 0;
    for (int32 i = 0; i < count; ++i) {
        Input* const input = &states[i];
        if (!input->controller.connection_type) {
            continue;
        }

        byte keys[LINUX_INPUT_BITS_SIZE(KEY_CNT)] = {};
        if (ioctl(input->controller.fd, EVIOCGKEY(sizeof(keys)), keys) < 0) {
            // ENODEV = unplugged
            input_controller_disconnect(input);
            disconnected |= 1U << i;

            continue;
        }

        ControllerInput controller = {};
        input_map_evdev(&controller, &input->controller, keys);
        input_set_controller_state(input, &controller, time);
        input->time_last_input_check = time;
    }

    return disconnected;
}

/**
 * Closes all controllers
 */
static inline
void input_controllers_cleanup(Input* const states, int32 count) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        if (states[i].controller.connection_type) {
            input_controller_disconnect(&states[i]);
        }
    }
}

/**
 * Registers for new input devices
 *
 * @return int32 Handle for input_devices_have_changed(), -1 = not available
 */
static inline
int32 input_device_notification_register() NO_EXCEPT
{
    const int32 fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);

    // IN_ATTRIB: the access rights are set after the device was created
    if (fd >= 0 && inotify_add_watch(fd, LINUX_INPUT_DIR, IN_CREATE | IN_ATTRIB) < 0) {
        close(fd);
        LOG_1("[WARNING] Couldn't register device notifications");

        return -1;
    }

    return fd;
}

static inline
void input_device_notification_unregister(int32* const notification) NO_EXCEPT
{
    if (*notification >= 0) {
        close(*notification);
        *notification = -1;
    }
}

/**
 * Checks if new input devices were connected since the last call (doesn't block)
 *
 * @param int32 notification Handle of input_device_notification_register()
 *
 * @return bool
 */
static inline
bool input_devices_have_changed(int32 notification) NO_EXCEPT
{
    if (notification < 0) {
        return false;
    }

    // We don't need to know which device it is
    alignas(inotify_event) char buffer[4096];
    bool changed = false;
    while (read(notification, buffer, sizeof(buffer)) > 0) {
        changed = true;
    }

    return changed;
}

#endif
