#include "plot_widget.h"
#include "font.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "widget_gui.h"
#include "widgets.h"
#include <stdio.h>

extern const font_header_t f_fixed46;

#define MAX_TRACES 6

#define FL_MAN_SCALE (1 << 0)
#define FL_CURSOR_ON (1 << 1)

// Forward declarations for overlays
static const Surface trace_select_overlay;
static const Surface plot_menu_overlay;

// TODO put state in a instance struct
static int y_offset = 500;
static int y_scale = 100;
static bool is_autoscale = true;
static bool trace_active[MAX_TRACES] = {true, true, true, true, true, true};

PlotState default_state = {0};

static uint32_t open_trace_select_cb(const Widget *w, uint32_t ev) {
    if (ev & EV_ENC_S) {
        gui_push_overlay(&trace_select_overlay, NULL, false);
        ev &= ~EV_ENC_S;
    }
    return ev;
}

static const Widget *const trace_widgets[] = {
    W_LABEL((245 - 150) / 2, 5, -1, -1, "\025Traces", NULL, H_MIDDLE | V_TOP),
    W_CHECK_BOX(15, 30, "\0220", &trace_active[0]),
    W_CHECK_BOX(45, 30, "1", &trace_active[1]),
    W_CHECK_BOX(75, 30, "2", &trace_active[2]),
    W_CHECK_BOX(15, 45, "3", &trace_active[3]),
    W_CHECK_BOX(45, 45, "4", &trace_active[4]),
    W_CHECK_BOX(75, 45, "5", &trace_active[5]),
};
static const Surface trace_select_overlay = {
    .widgets = trace_widgets,
    .count = 7,
    .bb = {.left = 150, .right = 245, .top = 5, .bottom = 60},
    .draw_decoration = overlay_decoration,
};

static const Widget *const menu_widgets[] = {
    W_BUTTON(6, 3 + 0, 13, 3 + 5, "T", open_trace_select_cb),
    W_BUTTON(6, 3 + 12, 13, 3 + 17, "C", open_trace_select_cb),
    W_TINY_SETTING(6, 3 + 24, 13, 3 + 29, "Ofs", &y_offset, -2000, 2000, 10, &f_fixed46),
    W_TINY_SETTING(6, 3 + 36, 13, 3 + 41, "Scl", &y_scale, -2000, 2000, 10, &f_fixed46),
    W_CHECK_BOX(7, 3 + 52, "A", &is_autoscale),
};
static const Surface plot_menu_overlay = {.widgets = menu_widgets,
                                          .count = 5,
                                          .bb = {230, 0, 255, 63},
                                          .draw_decoration = overlay_decoration};

uint32_t event_plot(const Widget *w, uint32_t ev) {
    printf("event_plot(%x)\n", ev);
    if (ev & EV_ENC_S) {
        gui_push_overlay(&plot_menu_overlay, NULL, false);
        ev &= ~EV_ENC_S;
    }
    return ev;
}

static void autoscale(const PlotData *d, unsigned rp, unsigned n_valid) {
    // Find the min, max and sum-value over all lines
    int min_value = 0, max_value = 0, sum_value = 0;
    for (int l = 0; l < d->n_lines; l++) {
        if (!trace_active[l])
            continue;

        const int16_t *y_data = d->y_data[l];
        unsigned rp_ = rp;  // local read-pointer

        for (int i = 0; i < n_valid; i++) {
            if (i == 0 && l == 0)
                min_value = max_value = y_data[rp_];
            else if (y_data[rp_] > max_value)
                max_value = y_data[rp_];
            else if (y_data[rp_] < min_value)
                min_value = y_data[rp_];
            sum_value += y_data[rp_];
            // Increment read-pointer
            rp_ = (rp_ + 1) % d->n_points;
        }
    }

    // Avoid division by 0
    if (max_value == min_value) {
        min_value--;
        max_value++;
    }

    y_scale = max_value - min_value;
    y_offset = min_value;
}

void draw_plot(const Widget *w, w_state_t state, unsigned event_flags) {
    const PlotData *d = (const PlotData *)w->data;
    // PlotState *ps = d->state;
    // if (ps == NULL)
    //     ps = &default_state;

    set_draw_mode(DRAW_SET);

    if (state == W_FOCUSED || state == W_EDITING)
        draw_rectangle_rbb(bb_add_spacing(w->bb, 4), 4, C_FOC);

    fill_rectangle_bb(w->bb, 0);

    // Find number of valid points
    unsigned n_valid = d->n_points;
    if (d->n_valid != NULL && *d->n_valid < n_valid)
        n_valid = *d->n_valid;
    // number of invalid points to skip
    unsigned n_skip = d->n_points - n_valid;

    // Initialize the read-pointer
    unsigned rp = 0;
    if (d->wp != NULL)
        rp = *d->wp;
    rp = (rp + n_skip) % d->n_points;

    // Plot some horizontal grid-lines
    draw_hline(w->bb.left, w->bb.right, w->bb.top, 0x10);
    draw_hline(w->bb.left, w->bb.right, (w->bb.top + w->bb.bottom + 1) / 2, 0x10);
    draw_hline(w->bb.left, w->bb.right, w->bb.bottom, 0x10);

    if (is_autoscale)
        autoscale(d, rp, n_valid);

    // Pre-calculate some values
    int delta_y = y_scale;
    int height = w->bb.top - w->bb.bottom;
    int denom_x = d->n_points - 1;
    int width = w->bb.right - w->bb.left;
    int last_x = -1, last_y = -1;

    // Plot the lines
    for (int l = 0; l < d->n_lines; l++) {

        if (!trace_active[l])
            continue;

        const int16_t *y_data = d->y_data[l];
        unsigned rp_ = rp;  // local read-pointer

        for (int i = 0; i < n_valid; i++) {
            // calculate x and y from data-point
            int x = w->bb.left + (width * (i + n_skip) + denom_x / 2) / denom_x;
            int val = y_data[rp_] - y_offset;
            int y = w->bb.bottom + (int)((val * height - (delta_y / 2)) / delta_y);

            // Increment read-pointer
            rp_ = (rp_ + 1) % d->n_points;

            if (i > 0 && d->do_lines)
                draw_line(last_x, last_y, x, y);
            else
                set_pixel(x, y, 0xff);

            last_x = x;
            last_y = y;
        }
    }

    // Print the labels
    char buf[32];

    int min_value = y_offset;
    int max_value = y_scale + min_value;

    if (d->format_label != NULL)
        d->format_label(max_value, buf, sizeof(buf));
    else
        snprintf(buf, sizeof(buf), "%d", max_value);
    fnt_draw_text(w->bb.left, w->bb.top + 1, buf, sizeof(buf), H_LEFT | V_TOP);

    if (d->format_label != NULL)
        d->format_label((max_value + min_value) / 2, buf, sizeof(buf));
    else
        snprintf(buf, sizeof(buf), "%d", (max_value + min_value) / 2);
    fnt_draw_text(
        w->bb.left, (w->bb.top + w->bb.bottom + 1) / 2, buf, sizeof(buf), H_LEFT | V_MIDDLE);

    if (d->format_label != NULL)
        d->format_label(min_value, buf, sizeof(buf));
    else
        snprintf(buf, sizeof(buf), "%d", min_value);
    fnt_draw_text(w->bb.left, w->bb.bottom, buf, sizeof(buf), H_LEFT | V_BOTTOM);
}
