#pragma once
#ifndef COMS_UI_CORE_H
#define COMS_UI_CORE_H

#include "../stdlib/Stdlib.h"
#include "attribute/UIAttributeDimension.h"
#include "UIElementType.h"

enum UIElementFlag : uint16 {
    UI_ELEMENT_FLAG_HITBOX = 1 << 0, // e.g. can be clicked to change focus
    UI_ELEMENT_FLAG_INTERACTABLE = 1 << 1, // Used for interaction (e.g. drop down, button, ...)
    UI_ELEMENT_FLAG_MOVABLE = 1 << 2, // Used for draggable areas (e.g. window title)
    UI_ELEMENT_FLAG_RESIZABLE = 1 << 3, // Used for resizable elements (e.g. window border)
    UI_ELEMENT_FLAG_HOVERABLE = 1 << 4, // Used for elements with hovering (e.g. links, buttons)
    UI_ELEMENT_FLAG_SELECTABLE = 1 << 5, // Used for selectable content (e.g. text)

    // The element is ignored by hit testing (e.g. mouse cursor, decorative elements)
    // Its children are still tested
    UI_ELEMENT_FLAG_IGNORE_HIT = 1 << 6,

    // Other elements are never moved in front of this element (e.g. mouse cursor)
    UI_ELEMENT_FLAG_ALWAYS_ON_TOP = 1 << 7,

    // The update function runs every ui_update(), otherwise only in content ticks
    // Only for updates that react to the user directly (e.g. the cursor, showing a window by hotkey),
    // content (e.g. statistics, labels) doesn't have to be updated more often than it can be read
    UI_ELEMENT_FLAG_UPDATE_TICK = 1 << 8,
};

// Elements with any of these flags "have an action bound"
// Used by the hit testing to bubble up to the closest element that can handle the input
#define UI_ELEMENT_FLAG_ACTION_MASK (UI_ELEMENT_FLAG_HITBOX \
    | UI_ELEMENT_FLAG_INTERACTABLE \
    | UI_ELEMENT_FLAG_MOVABLE \
    | UI_ELEMENT_FLAG_RESIZABLE \
    | UI_ELEMENT_FLAG_HOVERABLE \
    | UI_ELEMENT_FLAG_SELECTABLE)

enum UIState : byte {
    UI_STATE_NONE = 0,
    UI_STATE_ACTIVE = 1 << 0, // e.g. during drag and drop
    UI_STATE_FOCUS = 1 << 1, // e.g. active window or active input field etc.
    UI_STATE_HOVER = 1 << 2,
    UI_STATE_DISABLED = 1 << 3,
    UI_STATE_ANIMATION = 1 << 4,

    // The element AND all its children are neither rendered nor hit tested
    UI_STATE_HIDDEN = 1 << 5,
};

enum UIElementChangeType : byte {
    UI_ELEMENT_CHANGE_NONE = 0,

    // Everything that changes how an element looks MUST set one of these flags (+ UILayout::dirty),
    // ui_cache() doesn't detect changes on its own.
    // Exception: changes that are caused by the parent (e.g. a moved window), ui_cache() passes them on to the children

    // Dimensions changed
    UI_ELEMENT_CHANGE_DIM_OTHER = 1 << 0,

    UI_ELEMENT_CHANGE_POS = 1 << 1,

    // Z-axis changed
    UI_ELEMENT_CHANGE_ORDER = 1 << 2,

    // This is the most complex change since it can also result in different vertex counts
    // If the element outgrows its reserved range everything after this element has to be moved as well
    UI_ELEMENT_CHANGE_CONTENT = 1 << 3,
};

/**
 * Hot data of every UI element
 *
 * All elements live in UILayout::ui_element_buffer and form a tree that is stored in pre-order (depth-first):
 *      parent, child 1, grandchild 1.1, child 2, ...
 * This order is also the render order (painter's algorithm), later elements are drawn on top.
 *
 * Elements are allocated in pre-order whenever possible (e.g. a window allocates its title, label, buttons directly after itself)
 * This means that iterating the tree is basically a linear walk through memory.
 * Elements added later (e.g. a label added to an existing panel) are linked into the correct position
 * through next_offset/skip_offset without having to move any memory.
 *
 * All links are byte offsets into ui_element_buffer (no pointers) -> the buffer can be saved/loaded/copied as is
 * Offset 0 is ALWAYS the root element. Since nothing can link to the root, 0 is also used as "no element"
 */
struct UICore {
    UIElementType type;

    // UIState
    byte state;

    // UIElementFlag
    uint16 flags;

    // UIElementChangeType
    byte change_type;

    // Explicit padding
    byte _reserved[3];

    // 1-indexed, 0 = no function defined
    int16 update_func;
    int16 render_func;

    UIAttributeDimension dimension;

    // Offset of the parent element (0 = root, the root itself also has 0)
    int32 parent_offset;

    // Next element in pre-order (0 = end of the tree)
    // This is the first child if the element has children
    int32 next_offset;

    // Next element in pre-order that is NOT part of this element's subtree (0 = end of the tree)
    // Used to skip entire subtrees (e.g. hidden windows)
    // If next_offset == skip_offset the element has no children
    int32 skip_offset;

    // Last direct child (0 = no children), new children are linked behind it
    int32 last_child_offset;

    // Incremental caching
    // Where the vertices of this element are in the output of the last ui_cache() (= UILayout::ui_vertex_cache)

    // UILayout::cache_frame of the last ui_cache() that emitted this element (= copied or generated it)
    // The ranges below point into the output of exactly that ui_cache() call.
    // This does NOT mean the element is only re-usable for one frame: an unchanged element is copied every
    // ui_cache() and gets the new cache_frame each time, so it can be re-used for any number of frames.
    // It only becomes invalid if the element was NOT emitted by the last ui_cache() (e.g. it or a parent was hidden):
    // the ranges then still point into an older output, which doesn't exist anymore.
    uint32 cache_frame;

    // The counts are the reserved size (>= the used size)
    int32 cache_vertex_start;
    int32 cache_vertex_count;
    int32 cache_index_start;
    int32 cache_index_count;

    // zindex of the first vertex and the zindex after the element
    // @performance We could drop z from the ui, the elements are already drawn from back to front in one draw call.
    // This means the depth test is disabled for the ui and every vertex gets the same z. The vertex format and the
    // shaders stay the same.
    // It would remove the depth writes, the depth clear before the ui, the z shift of copied elements and all zindex
    // parameters. The performance gain is probably small, the main benefit is simpler code.
    // Afterwards everything (incl. custom render functions) must be created from back to front.
    f32 cache_zindex_start;
    f32 cache_zindex_end;
};

#endif
