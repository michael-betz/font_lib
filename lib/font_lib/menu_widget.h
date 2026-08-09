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
    MENU_CHECKBOX,
    MENU_STRING,
    MENU_ENUM,
    MENU_ACTION,
    MENU_SUBMENU
} MenuItemType;

typedef struct MenuItem {
    const char *icon;
    const char *label;
    MenuItemType type;
    void *value;  // Pointer to the variable in RAM (or NULL for MENU_ACTION / MENU_SUBMENU)
    int min;      // Also count of labels for MENU_ENUM, or count of children for MENU_SUBMENU
    int max;
    int step;
    const void *unit;  // E.g. " °C" or " %" or label array (const char *const *) for MENU_ENUM
    void (*callback)(const struct MenuItem *item);  // Used for MENU_ACTION
    const char *help_text;                          // Contextual multi-line help string
} MenuItem;

#define MENU_MAX_DEPTH 6

typedef struct {
    const MenuItem *items;
    uint8_t count;
    uint8_t selected_index;
    uint8_t scroll_offset;
} MenuLevel;

typedef struct {
    MenuLevel stack[MENU_MAX_DEPTH];
    uint8_t depth;
    bool is_editing_item;
} MenuState;

typedef struct {
    const MenuItem *items;
    uint8_t count;
    uint8_t row_height;
    uint8_t icon_width;
    const font_header_t *font_icon;
    const font_header_t *font_label;
    const font_header_t *font_value;
    MenuState *state;
} MenuWidgetData;

void draw_menu(const Widget *w, w_state_t state, unsigned event_flags);
uint32_t event_menu(const Widget *w, uint32_t ev);

typedef struct {
    MenuState *state;
    const font_header_t *font_help;
} MenuHelpWidgetData;

void draw_menu_help(const Widget *w, w_state_t state, unsigned event_flags);

#define W_MENU(_x0,                                                                                \
               _y0,                                                                                \
               _x1,                                                                                \
               _y1,                                                                                \
               _items,                                                                             \
               _count,                                                                             \
               _row_height,                                                                        \
               _icon_width,                                                                        \
               _font_icon,                                                                         \
               _font_label,                                                                        \
               _font_value,                                                                        \
               _state_ptr)                                                                         \
    &(Widget) {                                                                                    \
        .draw = draw_menu, .event = event_menu, .bb.left = (_x0), .bb.top = (_y0),                 \
        .bb.right = (_x1), .bb.bottom = (_y1), .selectable = true, .editable = true,               \
        .data = &(const MenuWidgetData) {                                                          \
            .items = (_items), .count = (_count), .row_height = _row_height,                       \
            .icon_width = _icon_width, .font_icon = (_font_icon), .font_label = (_font_label),     \
            .font_value = (_font_value), .state = (_state_ptr)                                     \
        }                                                                                          \
    }

#define W_MENU_HELP(_x0, _y0, _x1, _y1, _font_help, _state_ptr)                                    \
    &(Widget) {                                                                                    \
        .draw = draw_menu_help, .event = NULL, .bb.left = (_x0), .bb.top = (_y0),                  \
        .bb.right = (_x1), .bb.bottom = (_y1), .selectable = false, .editable = false,             \
        .data = &(const MenuHelpWidgetData) {                                                      \
            .state = (_state_ptr), .font_help = (_font_help)                                       \
        }                                                                                          \
    }
