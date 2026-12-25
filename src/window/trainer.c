#include "trainer.h"

#include "city/finance.h"
#include "city/emperor.h"
#include "game/state.h"
#include "game/trainer.h"
#include "graphics/button.h"
#include "graphics/color.h"
#include "graphics/font.h"
#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "window/city.h"

#include <stdio.h>

#define PANEL_X 16
#define PANEL_Y 8
#define PANEL_WIDTH_BLOCKS 38
#define PANEL_HEIGHT_BLOCKS 29

#define LEFT_X 40
#define RIGHT_X 328
#define COLUMN_WIDTH 272
#define FIRST_ROW_Y 92
#define ROW_HEIGHT 28
#define BUTTON_HEIGHT 24

#define CLOSE_X 456
#define CLOSE_Y 436
#define CLOSE_WIDTH 144

#define NUM_ACTION_BUTTONS TRAINER_ACTION_MAX
#define NUM_TOGGLE_BUTTONS TRAINER_TOGGLE_MAX

enum {
    EXTRA_ALL_ON = 0,
    EXTRA_ALL_OFF = 1,
    EXTRA_CLOSE = 2,
    NUM_EXTRA_BUTTONS = 3
};

#define NUM_BUTTONS (NUM_ACTION_BUTTONS + NUM_TOGGLE_BUTTONS + NUM_EXTRA_BUTTONS)

static void button_action(int action, int param2);
static void button_toggle(int toggle, int param2);
static void button_extra(int extra, int param2);

static const char *ACTION_LABELS[TRAINER_ACTION_MAX] = {
    "Add 1,000 Dn to treasury",
    "Add 10,000 Dn to treasury",
    "Add 100,000 Dn to treasury",
    "Add 5,000 Dn personal savings",
    "Max all ratings (once)",
    "Please all gods (once)",
    "Fill all granaries with food",
    "Stock all warehouses",
    "Unlock all buildings",
    "Kill all enemies on map",
    "Start an invasion",
    "Win mission now",
};

static const char *TOGGLE_LABELS[TRAINER_TOGGLE_MAX] = {
    "Infinite money",
    "Free construction",
    "Lock ratings at 100",
    "Happy citizens",
    "Perfect health",
    "Happy gods",
    "No fires or collapses",
    "No invasions",
};

static const char *EXTRA_LABELS[NUM_EXTRA_BUTTONS] = {
    "Turn all toggles ON",
    "Turn all toggles OFF",
    "Close",
};

static generic_button buttons[NUM_BUTTONS];

static struct {
    int focus_button_id;
    char status[128];
} data;

static void init_buttons(void)
{
    int index = 0;
    for (int i = 0; i < NUM_ACTION_BUTTONS; i++, index++) {
        generic_button *btn = &buttons[index];
        btn->x = LEFT_X;
        btn->y = FIRST_ROW_Y + i * ROW_HEIGHT;
        btn->width = COLUMN_WIDTH;
        btn->height = BUTTON_HEIGHT;
        btn->left_click_handler = button_action;
        btn->right_click_handler = button_none;
        btn->parameter1 = i;
        btn->parameter2 = 0;
    }
    for (int i = 0; i < NUM_TOGGLE_BUTTONS; i++, index++) {
        generic_button *btn = &buttons[index];
        btn->x = RIGHT_X;
        btn->y = FIRST_ROW_Y + i * ROW_HEIGHT;
        btn->width = COLUMN_WIDTH;
        btn->height = BUTTON_HEIGHT;
        btn->left_click_handler = button_toggle;
        btn->right_click_handler = button_none;
        btn->parameter1 = i;
        btn->parameter2 = 0;
    }
    for (int i = 0; i < NUM_EXTRA_BUTTONS; i++, index++) {
        generic_button *btn = &buttons[index];
        if (i == EXTRA_CLOSE) {
            btn->x = CLOSE_X;
            btn->y = CLOSE_Y;
            btn->width = CLOSE_WIDTH;
        } else {
            btn->x = RIGHT_X;
            btn->y = FIRST_ROW_Y + (NUM_TOGGLE_BUTTONS + 1 + i) * ROW_HEIGHT;
            btn->width = COLUMN_WIDTH;
        }
        btn->height = BUTTON_HEIGHT;
        btn->left_click_handler = button_extra;
        btn->right_click_handler = button_none;
        btn->parameter1 = i;
        btn->parameter2 = 0;
    }
}

static void init(void)
{
    data.focus_button_id = 0;
    snprintf(data.status, sizeof(data.status), "Tap an action, or switch toggles ON/OFF.");
    init_buttons();
}

static void set_status(const char *message)
{
    snprintf(data.status, sizeof(data.status), "%s", message);
}

static void draw_ascii(const char *str, int x, int y, font_t font, color_t color)
{
    text_draw((const uint8_t *) str, x, y, font, color);
}

static void draw_button(const generic_button *btn, int button_id)
{
    int has_focus = data.focus_button_id == button_id;
    if (has_focus) {
        graphics_fill_rect(btn->x + 1, btn->y + 1, btn->width - 2, btn->height - 2, COLOR_BLACK);
    }
    button_border_draw(btn->x, btn->y, btn->width, btn->height, has_focus);
}

static void draw_foreground(void)
{
    graphics_in_dialog();

    outer_panel_draw(PANEL_X, PANEL_Y, PANEL_WIDTH_BLOCKS, PANEL_HEIGHT_BLOCKS);
    text_draw_centered((const uint8_t *) "Julius Trainer", PANEL_X, PANEL_Y + 14,
        PANEL_WIDTH_BLOCKS * BLOCK_SIZE, FONT_LARGE_BLACK, 0);

    char line[128];
    snprintf(line, sizeof(line), "Treasury: %d Dn     Personal savings: %d Dn",
        city_finance_treasury(), city_emperor_personal_savings());
    text_draw_centered((const uint8_t *) line, PANEL_X, PANEL_Y + 44,
        PANEL_WIDTH_BLOCKS * BLOCK_SIZE, FONT_NORMAL_BLACK, 0);

    draw_ascii("Actions (one-shot)", LEFT_X, FIRST_ROW_Y - 18, FONT_NORMAL_BROWN, 0);
    draw_ascii("Toggles (stay on until switched off)", RIGHT_X, FIRST_ROW_Y - 18, FONT_NORMAL_BROWN, 0);

    int index = 0;
    for (int i = 0; i < NUM_ACTION_BUTTONS; i++, index++) {
        const generic_button *btn = &buttons[index];
        int focus = data.focus_button_id == index + 1;
        draw_button(btn, index + 1);
        draw_ascii(ACTION_LABELS[i], btn->x + 10, btn->y + 7,
            focus ? FONT_NORMAL_PLAIN : FONT_NORMAL_BLACK, focus ? COLOR_FONT_ORANGE : 0);
    }
    for (int i = 0; i < NUM_TOGGLE_BUTTONS; i++, index++) {
        const generic_button *btn = &buttons[index];
        int focus = data.focus_button_id == index + 1;
        int enabled = game_trainer_is_enabled(i);
        draw_button(btn, index + 1);
        draw_ascii(TOGGLE_LABELS[i], btn->x + 10, btn->y + 7,
            focus ? FONT_NORMAL_PLAIN : FONT_NORMAL_BLACK, focus ? COLOR_FONT_ORANGE : 0);
        const char *state = enabled ? "ON" : "OFF";
        int state_width = text_get_width((const uint8_t *) state, FONT_NORMAL_PLAIN);
        draw_ascii(state, btn->x + btn->width - state_width - 10, btn->y + 7,
            FONT_NORMAL_PLAIN, enabled ? 0x18a018 : COLOR_FONT_RED);
    }
    for (int i = 0; i < NUM_EXTRA_BUTTONS; i++, index++) {
        const generic_button *btn = &buttons[index];
        int focus = data.focus_button_id == index + 1;
        draw_button(btn, index + 1);
        text_draw_centered((const uint8_t *) EXTRA_LABELS[i], btn->x, btn->y + 7, btn->width,
            focus ? FONT_NORMAL_PLAIN : FONT_NORMAL_BLACK, focus ? COLOR_FONT_ORANGE : 0);
    }

    text_draw_ellipsized((const uint8_t *) data.status, LEFT_X, CLOSE_Y + 7,
        CLOSE_X - LEFT_X - 16, FONT_NORMAL_BLACK, 0);

    graphics_reset_dialog();
}

static void close_window(void)
{
    window_city_return();
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    if (game_trainer_consume_window_request()) {
        close_window();
        return;
    }
    const mouse *m_dialog = mouse_in_dialog(m);
    if (generic_buttons_handle_mouse(m_dialog, 0, 0, buttons, NUM_BUTTONS, &data.focus_button_id)) {
        return;
    }
    if (input_go_back_requested(m, h)) {
        close_window();
    }
}

static void button_action(int action, int param2)
{
    int result = game_trainer_run_action(action);
    char message[128];
    switch (action) {
        case TRAINER_ACTION_FILL_GRANARIES:
            snprintf(message, sizeof(message), result ? "Filled %d granaries." : "No granaries with free space.", result);
            break;
        case TRAINER_ACTION_STOCK_WAREHOUSES:
            snprintf(message, sizeof(message), result ? "Stocked %d warehouses." : "No warehouses with free space.", result);
            break;
        case TRAINER_ACTION_KILL_ENEMIES:
            snprintf(message, sizeof(message), result ? "Killed %d enemies." : "No enemies on the map.", result);
            break;
        case TRAINER_ACTION_START_INVASION:
            snprintf(message, sizeof(message),
                result ? "Invasion started. Good luck!" : "An army cannot enter this map anywhere.");
            break;
        case TRAINER_ACTION_WIN_MISSION:
            // victory is processed on the next game tick, which only runs in the city view and not while paused
            game_state_unpause();
            close_window();
            window_draw(1); // the city, for the victory dialog to appear on
            return;
        default:
            snprintf(message, sizeof(message), "Done: %s", ACTION_LABELS[action]);
            break;
    }
    set_status(message);
    window_invalidate();
}

static void button_toggle(int toggle, int param2)
{
    game_trainer_toggle(toggle);
    game_trainer_on_tick(); // apply immediately so the effect is visible right away
    char message[128];
    snprintf(message, sizeof(message), "%s: %s", TOGGLE_LABELS[toggle],
        game_trainer_is_enabled(toggle) ? "ON" : "OFF");
    set_status(message);
    window_invalidate();
}

static void button_extra(int extra, int param2)
{
    switch (extra) {
        case EXTRA_ALL_ON:
            for (int i = 0; i < TRAINER_TOGGLE_MAX; i++) {
                game_trainer_set_enabled(i, 1);
            }
            game_trainer_on_tick();
            set_status("All toggles are ON.");
            break;
        case EXTRA_ALL_OFF:
            game_trainer_reset();
            set_status("All toggles are OFF.");
            break;
        case EXTRA_CLOSE:
            close_window();
            return;
    }
    window_invalidate();
}

void window_trainer_show(void)
{
    window_type window = {
        WINDOW_TRAINER,
        window_draw_underlying_window,
        draw_foreground,
        handle_input
    };
    init();
    window_show(&window);
}
