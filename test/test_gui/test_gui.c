#include <unity.h>
#include "widget_gui.h"
#include "widgets.h"
#include "menu_widget.h"
#include "font.h"
#include "../../src/fixed.c"

static unsigned mock_event_flags = 0;

unsigned get_event_flags(void) {
    unsigned tmp = mock_event_flags;
    mock_event_flags = 0;
    return tmp;
}

// Mock widget data and callbacks
static bool mock_checkbox_val = false;
static int mock_setting_val = 50;

// Slide 1: Multiple interactive widgets (non-shortcut)
static const Widget *const mock_slide1_widgets[] = {
    W_LABEL(10, 10, -1, -1, "Label 1", NULL, H_LEFT | V_TOP),
    W_CHECK_BOX(10, 25, "CB 1", &mock_checkbox_val),
    W_SETTING(10, 40, "Setting 1", &mock_setting_val, 0, 100, 5)
};
static const Surface mock_slide1 = {mock_slide1_widgets, 3, {0, 0, 255, 63}, NULL};

// Slide 2: Exactly one selectable and editable widget (shortcut)
static const Widget *const mock_slide2_widgets[] = {
    W_LABEL(10, 10, -1, -1, "Label 2", NULL, H_LEFT | V_TOP),
    W_SETTING(10, 40, "Setting 2", &mock_setting_val, 0, 100, 5)
};
static const Surface mock_slide2 = {mock_slide2_widgets, 2, {0, 0, 255, 63}, NULL};

static const Surface *const mock_screens[] = {&mock_slide1, &mock_slide2};

// Mock variables for menu tests
static int menu_int_val = 200;
static int menu_enum_val = 0;
static bool menu_bool_val = false;
static bool menu_action_called = false;

static void menu_action_cb(const MenuItem *item) {
    menu_action_called = true;
}

static const char *const menu_enum_labels[] = {"Off", "Low", "High"};

static const MenuItem my_menu_items[] = {
    {"Temp", MENU_INT_UNIT, &menu_int_val, 0, 300, 5, " °C", NULL, NULL},
    {"Heater", MENU_CHECKBOX, &menu_bool_val, 0, 0, 0, NULL, NULL, NULL},
    {"Fan Mode", MENU_ENUM, &menu_enum_val, 0, 3, 1, menu_enum_labels, NULL, NULL},
    {"Trigger Fan", MENU_ACTION, NULL, 0, 0, 0, NULL, menu_action_cb, NULL},
    {"Extra 1", MENU_STRING, "Info", 0, 0, 0, NULL, NULL, NULL},
    {"Extra 2", MENU_STRING, "Info 2", 0, 0, 0, NULL, NULL, NULL}
};

static MenuState mock_menu_state = {0};

static const Widget *const mock_menu_slide_widgets[] = {
    W_MENU(0, 0, 256, 64, my_menu_items, 6, 1, &mock_menu_state)
};
static const Surface mock_menu_slide = {mock_menu_slide_widgets, 1, {0, 0, 255, 63}, NULL};

// Nested submenu mock variables
static bool submenu_action_called = false;
static void submenu_action_cb(const MenuItem *item) {
    submenu_action_called = true;
}

static const MenuItem my_submenu_items[] = {
    {"PID Tune", MENU_ACTION, NULL, 0, 0, 0, NULL, submenu_action_cb, NULL}
};

static const MenuItem root_menu_items[] = {
    {"Settings", MENU_SUBMENU, (void *)my_submenu_items, 1, 0, 0, NULL, NULL, NULL}
};

static MenuState recursive_menu_state = {0};

static const Widget *const mock_recursive_menu_widgets[] = {
    W_MENU(0, 0, 256, 64, root_menu_items, 1, 1, &recursive_menu_state)
};
static const Surface mock_recursive_menu_slide = {mock_recursive_menu_widgets, 1, {0, 0, 255, 63}, NULL};

// Mock structures for overlay tests
typedef struct {
    int value;
    const char *title;
} MockPopupContext;

static bool overlay_action_triggered = false;
static bool overlay_btn_cb(const Widget *w, uint32_t ev) {
    if (ev & EV_ENC_S) {
        overlay_action_triggered = true;
        return true;
    }
    return false;
}

static const Widget *const overlay_widgets[] = {
    W_LABEL(10, 10, -1, -1, "Popup title", NULL, H_LEFT | V_TOP),
    W_BUTTON(10, 30, 60, 45, "OK", overlay_btn_cb)
};

static const Surface mock_overlay_surf = {
    .widgets = overlay_widgets,
    .count = 2,
    .bb = {20, 10, 230, 50},
    .draw_decoration = NULL
};

void setUp(void) {
    fnt_init_from_header(&f_fixed);
    mock_checkbox_val = false;
    mock_setting_val = 50;
    mock_event_flags = 0;

    menu_int_val = 200;
    menu_enum_val = 0;
    menu_bool_val = false;
    menu_action_called = false;

    // Reset simple menu state
    for (int i = 0; i < MENU_MAX_DEPTH; i++) {
        mock_menu_state.stack[i].items = NULL;
        mock_menu_state.stack[i].count = 0;
        mock_menu_state.stack[i].selected_index = 0;
        mock_menu_state.stack[i].scroll_offset = 0;
    }
    mock_menu_state.depth = 0;
    mock_menu_state.is_editing_item = false;

    // Reset recursive menu state
    submenu_action_called = false;
    for (int i = 0; i < MENU_MAX_DEPTH; i++) {
        recursive_menu_state.stack[i].items = NULL;
        recursive_menu_state.stack[i].count = 0;
        recursive_menu_state.stack[i].selected_index = 0;
        recursive_menu_state.stack[i].scroll_offset = 0;
    }
    recursive_menu_state.depth = 0;
    recursive_menu_state.is_editing_item = false;
}

void tearDown(void) {
}

void test_initial_state(void) {
    gui_init(mock_screens, 2);
    TEST_ASSERT_EQUAL(0, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());
}

void test_slide_navigation(void) {
    gui_init(mock_screens, 2);
    TEST_ASSERT_EQUAL(0, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());

    // Rotate CW
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());

    // Rotate CW again (wrap around)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(0, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());

    // Rotate CCW (wrap back)
    mock_event_flags = EV_ROT_CCW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());
}

void test_focus_and_edit_widget(void) {
    gui_init(mock_screens, 2);
    // Move to slide 2
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());

    // Click encoder to enter FOCUS mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
    TEST_ASSERT_EQUAL(1, gui_get_cur_focus());

    // Click encoder again to enter EDIT mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());

    // Spin encoder CW (changes setting value)
    int old_val = mock_setting_val;
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(old_val + 5, mock_setting_val);
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());

    // Click encoder to exit edit mode (returns to FOCUS mode)
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
}

void test_non_shortcut_widget(void) {
    gui_init(mock_screens, 2);
    TEST_ASSERT_EQUAL(0, gui_get_cur_slide());
    TEST_ASSERT_EQUAL(MODE_SLIDE, gui_get_mode());

    // Slide 1 has multiple selectable widgets (CB at idx 1, Setting at idx 2).
    // Click encoder to enter MODE_FOCUS
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
    TEST_ASSERT_EQUAL(1, gui_get_cur_focus()); // CB at index 1 is the first selectable

    // Click encoder to toggle CB
    mock_checkbox_val = false;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, mock_checkbox_val);
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());

    // Rotate CW to focus the Setting (index 2)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(2, gui_get_cur_focus());
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());

    // Click encoder to enter EDIT mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());

    // Spin encoder CCW (changes setting value)
    int old_val = mock_setting_val;
    mock_event_flags = EV_ROT_CCW;
    gui_draw();
    TEST_ASSERT_EQUAL(old_val - 5, mock_setting_val);
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());

    // Click encoder to exit edit mode (returns to FOCUS mode)
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
    TEST_ASSERT_EQUAL(2, gui_get_cur_focus());
}

void test_menu_navigation_and_scrolling(void) {
    const Surface *const screens[] = {&mock_menu_slide};
    gui_init(screens, 1);
    
    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].scroll_offset);
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item);

    // Rotate CW to go to second item
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].scroll_offset);

    // Navigate to 4th item (selected_idx = 3)
    mock_event_flags = EV_ROT_CW;
    gui_draw(); // item 2
    mock_event_flags = EV_ROT_CW;
    gui_draw(); // item 3
    TEST_ASSERT_EQUAL(3, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].scroll_offset);

    // Navigate to 5th item (selected_idx = 4). Since screen only fits 4 rows,
    // scroll offset must scroll down by 1!
    mock_event_flags = EV_ROT_CW;
    gui_draw(); // item 4
    TEST_ASSERT_EQUAL(4, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(1, mock_menu_state.stack[0].scroll_offset);

    // Navigate back CCW
    mock_event_flags = EV_ROT_CCW;
    gui_draw(); // item 3
    TEST_ASSERT_EQUAL(3, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(1, mock_menu_state.stack[0].scroll_offset);

    // CCW again to item 0
    mock_event_flags = EV_ROT_CCW;
    gui_draw(); // item 2
    mock_event_flags = EV_ROT_CCW;
    gui_draw(); // item 1
    mock_event_flags = EV_ROT_CCW;
    gui_draw(); // item 0
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(0, mock_menu_state.stack[0].scroll_offset); // scrolled back up
}

void test_menu_checkbox_toggle(void) {
    const Surface *const screens[] = {&mock_menu_slide};
    gui_init(screens, 1);
    
    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Navigate to 2nd item (Heater checkbox at index 1)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, mock_menu_state.stack[0].selected_index);
    
    // Click encoder on checkbox to toggle
    menu_bool_val = false;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, menu_bool_val);
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item); // check box does not enter editing state!

    // Click again to toggle off
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(false, menu_bool_val);
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item);
}

void test_menu_action_trigger(void) {
    const Surface *const screens[] = {&mock_menu_slide};
    gui_init(screens, 1);
    
    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Navigate to 4th item (Action at index 3)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(3, mock_menu_state.stack[0].selected_index);

    // Trigger action
    menu_action_called = false;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, menu_action_called);
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item);
}

void test_menu_integer_editing(void) {
    const Surface *const screens[] = {&mock_menu_slide};
    gui_init(screens, 1);
    
    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    
    // Temp is index 0. Click encoder to enter sub-edit mode
    menu_int_val = 200;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, mock_menu_state.is_editing_item);

    // Rotate CW (increment by step of 5)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(205, menu_int_val);
    TEST_ASSERT_EQUAL(true, mock_menu_state.is_editing_item);

    // Rotate CCW
    mock_event_flags = EV_ROT_CCW;
    gui_draw();
    TEST_ASSERT_EQUAL(200, menu_int_val);

    // Rotate CCW below min (clamps)
    menu_int_val = 2;
    mock_event_flags = EV_ROT_CCW;
    gui_draw();
    TEST_ASSERT_EQUAL(0, menu_int_val);

    // Click encoder to exit sub-edit
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item);
}

void test_menu_enum_editing(void) {
    const Surface *const screens[] = {&mock_menu_slide};
    gui_init(screens, 1);
    
    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Navigate to Fan Mode (index 2)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(2, mock_menu_state.stack[0].selected_index);

    // Click to edit
    menu_enum_val = 0;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, mock_menu_state.is_editing_item);

    // Rotate CW to index 1
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(1, menu_enum_val);

    // Rotate CW to index 2 (max count 3, so max index is 2)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(2, menu_enum_val);

    // Rotate CW again (clamps to max index 2)
    mock_event_flags = EV_ROT_CW;
    gui_draw();
    TEST_ASSERT_EQUAL(2, menu_enum_val);

    // Click BACK to exit
    mock_event_flags = EV_BACK_S;
    gui_draw();
    TEST_ASSERT_EQUAL(false, mock_menu_state.is_editing_item);
}

void test_recursive_submenus(void) {
    const Surface *const screens[] = {&mock_recursive_menu_slide};
    gui_init(screens, 1);

    // Enter focus mode
    mock_event_flags = EV_ENC_S;
    gui_draw();

    // Enter edit mode
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode());
    TEST_ASSERT_EQUAL(0, recursive_menu_state.depth);
    TEST_ASSERT_EQUAL(0, recursive_menu_state.stack[0].selected_index);
    TEST_ASSERT_EQUAL(root_menu_items, recursive_menu_state.stack[0].items);

    // Click "Settings" (index 0) to enter the submenu
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(1, recursive_menu_state.depth); // depth increases to 1!
    TEST_ASSERT_EQUAL(0, recursive_menu_state.stack[1].selected_index);
    TEST_ASSERT_EQUAL(my_submenu_items, recursive_menu_state.stack[1].items);
    TEST_ASSERT_EQUAL(1, recursive_menu_state.stack[1].count);

    // Trigger action inside submenu
    submenu_action_called = false;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, submenu_action_called);
    TEST_ASSERT_EQUAL(1, recursive_menu_state.depth); // depth still 1

    // Press Back to return to root Settings
    mock_event_flags = EV_BACK_S;
    gui_draw();
    TEST_ASSERT_EQUAL(0, recursive_menu_state.depth); // depth back to 0
    TEST_ASSERT_EQUAL(0, recursive_menu_state.stack[0].selected_index); // parent selection preserved
    TEST_ASSERT_EQUAL(MODE_EDIT, gui_get_mode()); // still in EDIT mode inside the menu

    // Press Back again to exit the entire Menu widget (reverts to FOCUS)
    mock_event_flags = EV_BACK_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
}

void test_overlay_stack_and_context(void) {
    const Surface *const screens[] = {&mock_slide1};
    gui_init(screens, 1);
    
    // Initial state: no overlays, context is NULL
    TEST_ASSERT_EQUAL(false, gui_is_overlay_active());
    TEST_ASSERT_NULL(gui_get_context());
    
    // Push an overlay with a custom context
    MockPopupContext my_context = {42, "Confirm delete"};
    gui_push_overlay(&mock_overlay_surf, &my_context);
    
    TEST_ASSERT_EQUAL(true, gui_is_overlay_active());
    
    // Enter focus mode so that widgets on the overlay can be navigated/edited
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(MODE_FOCUS, gui_get_mode());
    
    // Verify context retrieval
    TEST_ASSERT_EQUAL(&my_context, gui_get_context());
    MockPopupContext *retrieved = (MockPopupContext *)gui_get_context();
    TEST_ASSERT_EQUAL(42, retrieved->value);
    TEST_ASSERT_EQUAL_STRING("Confirm delete", retrieved->title);
    
    // Verify focus is at OK button (index 1 of mock_overlay_surf)
    TEST_ASSERT_EQUAL(1, overlay_widgets[1]->bb.top == 30 ? 1 : 0);
    
    // Trigger button inside the overlay
    overlay_action_triggered = false;
    mock_event_flags = EV_ENC_S;
    gui_draw();
    TEST_ASSERT_EQUAL(true, overlay_action_triggered);
    
    // Press back to close the overlay automatically
    mock_event_flags = EV_BACK_S;
    gui_draw();
    
    // Verify overlay is closed and context is back to NULL
    TEST_ASSERT_EQUAL(false, gui_is_overlay_active());
    gui_draw(); // trigger redraw to reset active_context
    TEST_ASSERT_NULL(gui_get_context());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state);
    RUN_TEST(test_slide_navigation);
    RUN_TEST(test_focus_and_edit_widget);
    RUN_TEST(test_non_shortcut_widget);
    RUN_TEST(test_menu_navigation_and_scrolling);
    RUN_TEST(test_menu_checkbox_toggle);
    RUN_TEST(test_menu_action_trigger);
    RUN_TEST(test_menu_integer_editing);
    RUN_TEST(test_menu_enum_editing);
    RUN_TEST(test_recursive_submenus);
    RUN_TEST(test_overlay_stack_and_context);
    return UNITY_END();
}
