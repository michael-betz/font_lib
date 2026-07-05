#include "widget_gui.h"
#include "font.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "widgets.h"
#include <stddef.h>
#include <stdio.h>

// GUI State Machine
typedef enum { MODE_SLIDE, MODE_FOCUS, MODE_EDIT } gui_mode_t;

// pointer to a ROM array of ROM Screen pointers
static const Screen *const *slides;
static uint8_t slide_count = 0;
static uint8_t cur_slide = 0;
static uint8_t cur_focus = 0;
static gui_mode_t mode = MODE_SLIDE;

#define MAX_OVERLAY_DEPTH 4

typedef struct {
    const Screen *screen;
    uint8_t cur_focus;
} overlay_level_t;

static overlay_level_t overlay_stack[MAX_OVERLAY_DEPTH];
static uint8_t overlay_depth = 0;

void gui_init(const Screen *const *screens, uint8_t num_screens) {
    slides = screens;
    slide_count = num_screens;
    cur_slide = 0;
    mode = MODE_SLIDE;
    overlay_depth = 0;
}

void gui_push_overlay(const Screen *overlay) {
    if (overlay_depth < MAX_OVERLAY_DEPTH) {
        overlay_stack[overlay_depth].screen = overlay;
        // Find first selectable widget or default to 0
        uint8_t first_sel = 0;
        for (uint8_t i = 0; i < overlay->count; i++) {
            if (overlay->widgets[i]->selectable) {
                first_sel = i;
                break;
            }
        }
        overlay_stack[overlay_depth].cur_focus = first_sel;
        overlay_depth++;
        printf("Pushed overlay (depth=%d)\n", overlay_depth);
    }
}

void gui_pop_overlay(void) {
    if (overlay_depth > 0) {
        overlay_depth--;
        printf("Popped overlay (depth=%d)\n", overlay_depth);
    }
}

bool gui_is_overlay_active(void) { return overlay_depth > 0; }

// Helper to find the next interactive widget on a screen
static void step_focus_screen(const Screen *s, uint8_t *focus, int dir) {
    if (!s || s->count == 0)
        return;
    for (int i = 0; i < s->count; i++) {
        *focus = (*focus + dir + s->count) % s->count;
        if (s->widgets[*focus]->selectable)
            return;  // Found one
        if (dir == 0)
            dir = 1;
    }
    printf("step_focus: no selectable widget found\n");
}

// Returns the index of the widget if it is the ONLY selectable widget on the screen
// AND it is editable. Otherwise, returns -1.
static int get_shortcut_widget_screen(const Screen *s) {
    int selectable_count = 0;
    int target_idx = -1;
    for (int i = 0; i < s->count; i++) {
        if (s->widgets[i]->selectable) {
            selectable_count++;
            target_idx = i;
        }
    }

    if (selectable_count == 1 && s->widgets[target_idx]->editable) {
        return target_idx;
    }
    return -1;
}

void gui_draw(void) {
    static unsigned frame = 0;

    if (slide_count == 0)
        return;

    unsigned ev = get_event_flags();

    // add a dummy event to force screen redraw on first frame
    if (frame++ == 0)
        ev |= 0x80000000;

    // Resolve active screen and active focus level
    const Screen *s;
    uint8_t *focus_ptr;
    if (overlay_depth > 0) {
        s = overlay_stack[overlay_depth - 1].screen;
        focus_ptr = &overlay_stack[overlay_depth - 1].cur_focus;
    } else {
        s = slides[cur_slide];
        focus_ptr = &cur_focus;
    }
    const Widget *w = (s && s->count > 0) ? s->widgets[*focus_ptr] : NULL;

    // Handle BACK button globally
    if (ev & (EV_BACK_S | EV_ENC_L)) {
        if (mode == MODE_EDIT) {
            if (get_shortcut_widget_screen(s) >= 0) {
                if (overlay_depth > 0) {
                    gui_pop_overlay();
                    // Resolve back to previous screen
                    if (overlay_depth > 0) {
                        s = overlay_stack[overlay_depth - 1].screen;
                        focus_ptr = &overlay_stack[overlay_depth - 1].cur_focus;
                    } else {
                        s = slides[cur_slide];
                        focus_ptr = &cur_focus;
                    }
                    w = (s && s->count > 0) ? s->widgets[*focus_ptr] : NULL;
                    mode = MODE_FOCUS;
                } else {
                    mode = MODE_SLIDE;  // Skip focus on exit!
                    printf("shortcut: MODE_SLIDE\n");
                }
            } else {
                mode = MODE_FOCUS;
                printf("MODE_FOCUS\n");
            }
        } else if (mode == MODE_FOCUS) {
            if (overlay_depth > 0) {
                gui_pop_overlay();
                if (overlay_depth > 0) {
                    s = overlay_stack[overlay_depth - 1].screen;
                    focus_ptr = &overlay_stack[overlay_depth - 1].cur_focus;
                } else {
                    s = slides[cur_slide];
                    focus_ptr = &cur_focus;
                }
                w = (s && s->count > 0) ? s->widgets[*focus_ptr] : NULL;
            } else {
                mode = MODE_SLIDE;
                printf("MODE_SLIDE\n");
            }
        }
    }

    switch (mode) {
    case MODE_SLIDE:
        // Rotate changes slides.
        if (ev & EV_ROT_CW)
            cur_slide = (cur_slide + 1) % slide_count;
        if (ev & EV_ROT_CCW)
            cur_slide = (cur_slide - 1 + slide_count) % slide_count;

        // Push enters focus/edit mode
        if (ev & EV_ENC_S) {
            int shortcut = get_shortcut_widget_screen(s);
            if (shortcut >= 0) {
                cur_focus = shortcut;  // Set focus directly to the widget
                mode = MODE_EDIT;
                printf("shortcut: MODE_EDIT\n");
            } else {
                cur_focus = 0;
                step_focus_screen(s, &cur_focus, 0);  // Find first selectable
                if (s->widgets[cur_focus]->selectable) {
                    mode = MODE_FOCUS;
                    printf("MODE_FOCUS\n");
                }
            }
        }
        break;

    case MODE_FOCUS:
        // Rotate moves between widgets.
        if (ev & EV_ROT_CW)
            step_focus_screen(s, focus_ptr, 1);
        if (ev & EV_ROT_CCW)
            step_focus_screen(s, focus_ptr, -1);
        // Push enters edit mode (if widget is editable. Button and checkbox isn't).
        if ((ev & EV_ENC_S) && w && w->event) {
            if (w->editable) {
                mode = MODE_EDIT;
                printf("MODE_EDIT\n");
            } else {
                w->event(w, ev);
            }
        }
        break;

    case MODE_EDIT:
        // Push confirms edit and returns to focus or slide mode.
        if (ev & EV_ENC_S) {
            if (get_shortcut_widget_screen(s) >= 0) {
                if (overlay_depth > 0) {
                    gui_pop_overlay();
                    if (overlay_depth > 0) {
                        s = overlay_stack[overlay_depth - 1].screen;
                        focus_ptr = &overlay_stack[overlay_depth - 1].cur_focus;
                    } else {
                        s = slides[cur_slide];
                        focus_ptr = &cur_focus;
                    }
                    w = (s && s->count > 0) ? s->widgets[*focus_ptr] : NULL;
                    mode = MODE_FOCUS;
                } else {
                    mode = MODE_SLIDE;  // Skip focus on confirm!
                    printf("shortcut: MODE_SLIDE\n");
                }
            } else {
                mode = MODE_FOCUS;
                printf("MODE_FOCUS\n");
            }
        }
        // Otherwise, route events to the widget.
        else if (w && w->event)
            w->event(w, ev);
        break;
    }

    // Only erase the screen when ui-board events were received
    if (ev != 0) {
        // Reset translation & clipping to clean full screen first
        reset_draw_bb();
        fill(0);
    }

    // 1. Draw widgets on the base screen
    const Screen *base_s = slides[cur_slide];
    set_draw_bb(base_s->bb);

    for (uint8_t i = 0; i < base_s->count; i++) {
        const Widget *base_w = base_s->widgets[i];
        if (!base_w->draw)
            continue;

        w_state_t state = W_NORMAL;
        if (overlay_depth == 0 && mode != MODE_SLIDE && i == cur_focus) {
            state = (mode == MODE_EDIT) ? W_EDITING : W_FOCUSED;
        }
        base_w->draw(base_w, state, ev);
    }

    // 2. Draw each active overlay from bottom to top of the stack
    for (uint8_t d = 0; d < overlay_depth; d++) {
        const Screen *ov_s = overlay_stack[d].screen;

        // Reset offset to do background masking of the popup using absolute coordinates
        reset_draw_bb();

        // Solid black background mask for popup
        set_draw_mode(DRAW_SUB);
        fill_rectangle_bb(ov_s->bb, 0xE0);

        // Win95-like shading for overlay box
        set_draw_mode(DRAW_ADD);
        draw_rectangle_bb(ov_s->bb, 0x40);

        // Set draw bb to translate & clip inside the overlay screen bounds
        set_draw_bb(ov_s->bb);

        for (uint8_t i = 0; i < ov_s->count; i++) {
            const Widget *ov_w = ov_s->widgets[i];
            if (!ov_w->draw)
                continue;

            w_state_t state = W_NORMAL;
            // Only the topmost overlay receives focus/edit visual highlights
            if (d == overlay_depth - 1 && mode != MODE_SLIDE && i == overlay_stack[d].cur_focus) {
                state = (mode == MODE_EDIT) ? W_EDITING : W_FOCUSED;
            }
            ov_w->draw(ov_w, state, ev | 0x80000000);  // Add dummy event to force draw
        }
    }

    // Reset draw bounding box to normal full-screen coordinates
    reset_draw_bb();

    // Draw a tiny slide indicator at the left (e.g. dots)
    if (ev == 0)
        return;
    // Don't draw dots if an overlay is active to avoid visual clutter
    if (overlay_depth > 0)
        return;

    set_draw_mode(DRAW_SET);
    int dot_w = slide_count * 8;
    int start_y = 32 - (dot_w / 2);
    draw_rectangle_r(
        -6, start_y - 8, 8, start_y + slide_count * 8, 5, mode == MODE_SLIDE ? 0xFF : 0x20);
    for (int i = 0; i < slide_count; i++) {
        if (i == cur_slide)
            fill_ellipse(3, start_y + (i * 8), 2, 2, 0xF, mode == MODE_SLIDE ? 0xFF : 0x20);
        else
            draw_ellipse(3, start_y + (i * 8), 1, 1, 0xF, mode == MODE_SLIDE ? 0x80 : 0x20);
    }
}
