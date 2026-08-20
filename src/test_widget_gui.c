#include "font.h"
#include "fonts.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "menu_widget.h"
#include "plot_widget.h"
#include "print.h"
#include "widget_gui.h"
#include "widgets.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>

extern const font_header_t f_fixed;

static unsigned event_flags = 0, frame = 0;

void on_event_widget_gui(SDL_Event *e) {
    if (e->type == SDL_KEYUP) {
        if (e->key.keysym.sym == SDLK_DOWN) {
            if (event_flags & EV_ENC) {
                event_flags |= EV_ENC_S;
            }
            event_flags &= ~EV_ENC;
        }
    }

    if (e->type != SDL_KEYDOWN)
        return;

    // left / right = encoder rotation
    if (e->key.keysym.sym == SDLK_RIGHT) {
        event_flags |= EV_ROT_CW;
    } else if (e->key.keysym.sym == SDLK_LEFT) {
        event_flags |= EV_ROT_CCW;
    } else if (e->key.keysym.sym == SDLK_UP) {
        event_flags |= EV_BACK_S;
    } else if (e->key.keysym.sym == SDLK_DOWN) {
        event_flags |= EV_ENC;
    }
}

unsigned get_event_flags(void) {
    unsigned tmp = event_flags;
    event_flags &= EV_ENC;
    return tmp;
}

// ------------------
//  First slide: Buttons
// ------------------
// Example sensor callback
static void get_temp_cb(char *buf) { sprintf(buf, "\x10Temp: %d °C", frame % 150); }

static uint32_t button_cb(const Widget *w, uint32_t ev) {
    if (ev & EV_ENC_S) {
        printf("BUTTON event!!!\n");
        ev &= ~EV_ENC_S;
    }
    return ev;
}

static bool state = false;
static const Widget *const slide1_widgets[] = {
    W_LABEL(64, 2, -1, -1, "\x16Test1", NULL, H_MIDDLE | V_TOP),
    W_LABEL(64, 29, 150, 48, NULL, get_temp_cb, H_RIGHT | V_BOTTOM),
    W_CHECK_BOX(140, 12, "\x15LED", &state),
    W_BUTTON(200, 4, 251, 4 + 13, "\024Red", button_cb),
    W_BUTTON(200, 25, 251, 25 + 13, "\024Green", button_cb),
    W_BUTTON(200, 46, 251, 46 + 13, "\024Blue", button_cb),
};

static const Surface slide1 = {slide1_widgets, 6, {0, 0, 255, 63}};

// ------------------
//  Second slide: Choosers
// ------------------
int fan_speed = 50, heater = 50;
static const Widget *const slide2_widgets[] = {
    W_LABEL(128, 2, -1, -1, "\x16 Fan Controls", NULL, H_MIDDLE | V_TOP),
    W_SETTING(32, 48, "\x11Speed\x15", &fan_speed, 0, 100, 10, NULL),
    W_SETTING(128, 48, "\x11Heater\x15", &heater, -50, 50, 5, NULL),
};
static const Surface slide2 = {slide2_widgets, 3, {0, 0, 255, 63}};

// ------------------
//  Third slide: Table
// ------------------
int p_values[5] = {1253, 124, 12, 24, 1};
int t_values[5] = {1000, 1110, 1010, 1180, 1230};

#define N_HISTORY 200
static int16_t t_history[5][N_HISTORY] = {0};
static unsigned t_history_wp = 0;

// return true if the cell should be redrawn (dynamic value)
// return false if the cell is a static label
static bool cell(int row, int col, char *buffer, const int buffer_size) {
    const char *const l_labels[] = {"\020Inlet", "\020Outlet", "\020Diff", "\020Mult", "\020Bla"};
    switch (col) {
    case 0:
        if (row > 0)
            strncpy(buffer, l_labels[row - 1], buffer_size);
        return false;
    case 1:
        if (row > 0) {
            dec_dp(p_values[row - 1], 5, 0, buffer);
            return true;
        }
        strncpy(buffer, "\x10P [mbar]\x11", buffer_size);
        return false;
    case 2:
        if (row > 0) {
            dec_dp(t_values[row - 1], 5, 2, buffer);
            return true;
        }
        strncpy(buffer, "\x10T [°C]\x11", buffer_size);
        return false;
    }
}

int scroll_pos = 0;
static const Widget *const slide3_widgets[] = {
    W_GRID_VIEW(20, 4, cell, 6, 3, 15, 54, &scroll_pos),
    W_V_SCROLL(245, 5, 58, 8, &scroll_pos, 0, 3),
};
static const Surface slide3 = {slide3_widgets, 2, {0, 0, 255, 63}};

// --------------------------
//  Fourth slide: Trend plot
// --------------------------
const int16_t *lines[] = {t_history[0], t_history[1], t_history[2], t_history[3], t_history[4]};

void format_label(int16_t value, char *buffer, const int buffer_size) {
    *buffer++ = '\x12';
    dec_dp(value, 4, 2, buffer);
}

static const Widget *const slide4_widgets[] = {
    W_PLOT(20, 4, 200, 60, true, N_HISTORY, 5, NULL, &t_history_wp, NULL, lines, format_label),
};
static const Surface slide4 = {slide4_widgets, 1, {0, 0, 255, 63}};

// --------------------------
//  Fifth slide: Prusa Menu (Hierarchical / Recursive)
// --------------------------
static int prusa_temp = 215;
static int prusa_bed = 60;
static bool prusa_fan = false;
static int prusa_speed_mode = 1;
static const char *const speed_modes[] = {"Silent", "Normal", "Fast"};

static const Surface pid_tune_surfA;
static const Surface pid_tune_surfB;
static const Surface pid_tune_surfC;

uint32_t pid_tune_widgetsAF(const struct Widget *w, uint32_t ev) {
    gui_push_overlay(&pid_tune_surfB, NULL, true);
}

static const Widget *const pid_tune_widgetsA[] = {
    W_LABEL(100, 8, -1, -1, "\020Tune 1/3", NULL, H_MIDDLE | V_TOP),
    W_LABEL(100, 24, -1, -1, "\026A", NULL, H_MIDDLE | V_TOP),
    W_BUTTON(150, 24, 190, 35, "\020->", pid_tune_widgetsAF),
};
static const Widget *const pid_tune_widgetsB[] = {
    W_LABEL(100, 8, -1, -1, "\020Tune 2/3", NULL, H_MIDDLE | V_TOP),
    W_LABEL(100, 24, -1, -1, "\026B", NULL, H_MIDDLE | V_TOP),
    W_BUTTON(5, 24, 45, 35, "\020<-", NULL),
    W_BUTTON(150, 24, 190, 35, "\020->", NULL),
};
static const Widget *const pid_tune_widgetsC[] = {
    W_LABEL(100, 8, -1, -1, "\020Tune 3/3", NULL, H_MIDDLE | V_TOP),
    W_LABEL(100, 24, -1, -1, "\026C", NULL, H_MIDDLE | V_TOP),
    W_BUTTON(5, 24, 45, 35, "\020<-", NULL),
};
static const Surface pid_tune_surfA = {pid_tune_widgetsA, 3, {30, 8, 230, 58}, overlay_decoration};
static const Surface pid_tune_surfB = {pid_tune_widgetsB, 4, {30, 8, 230, 58}, overlay_decoration};
static const Surface pid_tune_surfC = {pid_tune_widgetsC, 3, {30, 8, 230, 58}, overlay_decoration};

static void prusa_autotune_cb(const MenuItem *item) {
    printf("Prusa action: Autotuning started!\n");
    gui_push_overlay(&pid_tune_surfA, NULL, false);
}

#define HLP0 "Set target temp.\nfor extruder.\nRec: 215 °C"
#define HLP1 "Set target temp.\nfor heatbed.\nRec: 60 °C"
#define HLP2 "Toggle print\ncooling fan\nON or OFF."
#define HLP3 "Set printing speed\nand noise profile."
#define HLP4 "Run nozzle PID\ncalibration to\nsteady temp-\nerature control."
#define HLP5 "3D Printer model\nname and variant."
#define HLP6 "Currently active\nfirmware version."
#define HLP7 "Adjust live print\nparameters like\nnozzle or bed\ntemperatures."
#define HLP8 "Configure hard-\nware profiles,\ncalibration &\nspeed modes."
#define HLP9 "View printer\nmodel and active\nfirmware\ninformation."

// Submenu levels
static const MenuItem tune_menu_items[] = {
    {NULL, "Nozzle", MENU_INT, &prusa_temp, 0, 300, 5, "°C", NULL, HLP0},
    {NULL, "Bed", MENU_INT, &prusa_bed, 0, 120, 5, "°C", NULL, HLP1},
    {NULL, "Fan", MENU_CHECKBOX, &prusa_fan, 0, 0, 0, NULL, NULL, HLP2},
};

static const MenuItem settings_menu_items[] = {
    {NULL, "Speed", MENU_ENUM, &prusa_speed_mode, 0, 3, 1, speed_modes, NULL, HLP3},
    {NULL, "Autotune PID", MENU_ACTION, NULL, 0, 0, 0, NULL, prusa_autotune_cb, HLP4},
};

static const MenuItem info_menu_items[] = {
    {NULL, "Model", MENU_STRING, "Prusa MK4", 0, 0, 0, NULL, NULL, HLP5},
    {NULL, "Firmware", MENU_STRING, "v6.0.4", 0, 0, 0, NULL, NULL, HLP6},
};

// Root level
static const MenuItem prusa_menu_items[] = {
    {"", "Tune", MENU_SUBMENU, (void *)tune_menu_items, 3, 0, 0, NULL, NULL, HLP7},
    {"\uF013", "Settings", MENU_SUBMENU, (void *)settings_menu_items, 2, 0, 0, NULL, NULL, HLP8},
    {"", "Info", MENU_SUBMENU, (void *)info_menu_items, 2, 0, 0, NULL, NULL, HLP9},
    {NULL, "Test 1", MENU_STRING, "Bla", 0, 0, 0, NULL, NULL, NULL},
    {NULL, "Test 2", MENU_STRING, "Blu", 0, 0, 0, NULL, NULL, NULL},
    {NULL, "Test 3", MENU_STRING, "Blbb", 0, 0, 0, NULL, NULL, NULL},
};

static MenuState prusa_menu_state = {0};

static const Widget *const slide5_widgets[] = {
    W_MENU(10,
           0,
           145,
           64,
           prusa_menu_items,
           6,
           16,
           20,
           &f_font_awesome_7_free,
           &f_fixed,
           &f_fixed_b,
           &prusa_menu_state),
    W_MENU_HELP(145, 4, 250, 64, &f_monogram, &prusa_menu_state)};
static const Surface slide5 = {slide5_widgets, 2, {0, 0, 255, 63}};

static const Surface *my_slides[] = {&slide1, &slide2, &slide3, &slide4, &slide5};

void test_widget_gui(void) {
    if (frame == 0) {
        draw_rectangle(0, 0, 256, 64, 0x88);
        fnt_init_from_header(&f_fixed);
        static const font_header_t *fnt_table[] = {
            &f_fixed,     // 0
            &f_fixed_b,   // 1
            &f_fixed46,   // 2
            &f_monogram,  // 3
            &f_ubuntu,    // 4
            &f_ubuntu_b,  // 5
            &f_vollkorn,  // 6
        };
        fnt_set_table(fnt_table, 7);
        gui_init(my_slides, 5);
    }
    set_draw_mode(DRAW_SET);
    gui_poll();

    set_draw_mode(DRAW_SET);
    draw_rectangle(-1, -1, 256, 64, 0x80);

    p_values[0] += 1;
    p_values[1] -= 1;
    p_values[2] = p_values[0] - p_values[1];

    for (int i = 0; i < 5; i++) {
        t_values[i] += random() & 1 ? 1 : -1;
        t_history[i][t_history_wp] = t_values[i];
    }
    t_history_wp = (t_history_wp + 1) % N_HISTORY;

    frame++;
}
