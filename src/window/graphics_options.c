#include "graphics_options.h"

#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "sound/effect.h"
#include "widget/city_3d.h"

#define PANEL_X 80
#define PANEL_Y 80
#define PANEL_WIDTH_BLOCKS 30
#define PANEL_HEIGHT_BLOCKS 18
#define LABEL_X (PANEL_X + 32)
#define BUTTON_X (PANEL_X + 240)
#define BUTTON_WIDTH 192
#define ROW_Y (PANEL_Y + 64)
#define ROW_HEIGHT 40
#define ROWS 4

static void button_setting(int row, int param2);
static void button_ok(int param1, int param2);

static generic_button buttons[] = {
    {BUTTON_X, ROW_Y, BUTTON_WIDTH, 20, button_setting, button_none, 0, 0},
    {BUTTON_X, ROW_Y + ROW_HEIGHT, BUTTON_WIDTH, 20, button_setting, button_none, 1, 0},
    {BUTTON_X, ROW_Y + 2 * ROW_HEIGHT, BUTTON_WIDTH, 20, button_setting, button_none, 2, 0},
    {BUTTON_X, ROW_Y + 3 * ROW_HEIGHT, BUTTON_WIDTH, 20, button_setting, button_none, 3, 0},
    {PANEL_X + (PANEL_WIDTH_BLOCKS * BLOCK_SIZE - 160) / 2, PANEL_Y + PANEL_HEIGHT_BLOCKS * BLOCK_SIZE - 56, 160, 20,
        button_ok, button_none, 0, 0},
};

static const char *ROW_LABELS[ROWS] = { "City view", "3D picture", "3D ground", "3D day and night" };

static const char *ROW_NOTES[ROWS] = {
    "F10 switches too",
    "Fast draws half as many pixels",
    "HD art is made on this device",
    "Moonlit nights, festival nights",
};

static struct {
    int focus_button_id;
    void (*close_callback)(void);
} data;

static const char *row_value(int row)
{
    switch (row) {
        case 0:
            return widget_city_3d_is_active() ? "3D city" : "2D map";
        case 1:
            return widget_city_3d_is_fast() ? "Fast" : "Sharp";
        case 2: {
            static const char *looks[] = { "Plain", "HD art", "Art" };
            return looks[widget_city_3d_look()];
        }
        default:
            return widget_city_3d_day_night() ? "On" : "Off";
    }
}

static void draw_foreground(void)
{
    graphics_in_dialog();

    outer_panel_draw(PANEL_X, PANEL_Y, PANEL_WIDTH_BLOCKS, PANEL_HEIGHT_BLOCKS);
    text_draw_centered((const uint8_t *) "Graphics", PANEL_X, PANEL_Y + 18, PANEL_WIDTH_BLOCKS * BLOCK_SIZE,
        FONT_LARGE_BLACK, 0);

    for (int row = 0; row < ROWS; row++) {
        int y = ROW_Y + row * ROW_HEIGHT;
        text_draw((const uint8_t *) ROW_LABELS[row], LABEL_X, y + 5, FONT_NORMAL_BLACK, 0);
        text_draw((const uint8_t *) ROW_NOTES[row], LABEL_X, y + 22, FONT_SMALL_PLAIN, COLOR_BLACK);
        label_draw(BUTTON_X, y, BUTTON_WIDTH / BLOCK_SIZE, data.focus_button_id == row + 1 ? 1 : 2);
        text_draw_centered((const uint8_t *) row_value(row), BUTTON_X, y + 4, BUTTON_WIDTH, FONT_NORMAL_GREEN, 0);
    }
    const generic_button *ok = &buttons[ROWS];
    label_draw(ok->x, ok->y, ok->width / BLOCK_SIZE, data.focus_button_id == ROWS + 1 ? 1 : 2);
    text_draw_centered((const uint8_t *) "OK", ok->x, ok->y + 4, ok->width, FONT_NORMAL_GREEN, 0);

    graphics_reset_dialog();
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    if (generic_buttons_handle_mouse(mouse_in_dialog(m), 0, 0, buttons, ROWS + 1, &data.focus_button_id)) {
        return;
    }
    if (input_go_back_requested(m, h)) {
        data.close_callback();
    }
}

static void button_setting(int row, int param2)
{
    switch (row) {
        case 0:
            widget_city_3d_toggle();
            break;
        case 1:
            widget_city_3d_set_fast(!widget_city_3d_is_fast());
            break;
        case 2:
            widget_city_3d_set_look((widget_city_3d_look() + 1) % 3);
            break;
        default:
            widget_city_3d_set_day_night(!widget_city_3d_day_night());
            break;
    }
    sound_effect_play(SOUND_EFFECT_ICON);
    window_invalidate();
}

static void button_ok(int param1, int param2)
{
    data.close_callback();
}

void window_graphics_options_show(void (*close_callback)(void))
{
    window_type window = {
        WINDOW_GRAPHICS_OPTIONS,
        window_draw_underlying_window,
        draw_foreground,
        handle_input
    };
    data.focus_button_id = 0;
    data.close_callback = close_callback;
    window_show(&window);
}
