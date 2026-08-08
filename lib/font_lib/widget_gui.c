#include "widget_gui.h"
#include "font.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "widgets.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// overlay_depth determines the display and navigation mode.
// overlay_depth == 0 is a special case
//   * when MODE is MODE_SLIDE, the user can change form one slide to the next
//   * the code below will call gui_push_overlay(replace = True) to replace the current
//     slide with the previous / next one from the slides[] list.
// overlay_depth > 0 means the currently shown surface is loaded from the stack:
//   * In this case, MODE_SLIDE is meaningless and behaves the same as MODE_FOCUS.
//   * surface_to_show = overlay_stack[overlay_depth] for all depths down to 0
//   * if a surface is full-screen, all the ones below it will be skipped

// pointer to a ROM array of ROM Screen pointers
static const Surface *const *slides;
static uint8_t slide_count = 0;
static uint8_t cur_slide = 0;

#define MAX_OVERLAY_DEPTH 8

typedef struct {
    const Surface *surf;
    uint8_t cur_focus;
    uint8_t mode;
    void *context;  // Template surfaces have a context associated with them. This points to it.
} overlay_level_t;

static overlay_level_t overlay_stack[MAX_OVERLAY_DEPTH];
static unsigned overlay_depth = 0;

static void *active_context = NULL;

void *gui_get_context(void) { return active_context; }

// Writes the index of the first selectable widget to `first_selectable`
// Returns true if there is only 1 selectable widget on the surface, which is also
// editable. This means we can short-cut directly to editing mode, because there are
// no other widgets to select.
static bool get_shortcut_widget(const Surface *s, int *first_selectable) {
    int selectable_count = 0;
    int first_sel = 0;
    for (int i = 0; i < s->count; i++) {
        if (s->widgets[i]->selectable) {
            if (selectable_count == 0) {
                first_sel = i;
                if (first_selectable != NULL)
                    *first_selectable = i;
            } else {
                return false;
            }
            selectable_count++;
        }
    }

    if (selectable_count == 1 && s->widgets[first_sel]->editable)
        return true;
    return false;
}

// When selecting a slide or opening an overlay, this will select the initial widget
// in focus or directly in edit mode (if there is only 1 widget)
// it sets the state in the current level of the overlay stack appropriately
static void select_initial_widget(const Surface *s) {
    // Shortcut if there's only a single editable widget: go straight to editing it
    int first_selectable = -1;
    bool is_shortcut = get_shortcut_widget(s, &first_selectable);
    if (is_shortcut) {
        overlay_stack[overlay_depth].mode = MODE_EDIT;
        printf("S[%d]: shortcut MODE_EDIT\n", overlay_depth);
    } else {
        overlay_stack[overlay_depth].mode = MODE_FOCUS;
        printf("S[%d]: MODE_FOCUS\n", overlay_depth);
    }
    overlay_stack[overlay_depth].cur_focus = first_selectable;
}

void gui_init(const Surface *const *slides_, unsigned n_slides) {
    slides = slides_;
    slide_count = n_slides;
    cur_slide = 0;
    overlay_depth = 0;
    overlay_stack[0].context = NULL;
    active_context = NULL;
    select_initial_widget(slides[0]);
}

void gui_push_overlay(const Surface *overlay, void *context, bool replace) {
    if (!replace && overlay_depth < (MAX_OVERLAY_DEPTH - 1))
        overlay_depth++;

    overlay_stack[overlay_depth].surf = overlay;
    overlay_stack[overlay_depth].context = context;
}

void gui_pop_overlay(void) {
    if (overlay_depth > 0) {
        overlay_depth--;
        printf("Popped overlay (depth=%d)\n", overlay_depth);
    }
}

bool gui_is_overlay_active(void) { return overlay_depth > 0; }

void gui_clear_overlays(void) { overlay_depth = 0; }

uint8_t gui_set_cur_slide(uint8_t slide_index) {
    if (slide_index < slide_count)
        cur_slide = slide_index;
}
uint8_t gui_get_cur_slide(void) { return cur_slide; }
uint8_t gui_get_cur_focus(void) { return overlay_stack[overlay_depth].cur_focus; }
gui_mode_t gui_get_mode(void) { return overlay_stack[overlay_depth].mode; }

// Helper to find the next interactive widget on a screen
static int step_focus_screen(int dir) {
    const Surface *s = overlay_stack[overlay_depth].surf;
    unsigned focus = overlay_stack[overlay_depth].cur_focus;

    if (!s || s->count == 0)
        return -1;

    for (int i = 0; i < s->count; i++) {
        focus = (focus + dir + s->count) % s->count;
        if (s->widgets[focus]->selectable) {
            overlay_stack[overlay_depth].cur_focus = focus;
            return focus;  // Found one
        }
    }
    printf("step_focus: no selectable widget found\n");
    return -1;
}

// Handles a single event and returns ev with that event cleared
static unsigned gui_event(unsigned ev) {
    unsigned ev_ = ev;

    // Resolve active screen and active focus level
    const Surface *s = overlay_stack[overlay_depth].surf;
    unsigned cur_focus = overlay_stack[overlay_depth].cur_focus;
    gui_mode_t mode = overlay_stack[overlay_depth].mode;
    active_context = overlay_stack[overlay_depth].context;
    const Widget *w = (s && s->count > 0) ? s->widgets[cur_focus] : NULL;

    // Send the event to the widget and give it a chance to consume the event
    if (mode == MODE_EDIT && w && w->event)
        ev = w->event(w, ev);

    // An event was consumed by the widget, return and re-iterate if there are more events
    if (ev != ev_)
        return ev;

    // No overlay windows are open, we allow slide navigation
    switch (mode) {
    case MODE_SLIDE:
        if (overlay_depth > 0) {
            printf("MODE_SLIDE is illegal when overlay is open, resetting mode");
            select_initial_widget(s);
            return ev;
        }

        // Rotate changes slides.
        if (ev & EV_ROT_CW)
            cur_slide = (cur_slide + 1) % slide_count;
        if (ev & EV_ROT_CCW)
            cur_slide = (cur_slide - 1 + slide_count) % slide_count;
        if (ev & (EV_ROT_CW | EV_ROT_CCW)) {
            gui_push_overlay(slides[cur_slide], NULL, true);
            ev &= ~(EV_ROT_CW | EV_ROT_CCW);
            return ev;
        }

        // Push enters focus/edit mode
        if (ev & EV_ENC_S) {
            select_initial_widget(s);
            ev &= ~(EV_ENC_S);
            return ev;
        }

        // Back button gets ignored?
        if (ev & (EV_ENC_L | EV_BACK_S)) {
            ev &= ~(EV_ENC_L | EV_BACK_S);
            return ev;
        }
        break;

    case MODE_FOCUS:
        // Rotate moves between widgets.
        if (ev & EV_ROT_CW)
            step_focus_screen(1);
        if (ev & EV_ROT_CCW)
            step_focus_screen(-1);
        if (ev & (EV_ROT_CW | EV_ROT_CCW)) {
            ev &= ~(EV_ROT_CW | EV_ROT_CCW);
            return ev;
        }

        // Push enters edit mode (if widget is editable. Button and checkbox aren't).
        if (ev & EV_ENC_S) {
            if (w && w->event && w->editable) {
                overlay_stack[overlay_depth].mode = MODE_EDIT;
                printf("MODE_EDIT\n");
            }
            ev &= ~EV_ENC_S;
            return ev;
        }

        // Back button either goes back to slide selection or closes the overlay window
        if (ev & (EV_ENC_L | EV_BACK_S)) {
            if (overlay_depth == 0) {
                overlay_stack[overlay_depth].mode = MODE_SLIDE;
                printf("MODE_SLIDE\n");
            } else {
                gui_pop_overlay();
            }
            ev &= ~(EV_ENC_L | EV_BACK_S);
            return ev;
        }
        break;

    case MODE_EDIT:
        // Push confirms edit and returns to focus or slide mode.
        if (ev & (EV_ENC_S | EV_ENC_L | EV_BACK_S)) {
            if (get_shortcut_widget(s, NULL)) {
                if (overlay_depth == 0) {
                    // Skip focus-mode on confirm!
                    overlay_stack[overlay_depth].mode = MODE_SLIDE;
                    printf("shortcut: MODE_SLIDE\n");
                } else {
                    gui_pop_overlay();
                    printf("shortcut: pop overlay\n");
                }
            } else {
                overlay_stack[overlay_depth].mode = MODE_FOCUS;
                printf("MODE_FOCUS\n");
            }
            ev &= ~(EV_ENC_S | EV_ENC_L | EV_BACK_S);
            return ev;
        }
        break;
    }

    if (ev > 0) {
        printf("Ignored events: %08x\n", ev);
        ev = 0;
    }

    return ev;
}

static void gui_draw(unsigned ev) {
    //--------------------------------
    // Drawing
    //--------------------------------
    // Only erase the screen when ui-board events were received
    if (ev != 0) {
        // Reset translation & clipping to clean full screen first
        reset_draw_bb();
        fill(0);
    }

    // Resolve active screen and active focus level
    // might have been changed by w->event()
    bool overlay_is_fullscreen = false;
    if (overlay_depth > 0) {
        s = overlay_stack[overlay_depth - 1].surf;
        focus_ptr = &overlay_stack[overlay_depth - 1].cur_focus;
        active_context = overlay_stack[overlay_depth - 1].context;
        if (s->bb.left <= 15 && s->bb.top <= 0 && s->bb.right >= FB_WIDTH - 1 &&
            s->bb.bottom >= FB_HEIGHT - 1) {
            // don't draw background if it is not visible
            overlay_is_fullscreen = true;
        }
    } else {
        s = slides[cur_slide];
        focus_ptr = &cur_focus;
        active_context = NULL;
    }
    w = (s && s->count > 0) ? s->widgets[*focus_ptr] : NULL;

    // 1. Draw widgets on the base screen.
    // But only if no fullscreen overlay is present, because then the basescreen wouldn't
    // be visible anyway.
    if (!overlay_is_fullscreen) {
        const Surface *base_s = slides[cur_slide];
        set_draw_bb(base_s->bb);
        active_context = NULL;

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
    }

    // 2. Draw each active overlay from bottom to top of the stack.
    // If the top overlay is fullscreen, we don't have to draw the rest!
    uint8_t start_index = overlay_is_fullscreen ? overlay_depth - 1 : 0;
    for (uint8_t d = start_index; d < overlay_depth; d++) {
        const Surface *surf = overlay_stack[d].surf;
        active_context = overlay_stack[d].context;

        // Reset offset to do background masking of the popup using absolute coordinates
        reset_draw_bb();

        // User-defined decoration function (clearing shading the background)
        if (surf->draw_decoration != NULL)
            surf->draw_decoration(surf);

        // Set draw bb to translate & clip inside the overlay screen bounds
        set_draw_bb(surf->bb);

        for (uint8_t i = 0; i < surf->count; i++) {
            const Widget *ov_w = surf->widgets[i];
            if (!ov_w->draw)
                continue;

            w_state_t state = W_NORMAL;
            // Only the topmost overlay receives focus/edit visual highlights
            if (d == overlay_depth - 1 && mode != MODE_SLIDE && i == overlay_stack[d].cur_focus) {
                state = (mode == MODE_EDIT) ? W_EDITING : W_FOCUSED;
            }
            ov_w->draw(ov_w, state,
                       ev | 0x80000000);  // Add dummy event to force draw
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

void gui_poll(void) {
    static unsigned frame = 0;

    if (slide_count == 0)
        return;

    //--------------------------------
    // Event routing
    //--------------------------------
    unsigned ev_ = ev = get_event_flags();

    // add a dummy event to force screen redraw on first frame
    if (frame++ == 0)
        ev |= 0x80000000;

    while (ev != 0) {
        // Handle events one by one
        ev = gui_event(ev);
    }

    //--------------------------------
    // Draw the GUI
    //--------------------------------
    gui_draw(ev_);
}
