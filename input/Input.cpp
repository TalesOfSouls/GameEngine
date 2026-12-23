/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_INPUT_C
#define COMS_INPUT_C

#include "../stdlib/Stdlib.h"
#include "../utils/BitUtils.h"
#include "../utils/StringUtils.h"
#include "../memory/BufferMemory.cpp"
#include "ControllerInput.h"
#include "InputConnectionType.h"
#include "Input.h"
#include "KeyCodes.h"

#ifdef _WIN32
    #include "../platform/win32/UtilsWin32.h"
#endif

// Finds the first input with a mouse (fallback = keyboard)
FORCE_INLINE
Input* input_kbm_find(Input* input, int count) NO_EXCEPT
{
    for (int i = 0; i < count; ++i) {
        if (input[i].mouse.handle[0]) {
            return &input[i];
        }
    }

    for (int i = 0; i < count; ++i) {
        if (input[i].keyboard.handle[0]) {
            return &input[i];
        }
    }

    return NULL;
}

FORCE_INLINE
v2_int16 input_keyboard_find_by_handle(Input* input, int count, InputHandle handle) NO_EXCEPT
{
    for (int16 i = 0; i < count; ++i) {
        for (int16 h = 0; h < ARRAY_COUNT(input[i].keyboard.handle); ++h) {
            if (input[i].keyboard.handle[h] == handle) {
                return {i, h};
            }
        }
    }

    return {-1, -1};
}

FORCE_INLINE
v2_int16 input_mouse_find_by_handle(Input* input, int count, InputHandle handle) NO_EXCEPT
{
    for (int16 i = 0; i < count; ++i) {
        for (int16 h = 0; h < ARRAY_COUNT(input[i].mouse.handle); ++h) {
            if (input[i].mouse.handle[h] == handle) {
                return {i, h};
            }
        }
    }

    return {-1, -1};
}

#if _WIN32
// Only the windows apis identify controllers by a handle
FORCE_INLINE
v2_int16 input_controller_find_by_handle(Input* input, int count, InputHandle handle) NO_EXCEPT
{
    for (int16 i = 0; i < count; ++i) {
        if (input[i].controller.connection_type && input[i].controller.handle == handle) {
            return {i, 0};
        }
    }

    return {-1, -1};
}
#endif

// Is any device connected to the input?
CONSTEXPR FORCE_INLINE
bool input_state_is_connected(const Input* const input) NO_EXCEPT
{
    return input->keyboard.handle[0] || input->mouse.handle[0] || input->controller.connection_type;
}

// Updates connection_type after a device (dis-)connected
inline
void input_state_connection_update(Input* const input) NO_EXCEPT
{
    if (input->controller.connection_type) {
        input->connection_type = input->controller.connection_type;
    } else if (input->keyboard.handle[0] || input->mouse.handle[0]) {
        // @bug This is not always true, how to check?
        input->connection_type = INPUT_CONNECTION_TYPE_USB;
    } else {
        input->connection_type = INPUT_CONNECTION_TYPE_NONE;
    }
}

/**
 * Amount of inputs that need to be handled = highest connected input + 1
 *
 * Inputs in between may be disconnected, they don't have any active keys -> handling them is cheap
 * This keeps the input index stable (e.g. player 2 stays player 2 even if player 1 disconnects)
 */
CONSTEXPR inline
int32 input_active_state_count(const Input* const states, int32 count) NO_EXCEPT
{
    for (int32 i = count - 1; i >= 0; --i) {
        if (input_state_is_connected(&states[i])) {
            return i + 1;
        }
    }

    return 0;
}

// Check if the input has a specific input device set
CONSTEXPR FORCE_INLINE
bool input_device_slot_is_free(const Input* const input, InputDeviceKind kind) NO_EXCEPT
{
    switch (kind) {
        case INPUT_DEVICE_KIND_KEYBOARD:
            return !input->keyboard.handle[0];
        case INPUT_DEVICE_KIND_MOUSE:
            return !input->mouse.handle[0];
        case INPUT_DEVICE_KIND_CONTROLLER:
            return !input->controller.connection_type;
        default:
            return false;
    }
}

/**
 * Finds the input state a new device should be assigned to
 *
 * Inputs the user configured for this device type come first (e.g. input 0 = kbm + controller -> shared by default).
 * Otherwise we take an input without user configuration that is not used by another device type, this way
 * additional devices get their own input.
 *
 * Reconnects of known devices are handled by the caller (device name/id matching)
 *
 * @param const byte* preferred_types Which InputType is preferred for which state
 *
 * @return int32 Input index (-1 = no input available)
 */
CONSTEXPR inline
int32 input_state_assign(
    const Input* const __restrict states, int32 count,
    InputDeviceKind kind,
    const byte* const __restrict preferred_types = NULL
) NO_EXCEPT
{
    const byte type = kind == INPUT_DEVICE_KIND_CONTROLLER
        ? INPUT_TYPE_CONTROLLER
        : INPUT_TYPE_MOUSE_KEYBOARD;

    if (preferred_types) {
        for (int32 i = 0; i < count; ++i) {
            if ((preferred_types[i] & type)
                && input_device_slot_is_free(&states[i], kind)
            ) {
                return i;
            }
        }
    }

    for (int32 i = 0; i < count; ++i) {
        if ((preferred_types && preferred_types[i])
            || !input_device_slot_is_free(&states[i], kind)
        ) {
            continue;
        }

        // Don't mix device types of different players (e.g. second keyboard + second controller)
        const bool other_connected = kind == INPUT_DEVICE_KIND_CONTROLLER
            ? (states[i].keyboard.handle[0] || states[i].mouse.handle[0])
            : (bool) states[i].controller.connection_type;

        if (!other_connected) {
            return i;
        }
    }

    return -1;
}

// Finds a controller by its device id (also disconnected ones -> reconnect)
CONSTEXPR inline
int32 input_controller_find_by_device_id(const Input* const states, int32 count, uint64 device_id) NO_EXCEPT
{
    if (!device_id) {
        return -1;
    }

    for (int32 i = 0; i < count; ++i) {
        if (states[i].controller.device_id == device_id) {
            return i;
        }
    }

    return -1;
}

/**
 * Releases all active keys of a device kind (e.g. device disconnected)
 *
 * The keys are set to released instead of being removed -> everyone sees the release once
 * They are removed by input_frame_begin() at the beginning of the next tick
 * Other devices of the same input keep their keys (e.g. controller disconnects, keyboard is still connected)
 *
 * @performance I don't think I absolutely need this function.
 *              It is only used on device disconnects
 *              and I don't think I have to handle the full key state cycle in such cases
 */
inline
void input_release_keys(Input* const input, InputDeviceKind kind) NO_EXCEPT
{
    InputState* const state = &input->state;

    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        InputKey* const key = &state->active_keys[i];
        if (!key->scan_code) {
            continue;
        }

        bool matches;
        switch (kind) {
            case INPUT_DEVICE_KIND_KEYBOARD: {
                matches = (key->scan_code & INPUT_KEYBOARD_PREFIX) != 0;
             } break;
            case INPUT_DEVICE_KIND_MOUSE: {
                matches = !(key->scan_code & (INPUT_KEYBOARD_PREFIX | INPUT_CONTROLLER_PREFIX));
             } break;
            case INPUT_DEVICE_KIND_CONTROLLER: {
                matches = (key->scan_code & INPUT_CONTROLLER_PREFIX) != 0;
             } break;
            default: {
                matches = false;
            }
        }

        if (!matches || (key->key_state & KEY_PRESS_TYPE_RELEASED)) {
            continue;
        }

        key->key_state = (key->key_state & KEY_PRESS_TYPE_PRESSED)
            ? (KEY_PRESS_TYPE_PRESSED | KEY_PRESS_TYPE_RELEASED)
            : KEY_PRESS_TYPE_RELEASED;
    }

    if (kind == INPUT_DEVICE_KIND_CONTROLLER) {
        memset(state->dx, 0, sizeof(state->dx));
        memset(state->dy, 0, sizeof(state->dy));
    }

    input->general_states |= INPUT_STATE_GENERAL_INPUT_CHANGE;
}

/**
 * Adds a handle to a kbm device
 *
 * @return bool false if the handle list is full
 */
inline
bool input_kbm_handle_add(KBMDevice* const device, InputHandle handle) NO_EXCEPT
{
    for (int32 i = 0; i < ARRAY_COUNT(device->handle); ++i) {
        if (device->handle[i] == handle) {
            return true;
        } else if (!device->handle[i]) {
            device->handle[i] = handle;
            return true;
        }
    }

    return false;
}

/**
 * Removes a handle from a kbm device and keeps the list compact
 *
 * @return bool true if the handle was found
 */
inline
bool input_kbm_handle_remove(KBMDevice* const device, InputHandle handle) NO_EXCEPT
{
    for (int32 i = 0; i < ARRAY_COUNT(device->handle); ++i) {
        if (device->handle[i] != handle) {
            continue;
        }

        for (int32 j = i; j < ARRAY_COUNT(device->handle) - 1; ++j) {
            device->handle[j] = device->handle[j + 1];
        }

        device->handle[ARRAY_COUNT(device->handle) - 1] = NULL;

        return true;
    }

    return false;
}

// Both hotkey mappings (Input::input_mappings)
static FORCE_INLINE CONSTEXPR
size_t input_mapping_memory_size(uint8 count) NO_EXCEPT
{
    return count * sizeof(Hotkey) * 2;
}

// Hotkey mappings + hotkey index (one block, the index follows the mappings)
static FORCE_INLINE CONSTEXPR
size_t input_memory_size(uint8 count) NO_EXCEPT
{
    return input_mapping_memory_size(count) + count * sizeof(HotkeyIndexEntry) * 2;
}

// count = count of possible hotkeys
inline
void input_init(Input* const input, uint8 count, BufferMemory* const buf) NO_EXCEPT
{
    static_assert(alignof(HotkeyIndexEntry) <= alignof(Hotkey) && sizeof(Hotkey) % alignof(HotkeyIndexEntry) == 0);

    input->hotkey_count = count;

    const size_t size = input_memory_size(input->hotkey_count);

    input->input_mappings[0] = (Hotkey *) memory_get(buf, size, alignof(Hotkey));
    input->input_mappings[1] = input->input_mappings[0] + input->hotkey_count;
    input->hotkey_index = (HotkeyIndexEntry *) (input->input_mappings[1] + input->hotkey_count);
    input->hotkey_index_count = 0;
    input->hotkey_index_dirty = true;

    // This clears both mappings[0] and mappings[1] + the index
    memset(input->input_mappings[0], 0, size);

    DEBUG_MEMORY_SUBREGION((uintptr_t) input->input_mappings[0], size);
}

// Resets the mapping
// Usually used for re-assigning hotkeys
FORCE_INLINE
void input_mapping_reset(Input* const input) NO_EXCEPT
{
    // This clears both mappings[0] and mappings[1]
    memset(input->input_mappings[0], 0, input_mapping_memory_size(input->hotkey_count));
    memset(&input->state, 0, sizeof(input->state));
    input->hotkey_index_dirty = true;
}

/**
 * Hotkey mapping of a device type
 * Mouse + keyboard use input_mappings[0], the controller uses input_mappings[1] if the input also has
 * mouse + keyboard hotkeys, otherwise input_mappings[0]
 *
 * @param Input*    input       Input state
 * @param byte      types       Device types the hotkeys were set up for (InputType)
 * @param bool      controller  Controller or mouse + keyboard mapping
 *
 * @return Hotkey* NULL if the input has no hotkeys for this device type
 */
FORCE_INLINE
Hotkey* input_hotkey_mapping(Input* const input, byte types, bool controller) NO_EXCEPT
{
    if (!controller) {
        return (types & INPUT_TYPE_MOUSE_KEYBOARD) ? input->input_mappings[0] : NULL;
    } else if (!(types & INPUT_TYPE_CONTROLLER)) {
        return NULL;
    }

    return (types & INPUT_TYPE_MOUSE_KEYBOARD)
        ? input->input_mappings[1]
        : input->input_mappings[0];
}

/**
 * Removes keys from the active keys
 *
 *      KEY_PRESS_TYPE_RELEASED = keys that were released (incl. PRESSED | RELEASED),
 *      KEY_PRESS_TYPE_NONE     = ALL keys, hard reset (e.g. window lost focus, window changes, hotkey remapping)
 *                                otherwise keys could get stuck since we never receive their release event
 */
inline
void input_clean_state(InputKey* const active_keys, KeyPressType press_status = KEY_PRESS_TYPE_RELEASED) NO_EXCEPT
{
    if (press_status) {
        for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
            if (active_keys[i].key_state & press_status) {
                memset(&active_keys[i], 0, sizeof(InputKey));
            }
        }
    } else {
        memset(active_keys, 0, MAX_KEY_PRESSES * sizeof(InputKey));
    }
}

/**
 * MUST be called once per tick for every input BEFORE the new input events are applied
 *      - keys released in the last tick are removed
 *      - keys pressed in the last tick become held
 *      - per tick values (mouse/stick delta, typed text, change flag) are reset
 *
 * This way everybody in the same tick (hotkeys, ui, game logic) sees the same key states incl. releases
 */
inline
void input_frame_begin(Input* const input) NO_EXCEPT
{
    InputState* const state = &input->state;

    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        InputKey* const key = &state->active_keys[i];

        if (key->key_state & KEY_PRESS_TYPE_RELEASED) {
            ZERO_PTR(key);
        } else if (key->key_state & KEY_PRESS_TYPE_PRESSED) {
            key->key_state = KEY_PRESS_TYPE_HELD;
        }
    }

    memset(state->dx, 0, sizeof(state->dx));
    memset(state->dy, 0, sizeof(state->dy));
    state->text_count = 0;

    input->general_states &= ~INPUT_STATE_GENERAL_INPUT_CHANGE;
}

// @param exclude_flags Keys with any of these InputKeyFlag are ignored (e.g. text keys while typing)
CONSTEXPR FORCE_INLINE
bool input_action_exists(
    const InputKey* const active_keys, int16 key,
    byte press_type = KEY_PRESS_TYPE_PRESSED, byte exclude_flags = 0
) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_keys[i].scan_code == (uint16) key
            && (active_keys[i].key_state & press_type)
            && !(active_keys[i].flags & exclude_flags)
        ) {
            return true;
        }
    }

    return false;
}

CONSTEXPR FORCE_INLINE
bool input_action_is_processed(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_keys[i].scan_code == (uint16) key
            && (active_keys[i].flags & INPUT_KEY_FLAG_PROCESSED)
        ) {
            return true;
        }
    }

    return false;
}

// Active key slot of a key (NULL = not active)
CONSTEXPR FORCE_INLINE
const InputKey* input_key_find(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_keys[i].scan_code == (uint16) key) {
            return &active_keys[i];
        }
    }

    return NULL;
}

CONSTEXPR FORCE_INLINE
bool input_is_down(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    const InputKey* const input_key = input_key_find(active_keys, key);
    return input_key && !(input_key->key_state & KEY_PRESS_TYPE_RELEASED);
}

CONSTEXPR FORCE_INLINE
bool input_is_pressed(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    const InputKey* const input_key = input_key_find(active_keys, key);
    return input_key && (input_key->key_state & KEY_PRESS_TYPE_PRESSED);
}

CONSTEXPR FORCE_INLINE
bool input_is_held(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    const InputKey* const input_key = input_key_find(active_keys, key);
    return input_key && (input_key->key_state & KEY_PRESS_TYPE_HELD);
}

CONSTEXPR FORCE_INLINE
bool input_is_released(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    const InputKey* const input_key = input_key_find(active_keys, key);
    return input_key && (input_key->key_state & KEY_PRESS_TYPE_RELEASED);
}

// Value of an active key (e.g. mouse wheel movement, stick value), 0 = key not active
CONSTEXPR FORCE_INLINE
int16 input_key_value(const InputKey* const active_keys, int16 key) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_keys[i].scan_code == key) {
            return active_keys[i].value;
        }
    }

    return 0;
}

CONSTEXPR FORCE_INLINE
bool inputs_are_down(
    const InputKey* const active_keys,
    int16 key0, int16 key1 = 0, int16 key2 = 0, int16 key3 = 0, int16 key4 = 0
) NO_EXCEPT
{
    return (key0 != 0 && input_is_down(active_keys, key0))
        && (key1 == 0 || input_is_down(active_keys, key1))
        && (key2 == 0 || input_is_down(active_keys, key2))
        && (key3 == 0 || input_is_down(active_keys, key3))
        && (key4 == 0 || input_is_down(active_keys, key4));
}

// We are binding hotkeys bi-directional:
//      * Which keys are required for a certain hotkey
//      * What are the hotkeys a key can trigger
inline void
input_add_hotkey(
    Hotkey* const mapping, uint8 hotkey,
    int16 key0, int16 key1 = 0, int16 key2 = 0,
    byte press_type = KEY_PRESS_TYPE_PRESSED
) NO_EXCEPT
{
    // Hotkey enums should start at 1 but in our array we are 0-indexed
    --hotkey;

    Hotkey* key = &mapping[hotkey];

    key->key_state = press_type;

    // Define required keys for hotkey
    int32 count = 0;
    key->scan_codes[count++] = key0;

    if (key1) {
        key->scan_codes[count++] = key1;
    }

    if (key2) {
        key->scan_codes[count++] = key2;
    }
}

inline void
input_add_hotkey(
    Hotkey* const __restrict mapping, uint8 hotkey,
    const Hotkey* const __restrict key
) NO_EXCEPT
{
    // Hotkey enums should start at 1 but in our array we are 0-indexed
    --hotkey;
    memcpy(&mapping[hotkey], key, sizeof(*key));
}

CONSTEXPR FORCE_INLINE HOT_CODE
bool hotkey_is_active(const uint16* const active_hotkeys, uint16 hotkey) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_hotkeys[i] == hotkey) {
            return true;
        }
    }

    return false;
}

CONSTEXPR FORCE_INLINE
int32 hotkey_key_count(const Hotkey* const key) NO_EXCEPT
{
    return (key->scan_codes[0] != 0) + (key->scan_codes[1] != 0) + (key->scan_codes[2] != 0);
}

/**
 * State of the keys of a hotkey independent from the hotkey evaluation
 * Useful for hotkeys that need the full press/hold/release cycle (e.g. ui pointer button, drag & drop)
 * Both mappings are checked, the first mapping where all keys are active wins
 *
 * @return byte KeyPressType flags:
 *           PRESSED  = all keys are down and at least one went down this tick
 *           HELD     = all keys are down
 *           RELEASED = all keys are active and at least one went up this tick
 *           0        = not active
 */
CONSTEXPR inline
byte input_hotkey_key_state(const Input* const input, uint16 hotkey) NO_EXCEPT
{
    ASSERT_TRUE(hotkey && hotkey <= input->hotkey_count);

    for (int32 m = 0; m < 2; ++m) {
        const Hotkey* const key = &input->input_mappings[m][hotkey - 1];

        byte state = KEY_PRESS_TYPE_HELD;
        bool any = false;
        for (int32 i = 0; i < MAX_HOTKEY_COMBINATION; ++i) {
            if (!key->scan_codes[i]) {
                continue;
            }

            const InputKey* const active = input_key_find(input->state.active_keys, key->scan_codes[i]);
            if (!active) {
                any = false;
                break;
            }

            any = true;
            state = (byte) (state | (active->key_state & (KEY_PRESS_TYPE_PRESSED | KEY_PRESS_TYPE_RELEASED)));

            // A released key is not down anymore
            if ((active->key_state & KEY_PRESS_TYPE_RELEASED)
                && !(active->key_state & KEY_PRESS_TYPE_PRESSED)
            ) {
                state = (byte) (state & ~KEY_PRESS_TYPE_HELD);
            }
        }

        if (any) {
            // pressed AND released within one tick -> not held
            if (state & KEY_PRESS_TYPE_RELEASED) {
                state = (byte) (state & ~KEY_PRESS_TYPE_HELD);
            }

            return state;
        }
    }

    return 0;
}

// Hotkey keys are currently down (pressed or held)
CONSTEXPR FORCE_INLINE
bool input_hotkey_is_down(const Input* const input, uint16 hotkey) NO_EXCEPT
{
    const byte state = input_hotkey_key_state(input, hotkey);

    // Branchless: held or (pressed and not released)
    return ((state & KEY_PRESS_TYPE_HELD) != 0)
        | ((state & (KEY_PRESS_TYPE_PRESSED | KEY_PRESS_TYPE_RELEASED)) == KEY_PRESS_TYPE_PRESSED);
}

/**
 * Value of the first key of a hotkey (e.g. mouse wheel delta, stick deflection)
 *
 * @return int16 0 if the hotkey is not active
 */
CONSTEXPR inline
int16 input_hotkey_value(const Input* const input, uint16 hotkey, int16* const scan_code = NULL) NO_EXCEPT
{
    ASSERT_TRUE(hotkey && hotkey <= input->hotkey_count);

    for (int32 m = 0; m < 2; ++m) {
        for (int32 i = 0; i < MAX_HOTKEY_COMBINATION; ++i) {
            const int16 code = input->input_mappings[m][hotkey - 1].scan_codes[i];
            if (!code) {
                continue;
            }

            const InputKey* const active = input_key_find(input->state.active_keys, code);
            if (active) {
                if (scan_code) {
                    *scan_code = code;
                }

                return active->value;
            }
        }
    }

    return 0;
}

// similar to hotkey_is_active but instead of just performing a lookup in the input_hotkey_state created results
// this is actively checking the current input state (not the hotkey state)
//
// A hotkey is active if ALL of its keys are down (or in the hotkey key state)
// and at least ONE key is in the hotkey key state
//      e.g. shift + tab (PRESSED): shift is held since a while, tab was pressed this tick -> active
inline HOT_CODE
bool hotkey_keys_are_active(
    const InputKey* const __restrict active_keys,
    const Hotkey* const __restrict mapping,
    uint16 hotkey,
    byte exclude_flags = 0
) NO_EXCEPT
{
    // Hotkeys are 0-indexed but the enum starts at 1
    --hotkey;

    const Hotkey* key = &mapping[hotkey];

    bool any_in_state = false;
    bool has_keys = false;
    for (int32 i = 0; i < MAX_HOTKEY_COMBINATION; ++i) {
        const int16 code = key->scan_codes[i];
        if (!code) {
            continue;
        }

        has_keys = true;

        const InputKey* const active = input_key_find(active_keys, code);
        if (!active || (active->flags & exclude_flags)) {
            return false;
        }

        const bool in_state = (active->key_state & key->key_state) != 0;
        const bool down = !(active->key_state & KEY_PRESS_TYPE_RELEASED)
            || (active->key_state & KEY_PRESS_TYPE_PRESSED);

        if (!in_state && !down) {
            return false;
        }

        any_in_state |= in_state;
    }

    return has_keys && any_in_state;
}

CONSTEXPR inline HOT_CODE
bool hotkey_keys_are_processed(
    const InputKey* const __restrict active_keys,
    const Hotkey* const __restrict mapping,
    uint16 hotkey
) NO_EXCEPT
{
    // Hotkeys are 0-indexed but the enum starts at 1
    --hotkey;

    const Hotkey* key = &mapping[hotkey];
    // If the hotkey allows held state (instead of just press/release),
    // the key is never considered processed
    if (key->key_state & KEY_PRESS_TYPE_HELD) {
        return false;
    }

    const int16 key0 = key->scan_codes[0];
    const int16 key1 = key->scan_codes[1];
    const int16 key2 = key->scan_codes[2];

    return (key0 || key1 || key2)
        && input_action_is_processed(active_keys, key0)
        && (!key1 || input_action_is_processed(active_keys, key1))
        && (!key2 || input_action_is_processed(active_keys, key2));
}

inline HOT_CODE
void hotkey_set_processed(
    InputKey* const __restrict active_keys,
    const Hotkey* const __restrict mapping,
    uint16 hotkey
) NO_EXCEPT
{
    // Hotkeys are 0-indexed but the enum starts at 1
    --hotkey;

    const Hotkey* const key = &mapping[hotkey];
    const int16 key0 = key->scan_codes[0];
    const int16 key1 = key->scan_codes[1];
    const int16 key2 = key->scan_codes[2];

    for (int i = 0; i < MAX_KEY_PRESSES; ++i) {
        if ((key0 && key0 == active_keys[i].scan_code)
            || (key1 && key1 == active_keys[i].scan_code)
            || (key2 && key2 == active_keys[i].scan_code)
        ) {
            active_keys[i].flags |= INPUT_KEY_FLAG_PROCESSED;
        }
    }
}

/**
 * Applies a key event to the active keys
 *
 * @return InputKey* The active key (NULL if all key slots are in use)
 */
inline HOT_CODE
InputKey* input_set_state(
    InputKey* const __restrict active_keys,
    const InputKey* const __restrict new_key
) NO_EXCEPT
{
    InputKey* free_state = NULL;

    // Insert new key state or change if key already exists
    for (int i = 0; i < MAX_KEY_PRESSES; ++i) {
        InputKey* key = &active_keys[i];

        if (!free_state && key->scan_code == 0) {
            free_state = key;
        } else if (key->scan_code == new_key->scan_code) {
            if (new_key->key_state & KEY_PRESS_TYPE_PRESSED) {
                // Key repeat (e.g. OS key repeat, controllers report pressed buttons on every poll)
                // A key that went down this tick stays PRESSED, otherwise it is HELD
                // A key that was released this tick and pressed again is PRESSED again
                if (key->key_state & KEY_PRESS_TYPE_RELEASED) {
                    key->key_state = KEY_PRESS_TYPE_PRESSED;
                    key->flags = 0;
                } else if (!(key->key_state & KEY_PRESS_TYPE_PRESSED)) {
                    key->key_state = KEY_PRESS_TYPE_HELD;
                }
            } else if (new_key->key_state & KEY_PRESS_TYPE_RELEASED) {
                // Pressed AND released within this tick -> keep the press, otherwise it would get lost
                key->key_state = (key->key_state & KEY_PRESS_TYPE_PRESSED)
                    ? (KEY_PRESS_TYPE_PRESSED | KEY_PRESS_TYPE_RELEASED)
                    : KEY_PRESS_TYPE_RELEASED;
            } else {
                key->key_state = new_key->key_state;
            }

            key->value += new_key->value;
            key->time = new_key->time;

            return key;
        }
    }

    if (!free_state) {
        return NULL;
    }

    memcpy(free_state, new_key, sizeof(*new_key));

    return free_state;
}


inline HOT_CODE
bool input_has_active_keys(InputKey* const __restrict active_keys) NO_EXCEPT {
    for (int i = 0; i < MAX_KEY_PRESSES; ++i) {
        if (active_keys[i].scan_code && active_keys[i].key_state) {
            return true;
        }
    }

    return false;
}

/**
 * Counts the keys/buttons that went down this tick (e.g. for the actions per minute)
 *
 * Held keys and OS key repeats are not counted (they are HELD after the first tick),
 * mouse movement and the mouse wheel are no presses
 *
 * @param const InputKey* active_keys Active keys of an input state
 *
 * @return int32
 */
CONSTEXPR inline
int32 input_pressed_count(const InputKey* const __restrict active_keys) NO_EXCEPT
{
    int32 count = 0;
    for (int i = 0; i < MAX_KEY_PRESSES; ++i) {
        count += (active_keys[i].scan_code && (active_keys[i].key_state & KEY_PRESS_TYPE_PRESSED)) ? 1 : 0;
    }

    return count;
}

// Default controller pointer axes: right stick = dx/dy[0] (camera, virtual cursor), left stick = dx/dy[1] (movement)
FORCE_INLINE
void input_controller_axes_default(Input* const input) NO_EXCEPT
{
    input->controller_axes[0] = CONTROLLER_BUTTON_STICK_RIGHT_HORIZONTAL;
    input->controller_axes[1] = CONTROLLER_BUTTON_STICK_RIGHT_VERTICAL;
    input->controller_axes[2] = CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL;
    input->controller_axes[3] = CONTROLLER_BUTTON_STICK_LEFT_VERTICAL;
}

/**
 * Current value of a controller axis (-128 - 127), 0 if it is inside the deadzone or not mapped
 * The axes are active keys with absolute values
 *
 * @param uint32 button ControllerButton (e.g. Input::controller_axes[0])
 */
CONSTEXPR inline
int32 input_controller_axis_value(const Input* const input, uint32 button) NO_EXCEPT
{
    if (button >= CONTROLLER_BUTTON_SIZE) {
        return 0;
    }

    const uint16 scan_code = (uint16) (INPUT_CONTROLLER_PREFIX | button);
    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        const InputKey* const key = &input->state.active_keys[i];
        if (key->scan_code == scan_code && !(key->key_state & KEY_PRESS_TYPE_RELEASED)) {
            return key->value;
        }
    }

    return 0;
}

/**
 * Stick deflection -> speed factor (-1.0 - 1.0)
 * The deadzone is removed (the movement starts at 0 at the edge of the deadzone) + response curve
 * Use it for time based movement (e.g. speed * dt), independent of the tick rate
 */
inline
f32 input_controller_axis_speed(int32 value, int32 deadzone) NO_EXCEPT
{
    const int32 magnitude = abs(value);
    if (magnitude <= deadzone) {
        return 0.0f;
    }

    // WARNING: oms_min/oms_max are branchless and only work for int types
    const f32 range = (f32) oms_max(127 - deadzone, 1);
    const f32 normalized = oms_min((f32) (magnitude - deadzone) / range, 1.0f);

    // Response curve (~x^2.5): small deflections move slowly (precise), full deflection moves fast
    const f32 speed = normalized * normalized * (0.4f + 0.6f * normalized);

    return value < 0 ? -speed : speed;
}

/**
 * Splits a stick axis into its two directions (0 - 127 each)
 *
 * @param ControllerButton negative Direction of negative values (up for vertical axes, left for horizontal axes)
 */
static inline
void input_controller_axis_split(
    ControllerInput* const controller,
    ControllerButton axis,
    ControllerButton negative, ControllerButton positive
) NO_EXCEPT
{
    const int32 value = controller->button[axis];

    // -(-128) doesn't fit into int8
    controller->button[negative] = (int8) (value < 0
        ? oms_min(-value, 127)
        : 0
    );
    controller->button[positive] = (int8) (value > 0 ? value : 0);
    controller->is_analog[negative] = true;
    controller->is_analog[positive] = true;
}

/**
 * Creates the stick direction keys from the stick axes (e.g. CONTROLLER_BUTTON_STICK_LEFT_UP)
 * Up is negative for all controllers (same as the window coordinates)
 */
inline
void input_controller_stick_directions(ControllerInput* const controller) NO_EXCEPT
{
    input_controller_axis_split(
        controller, CONTROLLER_BUTTON_STICK_LEFT_VERTICAL,
        CONTROLLER_BUTTON_STICK_LEFT_UP, CONTROLLER_BUTTON_STICK_LEFT_DOWN
    );
    input_controller_axis_split(
        controller, CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL,
        CONTROLLER_BUTTON_STICK_LEFT_LEFT, CONTROLLER_BUTTON_STICK_LEFT_RIGHT
    );
    input_controller_axis_split(
        controller, CONTROLLER_BUTTON_STICK_RIGHT_VERTICAL,
        CONTROLLER_BUTTON_STICK_RIGHT_UP, CONTROLLER_BUTTON_STICK_RIGHT_DOWN
    );
    input_controller_axis_split(
        controller, CONTROLLER_BUTTON_STICK_RIGHT_HORIZONTAL,
        CONTROLLER_BUTTON_STICK_RIGHT_LEFT, CONTROLLER_BUTTON_STICK_RIGHT_RIGHT
    );
}

// Controllers are a little bit special
// We need to manually check the specific buttons and set their key
// Since some controllers are constantly sending data like mad it's not possible to handle them event based
// We need to poll them and then check the old state against this new state (annoying but necessary)
// Mice are fully supported by RawInput and are fairly generalized in terms of their buttons -> no special function needed
inline
void input_set_controller_state(Input* input, ControllerInput* controller, uint64 time) NO_EXCEPT
{
    // The controller mappings only fill the axes, the direction keys are created here for all controller types
    input_controller_stick_directions(controller);

    // Only a real change of the controller state is an input change (INPUT_STATE_GENERAL_INPUT_CHANGE)
    // The controllers are polled every tick and the latest report is re-applied even if nothing changed,
    // marking every poll as a change made the ui re-cache every tick while a controller was connected
    bool changed = false;

    // Check active keys that might need to be set to inactive
    for (int i = 0; i < MAX_KEY_PRESSES; ++i) {
        InputKey* key = &input->state.active_keys[i];

        if ((key->scan_code & INPUT_CONTROLLER_PREFIX)
            && key->key_state != KEY_PRESS_TYPE_RELEASED
        ) {
            const uint32 scan_code = ((uint32) key->scan_code) & ~INPUT_CONTROLLER_PREFIX;

            if ((controller->is_analog[scan_code] && abs(controller->button[scan_code]) < input->deadzone)
                || (!controller->is_analog[scan_code] && controller->button[scan_code] == 0)
            ) {
                key->key_state = KEY_PRESS_TYPE_RELEASED;
                changed = true;
            }
        }
    }

    // Pointer movement axes (e.g. right stick = camera/virtual cursor, left stick = movement)
    // The mapping is part of the input (controller_axes), the default is set by input_controller_axes_default()
    // The stick movement is ADDED, a stick inside the deadzone must not reset the delta:
    // keyboard + mouse may share the input with the controller and the mouse movement of this tick is already in dx/dy[0]
    // (the deltas are reset every tick by input_frame_begin)
    for (int32 axis = 0; axis < 4; ++axis) {
        const ControllerButton button = input->controller_axes[axis];
        if (button >= CONTROLLER_BUTTON_SIZE) {
            continue;
        }

        if (abs(controller->button[button]) > input->deadzone) {
            int16* const delta = (axis & 1)
                ? &input->state.dy[axis >> 1]
                : &input->state.dx[axis >> 1];
            const int32 value = (input->controller_axes_invert & (1 << axis))
                ? -controller->button[button]
                : controller->button[button];
            *delta = (int16) (*delta + value / 8);
            changed = true;
        }
    }

    // General Keys
    // Every button/axis is a key -> it can be used in hotkeys (e.g. shoulder button = next ui element)
    for (uint16 i = 0; i < CONTROLLER_BUTTON_SIZE; ++i) {
        if ((controller->is_analog[i] && abs(controller->button[i]) > input->deadzone)
            || (!controller->is_analog[i] && controller->button[i] != 0)
        ) {
            InputKey key = {};
            key.scan_code = i | INPUT_CONTROLLER_PREFIX;
            key.key_state = KEY_PRESS_TYPE_PRESSED;
            key.value = controller->button[i];
            key.time = time;

            // New press (not active or released in the meantime) or a different analog value = change
            const InputKey* previous = NULL;
            for (int32 k = 0; k < MAX_KEY_PRESSES; ++k) {
                if (input->state.active_keys[k].scan_code == key.scan_code) {
                    previous = &input->state.active_keys[k];
                    break;
                }
            }

            if (!previous
                || (previous->key_state & KEY_PRESS_TYPE_RELEASED)
                || previous->value != controller->button[i]
            ) {
                changed = true;
            }

            // Analog values are absolute, they must not accumulate
            InputKey* const active = input_set_state(input->state.active_keys, &key);
            if (active) {
                active->value = controller->button[i];
            }
        }
    }

    if (changed) {
        input->general_states |= INPUT_STATE_GENERAL_INPUT_CHANGE;
    }
}

/**
 * Hash of the hotkey mappings (DEBUG_STRICT check of the hotkey index)
 *
 * @param const Input* input Input
 *
 * @return uint64
 */
static inline
uint64 input_hotkey_mapping_hash(const Input* const input) NO_EXCEPT
{
    // FNV-1a
    const byte* const data = (const byte *) input->input_mappings[0];
    const size_t size = input_mapping_memory_size(input->hotkey_count);

    uint64 hash = 0xCBF29CE484222325ULL;
    for (size_t i = 0; i < size; ++i) {
        hash = (hash ^ data[i]) * 0x100000001B3ULL;
    }

    return hash;
}

/**
 * Builds the hotkey index (Input::hotkey_index) from the hotkey mappings
 *
 * Every hotkey of both mappings with at least one key is added once, under its first key.
 * Sorted by the key, equal keys keep the hotkey + mapping order.
 *
 * @param Input* input Input
 *
 * @return void
 */
static
void input_hotkey_index_build(Input* const input) NO_EXCEPT
{
    HotkeyIndexEntry* const index = input->hotkey_index;
    int32 count = 0;

    for (int32 hotkey = 1; hotkey <= input->hotkey_count; ++hotkey) {
        for (int32 m = 0; m < 2; ++m) {
            const Hotkey* const key = &input->input_mappings[m][hotkey - 1];

            int16 first = 0;
            for (int32 i = 0; i < MAX_HOTKEY_COMBINATION; ++i) {
                if (key->scan_codes[i]) {
                    first = key->scan_codes[i];
                    break;
                }
            }

            if (!first) {
                continue;
            }

            // Insertion sort (stable -> hotkey + mapping order within the same key)
            // Only happens when the hotkeys change
            int32 j = count - 1;
            while (j >= 0 && index[j].scan_code > first) {
                index[j + 1] = index[j];
                --j;
            }

            index[j + 1] = { first, (uint8) hotkey, (uint8) m };
            ++count;
        }
    }

    input->hotkey_index_count = (int16) count;
    input->hotkey_index_dirty = false;
    input->hotkey_index_hash = input_hotkey_mapping_hash(input);
}

HOT_CODE
int32 input_hotkey_state_update(Input* const input, uint64 /* time */ = 0) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_INPUT_UPDATE);

    // @todo implement _HELD state based on time
    // @bug Maybe we then need to check if it is still held down through a poll event to avoid bugs when tabbing etc.

    InputState* const state = &input->state;
    memset(state->active_hotkeys, 0, sizeof(uint16) * ARRAY_COUNT(state->active_hotkeys));

    if (input->hotkeys_disabled) {
        return 0;
    }

    // While typing, keys that produce text don't trigger hotkeys (e.g. "w" = move forward)
    // Other keys (e.g. F1, ctrl+c) still work
    const byte exclude_flags = (input->context & HOTKEY_CONTEXT_TYPING)
        ? INPUT_KEY_FLAG_TEXT
        : 0;

    if ((input->context & HOTKEY_CONTEXT_TYPING) && input->text) {
        // Legacy text buffer (e.g. console), contains the printable text typed this tick
        char* pos = input->text;
        for (int32 i = 0; i < state->text_count; ++i) {
            if (state->text[i] >= 0x20 && state->text[i] != INPUT_TEXT_DELETE && state->text[i] < 0x110000) {
                pos += utf8_decode(state->text[i], pos);
            }
        }

        *pos = '\0';
    }

    int32 active_hotkeys = 0;

    if (input->hotkey_index_dirty) UNLIKELY {
        input_hotkey_index_build(input);
    }

    #if defined(DEBUG_STRICT) && DEBUG_STRICT
        // A mapping change without setting hotkey_index_dirty -> the index is outdated
        ASSERT_TRUE(input->hotkey_index_hash == input_hotkey_mapping_hash(input));
    #endif

    // One key can only trigger one non-held hotkey, so we need a priority
    // Hotkeys of the current context win against general hotkeys (context = 0)
    //      e.g. tab = next ui element while the ui is focused, otherwise tab = tab target
    // Within the same context hotkeys with more keys win against hotkeys with less keys
    //      e.g. shift + tab = previous ui element, NOT tab = next ui element
    // If they are still equal we use the lower hotkey id and its first mapping (the second mapping is only an alternative)
    //
    // A hotkey can only be active if all of its keys are active
    // -> only the hotkeys whose first key is an active key are candidates (usually a handful)
    // Candidate = sort key: priority (3 bits) | hotkey (8 bits) | mapping (1 bit)
    uint32 candidates[2 * 256];
    int32 candidate_count = 0;

    const HotkeyIndexEntry* const index = input->hotkey_index;
    const int32 index_count = input->hotkey_index_count;

    for (int32 k = 0; k < MAX_KEY_PRESSES; ++k) {
        const int16 code = (int16) state->active_keys[k].scan_code;
        if (!code) {
            continue;
        }

        // The same key in two slots (e.g. released + pressed again) only adds its hotkeys once
        bool duplicate = false;
        for (int32 j = 0; j < k; ++j) {
            if ((int16) state->active_keys[j].scan_code == code) {
                duplicate = true;
                break;
            }
        }

        if (duplicate) {
            continue;
        }

        // Lower bound of the key in the index
        int32 lo = 0;
        int32 hi = index_count;
        while (lo < hi) {
            const int32 mid = (lo + hi) >> 1;
            if (index[mid].scan_code < code) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }

        for (int32 i = lo; i < index_count && index[i].scan_code == code; ++i) {
            const HotkeyIndexEntry* const entry = &index[i];
            const Hotkey* const key = &input->input_mappings[entry->mapping][entry->hotkey - 1];

            // context != 0 -> context hotkey, only active if the input is in one of its contexts
            if (key->context && !(key->context & input->context)) {
                continue;
            }

            const uint32 priority = (key->context ? 0 : MAX_HOTKEY_COMBINATION)
                + (uint32) (MAX_HOTKEY_COMBINATION - hotkey_key_count(key));

            candidates[candidate_count++] = (priority << 9) | ((uint32) entry->hotkey << 1) | entry->mapping;
        }
    }

    // Insertion sort, usually only a few candidates
    for (int32 i = 1; i < candidate_count; ++i) {
        const uint32 value = candidates[i];
        int32 j = i - 1;
        while (j >= 0 && candidates[j] > value) {
            candidates[j + 1] = candidates[j];
            --j;
        }

        candidates[j + 1] = value;
    }

    // Hotkey + priority of the last active candidate (the second mapping is only an alternative)
    uint32 last_active = 0xFFFFFFFF;

    for (int32 i = 0; i < candidate_count; ++i) {
        if (active_hotkeys >= MAX_KEY_PRESSES) UNLIKELY {
            break;
        }

        const uint32 candidate = candidates[i];
        if ((candidate >> 1) == last_active) {
            continue;
        }

        const uint16 hotkey_idx = (uint16) ((candidate >> 1) & 0xFF);
        const Hotkey* const mapping = input->input_mappings[candidate & 1];

        if (!hotkey_keys_are_active(state->active_keys, mapping, hotkey_idx, exclude_flags)) {
            continue;
        }

        if (!hotkey_keys_are_processed(state->active_keys, mapping, hotkey_idx)
            && !hotkey_is_active(state->active_hotkeys, hotkey_idx)
        ) {
            state->active_hotkeys[active_hotkeys++] = hotkey_idx;
            hotkey_set_processed(state->active_keys, mapping, hotkey_idx);
        }

        last_active = candidate >> 1;
    }

    // WARNING: Released keys are NOT removed here, they stay visible for the rest of the tick (e.g. ui click handling)
    //          They are removed by input_frame_begin() at the beginning of the next tick

    return active_hotkeys;
}

CONSTEXPR inline
bool input_key_is_longpress(const InputState* state, int16 key, uint64 time, f32 dt = 0.0f) NO_EXCEPT
{
    for (int i = 0; i < ARRAY_COUNT(state->active_keys); ++i) {
        if (state->active_keys[i].scan_code == key) {
            return (f32) (time - state->active_keys[i].time) / 1000.0f >= (dt == 0.0f ? INPUT_LONG_PRESS_DURATION : dt);
        }
    }

    return false;
}

CONSTEXPR bool input_hotkey_is_longpress(const Input* input, uint8 hotkey, uint64 time, f32 dt = 0.0f) NO_EXCEPT
{
    bool is_longpress = false;
    for (int i = 0; i < ARRAY_COUNT(input->state.active_hotkeys); ++i) {
        if (input->state.active_hotkeys[i] != hotkey) {
            continue;
        }

        is_longpress = true;

        for (int j = 0; j < MAX_HOTKEY_COMBINATION; ++j) {
            bool potential_miss = true;
            bool both_empty = false;
            if (input->input_mappings[0][hotkey].scan_codes[j] > 0) {
                potential_miss = !input_key_is_longpress(
                    &input->state,
                    input->input_mappings[0][hotkey].scan_codes[j],
                    time,
                    dt
                );

                if (!potential_miss) {
                    continue;
                }
            } else {
                both_empty = true;
            }

            if (input->input_mappings[1][hotkey].scan_codes[j] > 0) {
                potential_miss = !input_key_is_longpress(
                    &input->state,
                    input->input_mappings[1][hotkey].scan_codes[j],
                    time,
                    dt
                );
            } else {
                both_empty &= true;
            }

            if (!both_empty && potential_miss) {
                return false;
            }
        }
    }

    return is_longpress;
}

#if _WIN32
// Uses the keyboard layout of the OS (android: the window event already has the unicode character)
inline
uint32 input_get_typed_character(InputState* state, uint64 time, uint64 dt) NO_EXCEPT
{
    byte keyboard_state[256] = {};
    for (int32 key_state = 0; key_state < ARRAY_COUNT(state->active_keys); ++key_state) {
        if (state->active_keys[key_state].scan_code == 0
            || state->active_keys[key_state].key_state == KEY_PRESS_TYPE_RELEASED
        ) {
            // no key defined for this down state
            continue;
        }

        keyboard_state[state->active_keys[key_state].virtual_code & 0x00FF] = 0x80;
    }

    for (int32 key_state = 0; key_state < ARRAY_COUNT(state->active_keys); ++key_state) {
        if (state->active_keys[key_state].scan_code == 0
            || ((state->active_keys[key_state].flags & INPUT_KEY_FLAG_PROCESSED)
                && state->active_keys[key_state].time - time <= dt)
        ) {
            // no key defined for this down state
            // key is already released
            // key was already processed and is not yet eligible for continuous output
            continue;
        }

        const uint32 code = key_to_unicode(
            state->active_keys[key_state].scan_code & 0x00FF,
            state->active_keys[key_state].virtual_code & 0x00FF,
            keyboard_state
        );

        if (code) {
            // We are not outputting a repeat character multiple times in low fps situations.
            // It is annoying as a user to suddenly have 10s of repeated character just because the game lagged
            state->active_keys[key_state].flags |= INPUT_KEY_FLAG_PROCESSED;
            state->active_keys[key_state].time = time;

            return code;
        }
    }

    return 0;
}
#endif

/**
 * Runs the events of the active hotkeys
 *
 * @param int32 input_id Index of the input (passed to the event callbacks)
 */
inline
void input_hotkeys_handle(const Input* const input, void* data, int32 input_id = 0) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_INPUT_HANDLE);

    const InputEvent* input_events[MAX_KEY_PRESSES] = {};
    int32 input_event_count = 0;

    // Identify possible input events
    for (int i = 0; i < ARRAY_COUNT(input_events); ++i) {
        const uint16 active_hotkey = input->state.active_hotkeys[i];

        const InputEvent* active_event = &input->hotkey_event_list[active_hotkey];
        if (!active_hotkey || !active_event->callback) {
            // This does NOT mean a hotkey that the user unbound
            // Tt means a hotkey is not assigned a function
            // Which doesn't make sense because it would mean the hotkey exists but never does anything.
            // This is a programmer error
            ASSERT_TRUE(!active_hotkey || (active_hotkey && !active_event->callback));

            continue;
        }

        int32 j = 0;
        // Checks if the input event is already added to the events to run or not
        for (; j < input_event_count; ++j) {
            if (input_events[j] == active_event) {
                break;
            }
        }

        // Input event already exists, check if we are allowed to add it another time (INPUT_EVENT_FLAG_MULTIPLE)
        // OR, first time input event is added (j >= input_event_count)
        if ((j < input_event_count && (input_events[j]->flag & INPUT_EVENT_FLAG_MULTIPLE))
            || j >= input_event_count
        ) {
            input_events[input_event_count++] = active_event;
            active_event->callback(data, input_id, active_hotkey);
        }
    }
}

/////////////////////////////////////////////////////////////////////////
// Hotkey binding (e.g. rebinding in the settings)
/////////////////////////////////////////////////////////////////////////

/**
 * Two key combinations consist of the same keys (in any order)
 *
 * @param const int16* a Keys (MAX_HOTKEY_COMBINATION, 0 = unused)
 * @param const int16* b Keys (MAX_HOTKEY_COMBINATION, 0 = unused)
 *
 * @return bool
 */
CONSTEXPR inline
bool hotkey_keys_equal(const int16* const __restrict a, const int16* const __restrict b) NO_EXCEPT
{
    for (int32 i = 0; i < MAX_HOTKEY_COMBINATION; ++i) {
        int32 count_a = 0;
        int32 count_b = 0;
        for (int32 j = 0; j < MAX_HOTKEY_COMBINATION; ++j) {
            count_a += a[j] == a[i];
            count_b += b[j] == a[i];
        }

        if (count_a != count_b) {
            return false;
        }
    }

    return true;
}

/**
 * Two hotkeys with the same keys collide if they can be active at the same time
 * (one of them is always available or both have the same context)
 *
 * @param byte a Hotkey::context
 * @param byte b Hotkey::context
 *
 * @return bool
 */
CONSTEXPR FORCE_INLINE
bool hotkey_contexts_collide(byte a, byte b) NO_EXCEPT
{
    return (a == 0) | (b == 0) | (a == b);
}

/**
 * Binds keys to a hotkey, other hotkeys with the same keys that would collide lose their keys
 *
 * @param Hotkey*       mapping Hotkeys of a device type (index = hotkey - 1)
 * @param int32         count   Amount of hotkeys in the mapping
 * @param int32         index   Index of the hotkey to bind
 * @param const int16*  keys    New keys (MAX_HOTKEY_COMBINATION)
 *
 * @return void
 */
inline
void hotkey_bind(Hotkey* const __restrict mapping, int32 count, int32 index, const int16* const __restrict keys) NO_EXCEPT
{
    Hotkey* const target = &mapping[index];

    for (int32 i = 0; i < count; ++i) {
        Hotkey* const other = &mapping[i];
        if (other != target
            && hotkey_keys_equal(other->scan_codes, keys)
            && hotkey_contexts_collide(other->context, target->context)
        ) {
            memset(other->scan_codes, 0, sizeof(other->scan_codes));
        }
    }

    memcpy(target->scan_codes, keys, sizeof(target->scan_codes));

    // A hotkey that was never bound has no key state -> it would never fire
    if (!target->key_state) {
        target->key_state = KEY_PRESS_TYPE_PRESSED;
    }
}

/**
 * The binding is for the controller mapping (controller prefix of the first key)
 *
 * @param const HotkeyBinding* binding Binding
 *
 * @return bool
 */
CONSTEXPR FORCE_INLINE
bool hotkey_binding_is_controller(const HotkeyBinding* const binding) NO_EXCEPT
{
    return ((uint16) binding->keys[0] & INPUT_CONTROLLER_PREFIX) != 0;
}

/**
 * Keys of a hotkey as if the bindings were applied in their order by hotkey_bind() (the mapping isn't changed)
 * Only the bindings of the device type of the mapping are used
 *
 * @param const Hotkey*         mapping     Hotkeys of a device type (index = hotkey - 1), NULL = no hotkeys
 * @param uint16                hotkey      Hotkey (1-indexed)
 * @param bool                  controller  Device type of the mapping
 * @param const HotkeyBinding*  bindings    Bindings that are not applied yet
 * @param int32                 count       Amount of bindings
 * @param int16*                keys        Keys (output, MAX_HOTKEY_COMBINATION, all 0 = not bound)
 *
 * @return void
 */
inline
void hotkey_keys_with_bindings(
    const Hotkey* const mapping,
    uint16 hotkey, bool controller,
    const HotkeyBinding* const bindings, int32 count,
    int16* const keys
) NO_EXCEPT
{
    memset(keys, 0, sizeof(int16) * MAX_HOTKEY_COMBINATION);
    if (!mapping) {
        return;
    }

    memcpy(keys, mapping[hotkey - 1].scan_codes, sizeof(int16) * MAX_HOTKEY_COMBINATION);
    const byte context = mapping[hotkey - 1].context;

    for (int32 i = 0; i < count; ++i) {
        const HotkeyBinding* const binding = &bindings[i];
        if (hotkey_binding_is_controller(binding) != controller) {
            continue;
        }

        if (binding->hotkey == hotkey) {
            memcpy(keys, binding->keys, sizeof(int16) * MAX_HOTKEY_COMBINATION);

            continue;
        }

        if (hotkey_keys_equal(keys, binding->keys)
            && hotkey_contexts_collide(context, mapping[binding->hotkey - 1].context)
        ) {
            memset(keys, 0, sizeof(int16) * MAX_HOTKEY_COMBINATION);
        }
    }
}

/**
 * Keyboard modifier that can be combined with other keys (shift, ctrl, alt)
 *
 * @param int16 key Key with device prefix
 *
 * @return bool
 */
CONSTEXPR inline
bool input_key_is_modifier(int16 key) NO_EXCEPT
{
    if (!((uint16) key & INPUT_KEYBOARD_PREFIX)) {
        return false;
    }

    // Right ctrl/alt have the same scan code as the left ones (E0 prefix is not stored)
    const int32 scan_code = key & 0xFF;

    return scan_code == KEY_SCAN_CODE_LSHIFT
        || scan_code == KEY_SCAN_CODE_RSHIFT
        || scan_code == KEY_SCAN_CODE_LCTRL
        || scan_code == KEY_SCAN_CODE_LALT;
}

/**
 * Keys that can be bound to hotkeys (e.g. not the mouse movement or a stick axis)
 *
 * @param int16 key Key with device prefix
 *
 * @return bool
 */
CONSTEXPR inline
bool input_key_is_bindable(int16 key) NO_EXCEPT
{
    const uint32 code = (uint16) key;

    if (code & INPUT_CONTROLLER_PREFIX) {
        // The axes themselves are no buttons (the direction keys like STICK_LEFT_UP are)
        const uint32 button = code & ~INPUT_CONTROLLER_PREFIX;

        return button < (uint32) CONTROLLER_BUTTON_SIZE
            && button != (uint32) CONTROLLER_BUTTON_STICK_LEFT_HORIZONTAL
            && button != (uint32) CONTROLLER_BUTTON_STICK_LEFT_VERTICAL
            && button != (uint32) CONTROLLER_BUTTON_STICK_RIGHT_HORIZONTAL
            && button != (uint32) CONTROLLER_BUTTON_STICK_RIGHT_VERTICAL;
    }

    if (code & INPUT_KEYBOARD_PREFIX) {
        return (code & 0xFF) != 0;
    }

    // Unsigned range check: code >= INPUT_MOUSE_BUTTON_1 && code <= INPUT_MOUSE_BUTTON_HWHEEL (one comparison)
    return code - (uint32) INPUT_MOUSE_BUTTON_1 <= (uint32) INPUT_MOUSE_BUTTON_HWHEEL - (uint32) INPUT_MOUSE_BUTTON_1;
}

enum InputKeyCaptureResult : byte {
    // Still waiting for keys
    INPUT_KEY_CAPTURE_NONE,

    // The keys are recorded
    INPUT_KEY_CAPTURE_DONE,

    // Esc was pressed
    INPUT_KEY_CAPTURE_CANCELLED,
};

/**
 * Records a key combination for a hotkey, call it every tick while recording
 *      Esc                         = cancel
 *      modifier + key              = combination (e.g. ctrl + s), max. MAX_HOTKEY_COMBINATION keys
 *      modifier released alone     = the modifier is the hotkey
 *      mouse button / controller   = single button
 *
 * @param const InputKey*   active_keys Active keys of the input (InputState::active_keys)
 * @param int16*            modifier    Recording state, last pressed modifier (0 when the recording starts)
 * @param int16*            keys        Output: recorded keys (MAX_HOTKEY_COMBINATION, only valid for INPUT_KEY_CAPTURE_DONE)
 *
 * @return InputKeyCaptureResult
 */
inline
InputKeyCaptureResult input_key_combination_capture(
    const InputKey* const __restrict active_keys,
    int16* const __restrict modifier,
    int16* const __restrict keys
) NO_EXCEPT
{
    memset(keys, 0, sizeof(int16) * MAX_HOTKEY_COMBINATION);

    for (int32 i = 0; i < MAX_KEY_PRESSES; ++i) {
        const InputKey* const key = &active_keys[i];
        const int16 code = (int16) key->scan_code;

        if (!key->scan_code || !input_key_is_bindable(code)) {
            continue;
        }

        if ((uint32) key->scan_code == (uint32) (INPUT_KEYBOARD_PREFIX | KEY_SCAN_CODE_ESCAPE)) {
            if (key->key_state & KEY_PRESS_TYPE_PRESSED) {
                return INPUT_KEY_CAPTURE_CANCELLED;
            }

            continue;
        }

        if (input_key_is_modifier(code)) {
            if (key->key_state & KEY_PRESS_TYPE_PRESSED) {
                *modifier = code;
            }

            // Released without another key -> the modifier alone
            if ((key->key_state & KEY_PRESS_TYPE_RELEASED) && *modifier == code) {
                keys[0] = code;

                return INPUT_KEY_CAPTURE_DONE;
            }

            continue;
        }

        if (!(key->key_state & KEY_PRESS_TYPE_PRESSED)) {
            continue;
        }

        // Modifiers that are still down + the key (only keyboard + mouse keys can be combined with modifiers)
        int32 count = 0;
        if (!((uint16) code & INPUT_CONTROLLER_PREFIX)) {
            for (int32 j = 0; j < MAX_KEY_PRESSES && count < MAX_HOTKEY_COMBINATION - 1; ++j) {
                const InputKey* const other = &active_keys[j];
                if (other->scan_code
                    && input_key_is_modifier((int16) other->scan_code)
                    && !(other->key_state & KEY_PRESS_TYPE_RELEASED)
                ) {
                    keys[count++] = (int16) other->scan_code;
                }
            }
        }

        keys[count] = code;

        return INPUT_KEY_CAPTURE_DONE;
    }

    return INPUT_KEY_CAPTURE_NONE;
}

#endif