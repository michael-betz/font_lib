#pragma once
#include "widget_gui.h"
#include <stdint.h>

// State needs to be in a separate struct which is held in ram
typedef struct {
    uint8_t flags;
    uint8_t cursor_trace;
    uint16_t trace_enable;
    int y_pos;
    int y_scale;
    int cursor_pos;
} PlotState;

// A trend-line plot
typedef struct {
    bool do_lines;            // Draw lines (true) or pixels?
    uint16_t n_points;        // How many points to plot
    uint16_t n_lines;         // How many lines to plot (y_data[n_lines])
    const int16_t *x_data;    // NULL: plot as time-series or array of n_points for XY plot
    const unsigned *wp;       // current write pointer for rolling mode, can be NULL
    const unsigned *n_valid;  // Number of valid points in rolling mode, can be NULL
    const int16_t **y_data;   // each of the n_lines elements is a pointer to an array of n_points
    const char **labels;      // a label for each trace. Can be NULL
    PlotState *state;         // Stores settings set through the popup menu, can be NULL
    void (*format_label)(int16_t value, char *buffer, const int buffer_size);
} PlotData;

void draw_plot(const Widget *w, w_state_t state, unsigned event_flags, void *context);
void event_plot(const Widget *w, uint32_t ev, void *context);

#define W_PLOT(_x0,                                                                                \
               _y0,                                                                                \
               _x1,                                                                                \
               _y1,                                                                                \
               _do_lines,                                                                          \
               _n_points,                                                                          \
               _n_lines,                                                                           \
               _x_data,                                                                            \
               _wp,                                                                                \
               _n_valid,                                                                           \
               _y_data,                                                                            \
               _format_label)                                                                      \
    &(const Widget) {                                                                              \
        .draw = draw_plot, .event = event_plot, .bb.left = (_x0), .bb.top = (_y0),                 \
        .bb.right = _x1, .bb.bottom = _y1, .selectable = true, .editable = false,                  \
        .data = &(const PlotData) {                                                                \
            .do_lines = _do_lines, .n_points = _n_points, .n_lines = _n_lines, .x_data = _x_data,  \
            .wp = _wp, .n_valid = _n_valid, .y_data = _y_data, .format_label = _format_label       \
        }                                                                                          \
    }
