#ifndef CITY_VIEW_H
#define CITY_VIEW_H

#include "core/buffer.h"

// TODO get rid of these
#define VIEW_X_MAX 165
#define VIEW_Y_MAX 325

typedef struct {
    int x;
    int y;
} view_tile, pixel_offset;

typedef void (map_callback)(int x, int y, int grid_offset);

void city_view_init(void);

int city_view_orientation(void);

void city_view_reset_orientation(void);

void city_view_get_camera(int *x, int *y);
void city_view_get_camera_absolute(int *x_abs, int *y_abs);
void city_view_get_pixel_offset(int *x, int *y);
void city_view_get_camera_in_pixels(int *x, int *y);

void city_view_set_camera(int x, int y);
void city_view_set_camera_absolute(int x_abs, int y_abs);

void city_view_set_camera_from_pixel_position(int x, int y);

void city_view_scroll(int x, int y);

void city_view_grid_offset_to_xy_view(int grid_offset, int *x_view, int *y_view);

void city_view_get_selected_tile_pixels(int *x_pixels, int *y_pixels);

int city_view_pixels_to_view_tile(int x_pixels, int y_pixels, view_tile *tile);

void city_view_set_selected_view_tile(const view_tile *tile);

int city_view_tile_to_grid_offset(const view_tile *tile);

void city_view_go_to_grid_offset(int grid_offset);

void city_view_rotate_left(void);

void city_view_rotate_right(void);

/**
 * Rotating the map starts a short animation. While it runs, the map is drawn in the new
 * orientation but turned back by the returned angle (degrees, measured on the ground plane),
 * which shrinks to 0 when the animation ends.
 * @return 1 while the animation runs
 */
int city_view_get_rotation_animation(double *degrees);
void city_view_stop_rotation_animation(void);

/** Rotation in degrees that the animation starts with after city_view_rotate_left() */
#define CITY_VIEW_ROTATE_LEFT_DEGREES 90.0

void city_view_set_viewport(int screen_width, int screen_height);

/**
 * Area of the screen the city map occupies (screen pixels)
 */
void city_view_get_viewport(int *x, int *y, int *width, int *height);

/**
 * Viewport in map drawing ("logical") pixels: equal to city_view_get_viewport() at 100% zoom.
 * The city is drawn at this size and then scaled to the screen viewport.
 */
void city_view_get_drawing_viewport(int *x, int *y, int *width, int *height);

#define CITY_VIEW_SCALE_MIN 50
#define CITY_VIEW_SCALE_MAX 400
#define CITY_VIEW_SCALE_DEFAULT 100

/** Zoom level in percent (100 = original size, 200 = everything twice as big) */
int city_view_get_scale(void);

/** Sets the zoom level, keeping the map point under (anchor_x, anchor_y) (screen pixels) in place */
void city_view_set_scale(int scale, int anchor_x, int anchor_y);

/** Sets the zoom level without moving the camera */
void city_view_set_scale_raw(int scale);

/** Converts between screen pixels and map drawing pixels */
void city_view_screen_to_logical(int *x, int *y);
void city_view_logical_to_screen(int *x, int *y);
void city_view_get_viewport_size_tiles(int *width, int *height);

int city_view_is_sidebar_collapsed(void);

void city_view_start_sidebar_toggle(void);

void city_view_toggle_sidebar(void);

void city_view_save_state(buffer *orientation, buffer *camera);

void city_view_load_state(buffer *orientation, buffer *camera);

void city_view_save_scenario_state(buffer *camera);

void city_view_load_scenario_state(buffer *camera);

void city_view_foreach_map_tile(map_callback *callback);

void city_view_foreach_valid_map_tile(map_callback *callback);

void city_view_foreach_valid_map_tile_row(map_callback *callback1, map_callback *callback2, map_callback *callback3);

void city_view_foreach_tile_in_range(int grid_offset, int size, int radius, map_callback *callback);

void city_view_foreach_minimap_tile(
    int x_offset, int y_offset, int absolute_x, int absolute_y,
    int width_tiles, int height_tiles, map_callback *callback);

#endif // CITY_VIEW_H
