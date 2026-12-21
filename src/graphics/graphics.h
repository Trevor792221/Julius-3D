#ifndef GRAPHICS_GRAPHICS_H
#define GRAPHICS_GRAPHICS_H

#include "graphics/color.h"

typedef enum {
    CLIP_NONE,
    CLIP_LEFT,
    CLIP_RIGHT,
    CLIP_TOP,
    CLIP_BOTTOM,
    CLIP_BOTH,
    CLIP_INVISIBLE
} clip_code;

typedef struct {
    clip_code clip_x;
    clip_code clip_y;
    int clipped_pixels_left;
    int clipped_pixels_right;
    int clipped_pixels_top;
    int clipped_pixels_bottom;
    int visible_pixels_x;
    int visible_pixels_y;
    int is_visible;
} clip_info;

void graphics_init_canvas(int width, int height);
const void *graphics_canvas(void);

/**
 * Redirects all drawing to an off-screen pixel buffer (used to draw the zoomed city map).
 * graphics_restore_canvas() switches back to the screen.
 */
void graphics_set_canvas(color_t *pixels, int width, int height);
void graphics_restore_canvas(void);

/**
 * Temporarily draws into a pixel buffer (used to turn game images into 3D textures), whatever
 * canvas is active. graphics_pop_canvas() puts back the previous canvas, clip and translation.
 */
void graphics_push_canvas(color_t *pixels, int width, int height);
void graphics_pop_canvas(void);

/**
 * Copies a rectangle of a pixel buffer to the current canvas, scaling it to the destination
 * size (nearest neighbour). Respects the current clip rectangle.
 */
void graphics_draw_scaled_from_buffer(const color_t *src, int src_stride, int src_x, int src_y,
    int src_width, int src_height, int dst_x, int dst_y, int dst_width, int dst_height);

/**
 * Like graphics_draw_scaled_from_buffer(), but also turns the picture by angle_degrees around
 * the centre of the rectangles. The rotation happens on a plane that is squashed vertically by
 * y_aspect (2 for the isometric map: the ground is drawn half as high as it is wide), so the map
 * appears to turn on the ground. Pixels outside the source rectangle are drawn black.
 */
void graphics_draw_rotated_from_buffer(const color_t *src, int src_stride, int src_x, int src_y,
    int src_width, int src_height, int dst_x, int dst_y, int dst_width, int dst_height,
    double angle_degrees, double y_aspect);

void graphics_in_dialog(void);
void graphics_reset_dialog(void);

void graphics_set_clip_rectangle(int x, int y, int width, int height);
void graphics_reset_clip_rectangle(void);
const clip_info *graphics_get_clip_info(int x, int y, int width, int height);

void graphics_save_to_buffer(int x, int y, int width, int height, color_t *buffer);
void graphics_draw_from_buffer(int x, int y, int width, int height, const color_t *buffer);

color_t *graphics_get_pixel(int x, int y);

void graphics_clear_screen(void);

void graphics_draw_vertical_line(int x, int y1, int y2, color_t color);
void graphics_draw_horizontal_line(int x1, int x2, int y, color_t color);

void graphics_draw_rect(int x, int y, int width, int height, color_t color);
void graphics_draw_inset_rect(int x, int y, int width, int height);

void graphics_fill_rect(int x, int y, int width, int height, color_t color);
void graphics_shade_rect(int x, int y, int width, int height, int darkness);

#endif // GRAPHICS_GRAPHICS_H
