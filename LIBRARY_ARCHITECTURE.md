# Font & Graphics Library: Architecture & Reference Guide

This document serves as a comprehensive technical guide for LLMs and developers to understand, maintain, and extend this microcontroller-targeted graphics and font library. It details the library's design patterns, module interaction, low-level render pipelines, state machines, and widget definitions.

---

## 1. High-Level Architecture & Layout

This library is a dual-layer graphics system designed for resource-constrained microcontrollers ($<32\text{ kB}$ ROM, minimal RAM). It is paired with an SDL2 simulator for rapid native prototyping on PC.

### Directory Structure

```text
├── lib/
│   ├── font_lib/             <-- Core Graphics and Font Library (header and implementation)
│   │   ├── font.c / .h           <-- UTF-8 variable-width anti-aliased font engine
│   │   ├── frame_buffer.c / .h   <-- Buffer layout, clipping region, draw-modes, and saturating pixel math
│   │   ├── graphics.c / .h       <-- Low-level primitives: AA lines, AA ellipses, rounded rectangles
│   │   ├── print.c / .h          <-- High-level numeric string formatters (C-style decimals and floats)
│   │   ├── widget_gui.c / .h     <-- Global UI State Machine (Slide -> Focus -> Edit) & event routers
│   │   ├── widgets.c / .h        <-- Core interactive/passive widgets (labels, checkboxes, plots, grids)
│   │   └── menu_widget.c / .h    <-- Hierarchical, stack-based submenus & contextual help observer
│   └── ui_board/             <-- Hardware abstract layer (OLED display controller interfaces)
├── src/                      <-- Simulator Prototyping Assets
│   ├── main.c                    <-- SDL2 entrypoint and driver loop
│   ├── test_graphics.c           <-- Interactive drawing simulator
│   └── test_widget_gui.c         <-- Prusa-style menu & widget simulator screens
└── test/                     <-- Test Harness
    └── test_gui/test_gui.c       <-- Native Unity Unit Tests (PIO compatible)
```

---

## 2. Frame Buffer & Pixel Pipeline (`frame_buffer.c` / `.h`)

The frame buffer abstraction supports 1-bit (SSD1306-style page addressing), 4-bit (SSD1322 greyscale), and 8-bit color depths defined at compile-time via build flags:
- `-D FB_BPP=1` (Monochrome)
- `-D FB_BPP=4` (16 shades of grey)
- `-D FB_BPP=8` (Greyscale simulator format)

### Memory Layout
`uint8_t framebuffer[FB_SIZE]` represents the active drawing grid.
- **1-Bit Mode**: Pixels are packed vertically in pages (pages of 8 vertical pixels), compatible with SSD1306 DMA streaming.
- **4-Bit Mode**: Two horizontal pixels are packed per byte, compatible with SSD1322.
- **8-Bit Mode**: Linear 1 byte per pixel.

### Pixel Manipulation Pointer
All drawing functions delegate coordinate plotting to the `pixel_ptr` function pointer:
```c
extern void (*pixel_ptr)(int, int, uint8_t);
```

By calling `set_draw_mode(t_draw_mode mode)`, `pixel_ptr` dynamically switches between four modes:
1. **`DRAW_SET`** (Uses `set_pixel`): Direct override of existing pixel value.
2. **`DRAW_ADD`** (Uses `add_pixel`): Brightness accumulator with saturating addition.
3. **`DRAW_SUB`** (Uses `subtract_pixel`): Brightness attenuator with saturating subtraction.
4. **`DRAW_INV`** (Uses `invert_pixel`): Blends/Inverts the background based on a value parameter.

### Clipping Window
All standard plotting commands respect a global rectangular boundary:
- Set limit: `set_draw_region(x0, y0, x1, y1)`
- Reset limit: `set_draw_region_full()`

---

## 3. Font Engine (`font.c` / `.h`)

Supports multi-font lookups, variable width characters, anti-aliased sub-pixels, and UTF-8 encoding.

### Font Struct Definitions
Fonts can be compiled directly into flash (`const font_header_t`) or streamed directly from binary files on an SD Card.

```c
typedef struct {
    uint8_t width;         // Width of the character bitmap (pixels)
    uint8_t height;        // Height of the character bitmap (pixels)
    int8_t lsb;            // Left side bearing
    int8_t tsb;            // Top side bearing
    int8_t advance;        // X-advance spacing
    uint32_t start_index;  // Offset in the glyph data table
} glyph_description_t;

typedef struct {
    uint32_t magic;
    uint16_t n_glyphs;
    uint16_t map_start;    // ASCII start character (usually ' ' = 32)
    uint16_t map_n;        // Count of linear mappings
    const uint32_t *map_table;
    const glyph_description_t *glyph_description_table;
    const uint8_t *glyph_data_table;
    uint16_t linespace;    // Height of line in pixels
    uint8_t flags;         // Flag outline, monospace, pixel formats, etc.
    const char *name;
} font_header_t;
```

### Inline Control Codes & Font Tables
You can load an array of up to 16 fonts via `fnt_set_table(const font_header_t *headers[], unsigned n)`. Inside strings, you can embed ASCII control characters `0x10` through `0x1F` to dynamically shift active fonts:
- `\x10` shifts the rendering font to table index `0`.
- `\x11` shifts the rendering font to table index `1`.
- `\x16` shifts to index `6` (useful for headings).

---

## 4. GUI State Machine (`widget_gui.c` / `.h`)

The user interface manages interaction with a single encoder (rotation + button) and a separate back button.

### Event Flags
Event flags are read once per frame via `get_event_flags()`. They map transitions:
```c
#define EV_ENC      (1 << 0)   // Encoder pressed (instantaneous status)
#define EV_BACK     (1 << 1)   // Back button pressed (instantaneous status)
#define EV_ENC_P    (1 << 4)   // Encoder push edge
#define EV_BACK_P   (1 << 5)   // Back button push edge
#define EV_ENC_S    (1 << 8)   // Encoder short push & release
#define EV_BACK_S   (1 << 9)   // Back button short push & release
#define EV_ENC_L    (1 << 12)  // Encoder long press
#define EV_BACK_L   (1 << 13)  // Back button long press
#define EV_ROT_CCW  (1 << 16)  // Counter-clockwise tick
#define EV_ROT_CW   (1 << 17)  // Clockwise tick
```

### State Transitions (`gui_mode_t`)
The GUI traverses through three modes:
1. **`MODE_SLIDE`**: Spinning the encoder shifts through screens (`cur_slide`). Pressing `EV_ENC_S` enters `MODE_FOCUS` (or `MODE_EDIT` directly if the slide is a single-widget "shortcut" slide).
2. **`MODE_FOCUS`**: Spinning the encoder steps focus through interactive widgets (`step_focus(dir)`). Pressing `EV_ENC_S` enters `MODE_EDIT` (if the focused widget is `.editable`), or directly calls `w->event(w, ev)` (if it is direct-acting like buttons/checkboxes).
3. **`MODE_EDIT`**: Spinning the encoder alters the widget's value. All rotary events are routed to `w->event(w, ev)`. Clicking `EV_ENC_S` confirms and exits back to `MODE_FOCUS` (or `MODE_SLIDE` if on a shortcut slide).

### Event Hook & Consumption
To allow composite widgets (like sub-menus) to handle internal sub-states, the event loop runs a pre-hook:
```c
bool consumed = false;
if (mode == MODE_EDIT && w && w->event) {
    consumed = w->event(w, ev);
}
```
If a widget returns `true` (consumed), the container skips default behaviors (like exiting `MODE_EDIT` on short-click or back-clicks).

---

## 5. Built-in Passive & Interactive Widgets (`widgets.c` / `.h`)

Interactive widgets must define their coordinate boundaries (`bb`), drawing rules (`draw`), event handlers (`event`), and interactive metadata (`selectable`, `editable`).

- **Label (`W_LABEL`)**: A passive text cell. Can be static text or dynamic via format callback `void (*format_value)(char *buf)`.
- **Button (`W_BUTTON`)**: Interactive action trigger. `selectable = true`, `editable = false`. Triggers callback immediately on short encoder click.
- **Checkbox (`W_CHECK_BOX`)**: Directly switches associated `bool *is_enabled` value on encoder press.
- **Setting (`W_SETTING`)**: Numerical input box. Enters `MODE_EDIT` on click. Rotation adds/subtracts a defined `step` and clamps the values between a `min` and `max` limit.
- **V-Scrollbar (`W_V_SCROLL`)**: Graphical side bar reflecting vertical positions. Enters `MODE_EDIT` on click to scroll through pages.
- **Grid View (`W_GRID_VIEW`)**: Highly optimized cellular grid for spreadsheet interfaces.

---

## 6. Hierarchical Submenu Widget (`menu_widget.c` / `.h`)

The `W_MENU(...)` widget is a robust component built for deep sub-menu directories and real-time settings adjustments.

### Design Pattern: ROM/RAM Partitioning
To save microcontroller RAM, all layout declarations (`MenuItem[]`) and descriptions are placed entirely in **const Flash ROM**. A singular mutable control structure, `MenuState`, is allocated in **RAM** and linked during layout definitions.

### Recursion Parent-Stack
Recursive navigation of sub-menus avoids runtime allocation (`malloc`) by managing a static internal stack tracking parent levels:

```c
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
```

- **Entrance**: Selecting a `MENU_SUBMENU` item increments `depth`, saves the current focus details, and populates `stack[depth]` with the nested layout structure.
- **Escapes**: Pressing `EV_BACK_S` when in non-edit mode pops the stack (`depth--`) restoring the precise selection/scroll offsets of the parent. If `depth == 0`, it returns `false` (unconsumed) allowing the GUI to cleanly exit the widget.

### Contextual Help Observer Widget (`W_MENU_HELP`)
Pairs alongside `W_MENU` to display instructions about the currently selected item:
- **How it works**: Simply takes the same `MenuState` pointer. During draw, it resolves `&st->stack[st->depth]` to identify the focused item and draws the matching `item->help_text`.
- **Formatting**: Leveraging `\n` parse capability in the font layer, descriptions span multiple lines beautifully.

---

## 7. Development & Extension Guidelines (Tips for Future AI Models)

If you are asked to introduce features, modify layouts, or resolve bugs, follow these steps to guarantee zero regressions and optimal memory usage:

### Step 1: Self-Verification First (Unity Test Suite)
Always run the PlatformIO Native testing runner to ensure the core state machine works before and after changes:
```bash
source /home/michael/.virtualenvs/ipy/bin/activate
pio test -e native
```
The test harness simulates key input sequences and verifies structural configurations via direct pixel array assertions.

### Step 2: Mind the ROM/RAM Limits
- Never introduce mutable settings inside `MenuItem` or `Widget` definitions. They must point to variables in RAM (e.g., pointers like `int *value`, `bool *is_enabled`).
- Ensure all menus and screens are compiled as `static const`.

### Step 3: Event Routing Contract
When implementing custom event loops:
- Return `true` if you want to lock the user inside the current interactive context (prevents the container from breaking out).
- Return `false` for standard confirmation events so that `widget_gui.c` can naturally transition focus.

### Step 4: Font Selection
When printing labels inside custom widgets, use the defined header constants (`0x10` to `0x1F`) inside string formatting parameters to set the typography shade (bold, regular, italic) cleanly.
