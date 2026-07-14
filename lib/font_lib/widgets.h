#pragma once
#include "font.h"
#include "widget_gui.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// -------------------------
//  Widgets
// -------------------------
// A label, static or dynamic
typedef struct {
    const char *text;                    // static string, used when callback is NULL
    void (*format_value)(char *buffer);  // Callback to get the string
    fnt_align_t align;
} LblData;

void draw_label(const Widget *w, w_state_t state, unsigned event_flags, void *context);

// Static label, only redraw when screens change. Set _format_value callback to NULL
// Dynamic label, redrawn on every frame, test its text from _format_value, ignores _text
// To erase background over a fixed size, set _x0, _y0, _x1 and _y1. Then _align detrmines
// the alignment of the text within this bounding box
// Alternatively, set _x0 and _y0 to the anchor point of the text and _x1 and _y1 to -1, then
// the area to erase is determined from the text size
#define W_LABEL(_x0, _y0, _x1, _y1, _text, _format_value, _align)                                  \
    &(const Widget) {                                                                              \
        .draw = draw_label, .event = NULL, .selectable = false, .bb.left = _x0, .bb.top = _y0,     \
        .bb.right = _x1, .bb.bottom = _y1, .data = &(const LblData) {                              \
            .text = (_text), .format_value = _format_value, .align = (_align)                      \
        }                                                                                          \
    }

// A button
void draw_button(const Widget *w, w_state_t state, unsigned event_flags, void *context);
#define W_BUTTON(_x0, _y0, _x1, _y1, _text, _event_cb)                                             \
    &(const Widget) {                                                                              \
        .draw = draw_button, .event = _event_cb, .bb.left = _x0, .bb.top = _y0, .bb.right = _x1,   \
        .bb.bottom = _y1, .selectable = true, .data = &(const LblData) {                           \
            .text = (_text), .format_value = NULL, .align = H_MIDDLE | V_MIDDLE                    \
        }                                                                                          \
    }

// // A rectangular check-box with a label which can be enabled / disabled
typedef struct {
    const char *text;
    bool *is_enabled;
} CheckBoxData;

void draw_check_box(const Widget *w, w_state_t state, unsigned event_flags, void *context);
void event_check_box(const Widget *w, uint32_t ev, void *context);

#define W_CHECK_BOX(_x, _y, _text, _is_enabled)                                                    \
    &(const Widget) {                                                                              \
        .draw = draw_check_box, .event = event_check_box, .bb.left = (_x), .bb.bottom = (_y),      \
        .selectable = true, .data = &(const CheckBoxData) {                                        \
            .text = (_text), .is_enabled = (_is_enabled)                                           \
        }                                                                                          \
    }

// A value setting which can increment / decrement a value with a step and min / max limits
typedef struct {
    const char *label;
    int *value;  // Points to RAM, but the SettingData struct itself is in ROM
    int min, max, step;
} SettingData;

void draw_setting(const Widget *w, w_state_t state, unsigned event_flags, void *context);
void draw_tiny_setting(const Widget *w, w_state_t state, unsigned event_flags, void *context);

void event_setting(const Widget *w, uint32_t ev, void *context);

#define W_SETTING(_x, _y, _label, _value_ptr, _min, _max, _step)                                   \
    &(const Widget) {                                                                              \
        .draw = draw_setting, .event = event_setting, .bb.left = (_x), .bb.bottom = (_y),          \
        .selectable = true, .editable = true, .data = &(const SettingData) {                       \
            .label = (_label), .value = (_value_ptr), .min = (_min), .max = (_max),                \
            .step = (_step)                                                                        \
        }                                                                                          \
    }

#define W_TINY_SETTING(_x0, _y0, _x1, _y1, _label, _value_ptr, _min, _max, _step)                  \
    &(const Widget) {                                                                              \
        .draw = draw_tiny_setting, .event = event_setting, .bb.left = _x0, .bb.top = _y0,          \
        .bb.right = _x1, .bb.bottom = _y1, .selectable = true, .editable = true,                   \
        .data = &(const SettingData) {                                                             \
            .label = (_label), .value = (_value_ptr), .min = (_min), .max = (_max),                \
            .step = (_step)                                                                        \
        }                                                                                          \
    }

// // A grid of cells. The format_cell() callback is called to get the content of each cell.
typedef struct {
    bool (*format_cell)(int row,
                        int col,
                        char *buffer,
                        const int buffer_size);  // Write the content of a cell into buffer
    int n_rows;
    int n_cols;
    int row_advance;           // pixels between 2 rows
    int col_advance;           // pixels between 2 columns
    const int *scroll_offset;  // to make it scroll, set to a position value from a W_V_SCROLL()
} GridViewData;

void draw_grid_view(const Widget *w, w_state_t state, unsigned event_flags, void *context);

#define W_GRID_VIEW(                                                                               \
    _x, _y, _format_cell, _n_rows, _n_cols, _row_advance, _col_advance, _scroll_offset)            \
    &(const Widget) {                                                                              \
        .draw = draw_grid_view, .event = NULL, .bb.left = (_x), .bb.top = (_y),                    \
        .selectable = false, .editable = false, .data = &(const GridViewData) {                    \
            .format_cell = _format_cell, .n_rows = _n_rows, .n_cols = _n_cols,                     \
            .row_advance = _row_advance, .col_advance = _col_advance,                              \
            .scroll_offset = _scroll_offset                                                        \
        }                                                                                          \
    }

// A vertical scroll-bar
typedef struct {
    int slider_height;
    int *position;
    int min_position;
    int max_position;
} VScrollData;

void draw_v_scroll(const Widget *w, w_state_t state, unsigned event_flags, void *context);
void event_v_scroll(const Widget *w, uint32_t ev, void *context);

#define W_V_SCROLL(_x0, _y0, _y1, _slider_height, _position, _min_position, _max_position)         \
    &(const Widget) {                                                                              \
        .draw = draw_v_scroll, .event = event_v_scroll, .bb.left = (_x0), .bb.top = (_y0),         \
        .bb.bottom = _y1, .selectable = true, .editable = true, .data = &(const VScrollData) {     \
            .slider_height = _slider_height, .position = _position, .min_position = _min_position, \
            .max_position = _max_position                                                          \
        }                                                                                          \
    }

// Standard decoration for overlay surfaces
void overlay_decoration(const Surface *surf);
