#include "photo_options.h"

#include "core/config.h"
#include "core/file.h"
#include "core/log.h"
#include "game/gallery.h"
#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/panel.h"
#include "graphics/png_file.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "render3d/photo.h"
#include "sound/effect.h"
#include "widget/city_3d.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define PANEL_X 80
#define PANEL_Y 70
#define PANEL_WIDTH_BLOCKS 30
#define PANEL_HEIGHT_BLOCKS 21
#define PANEL_WIDTH (PANEL_WIDTH_BLOCKS * BLOCK_SIZE)
#define LABEL_X (PANEL_X + 32)
#define BUTTON_X (PANEL_X + 304)
#define BUTTON_WIDTH 144
#define ROW_Y (PANEL_Y + 64)
#define ROW_HEIGHT 44
#define PHOTOS 3
#define SWATCH 32
#define SWATCH_STEP 52
#define SWATCH_Y (ROW_Y + 3 * ROW_HEIGHT + 26)
#define COLORS 8
#define BOTTOM_Y (PANEL_Y + PANEL_HEIGHT_BLOCKS * BLOCK_SIZE - 48)

enum { PHOTO_DAY, PHOTO_NIGHT, PHOTO_MAP };

static void button_photo(int photo, int param2);
static void button_color(int color, int param2);
static void button_close(int param1, int param2);
static void button_share(int param1, int param2);

#define SWATCH_BUTTON(i) {LABEL_X + (i) * SWATCH_STEP, SWATCH_Y, SWATCH, SWATCH, button_color, button_none, i, 0}

static generic_button buttons[] = {
    {BUTTON_X, ROW_Y, BUTTON_WIDTH, 20, button_photo, button_none, PHOTO_DAY, 0},
    {BUTTON_X, ROW_Y + ROW_HEIGHT, BUTTON_WIDTH, 20, button_photo, button_none, PHOTO_NIGHT, 0},
    {BUTTON_X, ROW_Y + 2 * ROW_HEIGHT, BUTTON_WIDTH, 20, button_photo, button_none, PHOTO_MAP, 0},
    SWATCH_BUTTON(0), SWATCH_BUTTON(1), SWATCH_BUTTON(2), SWATCH_BUTTON(3),
    SWATCH_BUTTON(4), SWATCH_BUTTON(5), SWATCH_BUTTON(6), SWATCH_BUTTON(7),
    {PANEL_X + (PANEL_WIDTH - 160) / 2, BOTTOM_Y, 160, 20, button_close, button_none, 0, 0},
};

// one button below the progress, or two when there is a picture to share
static generic_button single_button[] = {
    {PANEL_X + (PANEL_WIDTH - 160) / 2, BOTTOM_Y, 160, 20, button_close, button_none, 0, 0},
};
static generic_button share_buttons[] = {
    {PANEL_X + PANEL_WIDTH / 2 - 176, BOTTOM_Y, 160, 20, button_share, button_none, 0, 0},
    {PANEL_X + PANEL_WIDTH / 2 + 16, BOTTOM_Y, 160, 20, button_close, button_none, 0, 0},
};

static const char *LABELS[PHOTOS] = { "This view by day", "This view by night", "The whole map" };

static const struct {
    const char *name;
    color_t color;
    int transparent;
} BACKGROUNDS[COLORS] = {
    { "Parchment", 0xe9dfc6, 0 },
    { "White", 0xffffff, 0 },
    { "Marble grey", 0xb4b2ac, 0 },
    { "Black", 0x000000, 0 },
    { "Terracotta", 0xa8583a, 0 },
    { "Imperial purple", 0x4c2240, 0 },
    { "Sea blue", 0x24487a, 0 },
    { "Transparent", 0, 1 },
};

typedef enum {
    CHOOSING,
    TAKING,
    SAVED,
    FAILED
} stage;

static struct {
    int focus_button_id;
    void (*close_callback)(void);
    stage stage;
    char filename[FILE_NAME_MAX];
    int width, height;
    const char *problem; // why the last picture failed
    FILE *fp;
    png_file *png;
} data;

static int background(void)
{
    int choice = config_get(CONFIG_UI_3D_PHOTO_BACKGROUND);
    return choice >= 0 && choice < COLORS ? choice : 0;
}

static void describe(int photo, photo3d_request *request)
{
    widget_city_3d_describe_photo(request);
    request->night = photo == PHOTO_NIGHT;
    request->map_only = photo == PHOTO_MAP;
    request->background = BACKGROUNDS[background()].color;
    request->transparent = BACKGROUNDS[background()].transparent;
}

static int write_rows(void *user, const uint8_t *rows, int count)
{
    return png_file_write(data.png, rows, count);
}

/** Closes the file, whether the photo is complete or not; returns whether it was saved */
static int close_files(int complete)
{
    // first of all, as it may still be writing
    photo3d_stop();
    int ok = complete;
    if (data.png) {
        ok = png_file_end(data.png, complete) && ok;
        data.png = 0;
    }
    if (data.fp) {
        ok = gallery_close(data.fp, ok) && ok;
        data.fp = 0;
    }
    return ok;
}

static void start_photo(int photo)
{
    static const char *names[PHOTOS] = { "city by day", "city by night", "whole map" };
    time_t now = time(NULL);
    char moment[32];
    strftime(moment, sizeof(moment), "%Y-%m-%d %H.%M.%S", localtime(&now));
    snprintf(data.filename, FILE_NAME_MAX, "caesar 3 %s %s.png", names[photo], moment);

    photo3d_request request;
    describe(photo, &request);
    photo3d_size(&request, &data.width, &data.height);
    data.problem = "The picture's file could not be made";
    data.fp = gallery_create(data.filename);
    if (data.fp) {
        data.problem = "The picture's file could not be started";
        data.png = png_file_begin(data.fp, data.width, data.height, request.map_only && request.transparent);
    }
    if (data.png) {
        data.problem = "There is not enough free memory for this picture";
        widget_city_3d_prepare_photo();
        if (photo3d_start(&request, write_rows, 0)) {
            data.stage = TAKING;
            return;
        }
        widget_city_3d_finish_photo();
    }
    close_files(0);
    log_error(data.problem, data.filename, 0);
    data.stage = FAILED;
}

static void end_photo(int complete)
{
    static char stopped[80];
    snprintf(stopped, sizeof(stopped), "Writing stopped at %d%%: is the storage full?", photo3d_written());
    int ok = close_files(complete);
    data.problem = complete ? "The finished picture could not be added to the gallery" : stopped;
    widget_city_3d_finish_photo();
    data.stage = ok ? SAVED : FAILED;
    if (ok) {
        log_info("Saved screenshot:", data.filename, 0);
        sound_effect_play(SOUND_EFFECT_ICON);
    } else {
        log_error(data.problem, data.filename, 0);
    }
    window_invalidate();
}

static void draw_button(const generic_button *b, const char *text, int focused)
{
    label_draw(b->x, b->y, b->width / BLOCK_SIZE, focused ? 1 : 2);
    text_draw_centered((const uint8_t *) text, b->x, b->y + 4, b->width, FONT_NORMAL_GREEN, 0);
}

static void draw_swatch(int i)
{
    const generic_button *b = &buttons[PHOTOS + i];
    if (background() == i) {
        graphics_fill_rect(b->x - 5, b->y - 5, SWATCH + 10, SWATCH + 10, 0xff7c1d10);
        graphics_fill_rect(b->x - 2, b->y - 2, SWATCH + 4, SWATCH + 4, 0xffe9dfc6);
    } else if (data.focus_button_id == PHOTOS + i + 1) {
        graphics_fill_rect(b->x - 3, b->y - 3, SWATCH + 6, SWATCH + 6, 0xffe9dfc6);
    }
    graphics_fill_rect(b->x, b->y, SWATCH, SWATCH, ALPHA_OPAQUE | BACKGROUNDS[i].color);
    if (BACKGROUNDS[i].transparent) {
        for (int k = 0; k < 16; k++) {
            graphics_fill_rect(b->x + k % 4 * 8, b->y + k / 4 * 8, 8, 8, (k + k / 4) & 1 ? 0xff9a9a9a : 0xffe0e0e0);
        }
    }
    graphics_draw_rect(b->x, b->y, SWATCH, SWATCH, 0xff000000);
}

static void draw_choices(void)
{
    for (int i = 0; i < PHOTOS; i++) {
        int y = ROW_Y + i * ROW_HEIGHT, width, height;
        photo3d_request request;
        describe(i, &request);
        photo3d_size(&request, &width, &height);
        char size[60];
        snprintf(size, sizeof(size), "%d x %d pixels", width, height);
        text_draw((const uint8_t *) LABELS[i], LABEL_X, y + 5, FONT_NORMAL_BLACK, 0);
        text_draw((const uint8_t *) size, LABEL_X, y + 22, FONT_SMALL_PLAIN, COLOR_BLACK);
        draw_button(&buttons[i], "Take", data.focus_button_id == i + 1);
    }
    int width = text_draw((const uint8_t *) "Around the map:", LABEL_X, SWATCH_Y - 24, FONT_NORMAL_BLACK, 0);
    text_draw((const uint8_t *) BACKGROUNDS[background()].name, LABEL_X + width + 4, SWATCH_Y - 24, FONT_NORMAL_RED, 0);
    for (int i = 0; i < COLORS; i++) {
        draw_swatch(i);
    }
    draw_button(&buttons[PHOTOS + COLORS], "Close", data.focus_button_id == PHOTOS + COLORS + 1);
}

static void draw_line(const char *text, int y, font_t font)
{
    text_draw_centered((const uint8_t *) text, PANEL_X, y, PANEL_WIDTH, font, COLOR_BLACK);
}

static void draw_taking(void)
{
    const int x = PANEL_X + 48, y = PANEL_Y + 144, width = PANEL_WIDTH - 96, height = 24;
    int progress = photo3d_progress();
    char text[60];
    draw_line("Taking the picture...", PANEL_Y + 104, FONT_NORMAL_BLACK);
    graphics_fill_rect(x, y, width, height, 0xff000000);
    graphics_fill_rect(x + 2, y + 2, width - 4, height - 4, 0xffd8c8a0);
    graphics_fill_rect(x + 2, y + 2, (width - 4) * progress / 100, height - 4, 0xff7c1d10);
    snprintf(text, sizeof(text), "%d%% of %d x %d pixels", progress, data.width, data.height);
    draw_line(text, y + height + 12, FONT_NORMAL_BLACK);
    draw_button(&single_button[0], "Cancel", data.focus_button_id == 1);
}

static void draw_foreground(void)
{
    graphics_in_dialog();
    outer_panel_draw(PANEL_X, PANEL_Y, PANEL_WIDTH_BLOCKS, PANEL_HEIGHT_BLOCKS);
    draw_line("Screenshots", PANEL_Y + 18, FONT_LARGE_BLACK);
    char text[60];
    switch (data.stage) {
        case CHOOSING:
            draw_choices();
            break;
        case TAKING:
            draw_taking();
            break;
        case SAVED:
            snprintf(text, sizeof(text), "%d x %d pixels", data.width, data.height);
            draw_line("The picture is saved", PANEL_Y + 96, FONT_NORMAL_BLACK);
            draw_line(gallery_place(), PANEL_Y + 124, FONT_NORMAL_BLACK);
            draw_line(data.filename, PANEL_Y + 152, FONT_SMALL_PLAIN);
            draw_line(text, PANEL_Y + 170, FONT_SMALL_PLAIN);
            if (gallery_can_share()) {
                draw_button(&share_buttons[0], "Share", data.focus_button_id == 1);
                draw_button(&share_buttons[1], "OK", data.focus_button_id == 2);
            } else {
                draw_button(&single_button[0], "OK", data.focus_button_id == 1);
            }
            break;
        case FAILED:
            draw_line("The picture could not be saved", PANEL_Y + 104, FONT_NORMAL_BLACK);
            draw_line(data.problem, PANEL_Y + 132, FONT_NORMAL_BLACK);
            draw_button(&single_button[0], "OK", data.focus_button_id == 1);
            break;
    }
    graphics_reset_dialog();

    if (data.stage == TAKING) {
        // a part of the picture each time, so that the progress shows and the player can stop it
        photo3d_state state = photo3d_step();
        if (state != PHOTO3D_RUNNING) {
            end_photo(state == PHOTO3D_DONE);
        }
    }
}

static void draw_background(void)
{
    // the city must stay as it is until the picture is done
    if (data.stage != TAKING) {
        window_draw_underlying_window();
    }
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    generic_button *active = buttons;
    int count = PHOTOS + COLORS + 1;
    if (data.stage != CHOOSING) {
        int share = data.stage == SAVED && gallery_can_share();
        active = share ? share_buttons : single_button;
        count = share ? 2 : 1;
    }
    if (generic_buttons_handle_mouse(mouse_in_dialog(m), 0, 0, active, count, &data.focus_button_id)) {
        return;
    }
    if (input_go_back_requested(m, h)) {
        button_close(0, 0);
    }
}

static void button_photo(int photo, int param2)
{
    start_photo(photo);
    data.focus_button_id = 0;
}

static void button_color(int color, int param2)
{
    config_set(CONFIG_UI_3D_PHOTO_BACKGROUND, color);
    config_save();
    sound_effect_play(SOUND_EFFECT_ICON);
}

static void button_share(int param1, int param2)
{
    gallery_share();
}

static void button_close(int param1, int param2)
{
    data.focus_button_id = 0;
    if (data.stage == CHOOSING) {
        data.close_callback();
        return;
    }
    if (data.stage == TAKING) {
        close_files(0);
        widget_city_3d_finish_photo();
    }
    data.stage = CHOOSING;
    window_invalidate();
}

void window_photo_options_show(void (*close_callback)(void))
{
    window_type window = {
        WINDOW_PHOTO_OPTIONS,
        draw_background,
        draw_foreground,
        handle_input
    };
    data.focus_button_id = 0;
    data.stage = CHOOSING;
    data.close_callback = close_callback;
    window_show(&window);
}
