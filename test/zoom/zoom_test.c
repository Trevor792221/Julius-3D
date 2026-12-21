// Checks for map zoom: city view coordinate maths and the scaled blit used to draw the zoomed map.

#include "city/view.h"
#include "game/file.h"
#include "game/game.h"
#include "graphics/graphics.h"
#include "map/grid.h"

#include <stdio.h>
#include <stdlib.h>

static int failures;
static int checks;

#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("  ok   "); } else { printf("  FAIL "); failures++; } \
    printf(__VA_ARGS__); printf("\n"); \
} while (0)

// minimal stand-ins for the platform layer used by graphics.c
static color_t screen_pixels[64 * 64];
void *system_create_framebuffer(int width, int height)
{
    return screen_pixels;
}
int screen_dialog_offset_x(void)
{
    return 0;
}
int screen_dialog_offset_y(void)
{
    return 0;
}

static int grid_offset_at_screen(int x, int y)
{
    view_tile view;
    city_view_screen_to_logical(&x, &y);
    if (!city_view_pixels_to_view_tile(x, y, &view)) {
        return -1;
    }
    return city_view_tile_to_grid_offset(&view);
}

static void test_view(void)
{
    if (!game_file_load_saved_game("brugle-massilia-start.sav")) {
        printf("Unable to load save\n");
        failures++;
        return;
    }
    city_view_set_viewport(1280, 720);
    int x, y, w, h;
    city_view_get_viewport(&x, &y, &w, &h);
    int dx, dy, dw, dh;
    city_view_get_drawing_viewport(&dx, &dy, &dw, &dh);
    CHECK(city_view_get_scale() == 100 && w == dw && h == dh, "100%%: drawing viewport equals screen viewport (%dx%d)", w, h);

    // the tile under the zoom anchor must stay under it
    int anchors[][2] = { {x + w / 2, y + h / 2}, {x + 100, y + 80}, {x + w - 50, y + h - 40} };
    int scales[] = { 200, 150, 75, 50, 130, 100 };
    for (int a = 0; a < 3; a++) {
        int ax = anchors[a][0];
        int ay = anchors[a][1];
        for (int s = 0; s < 6; s++) {
            int before = grid_offset_at_screen(ax, ay);
            city_view_set_scale(scales[s], ax, ay);
            int after = grid_offset_at_screen(ax, ay);
            CHECK(before > 0 && before == after, "zoom to %d%% at (%d,%d): tile under anchor stays the same (%d -> %d)",
                scales[s], ax, ay, before, after);
        }
    }

    city_view_set_scale(200, x + w / 2, y + h / 2);
    city_view_get_viewport(&x, &y, &w, &h);
    city_view_get_drawing_viewport(&dx, &dy, &dw, &dh);
    CHECK(w == 1120 - 2 && h == 720 - 24, "200%%: screen viewport unchanged (%dx%d)", w, h);
    CHECK(abs(dw - w / 2) <= 1 && abs(dh - h / 2) <= 1, "200%%: drawing viewport is half size (%dx%d)", dw, dh);

    city_view_set_scale(50, x + w / 2, y + h / 2);
    city_view_get_drawing_viewport(&dx, &dy, &dw, &dh);
    CHECK(abs(dw - w * 2) <= 2 && abs(dh - h * 2) <= 2, "50%%: drawing viewport is double size (%dx%d)", dw, dh);

    city_view_set_scale(10, x, y);
    CHECK(city_view_get_scale() == CITY_VIEW_SCALE_MIN, "zoom is clamped to minimum (%d%%)", city_view_get_scale());
    city_view_set_scale(1000, x, y);
    CHECK(city_view_get_scale() == CITY_VIEW_SCALE_MAX, "zoom is clamped to maximum (%d%%)", city_view_get_scale());

    // round trip screen -> logical -> screen
    city_view_set_scale(200, x, y);
    int px = x + 301, py = y + 177;
    int lx = px, ly = py;
    city_view_screen_to_logical(&lx, &ly);
    city_view_logical_to_screen(&lx, &ly);
    CHECK(abs(lx - px) <= 2 && abs(ly - py) <= 2, "screen -> map -> screen round trip at 200%% (%d,%d -> %d,%d)", px, py, lx, ly);
    city_view_set_scale_raw(100);
}

static void test_scaled_blit(void)
{
    graphics_init_canvas(64, 64);
    // 4x4 source with distinct pixels, scaled 2x into the 64x64 screen at (10, 10)
    color_t src[16];
    for (int i = 0; i < 16; i++) {
        src[i] = (color_t) (i + 1);
    }
    graphics_draw_scaled_from_buffer(src, 4, 0, 0, 4, 4, 10, 10, 8, 8);
    int ok = 1;
    for (int yy = 0; yy < 8; yy++) {
        for (int xx = 0; xx < 8; xx++) {
            if (screen_pixels[(10 + yy) * 64 + 10 + xx] != src[(yy / 2) * 4 + xx / 2]) {
                ok = 0;
            }
        }
    }
    CHECK(ok && screen_pixels[9 * 64 + 10] == 0 && screen_pixels[18 * 64 + 10] == 0, "2x scaled blit (and nothing outside)");

    // 2x down-scaling picks every other pixel
    graphics_clear_screen();
    graphics_draw_scaled_from_buffer(src, 4, 0, 0, 4, 4, 0, 0, 2, 2);
    CHECK(screen_pixels[0] == 1 && screen_pixels[1] == 3 && screen_pixels[64] == 9 && screen_pixels[65] == 11,
        "0.5x scaled blit");

    // clipping
    graphics_clear_screen();
    graphics_set_clip_rectangle(0, 0, 12, 12);
    graphics_draw_scaled_from_buffer(src, 4, 0, 0, 4, 4, 10, 10, 8, 8);
    graphics_reset_clip_rectangle();
    CHECK(screen_pixels[10 * 64 + 10] == 1 && screen_pixels[11 * 64 + 11] == 1 &&
        screen_pixels[12 * 64 + 12] == 0 && screen_pixels[10 * 64 + 12] == 0, "scaled blit respects clip rectangle");

    // drawing into an off-screen canvas and back
    color_t off[8 * 8] = {0};
    graphics_set_canvas(off, 8, 8);
    graphics_fill_rect(2, 2, 2, 2, 0x123456);
    graphics_restore_canvas();
    CHECK(off[2 * 8 + 2] == 0x123456 && off[3 * 8 + 3] == 0x123456 && off[0] == 0 &&
        graphics_canvas() == screen_pixels, "off-screen canvas redirect");
}

int main(void)
{
    if (!game_pre_init() || !game_init()) {
        printf("Unable to initialize game\n");
        return 1;
    }
    test_view();
    test_scaled_blit();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
