#include "city_3d.h"

#include "building/construction.h"
#include "building/properties.h"
#include "city/festival.h"
#include "city/finance.h"
#include "city/view.h"
#include "core/config.h"
#include "city/warning.h"
#include "core/string.h"
#include "core/time.h"
#include "core/image.h"
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "graphics/panel.h"
#include "graphics/screen.h"
#include "graphics/text.h"
#include "game/time.h"
#include "graphics/window.h"
#include "input/hotkey.h"
#include "input/scroll.h"
#include "input/touch.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "render3d/camera.h"
#include "render3d/mesh.h"
#include "render3d/models.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "render3d/texture.h"
#include "render3d/view3d.h"
#include "sound/effect.h"
#include "widget/city.h"
#include "widget/city_building_ghost.h"
#include "widget/city_with_overlay.h"
#include "widget/minimap.h"
#include "window/building_info.h"
#include "window/city.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CLICK_DISTANCE 6
#define BUTTON_GAP 4
#define SLOW_FRAME_MILLIS 45

typedef enum {
    BUTTON_NONE = 0,
    BUTTON_TURN_LEFT,
    BUTTON_TURN_RIGHT,
    BUTTON_TILT_UP,
    BUTTON_TILT_DOWN,
    BUTTON_ZOOM_IN,
    BUTTON_ZOOM_OUT,
    BUTTON_FORWARD,
    BUTTON_BACK,
    BUTTON_MODE
} button_id;

typedef struct {
    button_id id;
    const char *label;
    int hold;
    int x, y, width, height;
} button;

#define MAX_BUTTONS 8

static struct {
    int active;
    int toggle_requested;
    int initialized;
    camera3d camera;
    camera3d_frame frame;
    int frame_valid;
    // viewport of the last frame
    int view_x, view_y, view_width, view_height;
    // 2D camera when we last synchronised, to follow minimap clicks
    int last_2d_camera_x, last_2d_camera_y;
    // input
    int dragging;        // 1 = left/one finger, 2 = right
    int drag_moved;
    int drag_start_x, drag_start_y;
    int last_x, last_y;
    int gesture_active;
    int gesture_lock;
    float gesture_distance;
    float gesture_angle;
    int gesture_mid_x, gesture_mid_y;
    button_id pressed_button;
    int pressed_over;
    int constructing;
    // where the drag began, and the map as it was then, to show what is about to change
    int start_x, start_y;
    int terrain_before[GRID_SIZE * GRID_SIZE];
    unsigned char plaza_before[GRID_SIZE * GRID_SIZE];
    // hovered tile
    int hover_valid;
    int hover_x, hover_y;
    // the pointer still rests where something was just built: nothing is marked there until it moves on
    int built_there, built_x, built_y;
    int pointer_x, pointer_y;
    // timing
    time_millis last_input_time;
    float frame_millis_average;
    // quality: 1 = half resolution
    int half_resolution;
    int auto_quality_done;
    color_t *low_buffer;
    size_t low_buffer_size;
    // military orders: clicks are captured instead of opening info windows
    int capture_clicks;
    int captured_grid_offset;
    // turning animation for the rotate hotkeys
    float yaw_remaining;
    button buttons[MAX_BUTTONS];
    int num_buttons;
} data;

void widget_city_3d_request_toggle(void)
{
    data.toggle_requested = 1;
}

int widget_city_3d_consume_toggle_request(void)
{
    int requested = data.toggle_requested;
    data.toggle_requested = 0;
    return requested;
}

int widget_city_3d_is_active(void)
{
    return data.active;
}

static int center_tile_of_2d_view(int *x, int *y)
{
    int vx, vy, vw, vh;
    city_view_get_viewport(&vx, &vy, &vw, &vh);
    int px = vx + vw / 2, py = vy + vh / 2;
    city_view_screen_to_logical(&px, &py);
    view_tile tile;
    if (!city_view_pixels_to_view_tile(px, py, &tile)) {
        return 0;
    }
    int grid_offset = city_view_tile_to_grid_offset(&tile);
    if (grid_offset <= 0) {
        return 0;
    }
    *x = map_grid_offset_to_x(grid_offset);
    *y = map_grid_offset_to_y(grid_offset);
    return 1;
}

static float yaw_for_orientation(void)
{
    // the isometric map at orientation 0 looks towards decreasing x and y; every turn of the
    // 2D map (orientation + 2) turns that view by a quarter towards increasing angles
    int quarter = city_view_orientation() / 2;
    return (float) (-M_PI * 3 / 4 + quarter * M_PI / 2);
}

static void sync_from_2d(int reset_angle)
{
    int x, y;
    scene3d_set_overlay(city_with_overlay_for_3d());
    scene3d_update();
    if (!center_tile_of_2d_view(&x, &y)) {
        int w, h;
        map_grid_size(&w, &h);
        x = w / 2;
        y = h / 2;
    }
    if (reset_angle || !data.initialized) {
        camera3d_init(&data.camera, x + 0.5f, y + 0.5f, yaw_for_orientation());
        data.initialized = 1;
    } else {
        data.camera.target_x = x + 0.5f;
        data.camera.target_z = y + 0.5f;
        data.camera.street_x = x + 0.5f;
        data.camera.street_z = y + 0.5f;
    }
    city_view_get_camera(&data.last_2d_camera_x, &data.last_2d_camera_y);
}

static void sync_to_2d(void)
{
    float x = data.camera.mode == CAMERA3D_STREET ? data.camera.street_x : data.camera.target_x;
    float z = data.camera.mode == CAMERA3D_STREET ? data.camera.street_z : data.camera.target_z;
    int w, h;
    map_grid_size(&w, &h);
    int tx = (int) x, ty = (int) z;
    if (tx >= 0 && ty >= 0 && tx < w && ty < h) {
        city_view_go_to_grid_offset(map_grid_offset(tx, ty));
    }
}

// the choices from the graphics settings
static void apply_settings(void)
{
    int look = config_get(CONFIG_UI_3D_LOOK);
    scene3d_set_use_art(look != 0);
    texture3d_set_hd_enabled(look == 1);
    int quality = config_get(CONFIG_UI_3D_QUALITY);
    if (quality) {
        data.half_resolution = quality == 2;
        data.auto_quality_done = 1;
    }
}

int widget_city_3d_look(void)
{
    int look = config_get(CONFIG_UI_3D_LOOK);
    return look >= 0 && look <= 2 ? look : 0;
}

void widget_city_3d_set_look(int look)
{
    config_set(CONFIG_UI_3D_LOOK, look);
    config_save();
    apply_settings();
}

int widget_city_3d_is_fast(void)
{
    int quality = config_get(CONFIG_UI_3D_QUALITY);
    return quality ? quality == 2 : data.half_resolution;
}

void widget_city_3d_set_fast(int fast)
{
    config_set(CONFIG_UI_3D_QUALITY, fast ? 2 : 1);
    config_save();
    apply_settings();
}

int widget_city_3d_day_night(void)
{
    return config_get(CONFIG_UI_3D_DAY_NIGHT);
}

void widget_city_3d_set_day_night(int on)
{
    config_set(CONFIG_UI_3D_DAY_NIGHT, !!on);
    config_save();
}

void widget_city_3d_set_active(int active)
{
    if (active == data.active) {
        return;
    }
    if (active) {
        data.active = 1;
        scene3d_set_gradual(1);
        data.pressed_button = BUTTON_NONE;
        data.dragging = 0;
        data.gesture_lock = 0;
        // the game's images are loaded: the models may be painted with them
        texture3d_set_art_enabled(1);
        apply_settings();
        sync_from_2d(1);
        city_view_stop_rotation_animation();
    } else {
        sync_to_2d();
        data.active = 0;
        scene3d_free();
        r3d_free();
        free(data.low_buffer);
        data.low_buffer = 0;
        data.low_buffer_size = 0;
        data.initialized = 0;
    }
    window_invalidate();
}

void widget_city_3d_toggle(void)
{
    widget_city_3d_set_active(!data.active);
}

void widget_city_3d_rotate(int direction)
{
    data.yaw_remaining += (float) (direction * M_PI / 4);
}

// ---------------------------------------------------------------------------------------------
// Buttons

// the game's own stone buttons (the large labels of the main menu)
static int button_height(void)
{
    const image *img = image_get(image_group(GROUP_PANEL_BUTTON));
    return img && img->height > 0 ? img->height : 24;
}

static void add_button(button_id id, const char *label, int hold, int x, int y, int width)
{
    if (data.num_buttons >= MAX_BUTTONS) {
        return;
    }
    button *b = &data.buttons[data.num_buttons++];
    b->id = id;
    b->label = label;
    b->hold = hold;
    b->x = x;
    b->y = y;
    b->width = width;
    b->height = button_height();
}

static void layout_buttons(void)
{
    int vx, vy, vw, vh;
    city_view_get_viewport(&vx, &vy, &vw, &vh);
    data.num_buttons = 0;
    int y = vy + vh - button_height() - 8;
    int x = vx + 8;
    int w = (vw >= 620 ? 4 : 3) * BLOCK_SIZE;
    if (data.camera.mode == CAMERA3D_STREET) {
        add_button(BUTTON_TURN_LEFT, "Left", 1, x, y, w);
        add_button(BUTTON_FORWARD, "Walk", 1, x + (w + BUTTON_GAP), y, w);
        add_button(BUTTON_BACK, "Back", 1, x + 2 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_TURN_RIGHT, "Right", 1, x + 3 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_TILT_UP, "Up", 1, x + 4 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_TILT_DOWN, "Down", 1, x + 5 * (w + BUTTON_GAP), y, w);
    } else {
        add_button(BUTTON_TURN_LEFT, "Left", 1, x, y, w);
        add_button(BUTTON_TURN_RIGHT, "Right", 1, x + (w + BUTTON_GAP), y, w);
        add_button(BUTTON_TILT_UP, "Tilt+", 1, x + 2 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_TILT_DOWN, "Tilt-", 1, x + 3 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_ZOOM_IN, "+", 1, x + 4 * (w + BUTTON_GAP), y, w);
        add_button(BUTTON_ZOOM_OUT, "-", 1, x + 5 * (w + BUTTON_GAP), y, w);
    }
    int mode_width = 7 * BLOCK_SIZE;
    int left_end = x + 6 * (w + BUTTON_GAP);
    int rx = vx + vw - 8 - mode_width;
    int ry = y;
    if (rx < left_end) {
        // not enough room on one line: put it above
        rx = x;
        ry = y - button_height() - BUTTON_GAP;
    }
    add_button(BUTTON_MODE, data.camera.mode == CAMERA3D_STREET ? "Aerial view" : "Street view", 0,
        rx, ry, mode_width);
}

static button *button_at(int x, int y)
{
    for (int i = 0; i < data.num_buttons; i++) {
        button *b = &data.buttons[i];
        if (x >= b->x && x < b->x + b->width && y >= b->y && y < b->y + b->height) {
            return b;
        }
    }
    return 0;
}

static int open_run_length(int x, int y, int dx, int dy)
{
    int n = 0;
    while (n < 24 && scene3d_is_walkable(x + dx * (n + 1), y + dy * (n + 1))) {
        n++;
    }
    return n;
}

// Puts the street camera on the nearest road (or walkable) tile and turns it
// down the longest open stretch, so street view does not start facing a wall
static void place_street_camera(void)
{
    int sx = (int) data.camera.street_x, sz = (int) data.camera.street_z;
    int best_x = -1, best_y = -1, best_road = 0, best_dist = 1 << 30;
    for (int dy = -12; dy <= 12; dy++) {
        for (int dx = -12; dx <= 12; dx++) {
            int x = sx + dx, y = sz + dy;
            if (!scene3d_is_walkable(x, y)) {
                continue;
            }
            int road = map_grid_is_inside(x, y, 1) && map_terrain_is(map_grid_offset(x, y), TERRAIN_ROAD);
            int dist = dx * dx + dy * dy;
            if ((road && !best_road) || (road == best_road && dist < best_dist)) {
                best_x = x;
                best_y = y;
                best_road = road;
                best_dist = dist;
            }
        }
    }
    if (best_x < 0) {
        return;
    }
    data.camera.street_x = best_x + 0.5f;
    data.camera.street_z = best_y + 0.5f;
    static const int dirs[8][2] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
    int best_dir = -1, best_len = 0;
    for (int d = 0; d < 8; d++) {
        int len = open_run_length(best_x, best_y, dirs[d][0], dirs[d][1]);
        if (d & 1) {
            len = len * 3 / 2; // diagonal steps are longer
        }
        if (len > best_len) {
            best_len = len;
            best_dir = d;
        }
    }
    if (best_dir >= 0) {
        data.camera.yaw = (float) (best_dir * M_PI / 4);
    }
}

static void toggle_street(void)
{
    camera3d_set_mode(&data.camera, data.camera.mode == CAMERA3D_STREET ? CAMERA3D_ORBIT : CAMERA3D_STREET);
    if (data.camera.mode == CAMERA3D_STREET && !widget_city_is_following()) {
        place_street_camera();
    }
}

static void click_button(button_id id)
{
    switch (id) {
        case BUTTON_MODE:
            toggle_street();
            break;
        default:
            break;
    }
    sound_effect_play(SOUND_EFFECT_ICON);
}

static void apply_held_button(button_id id, float seconds)
{
    camera3d *c = &data.camera;
    int street = c->mode == CAMERA3D_STREET;
    switch (id) {
        case BUTTON_TURN_LEFT:
            c->yaw -= 1.5f * seconds;
            break;
        case BUTTON_TURN_RIGHT:
            c->yaw += 1.5f * seconds;
            break;
        case BUTTON_TILT_UP:
            if (street) {
                c->street_pitch += 0.9f * seconds;
            } else {
                c->orbit_pitch -= 0.8f * seconds;
            }
            break;
        case BUTTON_TILT_DOWN:
            if (street) {
                c->street_pitch -= 0.9f * seconds;
            } else {
                c->orbit_pitch += 0.8f * seconds;
            }
            break;
        case BUTTON_ZOOM_IN:
            c->distance *= powf(0.4f, seconds);
            break;
        case BUTTON_ZOOM_OUT:
            c->distance *= powf(2.5f, seconds);
            break;
        case BUTTON_FORWARD:
            camera3d_walk(c, 0, 2.6f * seconds, scene3d_is_walkable);
            widget_city_stop_following();
            break;
        case BUTTON_BACK:
            camera3d_walk(c, 0, -2.0f * seconds, scene3d_is_walkable);
            widget_city_stop_following();
            break;
        default:
            break;
    }
}

static void draw_button(const button *b, int pressed)
{
    large_label_draw(b->x, b->y, b->width / BLOCK_SIZE, pressed ? 1 : 0);
    const uint8_t *label = string_from_ascii(b->label);
    text_draw_centered(label, b->x, b->y + (b->height - 12) / 2 + 1, b->width, FONT_NORMAL_GREEN, 0);
}

int widget_city_3d_bottom_controls_height(void)
{
    if (!data.active) {
        return 0;
    }
    layout_buttons();
    if (!data.num_buttons) {
        return 0;
    }
    int top = data.buttons[0].y;
    for (int i = 1; i < data.num_buttons; i++) {
        if (data.buttons[i].y < top) {
            top = data.buttons[i].y;
        }
    }
    int vx, vy, vw, vh;
    city_view_get_viewport(&vx, &vy, &vw, &vh);
    int bottom = vy + vh;
    return bottom > top ? bottom - top : 0;
}

void widget_city_3d_draw_overlay(void)
{
    if (!data.active) {
        return;
    }
    layout_buttons();
    int vx, vy, vw, vh;
    city_view_get_viewport(&vx, &vy, &vw, &vh);
    graphics_set_clip_rectangle(vx, vy, vw, vh);
    for (int i = 0; i < data.num_buttons; i++) {
        draw_button(&data.buttons[i], data.pressed_button == data.buttons[i].id && data.pressed_over);
    }
    graphics_reset_clip_rectangle();
}

// ---------------------------------------------------------------------------------------------
// Picking

static int tile_at_screen(int sx, int sy, int *tile_x, int *tile_y)
{
    if (!data.frame_valid || data.view_width <= 0 || data.view_height <= 0) {
        return 0;
    }
    float aspect = (float) data.view_width / data.view_height;
    float nx = ((sx - data.view_x) + 0.5f) / data.view_width * 2 - 1;
    float ny = 1 - ((sy - data.view_y) + 0.5f) / data.view_height * 2;
    vec3 dir = camera3d_ray(&data.frame, aspect, nx, ny);
    // use the depth of what was actually drawn under the cursor: exact for roofs, walkers and
    // anything else whose shape is not a box filling its tile
    float depth = r3d_depth_at((sx - data.view_x + 0.5f) / data.view_width,
        (sy - data.view_y + 0.5f) / data.view_height);
    float along = v3_dot(dir, data.frame.forward);
    if (depth > 0 && along > 0.01f) {
        float distance = 1.0f / depth / along;
        // step slightly into the surface, so a wall on a tile edge picks the tile behind it
        vec3 p = v3_add(data.frame.eye, v3_scale(dir, distance + 0.03f));
        int map_width, map_height;
        scene3d_map_size(&map_width, &map_height);
        int x = (int) floorf(p.x), y = (int) floorf(p.z);
        if (x >= 0 && y >= 0 && x < map_width && y < map_height) {
            *tile_x = x;
            *tile_y = y;
            return 1;
        }
    }
    vec3 hit;
    return scene3d_raycast(data.frame.eye, dir, data.frame.far_distance, tile_x, tile_y, &hit);
}

static int in_view(int x, int y)
{
    return x >= data.view_x && x < data.view_x + data.view_width &&
        y >= data.view_y && y < data.view_y + data.view_height;
}

void widget_city_3d_capture_clicks(int capture)
{
    data.capture_clicks = capture;
}

int widget_city_3d_consume_click(int *grid_offset)
{
    if (data.captured_grid_offset > 0) {
        *grid_offset = data.captured_grid_offset;
        data.captured_grid_offset = 0;
        return 1;
    }
    return 0;
}

static void show_info(int sx, int sy)
{
    int tx, ty;
    if (!tile_at_screen(sx, sy, &tx, &ty)) {
        return;
    }
    if (data.capture_clicks) {
        data.captured_grid_offset = map_grid_offset(tx, ty);
        return;
    }
    if (city_has_warnings()) {
        city_warning_clear_all();
        return;
    }
    window_building_info_show(map_grid_offset(tx, ty));
}

/** Where a place in the world is on the screen; 0 if it is not in the picture */
static int spot_on_screen(vec3 p, int *x, int *y)
{
    if (!data.frame_valid || data.view_width <= 0 || data.view_height <= 0) {
        return 0;
    }
    const camera3d_frame *f = &data.frame;
    vec3 d = v3_sub(p, f->eye), right = v3_normalize(v3_cross(f->forward, v3(0, 1, 0))), up = v3_cross(right, f->forward);
    float along = v3_dot(d, f->forward);
    if (along < 0.1f) {
        return 0;
    }
    float focal = data.view_height * 0.5f / tanf(f->fov_y / 2) / along;
    float sx = data.view_width * 0.5f + v3_dot(d, right) * focal, sy = data.view_height * 0.5f - v3_dot(d, up) * focal;
    if (sx < 0 || sy < 0 || sx >= data.view_width || sy >= data.view_height) {
        return 0;
    }
    *x = data.view_x + (int) sx;
    *y = data.view_y + (int) sy;
    return 1;
}

int widget_city_3d_construction_spot(int *x, int *y)
{
    if (!data.active || !data.constructing || !data.hover_valid) {
        return 0;
    }
    float tx = data.hover_x + 0.5f, tz = data.hover_y + 0.5f;
    return spot_on_screen(v3(tx, scene3d_ground_height(tx, tz), tz), x, y);
}

// ---------------------------------------------------------------------------------------------
// Construction

static void construction_tile(int tx, int ty, int *x, int *y)
{
    // building_construction_place_building() shifts the building depending on the 2D map's
    // orientation; undo that so the building's corner is on the chosen tile
    *x = tx;
    *y = ty;
    if (building_construction_is_updatable()) {
        return;
    }
    building_type type = building_construction_type();
    int size = building_properties_for_type(type)->size;
    if (type == BUILDING_WAREHOUSE) {
        size = 3;
    }
    // the building is centred on the finger or the pointer, not hanging off one corner
    tx -= (size - 1) / 2;
    ty -= (size - 1) / 2;
    *x = tx;
    *y = ty;
    switch (city_view_orientation()) {
        case 2: *x = tx + size - 1; break;
        case 4: *x = tx + size - 1; *y = ty + size - 1; break;
        case 6: *y = ty + size - 1; break;
        default: break;
    }
}

static void construction_start(int sx, int sy)
{
    int tx, ty;
    if (!tile_at_screen(sx, sy, &tx, &ty)) {
        return;
    }
    int x, y;
    construction_tile(tx, ty, &x, &y);
    data.start_x = tx;
    data.start_y = ty;
    for (int i = 0; i < GRID_SIZE * GRID_SIZE; i++) {
        data.terrain_before[i] = map_terrain_get(i);
        data.plaza_before[i] = map_property_is_plaza_or_earthquake(i) != 0;
    }
    building_construction_start(x, y, map_grid_offset(x, y));
    data.constructing = 1;
}

static void construction_update(int sx, int sy)
{
    int tx, ty;
    if (!data.constructing || !building_construction_in_progress() || !tile_at_screen(sx, sy, &tx, &ty)) {
        return;
    }
    int x, y;
    construction_tile(tx, ty, &x, &y);
    building_construction_update(x, y, map_grid_offset(x, y));
}

static void construction_end(void)
{
    if (data.constructing && building_construction_in_progress()) {
        if (building_construction_type() != BUILDING_NONE) {
            sound_effect_play(SOUND_EFFECT_BUILD);
        }
        building_construction_place();
        data.built_there = data.hover_valid && building_construction_type() != BUILDING_CLEAR_LAND;
        data.built_x = data.pointer_x;
        data.built_y = data.pointer_y;
        widget_minimap_invalidate();
        scene3d_city_changed();
    }
    data.constructing = 0;
}

/**
 * Drops a construction that was started but will not be finished (a second finger came down, or
 * the touch was lost), keeping the chosen building. Left in progress, it would stop the sidebar
 * and the top menu from taking any input.
 */
static void construction_abort(void)
{
    if (building_construction_in_progress()) {
        building_type type = building_construction_type();
        building_construction_cancel();
        // setting the type again also clears "in progress", which cancelling leaves set when no
        // building is chosen
        building_construction_set_type(type);
        window_request_refresh();
    }
    data.constructing = 0;
}

void widget_city_3d_release_stuck_input(const mouse *m)
{
    if (!data.active || !building_construction_in_progress()) {
        return;
    }
    // a construction only stays in progress while the 3D view is building with the button or
    // finger still down (or just lifted, to place it)
    if (!data.constructing || (!m->left.is_down && !m->left.went_up)) {
        construction_abort();
    }
}

static void construction_cancel(void)
{
    building_construction_cancel();
    data.constructing = 0;
    window_request_refresh();
}

// ---------------------------------------------------------------------------------------------
// Input

static float ground_units_per_pixel(void)
{
    if (data.view_height <= 0) {
        return 0.05f;
    }
    return 2.0f * data.camera.distance * tanf(data.frame.fov_y / 2) / data.view_height;
}

static void drag_camera(int dx, int dy, int right_button)
{
    camera3d *c = &data.camera;
    if (c->mode == CAMERA3D_STREET) {
        c->yaw -= dx * 0.006f;
        c->street_pitch += dy * 0.006f;
        return;
    }
    if (right_button) {
        c->yaw += dx * 0.008f;
        c->orbit_pitch += dy * 0.006f;
        return;
    }
    float k = ground_units_per_pixel();
    float s = sinf(c->orbit_pitch);
    if (s < 0.35f) {
        s = 0.35f;
    }
    camera3d_pan(c, -dx * k, dy * k / s);
    widget_city_stop_following();
}

static void handle_mouse(const mouse *m)
{
    int over_view = in_view(m->x, m->y);
    data.pointer_x = m->x;
    data.pointer_y = m->y;
    data.hover_valid = over_view && tile_at_screen(m->x, m->y, &data.hover_x, &data.hover_y);

    // buttons
    button *b = button_at(m->x, m->y);
    if (m->left.went_down && b) {
        data.pressed_button = b->id;
        data.pressed_over = 1;
        return;
    }
    if (data.pressed_button) {
        data.pressed_over = b && b->id == data.pressed_button;
        if (m->left.went_up || !m->left.is_down) {
            button_id id = data.pressed_button;
            data.pressed_button = BUTTON_NONE;
            if (b && b->id == id && !b->hold) {
                click_button(id);
            }
        }
        return;
    }

    // zoom / walk with the wheel
    if (m->scrolled != SCROLL_NONE && over_view) {
        if (data.camera.mode == CAMERA3D_STREET) {
            camera3d_walk(&data.camera, 0, m->scrolled == SCROLL_UP ? 0.6f : -0.6f, scene3d_is_walkable);
        } else {
            data.camera.distance *= m->scrolled == SCROLL_UP ? 0.85f : 1.0f / 0.85f;
        }
    }

    int building = building_construction_type() != BUILDING_NONE;
    if (building) {
        if (m->left.went_down && over_view) {
            construction_start(m->x, m->y);
        }
        if (m->left.is_down || building_construction_in_progress()) {
            construction_update(m->x, m->y);
        }
        if (m->left.went_up) {
            construction_end();
        }
    }

    if (!data.dragging) {
        if (m->left.went_down && over_view && !building) {
            data.dragging = 1;
        } else if (m->right.went_down && over_view) {
            data.dragging = 2;
        }
        if (data.dragging) {
            data.drag_moved = 0;
            data.drag_start_x = data.last_x = m->x;
            data.drag_start_y = data.last_y = m->y;
        }
        return;
    }
    int down = data.dragging == 1 ? m->left.is_down : m->right.is_down;
    int dx = m->x - data.last_x;
    int dy = m->y - data.last_y;
    data.last_x = m->x;
    data.last_y = m->y;
    if (abs(m->x - data.drag_start_x) > CLICK_DISTANCE || abs(m->y - data.drag_start_y) > CLICK_DISTANCE) {
        data.drag_moved = 1;
    }
    if (data.drag_moved && (dx || dy)) {
        drag_camera(dx, dy, data.dragging == 2);
    }
    if (!down) {
        if (!data.drag_moved) {
            if (data.dragging == 2 && building) {
                construction_cancel();
            } else {
                show_info(data.drag_start_x, data.drag_start_y);
            }
        }
        data.dragging = 0;
    }
}

static float touch_distance(const touch *a, const touch *b)
{
    float dx = (float) (a->current_point.x - b->current_point.x);
    float dy = (float) (a->current_point.y - b->current_point.y);
    return sqrtf(dx * dx + dy * dy);
}

static float touch_angle(const touch *a, const touch *b)
{
    return atan2f((float) (b->current_point.y - a->current_point.y),
        (float) (b->current_point.x - a->current_point.x));
}

static void handle_gesture(const touch *first, const touch *last)
{
    float distance = touch_distance(first, last);
    float angle = touch_angle(first, last);
    int mid_x = (first->current_point.x + last->current_point.x) / 2;
    int mid_y = (first->current_point.y + last->current_point.y) / 2;
    if (!data.gesture_active) {
        data.gesture_active = 1;
        data.gesture_lock = 1;
        data.gesture_distance = distance;
        data.gesture_angle = angle;
        data.gesture_mid_x = mid_x;
        data.gesture_mid_y = mid_y;
        data.dragging = 0;
        data.pressed_button = BUTTON_NONE;
        if (data.constructing) {
            construction_cancel();
        }
        return;
    }
    camera3d *c = &data.camera;
    float turn = angle - data.gesture_angle;
    if (turn > (float) M_PI) {
        turn -= (float) (2 * M_PI);
    } else if (turn < (float) -M_PI) {
        turn += (float) (2 * M_PI);
    }
    c->yaw -= turn;
    if (c->mode == CAMERA3D_STREET) {
        if (data.gesture_distance > 1) {
            camera3d_walk(c, 0, (distance - data.gesture_distance) * 0.02f, scene3d_is_walkable);
        }
        c->street_pitch += (mid_y - data.gesture_mid_y) * 0.005f;
    } else {
        if (distance > 1) {
            c->distance *= data.gesture_distance / distance;
        }
        c->orbit_pitch += (mid_y - data.gesture_mid_y) * 0.006f;
    }
    data.gesture_distance = distance;
    data.gesture_angle = angle;
    data.gesture_mid_x = mid_x;
    data.gesture_mid_y = mid_y;
    widget_city_stop_following();
}

static void handle_touch(void)
{
    const touch *first = touch_get_earliest();
    const touch *last = touch_get_latest();
    data.hover_valid = 0;
    int two_fingers = first->in_use && last->in_use && last != first && !first->has_ended && !last->has_ended;
    if (two_fingers) {
        if (data.constructing) {
            construction_abort();
        }
        data.dragging = 0;
        handle_gesture(first, last);
        return;
    }
    data.gesture_active = 0;
    if (data.gesture_lock) {
        if (!first->in_use || (first->has_ended && (!last->in_use || last->has_ended))) {
            data.gesture_lock = 0;
        }
        return;
    }
    if (!first->in_use) {
        data.pressed_button = BUTTON_NONE;
        data.dragging = 0;
        if (data.constructing) {
            construction_abort();
        }
        return;
    }
    int x = first->current_point.x, y = first->current_point.y;
    if (first->has_started) {
        button *b = button_at(first->start_point.x, first->start_point.y);
        if (b) {
            data.pressed_button = b->id;
            data.pressed_over = 1;
        } else if (in_view(first->start_point.x, first->start_point.y)) {
            data.dragging = 1;
            data.drag_moved = 0;
            data.drag_start_x = data.last_x = first->start_point.x;
            data.drag_start_y = data.last_y = first->start_point.y;
            if (building_construction_type()) {
                construction_start(x, y);
            }
        }
    }
    if (data.pressed_button) {
        button *b = button_at(x, y);
        data.pressed_over = b && b->id == data.pressed_button;
        if (first->has_ended) {
            button_id id = data.pressed_button;
            data.pressed_button = BUTTON_NONE;
            if (b && b->id == id && !b->hold) {
                click_button(id);
            }
        }
        return;
    }
    if (!data.dragging) {
        return;
    }
    int dx = x - data.last_x;
    int dy = y - data.last_y;
    data.last_x = x;
    data.last_y = y;
    if (abs(x - data.drag_start_x) > CLICK_DISTANCE * 2 || abs(y - data.drag_start_y) > CLICK_DISTANCE * 2) {
        data.drag_moved = 1;
    }
    if (building_construction_type()) {
        // the building follows the finger, its tiles green where it fits and red where not;
        // lifting the finger places it
        data.hover_valid = tile_at_screen(x, y, &data.hover_x, &data.hover_y);
        construction_update(x, y);
        if (first->has_ended) {
            construction_end();
            data.dragging = 0;
            data.hover_valid = 0;
        }
        return;
    }
    if (data.drag_moved && (dx || dy)) {
        drag_camera(dx, dy, 0);
    }
    if (first->has_ended) {
        if (!data.drag_moved && touch_was_click(first)) {
            show_info(data.drag_start_x, data.drag_start_y);
        }
        data.dragging = 0;
    }
}

static void handle_keyboard_scroll(const mouse *m, float seconds)
{
    pixel_offset delta;
    if (!scroll_get_delta(m, &delta, SCROLL_TYPE_CITY)) {
        return;
    }
    camera3d *c = &data.camera;
    if (c->mode == CAMERA3D_STREET) {
        // left/right turn, up/down walk
        c->yaw += delta.x * 0.004f;
        camera3d_walk(c, 0, -delta.y * 0.02f, scene3d_is_walkable);
    } else {
        float k = c->distance * 0.0025f;
        camera3d_pan(c, delta.x * k, -delta.y * k);
    }
    widget_city_stop_following();
    (void) seconds;
}

static void update_follow(void)
{
    int figure_id = widget_city_followed_figure_id();
    if (!figure_id) {
        return;
    }
    vec3 position;
    float yaw;
    if (!scene3d_figure_position(figure_id, &position, &yaw)) {
        return;
    }
    camera3d *c = &data.camera;
    if (c->mode == CAMERA3D_STREET) {
        // ride along: just behind the walker, turning with it
        float diff = yaw - c->yaw;
        while (diff > (float) M_PI) {
            diff -= (float) (2 * M_PI);
        }
        while (diff < (float) -M_PI) {
            diff += (float) (2 * M_PI);
        }
        c->yaw += diff * 0.08f;
        c->street_x = position.x - cosf(c->yaw) * 0.6f;
        c->street_z = position.z - sinf(c->yaw) * 0.6f;
    } else {
        c->target_x += (position.x - c->target_x) * 0.25f;
        c->target_z += (position.z - c->target_z) * 0.25f;
    }
}

void widget_city_3d_handle_input(const mouse *m, const hotkeys *h)
{
    time_millis now = time_get_millis();
    float seconds = data.last_input_time ? (now - data.last_input_time) / 1000.0f : 0;
    if (seconds > 0.1f || seconds < 0) {
        seconds = 0.1f;
    }
    data.last_input_time = now;
    layout_buttons();

    if (m->is_touch) {
        handle_touch();
    } else {
        handle_mouse(m);
    }
    if (data.pressed_button && data.pressed_over) {
        apply_held_button(data.pressed_button, seconds);
    }
    handle_keyboard_scroll(m, seconds);

    if (h->escape_pressed) {
        if (building_construction_type()) {
            construction_cancel();
        } else if (widget_city_is_following()) {
            widget_city_stop_following();
        } else if (data.camera.mode == CAMERA3D_STREET) {
            toggle_street();
        } else {
            hotkey_handle_escape(); // as in the flat view
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing

static void draw_tile_outline(int x, int y, int size, color_t color)
{
    float h[4] = {
        scene3d_ground_height((float) x + 0.01f, (float) y + 0.01f),
        scene3d_ground_height((float) x + size - 0.01f, (float) y + 0.01f),
        scene3d_ground_height((float) x + size - 0.01f, (float) y + size - 0.01f),
        scene3d_ground_height((float) x + 0.01f, (float) y + size - 0.01f)
    };
    vec3 p[4] = {
        v3((float) x, h[0] + 0.03f, (float) y),
        v3((float) x + size, h[1] + 0.03f, (float) y),
        v3((float) x + size, h[2] + 0.03f, (float) y + size),
        v3((float) x, h[3] + 0.03f, (float) y + size)
    };
    for (int i = 0; i < 4; i++) {
        r3d_draw_line(p[i], p[(i + 1) % 4], color);
    }
}

#define PLACE_OK_COLOR 0x30e040
#define PLACE_BLOCKED_COLOR 0xf02a20

/** A see-through square over a tile: on the ground, or on top of what stands in the way */
static void draw_tile_glass(mesh *m, int x, int y, color_t color, int on_top)
{
    float h[4] = {
        scene3d_ground_height((float) x + 0.01f, (float) y + 0.01f),
        scene3d_ground_height((float) x + 0.99f, (float) y + 0.01f),
        scene3d_ground_height((float) x + 0.99f, (float) y + 0.99f),
        scene3d_ground_height((float) x + 0.01f, (float) y + 0.99f)
    };
    float top = on_top ? scene3d_tile_top(x, y) : -1e9f;
    for (int i = 0; i < 4; i++) {
        h[i] = fmaxf(h[i], top) + 0.035f;
    }
    // a little inset, so the squares of a building read as its tiles
    const float in = 0.05f;
    vec3 p0 = v3(x + in, h[0], y + in), p1 = v3(x + 1 - in, h[1], y + in);
    vec3 p2 = v3(x + 1 - in, h[2], y + 1 - in), p3 = v3(x + in, h[3], y + 1 - in);
    mesh_tri(m, p0, p3, p2, color);
    mesh_tri(m, p0, p2, p1, color);
}

// see-through buildings that are not there yet
static struct {
    int ready;
    mesh model;
    mesh lit;
    int turns;
} ghosts;

/** @param variant The way it faces, or which part of a hippodrome */
static void begin_ghosts(building_type type, int size, int variant)
{
    if (!ghosts.ready) {
        mesh_init(&ghosts.model);
        mesh_init(&ghosts.lit);
        ghosts.ready = 1;
    }
    mesh_clear(&ghosts.model);
    mesh_clear(&ghosts.lit);
    building b;
    memset(&b, 0, sizeof(b));
    b.type = type;
    b.size = size;
    b.state = BUILDING_STATE_IN_USE;
    if (type == BUILDING_HIPPODROME) {
        b.prev_part_building_id = variant > 0;
        b.next_part_building_id = variant < 2;
    } else if (type == BUILDING_GATEHOUSE || type == BUILDING_TRIUMPHAL_ARCH) {
        b.subtype.orientation = variant;
    } else if (type == BUILDING_DOCK) {
        b.data.dock.orientation = variant;
    } else if (type == BUILDING_SHIPYARD || type == BUILDING_WHARF) {
        b.data.industry.orientation = variant;
    }
    int result = model_building(&ghosts.model, &b);
    if (result == MODEL_NONE) {
        mesh_clear(&ghosts.model);
    }
    ghosts.turns = result >= MODEL_FIXED_TURNS ? (result - MODEL_FIXED_TURNS) & 3 : 0;
}

static void add_ghost(int x, int y, int size)
{
    float base = -1e9f;
    for (int dy = 0; dy < size; dy++) {
        for (int dx = 0; dx < size; dx++) {
            base = fmaxf(base, scene3d_ground_height(x + dx + 0.5f, y + dy + 0.5f));
        }
    }
    // models are kept unlit: turn and light it like the city's buildings
    mesh_emit(&ghosts.lit, &ghosts.model, (float) x, base, (float) y, ghosts.turns, size / 2.0f, size / 2.0f);
}

static void draw_ghosts(void)
{
    if (ghosts.lit.count) {
        r3d_draw_glass(ghosts.lit.v, ghosts.lit.count, 0, 0, 0, 0, 0x9cffa0, 110);
    }
}

/** A bridge from the shore the pointer is at to the other side: green if it can be built, or red */
static void draw_bridge_placement(int x, int y, building_type type)
{
    static mesh glass;
    static int glass_ready;
    if (!glass_ready) {
        mesh_init(&glass);
        glass_ready = 1;
    }
    mesh_clear(&glass);
    int length, direction;
    int ok = map_bridge_calculate_length_direction(x, y, &length, &direction) != 0 &&
        length >= (type == BUILDING_SHIP_BRIDGE ? 5 : 2) && city_finance_can_construct();
    color_t color = ok ? PLACE_OK_COLOR : PLACE_BLOCKED_COLOR;
    int dx = direction == DIR_2_RIGHT ? 1 : (direction == DIR_6_LEFT ? -1 : 0);
    int dy = direction == DIR_4_BOTTOM ? 1 : (direction == DIR_0_TOP && length ? -1 : 0);
    int tiles = length > 1 ? length : 1;
    float height = type == BUILDING_SHIP_BRIDGE ? 1.0f : 0.35f;
    for (int i = 0; i < tiles; i++) {
        int tx = x + dx * i, ty = y + dy * i;
        if (!map_grid_is_inside(tx, ty, 1)) {
            break;
        }
        draw_tile_glass(&glass, tx, ty, color, 0);
        if (ok && i > 0 && i < tiles - 1) {
            // the deck
            float ground = scene3d_ground_height(tx + 0.5f, ty + 0.5f) + height;
            float side_x = dx ? 0 : 0.2f, side_z = dy ? 0 : 0.2f;
            mesh_box(&glass, tx + side_x, ground, ty + side_z, tx + 1 - side_x, ground + 0.08f, ty + 1 - side_z, color, color);
        }
    }
    r3d_draw_glass(glass.v, glass.count, 0, 0, 0, 1, 0xffffff, 120);
    draw_tile_outline(x, y, 1, color);
}

/**
 * Where the chosen building would go: green squares on the ground where it can stand, red ones
 * on top of whatever is in the way, and a see-through ghost of the building when it fits
 */
static void draw_placement(int tx, int ty)
{
    building_type type = building_construction_type();
    int x, y;
    construction_tile(tx, ty, &x, &y);
    if (type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE) {
        draw_bridge_placement(x, y, type);
        return;
    }
    int blocked[25];
    // the building itself, and what comes with it: the rest of a hippodrome, the parade ground of a fort
    struct { building_type type; int x, y, size; } parts[3];
    int num_parts = 1;
    int ok = city_building_ghost_check_tiles(x, y, &parts[0].x, &parts[0].y, &parts[0].size, blocked);
    parts[0].type = type;
    if (type == BUILDING_HIPPODROME) {
        for (; num_parts < 3; num_parts++) {
            parts[num_parts] = parts[0];
            parts[num_parts].x += 5 * num_parts;
        }
    } else if (building_is_fort(type)) {
        parts[1] = parts[0];
        parts[1].type = BUILDING_FORT_GROUND;
        parts[1].x += 3;
        parts[1].y -= 1;
        parts[1].size = 4;
        num_parts = 2;
    }
    static mesh glass;
    static int glass_ready;
    if (!glass_ready) {
        mesh_init(&glass);
        glass_ready = 1;
    }
    mesh_clear(&glass);
    int all_blocked = 1;
    for (int i = 0; i < parts[0].size * parts[0].size; i++) {
        all_blocked &= blocked[i] != 0;
    }
    for (int i = 0; i < num_parts; i++) {
        int size = parts[i].size;
        for (int dy = 0; dy < size; dy++) {
            for (int dx = 0; dx < size; dx++) {
                int px = parts[i].x + dx, py = parts[i].y + dy;
                int b = i ? all_blocked || !map_grid_is_inside(px, py, 1) || !map_tiles_are_clear(px, py, 1, TERRAIN_ALL) :
                    blocked[dy * size + dx];
                ok &= !b;
                draw_tile_glass(&glass, px, py, b ? PLACE_BLOCKED_COLOR : PLACE_OK_COLOR, b);
            }
        }
    }
    r3d_draw_glass(glass.v, glass.count, 0, 0, 0, 1, 0xffffff, 120);
    for (int i = 0; i < num_parts; i++) {
        draw_tile_outline(parts[i].x, parts[i].y, parts[i].size, ok ? PLACE_OK_COLOR : PLACE_BLOCKED_COLOR);
    }
    for (int i = 0; ok && i < num_parts; i++) {
        begin_ghosts(parts[i].type, parts[i].size,
            type == BUILDING_HIPPODROME ? i : city_building_ghost_orientation(x, y));
        add_ghost(parts[i].x, parts[i].y, parts[i].size);
        draw_ghosts();
    }
}

/** Whether a tile is about to be cleared */
static int is_being_cleared(int grid_offset)
{
    if (map_property_is_deleted(grid_offset)) {
        return 1;
    }
    int building_id = map_building_at(grid_offset);
    if (building_id) {
        const building *b = building_main(building_get(building_id));
        return b->state == BUILDING_STATE_DELETED_BY_PLAYER || map_property_is_deleted(b->grid_offset);
    }
    return (data.terrain_before[grid_offset] & ~map_terrain_get(grid_offset) & TERRAIN_NOT_CLEAR) != 0;
}

/** The squares of an end of an aqueduct, where a reservoir comes unless there is one */
static void add_reservoir_end(mesh *glass, int x, int y)
{
    if (map_grid_is_inside(x - 1, y - 1, 3) && map_building_is_reservoir(x - 1, y - 1)) {
        return;
    }
    int ok = 1;
    for (int ty = y - 1; ty <= y + 1; ty++) {
        for (int tx = x - 1; tx <= x + 1; tx++) {
            int blocked = !map_grid_is_inside(tx, ty, 1) || !map_tiles_are_clear(tx, ty, 1, TERRAIN_ALL);
            draw_tile_glass(glass, tx, ty, blocked ? PLACE_BLOCKED_COLOR : PLACE_OK_COLOR, blocked);
            ok &= !blocked;
        }
    }
    if (ok) {
        add_ghost(x - 1, y - 1, 3);
    }
}

/**
 * What is drawn by dragging, while the button or finger is still down: green squares for what comes
 * (with see-through houses and reservoirs), red ones for what is in the way or goes
 */
static void draw_dragged(building_type type)
{
    static mesh glass;
    static int glass_ready;
    if (!glass_ready) {
        mesh_init(&glass);
        glass_ready = 1;
    }
    mesh_clear(&glass);
    begin_ghosts(type == BUILDING_DRAGGABLE_RESERVOIR ? BUILDING_RESERVOIR : type, type == BUILDING_DRAGGABLE_RESERVOIR ? 3 : 1, 0);
    int dragging = data.constructing && building_construction_in_progress();
    int start_x = dragging ? data.start_x : data.hover_x, start_y = dragging ? data.start_y : data.hover_y;
    int is_area = type == BUILDING_HOUSE_VACANT_LOT || type == BUILDING_GARDENS;
    if (is_area) {
        // every square of the area: with or without something in the way
        int x_min, y_min, x_max, y_max;
        map_grid_start_end_to_area(start_x, start_y, data.hover_x, data.hover_y, &x_min, &y_min, &x_max, &y_max);
        int money = city_finance_can_construct();
        for (int y = y_min; y <= y_max; y++) {
            for (int x = x_min; x <= x_max; x++) {
                int offset = map_grid_offset(x, y);
                int terrain = dragging ? data.terrain_before[offset] : map_terrain_get(offset);
                int blocked = (terrain & TERRAIN_NOT_CLEAR) || !money;
                if (blocked && !dragging) {
                    continue; // only the pointer passing by, often right after building there
                }
                draw_tile_glass(&glass, x, y, blocked ? PLACE_BLOCKED_COLOR : PLACE_OK_COLOR, blocked);
                if (!blocked && type == BUILDING_HOUSE_VACANT_LOT) {
                    add_ghost(x, y, 1);
                }
            }
        }
    } else if (dragging) {
        const int added = TERRAIN_ROAD | TERRAIN_WALL | TERRAIN_AQUEDUCT;
        for (int y = 0; y < map_grid_height(); y++) {
            for (int x = 0; x < map_grid_width(); x++) {
                int offset = map_grid_offset(x, y);
                if (type == BUILDING_CLEAR_LAND) {
                    if (is_being_cleared(offset)) {
                        draw_tile_glass(&glass, x, y, PLACE_BLOCKED_COLOR, 1);
                    }
                } else if ((map_terrain_get(offset) & ~data.terrain_before[offset] & added) ||
                    (type == BUILDING_PLAZA && map_property_is_plaza_or_earthquake(offset) && !data.plaza_before[offset])) {
                    draw_tile_glass(&glass, x, y, PLACE_OK_COLOR, 0);
                }
            }
        }
    }
    if (!dragging && !is_area && type != BUILDING_CLEAR_LAND && type != BUILDING_DRAGGABLE_RESERVOIR) {
        // a road cannot begin on a tree, a plaza only on a road
        int terrain = map_terrain_get(map_grid_offset(start_x, start_y));
        int blocked = type == BUILDING_PLAZA ? !(terrain & TERRAIN_ROAD) :
            (terrain & TERRAIN_NOT_CLEAR & ~(TERRAIN_ROAD | TERRAIN_WALL | TERRAIN_AQUEDUCT)) != 0;
        if (!blocked || data.constructing) {
            draw_tile_glass(&glass, start_x, start_y, blocked ? PLACE_BLOCKED_COLOR : PLACE_OK_COLOR, blocked);
        }
    }
    if (type == BUILDING_DRAGGABLE_RESERVOIR) {
        add_reservoir_end(&glass, data.hover_x, data.hover_y);
        if (start_x != data.hover_x || start_y != data.hover_y) {
            add_reservoir_end(&glass, start_x, start_y);
        }
    }
    if (glass.count) {
        r3d_draw_glass(glass.v, glass.count, 0, 0, 0, 1, 0xffffff, 120);
    }
    draw_ghosts();
}

static void draw_highlights(void)
{
    building_type type = building_construction_type();
    if (data.built_there) {
        if (!data.constructing && abs(data.pointer_x - data.built_x) + abs(data.pointer_y - data.built_y) < 8) {
            return;
        }
        data.built_there = 0;
    }
    if (type && data.hover_valid && !building_construction_is_updatable()) {
        draw_placement(data.hover_x, data.hover_y);
    } else if (type && data.hover_valid) {
        draw_dragged(type);
        draw_tile_outline(data.hover_x, data.hover_y, 1, type == BUILDING_CLEAR_LAND ? PLACE_BLOCKED_COLOR : PLACE_OK_COLOR);
    } else if (data.hover_valid && !data.dragging && data.camera.mode == CAMERA3D_ORBIT) {
        draw_tile_outline(data.hover_x, data.hover_y, 1, COLOR_FONT_YELLOW);
    }
}

static color_t *get_low_buffer(int width, int height)
{
    size_t needed = (size_t) width * height;
    if (needed > data.low_buffer_size) {
        color_t *buffer = realloc(data.low_buffer, needed * sizeof(color_t));
        if (!buffer) {
            return 0;
        }
        data.low_buffer = buffer;
        data.low_buffer_size = needed;
    }
    return data.low_buffer;
}

static void follow_2d_camera_changes(void)
{
    // the minimap (and bookmarks) move the 2D camera: follow it
    int x, y;
    city_view_get_camera(&x, &y);
    if (x != data.last_2d_camera_x || y != data.last_2d_camera_y) {
        sync_from_2d(0);
    }
}

/** Whether the city is celebrating: from the month a festival is held, through the night after it */
static int festival_now(void)
{
    static int was_planned;
    static int festive;
    int planned = city_festival_is_planned();
    int months = city_festival_months_since_last();
    if (was_planned && !planned && months == 1) {
        festive = 1;
    }
    // a day and night takes two months: the festival lasts until a night has gone by
    if (months > 2) {
        festive = 0;
    }
    was_planned = planned;
    return festive;
}

/** The time of day follows the game's own clock: a day and night every two months, standing still when paused */
static void update_time_of_day(void)
{
    if (!config_get(CONFIG_UI_3D_DAY_NIGHT)) {
        view3d_set_cycle(-1, 0);
        return;
    }
    int ticks = ((game_time_month() & 1) * 16 + game_time_day()) * 50 + game_time_tick();
    view3d_set_cycle((ticks + 0.5f) / (2 * 16 * 50.0f), festival_now());
}

void widget_city_3d_describe_photo(photo3d_request *request)
{
    int x, y, width, height, map_width, map_height;
    city_view_get_viewport(&x, &y, &width, &height);
    map_grid_size(&map_width, &map_height);
    memset(request, 0, sizeof(photo3d_request));
    float aspect = width > 0 && height > 0 ? (float) width / height : 1.5f;
    request->aspect = aspect < 0.5f ? 0.5f : (aspect > 2.5f ? 2.5f : aspect);
    request->festive = festival_now();
    if (data.active && data.initialized) {
        const camera3d *c = &data.camera;
        request->yaw = c->yaw;
        if (c->mode == CAMERA3D_STREET) {
            // the houses around, more of them ahead
            request->x = c->street_x + 3 * cosf(c->yaw);
            request->z = c->street_z + 3 * sinf(c->yaw);
            request->tiles_across = aspect < 1 ? 9 : 15;
        } else {
            request->x = c->target_x;
            request->z = c->target_z;
            // as wide as what is seen around the middle of the view; a tile is 1.41 wide from corner to corner
            float fov = data.frame_valid ? data.frame.fov_y : 0.87f;
            request->tiles_across = 2 * c->distance * tanf(fov / 2) * aspect / 1.41421356f;
        }
    } else {
        int tile_x = map_width / 2, tile_y = map_height / 2;
        center_tile_of_2d_view(&tile_x, &tile_y);
        request->x = tile_x + 0.5f;
        request->z = tile_y + 0.5f;
        request->yaw = yaw_for_orientation();
        request->tiles_across = width / 60.0f * 100 / city_view_get_scale();
    }
    float most = (map_width + map_height) / 2.0f;
    request->tiles_across = request->tiles_across < 4 ? 4 : (request->tiles_across > most ? most : request->tiles_across);
}

void widget_city_3d_prepare_photo(void)
{
    if (!data.active) {
        texture3d_set_art_enabled(1);
        apply_settings();
    }
    texture3d_set_hd_enabled(config_get(CONFIG_UI_3D_LOOK) != 0); // the finest there is of the art
    scene3d_set_overlay(0); // the city itself, whatever the overlay on the screen
    scene3d_update();
}

void widget_city_3d_finish_photo(void)
{
    apply_settings();
    if (!data.active) {
        scene3d_free();
        r3d_free();
    }
}

void widget_city_3d_draw(void)
{
    if (!data.active) {
        return;
    }
    if (!data.initialized) {
        sync_from_2d(1);
    }
    follow_2d_camera_changes();

    // smooth 45 degree turns from the rotate hotkeys
    if (data.yaw_remaining != 0) {
        float step = data.yaw_remaining * 0.25f;
        if (fabsf(data.yaw_remaining) < 0.01f) {
            step = data.yaw_remaining;
        }
        data.camera.yaw += step;
        data.yaw_remaining -= step;
    }
    update_follow();
    scene3d_set_overlay(city_with_overlay_for_3d());
    scene3d_update();
    int map_width, map_height;
    scene3d_map_size(&map_width, &map_height);
    camera3d_clamp(&data.camera, map_width, map_height);

    int x, y, width, height;
    city_view_get_viewport(&x, &y, &width, &height);
    data.view_x = x;
    data.view_y = y;
    data.view_width = width;
    data.view_height = height;
    if (width <= 0 || height <= 0) {
        return;
    }
    update_time_of_day();
    time_millis start = time_get_millis();
    if (data.half_resolution) {
        int lw = width / 2, lh = height / 2;
        color_t *buffer = get_low_buffer(lw, lh);
        if (buffer && lw > 0 && lh > 0) {
            view3d_render(buffer, lw, 0, 0, lw, lh, &data.camera, &data.frame);
            draw_highlights();
            graphics_set_clip_rectangle(x, y, width, height);
            graphics_draw_scaled_from_buffer(buffer, lw, 0, 0, lw, lh, x, y, width, height);
            graphics_reset_clip_rectangle();
        }
    } else {
        color_t *base = graphics_get_pixel(0, 0);
        int stride = (int) (graphics_get_pixel(0, 1) - base);
        view3d_render(base, stride, x, y, width, height, &data.camera, &data.frame);
        draw_highlights();
    }
    data.frame_valid = 1;
    time_millis elapsed = time_get_millis() - start;
    data.frame_millis_average = data.frame_millis_average * 0.9f + elapsed * 0.1f;
    if (!data.auto_quality_done && !data.half_resolution && data.frame_millis_average > SLOW_FRAME_MILLIS) {
        // the device is struggling: switch to half resolution once
        data.half_resolution = 1;
        data.auto_quality_done = 1;
    }
}
