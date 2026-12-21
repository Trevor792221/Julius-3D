#include "graphics.h"

#include "game/system.h"
#include "graphics/screen.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    color_t *pixels;
    int width;
    int height;
} canvas_t;

static canvas_t canvas;
static canvas_t screen_canvas;
static int canvas_redirected;

static struct {
    int x_start;
    int x_end;
    int y_start;
    int y_end;
} clip_rectangle = {0, 800, 0, 600};

static struct {
    int x;
    int y;
} translation;

static clip_info clip;

void graphics_init_canvas(int width, int height)
{
    canvas.pixels = system_create_framebuffer(width, height);
    memset(canvas.pixels, 0, (size_t) width * height * sizeof(color_t));
    canvas.width = width;
    canvas.height = height;

    graphics_set_clip_rectangle(0, 0, width, height);
}

const void *graphics_canvas(void)
{
    return canvas_redirected ? screen_canvas.pixels : canvas.pixels;
}

void graphics_set_canvas(color_t *pixels, int width, int height)
{
    if (!canvas_redirected) {
        screen_canvas = canvas;
        canvas_redirected = 1;
    }
    canvas.pixels = pixels;
    canvas.width = width;
    canvas.height = height;
    graphics_reset_clip_rectangle();
}

void graphics_restore_canvas(void)
{
    if (canvas_redirected) {
        canvas = screen_canvas;
        canvas_redirected = 0;
    }
    graphics_reset_clip_rectangle();
}

static struct {
    int active;
    canvas_t canvas;
    canvas_t screen_canvas;
    int canvas_redirected;
    int clip_x_start, clip_x_end, clip_y_start, clip_y_end;
    int translation_x, translation_y;
} pushed;

void graphics_push_canvas(color_t *pixels, int width, int height)
{
    pushed.active = 1;
    pushed.canvas = canvas;
    pushed.screen_canvas = screen_canvas;
    pushed.canvas_redirected = canvas_redirected;
    pushed.clip_x_start = clip_rectangle.x_start;
    pushed.clip_x_end = clip_rectangle.x_end;
    pushed.clip_y_start = clip_rectangle.y_start;
    pushed.clip_y_end = clip_rectangle.y_end;
    pushed.translation_x = translation.x;
    pushed.translation_y = translation.y;
    translation.x = 0;
    translation.y = 0;
    graphics_set_canvas(pixels, width, height);
}

void graphics_pop_canvas(void)
{
    if (!pushed.active) {
        return;
    }
    pushed.active = 0;
    canvas = pushed.canvas;
    screen_canvas = pushed.screen_canvas;
    canvas_redirected = pushed.canvas_redirected;
    translation.x = pushed.translation_x;
    translation.y = pushed.translation_y;
    clip_rectangle.x_start = pushed.clip_x_start;
    clip_rectangle.x_end = pushed.clip_x_end;
    clip_rectangle.y_start = pushed.clip_y_start;
    clip_rectangle.y_end = pushed.clip_y_end;
}

void graphics_draw_scaled_from_buffer(const color_t *src, int src_stride, int src_x, int src_y,
    int src_width, int src_height, int dst_x, int dst_y, int dst_width, int dst_height)
{
    if (src_width <= 0 || src_height <= 0 || dst_width <= 0 || dst_height <= 0) {
        return;
    }
    const clip_info *current_clip = graphics_get_clip_info(dst_x, dst_y, dst_width, dst_height);
    if (!current_clip->is_visible) {
        return;
    }
    int x_start = current_clip->clipped_pixels_left;
    int x_end = dst_width - current_clip->clipped_pixels_right;
    int y_start = current_clip->clipped_pixels_top;
    int y_end = dst_height - current_clip->clipped_pixels_bottom;

    // 16.16 fixed point steps through the source
    int64_t x_step = ((int64_t) src_width << 16) / dst_width;
    int64_t y_step = ((int64_t) src_height << 16) / dst_height;
    for (int dy = y_start; dy < y_end; dy++) {
        int sy = src_y + (int) ((dy * y_step) >> 16);
        const color_t *src_row = &src[sy * src_stride + src_x];
        color_t *dst = graphics_get_pixel(dst_x + x_start, dst_y + dy);
        int64_t sx_fixed = x_start * x_step;
        for (int dx = x_start; dx < x_end; dx++) {
            *dst++ = src_row[sx_fixed >> 16];
            sx_fixed += x_step;
        }
    }
}

static void translate_clip(int dx, int dy)
{
    clip_rectangle.x_start -= dx;
    clip_rectangle.x_end -= dx;
    clip_rectangle.y_start -= dy;
    clip_rectangle.y_end -= dy;
}

static void set_translation(int x, int y)
{
    int dx = x - translation.x;
    int dy = y - translation.y;
    translation.x = x;
    translation.y = y;
    translate_clip(dx, dy);
}

void graphics_in_dialog(void)
{
    set_translation(screen_dialog_offset_x(), screen_dialog_offset_y());
}

void graphics_reset_dialog(void)
{
    set_translation(0, 0);
}

void graphics_set_clip_rectangle(int x, int y, int width, int height)
{
    clip_rectangle.x_start = x;
    clip_rectangle.x_end = x + width;
    clip_rectangle.y_start = y;
    clip_rectangle.y_end = y + height;
    // fix clip rectangle going over the edges of the screen
    if (translation.x + clip_rectangle.x_start < 0) {
        clip_rectangle.x_start = -translation.x;
    }
    if (translation.y + clip_rectangle.y_start < 0) {
        clip_rectangle.y_start = -translation.y;
    }
    if (translation.x + clip_rectangle.x_end > canvas.width) {
        clip_rectangle.x_end = canvas.width - translation.x;
    }
    if (translation.y + clip_rectangle.y_end > canvas.height) {
        clip_rectangle.y_end = canvas.height - translation.y;
    }
}

void graphics_reset_clip_rectangle(void)
{
    clip_rectangle.x_start = 0;
    clip_rectangle.x_end = canvas.width;
    clip_rectangle.y_start = 0;
    clip_rectangle.y_end = canvas.height;
    translate_clip(translation.x, translation.y);
}

static void set_clip_x(int x_offset, int width)
{
    clip.clipped_pixels_left = 0;
    clip.clipped_pixels_right = 0;
    if (width <= 0
        || x_offset + width <= clip_rectangle.x_start
        || x_offset >= clip_rectangle.x_end) {
        clip.clip_x = CLIP_INVISIBLE;
        clip.visible_pixels_x = 0;
        return;
    }
    if (x_offset < clip_rectangle.x_start) {
        // clipped on the left
        clip.clipped_pixels_left = clip_rectangle.x_start - x_offset;
        if (x_offset + width <= clip_rectangle.x_end) {
            clip.clip_x = CLIP_LEFT;
        } else {
            clip.clip_x = CLIP_BOTH;
            clip.clipped_pixels_right = x_offset + width - clip_rectangle.x_end;
        }
    } else if (x_offset + width > clip_rectangle.x_end) {
        clip.clip_x = CLIP_RIGHT;
        clip.clipped_pixels_right = x_offset + width - clip_rectangle.x_end;
    } else {
        clip.clip_x = CLIP_NONE;
    }
    clip.visible_pixels_x = width - clip.clipped_pixels_left - clip.clipped_pixels_right;
}

static void set_clip_y(int y_offset, int height)
{
    clip.clipped_pixels_top = 0;
    clip.clipped_pixels_bottom = 0;
    if (height <= 0
        || y_offset + height <= clip_rectangle.y_start
        || y_offset >= clip_rectangle.y_end) {
        clip.clip_y = CLIP_INVISIBLE;
    } else if (y_offset < clip_rectangle.y_start) {
        // clipped on the top
        clip.clipped_pixels_top = clip_rectangle.y_start - y_offset;
        if (y_offset + height <= clip_rectangle.y_end) {
            clip.clip_y = CLIP_TOP;
        } else {
            clip.clip_y = CLIP_BOTH;
            clip.clipped_pixels_bottom = y_offset + height - clip_rectangle.y_end;
        }
    } else if (y_offset + height > clip_rectangle.y_end) {
        clip.clip_y = CLIP_BOTTOM;
        clip.clipped_pixels_bottom = y_offset + height - clip_rectangle.y_end;
    } else {
        clip.clip_y = CLIP_NONE;
    }
    clip.visible_pixels_y = height - clip.clipped_pixels_top - clip.clipped_pixels_bottom;
}

const clip_info *graphics_get_clip_info(int x, int y, int width, int height)
{
    set_clip_x(x, width);
    set_clip_y(y, height);
    if (clip.clip_x == CLIP_INVISIBLE || clip.clip_y == CLIP_INVISIBLE) {
        clip.is_visible = 0;
    } else {
        clip.is_visible = 1;
    }
    return &clip;
}

void graphics_save_to_buffer(int x, int y, int width, int height, color_t *buffer)
{
    const clip_info *current_clip = graphics_get_clip_info(x, y, width, height);
    if (!current_clip->is_visible) {
        return;
    }
    int min_x = x + current_clip->clipped_pixels_left;
    int min_dy = current_clip->clipped_pixels_top;
    int max_dy = height - current_clip->clipped_pixels_bottom;
    for (int dy = min_dy; dy < max_dy; dy++) {
        memcpy(&buffer[dy * width], graphics_get_pixel(min_x, y + dy),
            sizeof(color_t) * current_clip->visible_pixels_x);
    }
}

void graphics_draw_from_buffer(int x, int y, int width, int height, const color_t *buffer)
{
    const clip_info *current_clip = graphics_get_clip_info(x, y, width, height);
    if (!current_clip->is_visible) {
        return;
    }
    int min_x = x + current_clip->clipped_pixels_left;
    int min_dy = current_clip->clipped_pixels_top;
    int max_dy = height - current_clip->clipped_pixels_bottom;
    for (int dy = min_dy; dy < max_dy; dy++) {
        memcpy(graphics_get_pixel(min_x, y + dy), &buffer[dy * width],
            sizeof(color_t) * current_clip->visible_pixels_x);
    }
}

void graphics_draw_rotated_from_buffer(const color_t *src, int src_stride, int src_x, int src_y,
    int src_width, int src_height, int dst_x, int dst_y, int dst_width, int dst_height,
    double angle_degrees, double y_aspect)
{
    if (src_width <= 0 || src_height <= 0 || dst_width <= 0 || dst_height <= 0 || y_aspect <= 0) {
        return;
    }
    const clip_info *current_clip = graphics_get_clip_info(dst_x, dst_y, dst_width, dst_height);
    if (!current_clip->is_visible) {
        return;
    }
    int x_start = current_clip->clipped_pixels_left;
    int x_end = dst_width - current_clip->clipped_pixels_right;
    int y_start = current_clip->clipped_pixels_top;
    int y_end = dst_height - current_clip->clipped_pixels_bottom;

    // For every destination pixel d (relative to the destination centre) the source pixel is
    //   s = S^-1 * R(-angle) * S * (d * scale), with S = diag(1, y_aspect),
    // i.e. the inverse of turning the source by +angle on the squashed ground plane.
    double radians = angle_degrees * 3.14159265358979323846 / 180.0;
    double c = cos(radians);
    double s = sin(radians);
    double scale_x = (double) src_width / dst_width;
    double scale_y = (double) src_height / dst_height;
    // source = centre + [a b; e f] * d
    double a = c * scale_x;
    double b = s * y_aspect * scale_y;
    double e = -s / y_aspect * scale_x;
    double f = c * scale_y;
    double dst_cx = dst_width / 2.0;
    double dst_cy = dst_height / 2.0;
    double src_cx = src_x + src_width / 2.0;
    double src_cy = src_y + src_height / 2.0;

    int64_t step_x = (int64_t) (a * 65536.0);
    int64_t step_y = (int64_t) (e * 65536.0);
    for (int dy = y_start; dy < y_end; dy++) {
        double ry = dy + 0.5 - dst_cy;
        double rx = x_start + 0.5 - dst_cx;
        int64_t sx = (int64_t) ((src_cx + a * rx + b * ry) * 65536.0);
        int64_t sy = (int64_t) ((src_cy + e * rx + f * ry) * 65536.0);
        color_t *dst = graphics_get_pixel(dst_x + x_start, dst_y + dy);
        for (int dx = x_start; dx < x_end; dx++) {
            int px = (int) (sx >> 16);
            int py = (int) (sy >> 16);
            if (px >= src_x && px < src_x + src_width && py >= src_y && py < src_y + src_height) {
                *dst = src[py * src_stride + px];
            } else {
                *dst = COLOR_BLACK;
            }
            dst++;
            sx += step_x;
            sy += step_y;
        }
    }
}

color_t *graphics_get_pixel(int x, int y)
{
    return &canvas.pixels[(translation.y + y) * canvas.width + (translation.x + x)];
}

void graphics_clear_screen(void)
{
    memset(canvas.pixels, 0, sizeof(color_t) * canvas.width * canvas.height);
}

void graphics_draw_vertical_line(int x, int y1, int y2, color_t color)
{
    if (x < clip_rectangle.x_start || x >= clip_rectangle.x_end) {
        return;
    }
    int y_min = y1 < y2 ? y1 : y2;
    int y_max = y1 < y2 ? y2 : y1;
    y_min = y_min < clip_rectangle.y_start ? clip_rectangle.y_start : y_min;
    y_max = y_max >= clip_rectangle.y_end ? clip_rectangle.y_end - 1 : y_max;
    color_t *pixel = graphics_get_pixel(x, y_min);
    color_t *end_pixel = pixel + ((y_max - y_min) * canvas.width);
    while (pixel <= end_pixel) {
        *pixel = color;
        pixel += canvas.width;
    }
}

void graphics_draw_horizontal_line(int x1, int x2, int y, color_t color)
{
    if (y < clip_rectangle.y_start || y >= clip_rectangle.y_end) {
        return;
    }
    int x_min = x1 < x2 ? x1 : x2;
    int x_max = x1 < x2 ? x2 : x1;
    x_min = x_min < clip_rectangle.x_start ? clip_rectangle.x_start : x_min;
    x_max = x_max >= clip_rectangle.x_end ? clip_rectangle.x_end - 1 : x_max;
    color_t *pixel = graphics_get_pixel(x_min, y);
    color_t *end_pixel = pixel + (x_max - x_min);
    while (pixel <= end_pixel) {
        *pixel = color;
        ++pixel;
    }
}

void graphics_draw_rect(int x, int y, int width, int height, color_t color)
{
    graphics_draw_horizontal_line(x, x + width - 1, y, color);
    graphics_draw_horizontal_line(x, x + width - 1, y + height - 1, color);
    graphics_draw_vertical_line(x, y, y + height - 1, color);
    graphics_draw_vertical_line(x + width - 1, y, y + height - 1, color);
}

void graphics_draw_inset_rect(int x, int y, int width, int height)
{
    graphics_draw_horizontal_line(x, x + width - 1, y, COLOR_INSET_DARK);
    graphics_draw_vertical_line(x + width - 1, y, y + height - 1, COLOR_INSET_LIGHT);
    graphics_draw_horizontal_line(x, x + width - 1, y + height - 1, COLOR_INSET_LIGHT);
    graphics_draw_vertical_line(x, y, y + height - 1, COLOR_INSET_DARK);
}

void graphics_fill_rect(int x, int y, int width, int height, color_t color)
{
    for (int yy = y; yy < height + y; yy++) {
        graphics_draw_horizontal_line(x, x + width - 1, yy, color);
    }
}

void graphics_shade_rect(int x, int y, int width, int height, int darkness)
{
    const clip_info *cur_clip = graphics_get_clip_info(x, y, width, height);
    if (!cur_clip->is_visible) {
        return;
    }
    for (int yy = y + cur_clip->clipped_pixels_top; yy < y + height - cur_clip->clipped_pixels_bottom; yy++) {
        for (int xx = x + cur_clip->clipped_pixels_left; xx < x + width - cur_clip->clipped_pixels_right; xx++) {
            color_t *pixel = graphics_get_pixel(xx, yy);
            int r = (*pixel & 0xff0000) >> 16;
            int g = (*pixel & 0xff00) >> 8;
            int b = (*pixel & 0xff);
            int grey = (r + g + b) / 3 >> darkness;
            color_t new_pixel = (color_t) (grey << 16 | grey << 8 | grey);
            *pixel = new_pixel;
        }
    }
}
