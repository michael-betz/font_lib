#pragma once
#include "font.h"
#include "widget_gui.h"
#include <stdbool.h>
#include <stdint.h>

// -----------------------------
//  Menu Widget (Prusa Style)
// -----------------------------
typedef enum {
    MENU_INT,
    MENU_INT_UNIT,
    MENU_CHECKBOX,
    MENU_STRING,
    MENU_ENUM,
    MENU_ACTION,
    MENU_SUBMENU
} MenuItemType;

typedef struct MenuItem {
    const char *label;
    MenuItemType type;
    void *value; // Pointer to the variable in RAM (or NULL for MENU_ACTION / MENU_SUBMENU)
    int min;     // Also count of labels for MENU_ENUM, or count of children for MENU_SUBMENU
    int max;
    int step;
    const void *unit; // E.g. " °C" or " %" or label array (const char *const *) for MENU_ENUM
    void (*callback)(const struct MenuItem *item); // Used for MENU_ACTION
    const char *help_text; // Contextual multi-line help string
} MenuItem;

#define MENU_MAX_DEPTH 6

typedef struct {
    const MenuItem *items;
    int count;
    int selected_index;
    int scroll_offset;
} MenuLevel;

typedef struct {
    MenuLevel stack[MENU_MAX_DEPTH];
    int depth;
    bool is_editing_item;
} MenuState;

typedef struct {
    const MenuItem *items;
    int count;
    uint8_t value_font_idx;
    MenuState *state;
} MenuWidgetData;

void draw_menu(const Widget *w, w_state_t state, unsigned event_flags);
bool event_menu(const Widget *w, uint32_t ev);

typedef struct {
    MenuState *state;
} MenuHelpWidgetData;

void draw_menu_help(const Widget *w, w_state_t state, unsigned event_flags);

#define W_MENU(_x0, _y0, _x1, _y1, _items, _count, _value_font_idx, _state_ptr)                    \
    &(Widget) {                                                                                    \
        .draw = draw_menu, .event = event_menu, .bb.left = (_x0), .bb.top = (_y0),                 \
        .bb.right = (_x1), .bb.bottom = (_y1), .selectable = true, .editable = true,               \
        .data = &(const MenuWidgetData) {                                                          \
            .items = (_items), .count = (_count),                                                  \
            .value_font_idx = (_value_font_idx), .state = (_state_ptr)                             \
        }                                                                                          \
    }

#define W_MENU_HELP(_x0, _y0, _x1, _y1, _state_ptr)                                                \
    &(Widget) {                                                                                    \
        .draw = draw_menu_help, .event = NULL, .bb.left = (_x0), .bb.top = (_y0),                  \
        .bb.right = (_x1), .bb.bottom = (_y1), .selectable = false, .editable = false,             \
        .data = &(const MenuHelpWidgetData) {                                                      \
            .state = (_state_ptr)                                                                  \
        }                                                                                          \
    }
