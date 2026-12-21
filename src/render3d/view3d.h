#ifndef RENDER3D_VIEW3D_H
#define RENDER3D_VIEW3D_H

/**
 * @file
 * Draws a complete 3D frame of the city (sky, terrain, buildings, walkers) into a pixel buffer.
 */

#include "graphics/color.h"
#include "render3d/camera.h"

/**
 * Renders the city seen by `camera` into pixels[y * stride + x] for the given rectangle.
 * `frame_out` (optional) receives the matrices used, for picking.
 */
void view3d_render(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d *camera, camera3d_frame *frame_out);

#endif // RENDER3D_VIEW3D_H
