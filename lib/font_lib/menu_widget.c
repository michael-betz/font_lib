#include "menu_widget.h"
#include "frame_buffer.h"
#include "graphics.h"
#include <stdio.h>

#define C_FOC 0x88  // intensity value of cursor rectangle

static void ensure_initialized(MenuState *st, const MenuWidgetData *d) {
    if (st->depth == 0 && st->stack[0].items == NULL) {
        st->stack[0].items = d->items;
        st->stack[0].count = d->count;
        st->stack[0].selected_index = 0;
        st->stack[0].scroll_offset = 0;
    }
}

void draw_menu(const Widget *w, w_state_t state, unsigned event_flags) {
    const MenuWidgetData *d = (const MenuWidgetData *)w->data;
    MenuState *st = d->state;

    // only redraw on events
    if (event_flags == 0)
        return;

    ensure_initialized(st, d);

    MenuLevel *active = &st->stack[st->depth];

    int row_height = 16;
    int n_visible_rows = (w->bb.bottom - w->bb.top) / row_height;
    if (n_visible_rows <= 0)
        n_visible_rows = 4;

    // Make sure index limits are correct
    if (active->selected_index < 0)
        active->selected_index = 0;
    if (active->selected_index >= active->count)
        active->selected_index = active->count - 1;

    if (active->selected_index < active->scroll_offset) {
        active->scroll_offset = active->selected_index;
    }
    if (active->selected_index >= active->scroll_offset + n_visible_rows) {
        active->scroll_offset = active->selected_index - n_visible_rows + 1;
    }

    set_draw_mode(DRAW_SET);

    // Draw the visible rows
    for (int i = 0; i < n_visible_rows; i++) {
        int idx = active->scroll_offset + i;
        if (idx >= active->count)
            break;

        const MenuItem *item = &active->items[idx];
        int y_row_top = w->bb.top + i * row_height;
        int y_center = y_row_top + row_height / 2;

        // Draw label
        fnt_draw_text(w->bb.left + 6, y_center, item->label, 64, H_LEFT | V_MIDDLE);

        // Draw value
        bbox_t val_bb = {0, 0, 0, 0};
        char val_buf[32] = {0};
        val_buf[0] = 0x10 + d->value_font_idx;

        if (item->type == MENU_INT) {
            snprintf(val_buf + 1, sizeof(val_buf) - 1, "%d", *(int *)item->value);
            val_bb = fnt_draw_text(w->bb.right - 14, y_center, val_buf, 32, H_RIGHT | V_MIDDLE);
        } else if (item->type == MENU_INT_UNIT) {
            snprintf(val_buf + 1,
                     sizeof(val_buf) - 1,
                     "%d %s",
                     *(int *)item->value,
                     (const char *)item->unit);
            val_bb = fnt_draw_text(w->bb.right - 14, y_center, val_buf, 32, H_RIGHT | V_MIDDLE);
        } else if (item->type == MENU_CHECKBOX) {
            // Draw checkbox
            int cb_size = 8;
            int cb_x = w->bb.right - 22;
            int cb_y = y_center - cb_size / 2;
            draw_rectangle(cb_x, cb_y, cb_x + cb_size, cb_y + cb_size, 0xFF);
            if (*(bool *)item->value) {
                fill_rectangle(cb_x + 2, cb_y + 2, cb_x + cb_size - 2, cb_y + cb_size - 2, 0xFF);
            }
            val_bb.left = cb_x;
            val_bb.right = cb_x + cb_size;
            val_bb.top = cb_y;
            val_bb.bottom = cb_y + cb_size;
        } else if (item->type == MENU_STRING) {
            snprintf(val_buf + 1, sizeof(val_buf) - 1, "%s", (const char *)item->value);
            val_bb = fnt_draw_text(w->bb.right - 14, y_center, val_buf, 32, H_RIGHT | V_MIDDLE);
        } else if (item->type == MENU_ENUM) {
            const char *const *labels = (const char *const *)item->unit;
            int val = *(int *)item->value;
            snprintf(val_buf + 1, sizeof(val_buf) - 1, "%s", labels[val]);
            val_bb = fnt_draw_text(w->bb.right - 14, y_center, val_buf, 32, H_RIGHT | V_MIDDLE);
        } else if (item->type == MENU_SUBMENU) {
            snprintf(val_buf + 1, sizeof(val_buf) - 1, ">");
            val_bb = fnt_draw_text(w->bb.right - 14, y_center, val_buf, 32, H_RIGHT | V_MIDDLE);
        }

        // Highlight selected row
        if (idx == active->selected_index) {
            if (state == W_FOCUSED || state == W_EDITING) {
                if (st->is_editing_item) {
                    // Invert just the value area
                    set_draw_mode(DRAW_INV);
                    bbox_t tmp = bb_add_spacing(val_bb, 1);
                    tmp.left--;
                    tmp.right++;
                    fill_rectangle_rbb(tmp, 4, 0xFF);
                    set_draw_mode(DRAW_SET);
                } else {
                    // Draw selection box around the entire row
                    bbox_t row_bb = {
                        .left = w->bb.left + 2,
                        .top = y_row_top + 1,
                        .right = w->bb.right - 10,
                        .bottom = y_row_top + row_height - 1
                    };
                    draw_rectangle_rbb(row_bb, 3, C_FOC);
                }
            }
        }
    }

    // Draw scrollbar if there are more items than visible rows
    if (active->count > n_visible_rows) {
        int sb_x = w->bb.right - 5;
        int track_h = w->bb.bottom - w->bb.top;
        draw_vline(sb_x + 1, w->bb.top, w->bb.bottom, 0x40);

        int slider_h = track_h * n_visible_rows / active->count;
        if (slider_h < 6)
            slider_h = 6;
        int slider_y = w->bb.top + (active->scroll_offset * (track_h - slider_h)) /
                                       (active->count - n_visible_rows);
        fill_rectangle(sb_x, slider_y, sb_x + 3, slider_y + slider_h, 0x88);
    }
}

bool event_menu(const Widget *w, uint32_t ev) {
    const MenuWidgetData *d = (const MenuWidgetData *)w->data;
    MenuState *st = d->state;

    ensure_initialized(st, d);

    MenuLevel *active = &st->stack[st->depth];

    if (st->is_editing_item) {
        const MenuItem *item = &active->items[active->selected_index];

        // Handle Back button to stop editing
        if (ev & EV_BACK_S) {
            st->is_editing_item = false;
            return true;  // consumed
        }

        // Handle Encoder click to confirm and stop editing
        if (ev & EV_ENC_S) {
            st->is_editing_item = false;
            return true;  // consumed
        }

        // Handle edit values
        if (ev & (EV_ROT_CW | EV_ROT_CCW)) {
            if (item->type == MENU_INT || item->type == MENU_INT_UNIT) {
                int *val = (int *)item->value;
                if (ev & EV_ROT_CW) {
                    *val += item->step;
                    if (*val > item->max)
                        *val = item->max;
                } else {
                    *val -= item->step;
                    if (*val < item->min)
                        *val = item->min;
                }
            } else if (item->type == MENU_ENUM) {
                int *val = (int *)item->value;
                if (ev & EV_ROT_CW) {
                    *val += 1;
                    if (*val >= item->max)
                        *val = item->max - 1;
                } else {
                    *val -= 1;
                    if (*val < 0)
                        *val = 0;
                }
            }
            return true;  // consumed
        }
    } else {
        // We are navigating the menu items
        if (ev & (EV_ROT_CW | EV_ROT_CCW)) {
            if (ev & EV_ROT_CW) {
                if (active->selected_index < active->count - 1) {
                    active->selected_index++;
                }
            } else {
                if (active->selected_index > 0) {
                    active->selected_index--;
                }
            }
            return true;  // consumed
        }

        if (ev & EV_ENC_S) {
            const MenuItem *item = &active->items[active->selected_index];
            if (item->type == MENU_CHECKBOX) {
                bool *val = (bool *)item->value;
                *val = !(*val);
            } else if (item->type == MENU_ACTION) {
                if (item->callback) {
                    item->callback(item);
                }
            } else if (item->type == MENU_SUBMENU) {
                if (st->depth < MENU_MAX_DEPTH - 1) {
                    st->depth++;
                    MenuLevel *next = &st->stack[st->depth];
                    next->items = (const MenuItem *)item->value;
                    next->count = item->min;
                    next->selected_index = 0;
                    next->scroll_offset = 0;
                }
            } else if (item->type == MENU_INT || item->type == MENU_INT_UNIT ||
                       item->type == MENU_ENUM) {
                st->is_editing_item = true;
            }
            return true;  // consumed
        }

        if (ev & EV_BACK_S) {
            if (st->depth > 0) {
                // Restore state: pop from depth
                // Clear current depth slot for clean behavior next time we enter
                st->stack[st->depth].items = NULL;
                st->stack[st->depth].count = 0;
                st->depth--;
                return true;  // consumed
            }
        }
    }

    return false;
}

void draw_menu_help(const Widget *w, w_state_t state, unsigned event_flags) {
    const MenuHelpWidgetData *d = (const MenuHelpWidgetData *)w->data;
    MenuState *st = d->state;

    // only redraw on events
    if (event_flags == 0)
        return;

    // If the menu hasn't been initialized yet, do nothing
    if (st->stack[0].items == NULL)
        return;

    if (st->depth < 0 || st->depth >= MENU_MAX_DEPTH)
        return;

    MenuLevel *active = &st->stack[st->depth];
    if (active->items == NULL || active->count == 0)
        return;

    if (active->selected_index < 0 || active->selected_index >= active->count)
        return;

    const MenuItem *item = &active->items[active->selected_index];

    set_draw_mode(DRAW_SET);

    if (item->help_text != NULL) {
        // Draw help text starting a few pixels down for a neat layout.
        // multi-line text is natively supported by our \n parsing in fnt_draw_text.
        fnt_draw_text(w->bb.right, w->bb.top, item->help_text, 128, H_RIGHT | V_TOP);
    }
}
