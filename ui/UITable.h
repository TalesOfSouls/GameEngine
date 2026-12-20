#pragma once
#ifndef COMS_UI_TABLE_H
#define COMS_UI_TABLE_H

#include "../stdlib/Stdlib.h"
#include "attribute/UIAttributeFont.h"
#include "UICore.h"

// Rows of a table without row_capacity in the layout file
#define UI_TABLE_ROW_CAPACITY_DEFAULT 32

// Default cached rows of a dynamic table without row_capacity = visible rows * factor
// (the rows before + after the visible rows are cached for scrolling, see virtual tables)
#define UI_TABLE_ROW_CACHE_FACTOR 3

// Table with a header row, a scrollable body and an optional footer row
//
// The table renders all cells itself (no element per cell/row) and only creates vertices for the visible rows.
// Data in the ui_element_buffer (one string per column):
//      columns:        header titles (string list)
//      column_widths:  f32 per column, fraction of the table width (sum = 1.0)
//      rows:           int32 per row = offset of the cell strings of that row
//      footer:         footer cell strings (0 = no footer)
// Static tables store the cell strings of a row as string list, dynamic tables as fixed size cells
//
// Static tables (cell_capacity = 0): every added row stores its strings once (ui_table_add_row)
// Dynamic tables (cell_capacity > 0): every cell has a fixed size buffer that is reserved at creation
//      -> the content can be changed at any time without using more memory (ui_table_set_cell, ui_table_set_row_count)
//      e.g. profiler, log output, stats that change every frame
//
// Virtual tables (dynamic table with row_count > row_capacity, e.g. a list with thousands of entries):
//      Only row_capacity rows are cached (row_first .. row_first + row_capacity - 1), every other row is empty.
//      All row indices of the api are rows of the whole table (selected, hovered, ui_table_set_cell(), ...)
//      Scrolling by the input moves the cached rows once the visible rows leave them and calls on_range
//      -> the owner fills row_first .. row_first + ui_table_window_count() - 1 again.
//      Changes of the owner (row count, scroll_to_row, ...) call ui_table_window_update() + fill the rows directly.
//      row_capacity must be larger than the amount of visible rows.
//
// 172 bytes
struct UITable {
    UICore core;

    // RGBA
    uint32 header_color;
    uint32 row_color;
    uint32 row_color_alt;
    uint32 row_color_hover;
    uint32 row_color_selected;
    uint32 footer_color;
    uint32 border_color;

    UIAttributeFont font;

    int32 columns;
    int32 column_widths;
    int32 rows;
    int32 footer;

    // Optional text color per row (uint32[row_capacity], 0 = font.color)
    int32 row_text_colors;

    // Dynamic tables only: value per row for the owner of the table (int32[row_capacity], e.g. the id of the data in the row)
    // Not used by the table itself
    int32 row_values;

    // Value for the owner of the table (not used by the table itself, e.g. the current level of a drill down table)
    int32 user_value;

    // 1-indexed action that is called when the selected row changes (layout->on_actions, 0 = none)
    int32 on_change;

    // 1-indexed action that is called when scrolling moved the cached rows of a virtual table (0 = none)
    // The action fills the new cached rows
    int32 on_range;

    // Height of every row incl. header and footer
    f32 row_height;

    // Vertical scroll offset of the body in px
    f32 scroll;

    int32 row_count;

    // First cached row (always 0 unless the table is virtual)
    int32 row_first;

    // -1 = none
    int32 selected;
    int32 hovered;

    int16 column_count;

    // Max rows that can be added/cached (memory for the row offsets is reserved at creation)
    int16 row_capacity;

    // Bytes per cell incl. \0 (0 = static table)
    int16 cell_capacity;
};

#endif
