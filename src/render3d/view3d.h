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

/** Looks for the time of day (a prototype of a few looks, for choosing between them) */
typedef enum {
    VIEW3D_TIME_DAY,
    VIEW3D_TIME_GOLDEN,   /**< low warm sun, cool shadows */
    VIEW3D_TIME_DUSK,     /**< blue hour: the lamps come on */
    VIEW3D_TIME_NIGHT,    /**< moonlit night with warm lamps and lit windows */
    VIEW3D_TIME_FESTIVAL, /**< dark night, many coloured lanterns */
    VIEW3D_TIME_COUNT
} view3d_time_style;

void view3d_set_time(int time);
int view3d_time(void);

/** Moves the clock of the flickering flames on (for tests) */
void view3d_add_seconds(float seconds);

#endif // RENDER3D_VIEW3D_H
