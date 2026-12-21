#ifndef RENDER3D_RASTER_H
#define RENDER3D_RASTER_H

/**
 * @file
 * Software triangle rasterizer with a depth buffer. Draws into any 32-bit pixel buffer,
 * so the 3D view can be drawn straight into the game's own screen canvas.
 */

#include "graphics/color.h"
#include "render3d/math3d.h"

typedef struct {
    float x, y, z;
    color_t color; // already lit
} r3d_vertex;

typedef struct {
    int triangles_submitted;
    int triangles_drawn;
} r3d_stats;

/**
 * Starts a frame. Pixels are written to pixels[y * stride + x] for x in [x, x + width) and
 * y in [y, y + height). The depth buffer is cleared, the colour buffer is not.
 */
void r3d_begin(color_t *pixels, int stride, int x, int y, int width, int height);

/** Sets the camera: view and projection matrices, and the eye position (for fog). */
void r3d_set_camera(const mat4 *view, const mat4 *projection, vec3 eye);

/** Linear fog towards fog_color between start and end distance from the eye. end <= 0 disables fog. */
void r3d_set_fog(color_t fog_color, float start, float end);

/**
 * Draws a list of triangles (3 vertices each), offset by (dx, dy, dz) and turned around the
 * vertical axis by yaw radians (applied before the offset).
 * Triangles facing away from the camera are skipped unless double_sided is set.
 */
void r3d_draw(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided);

/**
 * Like r3d_draw, but every vertex colour is multiplied by tint (0xRRGGBB, 0xffffff = unchanged).
 */
void r3d_draw_tinted(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided, color_t tint);

/** Draws a straight line in world space on top of everything already drawn (no depth test). */
void r3d_draw_line(vec3 a, vec3 b, color_t color);

/** Projects a world point to screen. Returns 0 if it is behind the camera. */
int r3d_project(vec3 p, float *screen_x, float *screen_y);

/**
 * Depth of the last drawn frame at a point of the viewport, given as fractions (0..1) of its
 * width and height. Returns 1/w (w = distance along the view direction), or 0 if nothing was
 * drawn there.
 */
float r3d_depth_at(float u, float v);

/** Returns 1 if the axis-aligned box may be visible (frustum test). */
int r3d_box_visible(vec3 min, vec3 max);

const r3d_stats *r3d_get_stats(void);

/** Releases the depth buffer */
void r3d_free(void);

#endif // RENDER3D_RASTER_H
