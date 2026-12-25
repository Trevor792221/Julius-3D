#include "city.h"

#include "building/construction.h"
#include "building/properties.h"
#include "city/finance.h"
#include "city/view.h"
#include "city/warning.h"
#include "core/direction.h"
#include "core/string.h"
#include "figure/formation_legion.h"
#include "game/settings.h"
#include "game/trainer.h"
#include "game/state.h"
#include "graphics/button.h"
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/scroll.h"
#include "input/touch.h"
#include "map/building.h"
#include "map/grid.h"
#include "scenario/property.h"
#include "sound/city.h"
#include "sound/speech.h"
#include "sound/effect.h"
#include "widget/city_3d.h"
#include "widget/city_building_ghost.h"
#include "widget/city_figure.h"
#include "graphics/lang_text.h"
#include "figure/figure.h"
#include "widget/city_with_overlay.h"
#include "widget/city_without_overlay.h"
#include "widget/minimap.h"
#include "window/building_info.h"
#include "window/city.h"

#include <math.h>
#include <stdlib.h>

static struct {
    map_tile current_tile;
    map_tile selected_tile;
    int new_start_grid_offset;
    int capture_input;
} data;

#define PINCH_START_DISTANCE 12

static struct {
    color_t *buffer;
    size_t buffer_size;
    // pinch-to-zoom state
    int pinch_active;     // two fingers are zooming/panning the map
    int pinch_lock;       // ignore other touch input until all fingers are lifted
    int start_distance;
    int start_scale;
    int last_mid_x;
    int last_mid_y;
    int scroll_remainder_x;
    int scroll_remainder_y;
} zoom;

static void set_city_clip_rectangle(void)
{
    int x, y, width, height;
    city_view_get_viewport(&x, &y, &width, &height);
    graphics_set_clip_rectangle(x, y, width, height);
}

static void set_city_drawing_clip_rectangle(void)
{
    int x, y, width, height;
    city_view_get_drawing_viewport(&x, &y, &width, &height);
    graphics_set_clip_rectangle(x, y, width, height);
}

static void draw_city(void)
{
    set_city_drawing_clip_rectangle();
    if (game_state_overlay()) {
        city_with_overlay_draw(&data.current_tile);
    } else {
        city_without_overlay_draw(0, 0, &data.current_tile);
    }
    graphics_reset_clip_rectangle();
}

static color_t *get_zoom_buffer(int width, int height)
{
    size_t needed = (size_t) width * height;
    if (needed > zoom.buffer_size) {
        color_t *buffer = realloc(zoom.buffer, needed * sizeof(color_t));
        if (!buffer) {
            return 0;
        }
        zoom.buffer = buffer;
        zoom.buffer_size = needed;
    }
    return zoom.buffer;
}

// FOLLOW CAM

#define FOLLOW_MIN_SCALE 200
#define FOLLOW_BANNER_MARGIN 12
#define FOLLOW_BANNER_FONT FONT_NORMAL_GREEN // the font of the game's stone buttons

static struct {
    int figure_id;
    int created_sequence;
} follow;

static void stop_following(void)
{
    if (follow.figure_id) {
        follow.figure_id = 0;
        city_figure_set_tracked(0);
        window_invalidate();
    }
}

void widget_city_stop_following(void)
{
    stop_following();
}

int widget_city_is_following(void)
{
    return follow.figure_id != 0;
}

int widget_city_followed_figure_id(void)
{
    return follow.figure_id;
}

static figure *get_followed_figure(void)
{
    if (!follow.figure_id) {
        return 0;
    }
    figure *f = figure_get(follow.figure_id);
    // the figure may have died, or a different game may have been loaded
    if (f->state != FIGURE_STATE_ALIVE || f->created_sequence != follow.created_sequence) {
        stop_following();
        return 0;
    }
    return f;
}

void widget_city_follow_figure(int figure_id)
{
    if (figure_id <= 0) {
        return;
    }
    figure *f = figure_get(figure_id);
    if (f->state != FIGURE_STATE_ALIVE) {
        return;
    }
    follow.figure_id = figure_id;
    follow.created_sequence = f->created_sequence;
    city_figure_set_tracked(figure_id);
    scroll_stop();
    int x, y, width, height;
    city_view_get_viewport(&x, &y, &width, &height);
    if (city_view_get_scale() < FOLLOW_MIN_SCALE) {
        city_view_set_scale(FOLLOW_MIN_SCALE, x + width / 2, y + height / 2);
    }
    if (f->grid_offset > 0) {
        city_view_go_to_grid_offset(f->grid_offset);
    }
}

static void update_follow_camera(void)
{
    figure *f = get_followed_figure();
    if (!f) {
        return;
    }
    int figure_x, figure_y;
    if (city_figure_get_tracked_position(&figure_x, &figure_y)) {
        // keep the figure (a bit above its feet) in the middle of the map
        int x, y, width, height;
        city_view_get_drawing_viewport(&x, &y, &width, &height);
        int dx = figure_x - (x + width / 2);
        int dy = figure_y - 10 - (y + height / 2);
        if (dx || dy) {
            city_view_scroll(dx, dy);
        }
    } else if (f->grid_offset > 0) {
        // not visible (e.g. inside a building or just off screen): jump to its tile
        city_view_go_to_grid_offset(f->grid_offset);
    }
}

typedef struct {
    int x;
    int y;
    int width_blocks;
    int height;
    int text_width;
    const uint8_t *prefix;
    const uint8_t *suffix;
} follow_banner;

/** The banner is a stone button of the game, as wide as its text needs; shorter texts where the screen is narrow */
static void get_follow_banner(const figure *f, follow_banner *banner)
{
    static const char *const TEXTS[][2] = {
        { "Following: ", "  (tap here to stop)" }, { "Following: ", "  (tap to stop)" }, { "", "  (tap to stop)" }, { "", "" }
    };
    int view_x, view_y, view_width, view_height;
    city_view_get_viewport(&view_x, &view_y, &view_width, &view_height);
    for (int i = 0; i < 4; i++) {
        banner->prefix = string_from_ascii(TEXTS[i][0]);
        banner->suffix = string_from_ascii(TEXTS[i][1]);
        banner->text_width = text_get_width(banner->prefix, FOLLOW_BANNER_FONT) +
            lang_text_get_width(64, f->type, FONT_NORMAL_RED) + text_get_width(banner->suffix, FOLLOW_BANNER_FONT);
        banner->width_blocks = (banner->text_width + 2 * FOLLOW_BANNER_MARGIN + BLOCK_SIZE - 1) / BLOCK_SIZE;
        if (banner->width_blocks * BLOCK_SIZE <= view_width - 8) {
            break;
        }
    }
    const image *stone = image_get(image_group(GROUP_PANEL_BUTTON));
    banner->height = stone && stone->height > 0 ? stone->height : 24;
    banner->x = view_x + (view_width - banner->width_blocks * BLOCK_SIZE) / 2;
    // stay clear of the 3D view's buttons
    int controls = widget_city_3d_bottom_controls_height();
    banner->y = view_y + view_height - banner->height - (controls ? controls + 6 : 16);
}

static int is_follow_banner(int x, int y)
{
    if (!follow.figure_id) {
        return 0;
    }
    follow_banner banner;
    get_follow_banner(figure_get(follow.figure_id), &banner);
    return x >= banner.x && x < banner.x + banner.width_blocks * BLOCK_SIZE &&
        y >= banner.y && y < banner.y + banner.height;
}

void widget_city_draw_follow_banner(void)
{
    figure *f = get_followed_figure();
    if (!f) {
        return;
    }
    follow_banner banner;
    get_follow_banner(f, &banner);
    const touch *t = touch_get_earliest();
    int pressed = t->in_use && is_follow_banner(t->start_point.x, t->start_point.y) &&
        is_follow_banner(t->current_point.x, t->current_point.y);
    large_label_draw(banner.x, banner.y, banner.width_blocks, pressed);
    int x = banner.x + (banner.width_blocks * BLOCK_SIZE - banner.text_width) / 2;
    int y = banner.y + (banner.height - 12) / 2 + 1;
    x += text_draw(banner.prefix, x, y, FOLLOW_BANNER_FONT, 0);
    x += lang_text_draw(64, f->type, x, y, FONT_NORMAL_RED);
    text_draw(banner.suffix, x, y, FOLLOW_BANNER_FONT, 0);
}

/**
 * @return 1 if the input was on the follow banner and must not reach the map
 */
static int handle_follow_banner(const mouse *m)
{
    if (!follow.figure_id) {
        return 0;
    }
    int x = m->x;
    int y = m->y;
    if (m->is_touch) {
        const touch *t = touch_get_earliest();
        if (!t->in_use) {
            return 0;
        }
        x = t->current_point.x;
        y = t->current_point.y;
        if (!is_follow_banner(t->start_point.x, t->start_point.y)) {
            return 0;
        }
        if (touch_was_click(t)) {
            stop_following();
        }
        return 1;
    }
    if (!is_follow_banner(x, y)) {
        return 0;
    }
    if (m->left.went_up) {
        stop_following();
    }
    return 1;
}

// DRAWING

void widget_city_draw(void)
{
    if (widget_city_3d_is_active()) {
        widget_city_3d_draw();
        return;
    }
    double rotation = 0;
    int rotating = city_view_get_rotation_animation(&rotation);
    city_figure_reset_tracked_drawn();
    if (city_view_get_scale() == 100 && !rotating) {
        draw_city();
        update_follow_camera();
        return;
    }
    // Zoomed or rotating: draw the map at its normal size into an off-screen buffer,
    // then scale (and turn) that to the area the map takes up on the screen.
    int x, y, width, height;
    city_view_get_drawing_viewport(&x, &y, &width, &height);
    int buffer_width = x + width;
    int buffer_height = y + height;
    color_t *buffer = get_zoom_buffer(buffer_width, buffer_height);
    if (!buffer) {
        // out of memory: fall back to unzoomed drawing
        city_view_set_scale_raw(100);
        city_view_stop_rotation_animation();
        draw_city();
        update_follow_camera();
        return;
    }
    graphics_set_canvas(buffer, buffer_width, buffer_height);
    graphics_fill_rect(x, y, width, height, COLOR_BLACK);
    draw_city();
    graphics_restore_canvas();

    int screen_x, screen_y, screen_width, screen_height;
    city_view_get_viewport(&screen_x, &screen_y, &screen_width, &screen_height);
    set_city_clip_rectangle();
    if (rotating) {
        graphics_draw_rotated_from_buffer(buffer, buffer_width, x, y, width, height,
            screen_x, screen_y, screen_width, screen_height, rotation, 2.0);
    } else {
        graphics_draw_scaled_from_buffer(buffer, buffer_width, x, y, width, height,
            screen_x, screen_y, screen_width, screen_height);
    }
    graphics_reset_clip_rectangle();
    update_follow_camera();
}

void widget_city_draw_for_figure(int figure_id, pixel_coordinate *coord)
{
    // figure portraits are always taken at normal size
    int scale = city_view_get_scale();
    if (scale != 100) {
        city_view_set_scale_raw(100);
    }
    set_city_clip_rectangle();

    city_without_overlay_draw(figure_id, coord, &data.current_tile);

    graphics_reset_clip_rectangle();
    if (scale != 100) {
        city_view_set_scale_raw(scale);
    }
}

static int draw_shadowed_number(int number, const char *postfix, int x, int y, font_t font, color_t color)
{
    text_draw_number_colored(number, '@', postfix, x + 1, y + 1, font, COLOR_BLACK);
    return text_draw_number_colored(number, '@', postfix, x, y, font, color);
}

void widget_city_draw_construction_cost_and_size(void)
{
    if (scroll_in_progress() && !widget_city_3d_is_active()) {
        return;
    }
    int size_x, size_y;
    int cost = game_trainer_is_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION) ? 0 : building_construction_cost();
    int has_size = building_construction_size(&size_x, &size_y);
    if (!cost && !has_size) {
        return;
    }
    int cost_x, cost_y, sizes_x, sizes_y;
    if (widget_city_3d_is_active()) {
        int x, y;
        if (!widget_city_3d_construction_spot(&x, &y)) {
            return;
        }
        // beside and above, clear of the finger
        cost_x = sizes_x = x + 32;
        cost_y = y - 40;
        sizes_y = y - 22;
    } else {
        int tile_x, tile_y;
        city_view_get_selected_tile_pixels(&tile_x, &tile_y);
        // the text is drawn unzoomed on top of the (possibly zoomed) map
        int scale = city_view_get_scale();
        city_view_logical_to_screen(&tile_x, &tile_y);
        cost_x = tile_x + 58 * scale / 100;
        cost_y = tile_y;
        sizes_x = tile_x - 15 * scale / 100;
        sizes_y = tile_y + 25 * scale / 100;
    }
    set_city_clip_rectangle();
    if (cost) {
        color_t color;
        if (cost <= city_finance_treasury()) {
            // Color blind friendly
            color = scenario_property_climate() == CLIMATE_DESERT ? COLOR_FONT_ORANGE : COLOR_FONT_ORANGE_LIGHT;
        } else {
            color = COLOR_FONT_RED;
        }
        draw_shadowed_number(cost, " ", cost_x, cost_y, FONT_NORMAL_PLAIN, color);
    }
    if (has_size) {
        int width = draw_shadowed_number(size_x, "x", sizes_x, sizes_y, FONT_SMALL_PLAIN, COLOR_FONT_YELLOW) -
            text_get_width(string_from_ascii("  "), FONT_SMALL_PLAIN);
        draw_shadowed_number(size_y, " ", sizes_x + width, sizes_y, FONT_SMALL_PLAIN, COLOR_FONT_YELLOW);
    }
    graphics_reset_clip_rectangle();
}

static void draw_pause_icon(int x_offset, int y_offset)
{
    graphics_draw_horizontal_line(x_offset + 3, x_offset + 11, y_offset + 3, COLOR_BLACK);
    graphics_draw_vertical_line(x_offset + 3, y_offset + 4, y_offset + 16, COLOR_BLACK);
    graphics_fill_rect(x_offset + 4, y_offset + 4, 8, 13, COLOR_WHITE);

    x_offset += 13;

    graphics_draw_horizontal_line(x_offset + 3, x_offset + 11, y_offset + 3, COLOR_BLACK);
    graphics_draw_vertical_line(x_offset + 3, y_offset + 4, y_offset + 16, COLOR_BLACK);
    graphics_fill_rect(x_offset + 4, y_offset + 4, 8, 13, COLOR_WHITE);
}

static void draw_pause_button(void)
{
    inner_panel_draw(16, 40, 3, 2);
    button_border_draw(16, 40, 3 * BLOCK_SIZE, 2 * BLOCK_SIZE, 0);
    if (game_state_is_paused()) {
        image_draw(image_group(GROUP_ARROW_MESSAGE_PROBLEMS), 26, 46);
    } else {
        draw_pause_icon(26, 46);
    }
}

static void draw_cancel_construction_button(void)
{
    if (!building_construction_type()) {
        return;
    }
    int city_x, city_y, width, height;
    city_view_get_viewport(&city_x, &city_y, &width, &height);
    int x_offset = width - 4 * BLOCK_SIZE;
    int y_offset = 40;
    inner_panel_draw(x_offset, y_offset, 3, 2);
    button_border_draw(x_offset, y_offset, 3 * BLOCK_SIZE, 2 * BLOCK_SIZE, 0);
    // Use clip rectangle to remove the border of the "X" image
    graphics_set_clip_rectangle(x_offset + 5, y_offset + 5, 37, 24);
    image_draw(image_group(GROUP_OK_CANCEL_SCROLL_BUTTONS) + 4, x_offset + 4, y_offset + 4);
    graphics_reset_clip_rectangle();
}

#define TOUCH_3D_BUTTON_Y 96

static void draw_3d_button(void)
{
    if (widget_city_3d_is_active()) {
        return;
    }
    inner_panel_draw(16, TOUCH_3D_BUTTON_Y, 3, 2);
    button_border_draw(16, TOUCH_3D_BUTTON_Y, 3 * BLOCK_SIZE, 2 * BLOCK_SIZE, 0);
    text_draw_centered(string_from_ascii("3D"), 16, TOUCH_3D_BUTTON_Y + 10, 3 * BLOCK_SIZE,
        FONT_NORMAL_WHITE, 0);
}

void widget_city_draw_touch_buttons(void)
{
    draw_pause_button();
    draw_3d_button();
    draw_cancel_construction_button();
}

static int is_3d_button(int x, int y)
{
    return !widget_city_3d_is_active() && x < 5 * BLOCK_SIZE &&
        y >= TOUCH_3D_BUTTON_Y - 4 && y < TOUCH_3D_BUTTON_Y + 2 * BLOCK_SIZE + 8;
}

static int is_pause_button(int x, int y)
{
    return x < 5 * BLOCK_SIZE && y >= 24 && y < 24 + 4 * BLOCK_SIZE;
}

static int is_cancel_construction_button(int x, int y)
{
    if (!building_construction_type()) {
        return 0;
    }
    int city_x, city_y, width, height;
    city_view_get_viewport(&city_x, &city_y, &width, &height);

    int touch_width = 5 * BLOCK_SIZE;
    int touch_height = 4 * BLOCK_SIZE;
    int x_offset = width - touch_width;
    int y_offset = 24;
    return x >= x_offset && x < x_offset + touch_width && y >= y_offset && y < y_offset + touch_height;
}

// INPUT HANDLING

static void update_city_view_coords(int x, int y, map_tile *tile)
{
    view_tile view;
    city_view_screen_to_logical(&x, &y);
    if (city_view_pixels_to_view_tile(x, y, &view)) {
        tile->grid_offset = city_view_tile_to_grid_offset(&view);
        city_view_set_selected_view_tile(&view);
        tile->x = map_grid_offset_to_x(tile->grid_offset);
        tile->y = map_grid_offset_to_y(tile->grid_offset);
    } else {
        tile->grid_offset = tile->x = tile->y = 0;
    }
}

static int handle_right_click_allow_building_info(const map_tile *tile)
{
    int allow = 1;
    if (!window_is(WINDOW_CITY)) {
        allow = 0;
    }
    window_city_show();

    if (!tile->grid_offset) {
        allow = 0;
    }
    if (allow && city_has_warnings()) {
        city_warning_clear_all();
        allow = 0;
    }
    return allow;
}

static int handle_legion_click(const map_tile *tile)
{
    if (tile->grid_offset) {
        int formation_id = formation_legion_at_grid_offset(tile->grid_offset);
        if (formation_id > 0 && !formation_get(formation_id)->in_distant_battle) {
            window_city_military_show(formation_id);
            return 1;
        }
    }
    return 0;
}

static void build_start(const map_tile *tile)
{
    if (tile->grid_offset) { // Allow building on paused
        building_construction_start(tile->x, tile->y, tile->grid_offset);
    }
}

static void build_move(const map_tile *tile)
{
    if (!building_construction_in_progress()) {
        return;
    }
    building_construction_update(tile->x, tile->y, tile->grid_offset);
}

static void build_end(void)
{
    if (building_construction_in_progress()) {
        if (building_construction_type() != BUILDING_NONE) {
            sound_effect_play(SOUND_EFFECT_BUILD);
        }
        building_construction_place();
        widget_minimap_invalidate();
    }
}

static int scale_to_logical(int screen_delta, int *remainder)
{
    int scale = city_view_get_scale();
    if (scale == 100) {
        *remainder = 0;
        return screen_delta;
    }
    int total = screen_delta * 100 + *remainder;
    int logical = total / scale;
    *remainder = total - logical * scale;
    return logical;
}

static void scroll_map(const mouse *m)
{
    static int remainder_x, remainder_y;
    pixel_offset delta;
    if (scroll_get_delta(m, &delta, SCROLL_TYPE_CITY)) {
        // the player scrolled the map themselves: stop the follow cam
        stop_following();
        // scrolling speed and dragging are in screen pixels: convert to map pixels
        city_view_scroll(scale_to_logical(delta.x, &remainder_x), scale_to_logical(delta.y, &remainder_y));
        sound_city_decay_views();
    }
}

static int input_coords_in_city(int x, int y);

static int touch_distance(const touch *a, const touch *b)
{
    double dx = a->current_point.x - b->current_point.x;
    double dy = a->current_point.y - b->current_point.y;
    return (int) sqrt(dx * dx + dy * dy);
}

static void finish_pinch(void)
{
    // snap to exactly 100% when close, for a pixel-perfect map
    int scale = city_view_get_scale();
    if (zoom.pinch_active && scale != 100 && abs(scale - 100) <= 7) {
        city_view_set_scale(100, zoom.last_mid_x, zoom.last_mid_y);
    }
    zoom.pinch_active = 0;
    zoom.pinch_lock = 0;
}

/**
 * Two fingers on the map: pinch to zoom, move both to pan.
 * @return 1 if the touch input was used for zooming and must not be handled further
 */
static int handle_pinch_zoom(void)
{
    const touch *first = touch_get_earliest();
    const touch *last = touch_get_latest();
    if (!first->in_use) {
        if (zoom.pinch_lock) {
            finish_pinch();
        }
        return 0;
    }
    int two_fingers = last->in_use && last != first && !first->has_ended && !last->has_ended;
    if (two_fingers) {
        int mid_x = (first->current_point.x + last->current_point.x) / 2;
        int mid_y = (first->current_point.y + last->current_point.y) / 2;
        int distance = touch_distance(first, last);
        if (!zoom.pinch_lock) {
            if (!input_coords_in_city(mid_x, mid_y)) {
                return 0;
            }
            // second finger just went down: stop any one-finger dragging
            zoom.pinch_lock = 1;
            zoom.pinch_active = 0;
            zoom.start_distance = distance;
            zoom.start_scale = city_view_get_scale();
            zoom.last_mid_x = mid_x;
            zoom.last_mid_y = mid_y;
            zoom.scroll_remainder_x = zoom.scroll_remainder_y = 0;
            scroll_stop();
            return 1;
        }
        if (!zoom.pinch_active) {
            if (abs(distance - zoom.start_distance) < PINCH_START_DISTANCE &&
                abs(mid_x - zoom.last_mid_x) < PINCH_START_DISTANCE &&
                abs(mid_y - zoom.last_mid_y) < PINCH_START_DISTANCE) {
                return 1; // fingers haven't moved enough yet: could still be a two-finger tap
            }
            zoom.pinch_active = 1;
            zoom.start_distance = distance;
            zoom.start_scale = city_view_get_scale();
            zoom.last_mid_x = mid_x;
            zoom.last_mid_y = mid_y;
            building_construction_cancel();
        }
        // pan: the map follows the midpoint between the fingers
        int pan_x = scale_to_logical(zoom.last_mid_x - mid_x, &zoom.scroll_remainder_x);
        int pan_y = scale_to_logical(zoom.last_mid_y - mid_y, &zoom.scroll_remainder_y);
        if (pan_x || pan_y) {
            city_view_scroll(pan_x, pan_y);
        }
        // zoom around the midpoint
        if (zoom.start_distance > 0) {
            int scale = zoom.start_scale * distance / zoom.start_distance;
            city_view_set_scale(scale, mid_x, mid_y);
        }
        zoom.last_mid_x = mid_x;
        zoom.last_mid_y = mid_y;
        window_invalidate();
        return 1;
    }
    if (zoom.pinch_lock) {
        // one of the fingers was lifted. Two-finger tap without zooming: cancel construction, as before
        if (!zoom.pinch_active && last->in_use && touch_was_click(last)) {
            building_construction_cancel();
            window_request_refresh();
        }
        // wait until all fingers are lifted before handling touches normally again
        return 1;
    }
    return 0;
}

static void handle_mouse_wheel_zoom(const mouse *m)
{
    if (m->scrolled == SCROLL_NONE || !input_coords_in_city(m->x, m->y)) {
        return;
    }
    int scale = city_view_get_scale();
    int step = scale >= 100 ? 20 : 10;
    scale += m->scrolled == SCROLL_UP ? step : -step;
    city_view_set_scale(scale, m->x, m->y);
    window_invalidate();
}

static int adjust_offset_for_orientation(int grid_offset, int size)
{
    switch (city_view_orientation()) {
        case DIR_0_TOP:
            return map_grid_add_delta(grid_offset, -size + 1, -size + 1);
        case DIR_2_RIGHT:
            return map_grid_add_delta(grid_offset, 0, -size + 1);
        case DIR_6_LEFT:
            return map_grid_add_delta(grid_offset, -size + 1, 0);
        default:
            return grid_offset;
    }
}

static int has_confirmed_construction(int ghost_offset, int tile_offset, int range_size)
{
    tile_offset = adjust_offset_for_orientation(tile_offset, range_size);
    int x = map_grid_offset_to_x(tile_offset);
    int y = map_grid_offset_to_y(tile_offset);
    if (ghost_offset <= 0 || !map_grid_is_inside(x, y, range_size)) {
        return 0;
    }
    for (int dy = 0; dy < range_size; dy++) {
        for (int dx = 0; dx < range_size; dx++) {
            if (ghost_offset == tile_offset + map_grid_delta(dx, dy)) {
                return 1;
            }
        }
    }
    return 0;
}

static int input_coords_in_city(int x, int y)
{
    if (is_pause_button(x, y) || is_cancel_construction_button(x, y) || is_follow_banner(x, y) ||
        (mouse_get()->is_touch && is_3d_button(x, y))) {
        return 0;
    }
    int x_offset, y_offset, width, height;
    city_view_get_viewport(&x_offset, &y_offset, &width, &height);

    x -= x_offset;
    y -= y_offset;

    return (x >= 0 && x < width && y >= 0 && y < height);
}

static void handle_touch_scroll(const touch *t)
{
    if (building_construction_type()) {
        if (t->has_started) {
            int x_offset, y_offset, width, height;
            city_view_get_viewport(&x_offset, &y_offset, &width, &height);
            scroll_set_custom_margins(x_offset, y_offset, width, height);
        }
        if (t->has_ended) {
            scroll_restore_margins();
        }
        return;
    }
    scroll_restore_margins();

    if (!data.capture_input) {
        return;
    }
    int was_click = touch_was_click(touch_get_latest());
    if (t->has_started || was_click) {
        scroll_drag_start(1);
        return;
    }
    if (!touch_not_click(t)) {
        return;
    }
    if (t->has_ended) {
        scroll_drag_end();
    }
}

static void handle_last_touch(void)
{
    const touch *last = touch_get_latest();
    if (last->in_use && touch_was_click(last)) {
        building_construction_cancel();
        window_request_refresh();
    }
}

static int handle_play_pause_button(const touch *t)
{
    if (is_pause_button(t->current_point.x, t->current_point.y)) {
        game_state_toggle_paused();
        return 1;
    }
    return 0;
}

static int handle_cancel_construction_button(const touch *t)
{
    if (is_cancel_construction_button(t->current_point.x, t->current_point.y)) {
        building_construction_cancel();
        window_request_refresh();
        return 1;
    }
    return 0;
}

/** Whether the chosen building fits at the tile, as its ghost shows it (all tiles green) */
static int can_place_at(const map_tile *tile)
{
    int base_x, base_y, size;
    int blocked[25];
    return city_building_ghost_check_tiles(tile->x, tile->y, &base_x, &base_y, &size, blocked);
}

static void handle_first_touch(map_tile *tile)
{
    const touch *first = touch_get_earliest();
    building_type type = building_construction_type();

    if (touch_was_click(first)) {
        if (handle_play_pause_button(first) || handle_cancel_construction_button(first) || handle_legion_click(tile)) {
            return;
        }
        if (is_3d_button(first->current_point.x, first->current_point.y)) {
            scroll_drag_end();
            data.capture_input = 0;
            // this touch started a construction like any other: end it, or the sidebar and
            // the top menu would stop taking input
            if (building_construction_in_progress()) {
                building_type type = building_construction_type();
                building_construction_cancel();
                building_construction_set_type(type);
            }
            widget_city_3d_set_active(1);
            return;
        }
        if (type == BUILDING_NONE && handle_right_click_allow_building_info(tile)) {
            scroll_drag_end();
            data.capture_input = 0;
            window_building_info_show(tile->grid_offset);
            return;
        }
    }

    handle_touch_scroll(first);

    if (!input_coords_in_city(first->current_point.x, first->current_point.y) || type == BUILDING_NONE) {
        return;
    }

    if (building_construction_is_updatable()) {
        if (!building_construction_in_progress()) {
            if (first->has_started) {
                build_start(tile);
                data.new_start_grid_offset = 0;
            }
        } else {
            if (first->has_started) {
                if (data.selected_tile.grid_offset != tile->grid_offset) {
                    data.new_start_grid_offset = tile->grid_offset;
                }
            }
            if (touch_not_click(first) && data.new_start_grid_offset) {
                data.new_start_grid_offset = 0;
                data.selected_tile.grid_offset = 0;
                building_construction_cancel();
                build_start(tile);
            }
            build_move(tile);
            if (data.selected_tile.grid_offset != tile->grid_offset) {
                data.selected_tile.grid_offset = 0;
            }
            if (first->has_ended) {
                if (data.selected_tile.grid_offset == tile->grid_offset) {
                    build_end();
                    widget_city_clear_current_tile();
                    data.new_start_grid_offset = 0;
                } else {
                    data.selected_tile.grid_offset = tile->grid_offset;
                }
            }
        }
        return;
    }

    int size = building_properties_for_type(type)->size;
    if (type == BUILDING_WAREHOUSE) {
        size = 3;
    }

    if (touch_was_click(first) && first->has_ended && data.capture_input &&
        has_confirmed_construction(data.selected_tile.grid_offset, tile->grid_offset, size)) {
        build_start(&data.selected_tile);
        build_move(&data.selected_tile);
        build_end();
        widget_city_clear_current_tile();
    } else if (first->has_ended && touch_not_click(first) && data.capture_input && tile->grid_offset &&
        input_coords_in_city(first->current_point.x, first->current_point.y) && can_place_at(tile)) {
        // dragged the building, green, to where it fits: lifting the finger places it
        build_start(tile);
        build_move(tile);
        build_end();
        widget_city_clear_current_tile();
        data.selected_tile.grid_offset = 0;
    } else if (first->has_ended) {
        data.selected_tile = *tile;
    }
}

static void handle_touch(void)
{
    if (handle_pinch_zoom()) {
        building_construction_reset_draw_as_constructing();
        return;
    }
    const touch *first = touch_get_earliest();
    if (!first->in_use) {
        scroll_restore_margins();
        return;
    }

    map_tile *tile = &data.current_tile;
    if (!building_construction_in_progress() || input_coords_in_city(first->current_point.x, first->current_point.y)) {
        update_city_view_coords(first->current_point.x, first->current_point.y, tile);
    }

    if (first->has_started && input_coords_in_city(first->current_point.x, first->current_point.y)) {
        data.capture_input = 1;
        scroll_restore_margins();
    }

    handle_last_touch();
    handle_first_touch(tile);

    if (first->has_ended) {
        data.capture_input = 0;
    }

    building_construction_reset_draw_as_constructing();
}

int widget_city_has_input(void)
{
    return data.capture_input;
}

static void handle_mouse(const mouse *m)
{
    map_tile *tile = &data.current_tile;
    handle_mouse_wheel_zoom(m);
    update_city_view_coords(m->x, m->y, tile);
    building_construction_reset_draw_as_constructing();
    if (m->left.went_down) {
        if (handle_legion_click(tile)) {
            return;
        }
        if (!building_construction_in_progress()) {
            build_start(tile);
        }
        build_move(tile);
    } else if (m->left.is_down || building_construction_in_progress()) {
        build_move(tile);
    }
    if (m->left.went_up) {
        build_end();
    }
    if (m->right.went_down && input_coords_in_city(m->x, m->y) && !building_construction_type()) {
        scroll_drag_start(0);
    }
    if (m->right.went_up) {
        if (!building_construction_type()) {
            int has_scrolled = scroll_drag_end();
            if (!has_scrolled && handle_right_click_allow_building_info(tile)) {
                window_building_info_show(tile->grid_offset);
            }
        } else {
            building_construction_cancel();
            window_request_refresh();
        }
    }
}

void widget_city_handle_input(const mouse *m, const hotkeys *h)
{
    if (handle_follow_banner(m)) {
        return;
    }
    if (widget_city_3d_is_active()) {
        if (m->is_touch) {
            const touch *t = touch_get_earliest();
            if (t->in_use && touch_was_click(t) &&
                (handle_play_pause_button(t) || handle_cancel_construction_button(t))) {
                return;
            }
        }
        widget_city_3d_handle_input(m, h);
        return;
    }
    scroll_map(m);

    if (m->is_touch) {
        handle_touch();
    } else {
        handle_mouse(m);
    }

    if (h->escape_pressed) {
        if (building_construction_type()) {
            building_construction_cancel();
            window_request_refresh();
        } else if (follow.figure_id) {
            stop_following();
        } else {
            hotkey_handle_escape();
        }
    }
}

static void military_map_click(int legion_formation_id, const map_tile *tile)
{
    if (!tile->grid_offset) {
        return;
    }
    formation *m = formation_get(legion_formation_id);
    if (m->in_distant_battle || m->cursed_by_mars) {
        return;
    }
    int other_formation_id = formation_legion_at_building(tile->grid_offset);
    if (other_formation_id && other_formation_id == legion_formation_id) {
        formation_legion_return_home(m);
    } else {
        formation_legion_move_to(m, tile->x, tile->y);
        sound_speech_play_file("wavs/cohort5.wav");
    }
    window_city_show();
}

void widget_city_handle_input_military(const mouse *m, const hotkeys *h, int legion_formation_id)
{
    if (handle_follow_banner(m)) {
        return;
    }
    map_tile *tile = &data.current_tile;
    if (widget_city_3d_is_active()) {
        if (h->escape_pressed) {
            data.capture_input = 0;
            city_warning_clear_all();
            window_city_show();
            return;
        }
        hotkeys no_escape = *h;
        no_escape.escape_pressed = 0;
        widget_city_3d_capture_clicks(1);
        widget_city_3d_handle_input(m, &no_escape);
        widget_city_3d_capture_clicks(0);
        int grid_offset;
        if (widget_city_3d_consume_click(&grid_offset)) {
            tile->grid_offset = grid_offset;
            tile->x = map_grid_offset_to_x(grid_offset);
            tile->y = map_grid_offset_to_y(grid_offset);
            military_map_click(legion_formation_id, tile);
        }
        return;
    }
    update_city_view_coords(m->x, m->y, tile);
    if (!city_view_is_sidebar_collapsed() && widget_minimap_handle_mouse(m)) {
        return;
    }
    if (!m->is_touch) {
        handle_mouse_wheel_zoom(m);
    } else {
        if (handle_pinch_zoom()) {
            return;
        }
        const touch *t = touch_get_earliest();
        if (!t->in_use) {
            return;
        }
        if (touch_was_click(t) && handle_play_pause_button(t)) {
            return;
        }
        if (t->has_started) {
            data.capture_input = 1;
        }
        handle_touch_scroll(t);
        if (t->has_ended) {
            data.capture_input = 0;
        }
    }
    scroll_map(m);
    if (m->right.went_up || h->escape_pressed) {
        data.capture_input = 0;
        city_warning_clear_all();
        window_city_show();
    } else {
        update_city_view_coords(m->x, m->y, tile);
        if ((!m->is_touch && m->left.went_down)
            || (m->is_touch && m->left.went_up && touch_was_click(touch_get_earliest()))) {
            military_map_click(legion_formation_id, tile);
        }
    }
}

int widget_city_current_grid_offset(void)
{
    return data.current_tile.grid_offset;
}

void widget_city_get_tooltip(tooltip_context *c)
{
    if (setting_tooltips() == TOOLTIPS_NONE) {
        return;
    }
    if (!window_is(WINDOW_CITY)) {
        return;
    }
    if (data.current_tile.grid_offset == 0) {
        return;
    }
    int grid_offset = data.current_tile.grid_offset;
    int building_id = map_building_at(grid_offset);
    int overlay = game_state_overlay();
    // regular tooltips
    if (overlay == OVERLAY_NONE && building_id && building_get(building_id)->type == BUILDING_SENATE) {
        c->type = TOOLTIP_SENATE;
        c->high_priority = 1;
        return;
    }
    // overlay tooltips
    if (overlay != OVERLAY_NONE) {
        c->text_group = 66;
        c->text_id = city_with_overlay_get_tooltip_text(c, grid_offset);
        if (c->text_id) {
            c->type = TOOLTIP_OVERLAY;
            c->high_priority = 1;
        }
    }
}

void widget_city_clear_current_tile(void)
{
    data.selected_tile.x = -1;
    data.selected_tile.y = -1;
    data.selected_tile.grid_offset = 0;
    data.current_tile.grid_offset = 0;
}
