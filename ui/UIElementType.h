#pragma once
#ifndef COMS_UI_ELEMENT_TYPE_H
#define COMS_UI_ELEMENT_TYPE_H

#include "../stdlib/Stdlib.h"

// A new element type must be added to the following functions
//
// UI.cpp: a missing type is a compile error on windows (build.sh of the GameEditor disables all warnings)
//      ui_element_cache_element    creates the vertices
//      ui_element_is_volatile      must the vertices be re-created every time?
//      ui_element_scroll_info      scroll area
//      ui_element_scroll_set
//      ui_element_click            pointer click
//      ui_element_drag_value       value follows the pointer while it is pressed
//      ui_element_hover_item       item under the pointer (e.g. table row)
//      ui_element_is_focusable     can it get the focus by keyboard/controller?
//      ui_element_key              keyboard/controller input while it has the focus
//      ui_element_value_get        value as number (e.g. settings)
//      ui_element_value_set
//      ui_input_owner_changed      reaction to a changed input that belongs to the element (e.g. search field)
//
// UILayout.cpp: only if the type can be used in layout files, a missing type is NOT a compile error
//      ui_txt_element_type         name in the layout file
//      ui_txt_element_create       creates the element
//      ui_txt_fields               properties that are directly written into the struct
//      ui_txt_property_apply       properties that need more than that (e.g. set functions)
//      ui_txt_part                 parts that can be styled (e.g. the title of a window)
//
// UIElementType.cpp: a missing type is NOT a compile error
//      ui_element_type_size
//      ui_element_type_to_id
enum UIElementType : byte {
    UI_ELEMENT_TYPE_BUTTON,
    UI_ELEMENT_TYPE_SELECT,
    UI_ELEMENT_TYPE_INPUT,
    UI_ELEMENT_TYPE_LABEL,
    UI_ELEMENT_TYPE_TEXTAREA,
    UI_ELEMENT_TYPE_IMAGE,
    UI_ELEMENT_TYPE_TEXT,
    UI_ELEMENT_TYPE_LINK,
    UI_ELEMENT_TYPE_TABLE,
    UI_ELEMENT_TYPE_VIEW_WINDOW,
    UI_ELEMENT_TYPE_VIEW_PANEL,
    UI_ELEMENT_TYPE_VIEW_TAB,
    UI_ELEMENT_TYPE_CURSOR,

    // Uses a callback function for update/rendering
    UI_ELEMENT_TYPE_CUSTOM,

    // Doesn't do anything is handled completely manual
    UI_ELEMENT_TYPE_MANUAL,

    // WARNING: New types are appended to keep the values of layout files stable
    UI_ELEMENT_TYPE_CHECKBOX,
    UI_ELEMENT_TYPE_RADIO,
    UI_ELEMENT_TYPE_SLIDER,

    // Option list in the popup of a select
    UI_ELEMENT_TYPE_OPTION_LIST,

    // Color swatch that opens a color popup
    UI_ELEMENT_TYPE_COLOR_PICKER,

    // Gradient or palette area in the popup of a color picker
    UI_ELEMENT_TYPE_COLOR_PANEL,

    // Named buffer of values (user data), never drawn
    UI_ELEMENT_TYPE_DATA,

    // Shows the video of the video player
    UI_ELEMENT_TYPE_VIDEO,

    UI_ELEMENT_TYPE_SIZE,
};

#endif